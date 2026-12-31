// WsmManager.exe — True Native Win32 + Windows 11 DWM Dark/Mica + Embedded WebView2 Desktop Application
// No external Edge browser window, no --app= flag, no browser chrome.
// Automatically starts wsmd.exe in the background and hosts the WSM Manager interface inside a native HWND.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wrl.h>
#include <WebView2.h>

#include "wsm/paths.hpp"
#include "wsm/event_log.hpp"
#include "wsm/manager_window.hpp"
#include "wsm/runtime_password.hpp"
#include "wsm/service_port.hpp"

#include <atomic>
#include <filesystem>
#include <string>
#include <thread>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {

ComPtr<ICoreWebView2Controller> g_controller;
ComPtr<ICoreWebView2> g_webview;
std::atomic<bool> g_password_busy{false};
wsm::runtime::ThemeMode g_theme_mode = wsm::runtime::ThemeMode::Auto;
bool g_system_light_theme = false;
wsm::runtime::ManagerZoomSetting g_zoom_setting{};
constexpr UINT kPasswordResult = WM_APP + 42;
struct PasswordResult { bool ok; std::string error; bool get = false; };
// A window that stayed black (#272): WebView2 failing, or the page not loading, was never said.
constexpr UINT_PTR kRetryTimer = 7;
std::wstring g_url;
int g_nav_failures = 0;
bool g_told = false;

// Said once; the window stays open. `hr` is the WebView2 or Windows error, for a report.
void tell_webview_problem(HWND hwnd, const wchar_t* what, HRESULT hr) {
    if (g_told) return;
    g_told = true;
    wchar_t code[16] = {};
    swprintf_s(code, L"0x%08X", static_cast<unsigned>(hr));
    {
        const std::wstring w = std::wstring(what) + L" (" + code + L")";
        std::string utf8(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr)), '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, utf8.data(), static_cast<int>(utf8.size()), nullptr, nullptr);
        if (!utf8.empty()) utf8.pop_back();
        wsm::core::log_event(wsm::core::resolve_wsm_root(), wsm::core::LogLevel::Error, "window", utf8);
    }
    std::wstring text = std::wstring(what) + L"\n\n(" + code + L")";
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || hr == HRESULT_FROM_WIN32(ERROR_PRODUCT_UNINSTALLED) ||
        hr == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)) {
        text += L"\n\nMicrosoft Edge WebView2 Runtime, which draws this window, seems to be missing. Open Microsoft's "
                L"download page now? Install the Evergreen runtime, then start WSM again.";
        if (MessageBoxW(hwnd, text.c_str(), L"WSM", MB_YESNO | MB_ICONWARNING) == IDYES)
            ShellExecuteW(nullptr, L"open", L"https://developer.microsoft.com/microsoft-edge/webview2/", nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    text += L"\n\nRestart Windows and start WSM again. If the window stays empty, repair \"Microsoft Edge WebView2 Runtime\" "
            L"in Windows Settings > Apps, and send WSM's diagnostics (in the tray icon's menu) with a report.";
    MessageBoxW(hwnd, text.c_str(), L"WSM", MB_OK | MB_ICONWARNING);
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::wstring json_string(const std::wstring& value) {
    std::wstring out = L"\"";
    for (wchar_t c : value) {
        if (c == L'\\' || c == L'\"') { out += L'\\'; out += c; }
        else if (c == L'\n') out += L"\\n";
        else if (c == L'\r') out += L"\\r";
        else if (c == L'\t') out += L"\\t";
        else if (c >= 32) out += c;
    }
    return out + L"\"";
}

std::string wide_to_utf8(const std::wstring& s) {
    if (s.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len, nullptr, nullptr);
    return out;
}

RECT get_monitor_work_area(HWND hwnd) {
    HMONITOR mon = nullptr;
    if (hwnd) {
        mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    } else {
        POINT pt{};
        GetCursorPos(&pt);
        mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (mon && GetMonitorInfoW(mon, &mi)) {
        return mi.rcWork;
    }
    RECT fallback{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    return fallback;
}

UINT get_window_dpi(HWND hwnd) {
    const UINT dpi = hwnd ? GetDpiForWindow(hwnd) : GetDpiForSystem();
    return wsm::runtime::normalize_dpi(dpi);
}

void apply_window_theme(HWND hwnd) {
    const auto eff = wsm::runtime::resolve_effective_theme(g_theme_mode, g_system_light_theme);
    const BOOL dark = eff == wsm::runtime::EffectiveTheme::Dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    const COLORREF caption = dark ? RGB(16, 18, 26) : RGB(246, 247, 251);
    const COLORREF caption_text = dark ? RGB(243, 245, 251) : RGB(16, 19, 26);
    DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
    DwmSetWindowAttribute(hwnd, 36 /* DWMWA_TEXT_COLOR */, &caption_text, sizeof(caption_text));
    DWORD backdrop = 2; /* DWMSBT_MAINWINDOW (Mica) */
    DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdrop, sizeof(backdrop));

    if (g_webview) {
        ComPtr<ICoreWebView2_13> wv13;
        ComPtr<ICoreWebView2Profile> profile;
        if (SUCCEEDED(g_webview.As(&wv13)) && SUCCEEDED(wv13->get_Profile(&profile)) && profile) {
            const COREWEBVIEW2_PREFERRED_COLOR_SCHEME scheme =
                g_theme_mode == wsm::runtime::ThemeMode::Light ? COREWEBVIEW2_PREFERRED_COLOR_SCHEME_LIGHT
                : g_theme_mode == wsm::runtime::ThemeMode::Dark ? COREWEBVIEW2_PREFERRED_COLOR_SCHEME_DARK
                : COREWEBVIEW2_PREFERRED_COLOR_SCHEME_AUTO;
            profile->put_PreferredColorScheme(scheme);
        }
    }
    InvalidateRect(hwnd, nullptr, TRUE);
}

void apply_window_zoom(HWND hwnd) {
    if (!g_controller) return;
    const RECT work = get_monitor_work_area(hwnd);
    const UINT dpi = get_window_dpi(hwnd);
    const int effective_pct = wsm::runtime::resolve_effective_zoom_percent(
        g_zoom_setting, work.right - work.left, work.bottom - work.top, dpi);
    g_controller->put_ZoomFactor(static_cast<double>(effective_pct) / 100.0);
}

void fit_window_to_screen(HWND hwnd) {
    if (IsZoomed(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    const RECT work = get_monitor_work_area(hwnd);
    const UINT dpi = get_window_dpi(hwnd);
    const auto r = wsm::runtime::compute_initial_window_rect(work, dpi);
    SetWindowPos(hwnd, nullptr, r.x, r.y, r.width, r.height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void send_host_appearance(HWND hwnd) {
    if (!g_webview) return;
    const RECT work = get_monitor_work_area(hwnd);
    const int work_w = std::max<int>(1, static_cast<int>(work.right - work.left));
    const int work_h = std::max<int>(1, static_cast<int>(work.bottom - work.top));
    const UINT dpi = get_window_dpi(hwnd);
    const int dpi_scale = wsm::runtime::dpi_to_scale_percent(dpi);
    const int logical_w = static_cast<int>(std::lround(static_cast<double>(work_w) * 96.0 / dpi));
    const int logical_h = static_cast<int>(std::lround(static_cast<double>(work_h) * 96.0 / dpi));
    const int recommended = wsm::runtime::recommend_manager_zoom_percent(work_w, work_h, dpi);
    const int effective_zoom = wsm::runtime::resolve_effective_zoom_percent(g_zoom_setting, work_w, work_h, dpi);
    const auto eff_theme = wsm::runtime::resolve_effective_theme(g_theme_mode, g_system_light_theme);

    std::wstring json = L"{\"type\":\"hostAppearance\""
        L",\"themeMode\":" + json_string(utf8_to_wide(wsm::runtime::theme_mode_name(g_theme_mode))) +
        L",\"systemTheme\":" + json_string(g_system_light_theme ? L"light" : L"dark") +
        L",\"effectiveTheme\":" + json_string(utf8_to_wide(wsm::runtime::effective_theme_name(eff_theme))) +
        L",\"zoomMode\":" + json_string(g_zoom_setting.is_auto ? L"auto" : L"custom") +
        L",\"zoomPercent\":" + std::to_wstring(effective_zoom) +
        L",\"recommendedZoom\":" + std::to_wstring(recommended) +
        L",\"dpi\":" + std::to_wstring(dpi) +
        L",\"dpiScale\":" + std::to_wstring(dpi_scale) +
        L",\"workWidth\":" + std::to_wstring(work_w) +
        L",\"workHeight\":" + std::to_wstring(work_h) +
        L",\"logicalWidth\":" + std::to_wstring(logical_w) +
        L",\"logicalHeight\":" + std::to_wstring(logical_h) + L"}";
    g_webview->PostWebMessageAsJson(json.c_str());
}

void send_password_result(const wchar_t* action, bool ok, const std::string& value) {
    if (!g_webview) return;
    std::wstring json = L"{\"type\":\"runtimePassword\",\"action\":" + json_string(action) +
        L",\"ok\":" + (ok ? L"true" : L"false") + (ok && wcscmp(action, L"get") == 0 ? L",\"password\":" : L",\"message\":") +
        json_string(utf8_to_wide(value)) + L"}";
    g_webview->PostWebMessageAsJson(json.c_str());
}

// Wakes (resumes or boots) the macOS runtime through wsmd, so a password change never fails only
// because the runtime was paused while idle. Waits for wsmd's answer, at most ~3 minutes.
void wake_runtime() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s != INVALID_SOCKET) {
        DWORD timeout = 180000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(17421);
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
            const char req[] = "POST /api/vm/start HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            send(s, req, static_cast<int>(sizeof(req) - 1), 0);
            char buf[512];
            while (recv(s, buf, sizeof(buf), 0) > 0) {}
        }
        closesocket(s);
    }
    WSACleanup();
}

std::wstring exe_dir() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::filesystem::path(buf).parent_path().wstring();
}

// False only when wsmd can't run because another program holds its port; the user has been told.
bool ensure_wsmd_running() {
    if (wsm::runtime::service_listening()) return true;
    std::wstring wsmd_path = exe_dir() + L"\\wsmd.exe";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(wsmd_path.c_str(), nullptr, nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, exe_dir().c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        bool exited = false;
        for (int i = 0; i < 40 && !exited; ++i) {
            exited = WaitForSingleObject(pi.hProcess, 80) == WAIT_OBJECT_0;
            if (wsm::runtime::service_listening()) { exited = false; break; }
        }
        CloseHandle(pi.hProcess);
        if (exited) {
            const std::wstring conflict = wsm::runtime::port_conflict_message();
            if (!conflict.empty()) {
                MessageBoxW(nullptr, conflict.c_str(), L"WSM", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
                return false;
            }
        }
    }
    return true;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case kPasswordResult: {
            auto* result = reinterpret_cast<PasswordResult*>(lParam);
            g_password_busy = false;
            if (result) { send_password_result(result->get ? L"get" : L"set", result->ok, result->error); delete result; }
            return 0;
        }
        case WM_TIMER:
            if (wParam == kRetryTimer) {
                KillTimer(hwnd, kRetryTimer);
                if (g_webview && !g_url.empty()) g_webview->Navigate(g_url.c_str());
            }
            return 0;
        case WM_SIZE:
            if (g_controller) {
                RECT bounds{};
                GetClientRect(hwnd, &bounds);
                g_controller->put_Bounds(bounds);
            }
            return 0;
        case WM_SETFOCUS:
            // Keyboard focus goes on to the page. Without it a screen reader (NVDA) found nothing
            // to read after switching back to WSM, until OCR clicked into the page (#187).
            if (g_controller) g_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            return 0;
        case WM_ERASEBKGND: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            const auto eff = wsm::runtime::resolve_effective_theme(g_theme_mode, g_system_light_theme);
            const COLORREF bg = eff == wsm::runtime::EffectiveTheme::Dark ? RGB(16, 18, 26) : RGB(246, 247, 251);
            HBRUSH brush = CreateSolidBrush(bg);
            FillRect(hdc, &rc, brush);
            DeleteObject(brush);
            return 1;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            const auto min_size = wsm::runtime::compute_min_track_size(
                get_monitor_work_area(hwnd), get_window_dpi(hwnd));
            mmi->ptMinTrackSize.x = min_size.width;
            mmi->ptMinTrackSize.y = min_size.height;
            return 0;
        }
        case WM_DPICHANGED: {
            if (const auto* suggested = reinterpret_cast<const RECT*>(lParam)) {
                HMONITOR mon = MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{};
                mi.cbSize = sizeof(mi);
                RECT work = (mon && GetMonitorInfoW(mon, &mi)) ? mi.rcWork : get_monitor_work_area(hwnd);
                const auto clamped = wsm::runtime::clamp_rect_to_work_area(*suggested, work);
                SetWindowPos(hwnd, nullptr, clamped.x, clamped.y, clamped.width, clamped.height,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            if (g_controller) {
                RECT bounds{};
                GetClientRect(hwnd, &bounds);
                g_controller->put_Bounds(bounds);
            }
            apply_window_zoom(hwnd);
            send_host_appearance(hwnd);
            return 0;
        }
        case WM_DISPLAYCHANGE: {
            if (!IsIconic(hwnd) && !IsZoomed(hwnd)) {
                RECT cur{};
                if (GetWindowRect(hwnd, &cur)) {
                    const auto clamped = wsm::runtime::clamp_rect_to_work_area(cur, get_monitor_work_area(hwnd));
                    if (clamped.x != cur.left || clamped.y != cur.top ||
                        clamped.width != (cur.right - cur.left) || clamped.height != (cur.bottom - cur.top)) {
                        SetWindowPos(hwnd, nullptr, clamped.x, clamped.y, clamped.width, clamped.height,
                                     SWP_NOZORDER | SWP_NOACTIVATE);
                    }
                }
            }
            apply_window_zoom(hwnd);
            send_host_appearance(hwnd);
            return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED: {
            const bool color_change = msg == WM_THEMECHANGED || !lParam ||
                _wcsicmp(reinterpret_cast<const wchar_t*>(lParam), L"ImmersiveColorSet") == 0;
            if (color_change) {
                g_system_light_theme = wsm::runtime::read_windows_apps_use_light_theme();
                apply_window_theme(hwnd);
                send_host_appearance(hwnd);
            }
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    if (!ensure_wsmd_running()) { CoUninitialize(); return 1; }

    const std::string wsm_root = wsm::core::resolve_wsm_root();
    g_theme_mode = wsm::runtime::read_manager_theme_mode(wsm_root);
    g_zoom_setting = wsm::runtime::read_manager_zoom_setting(wsm_root);
    g_system_light_theme = wsm::runtime::read_windows_apps_use_light_theme();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"WsmNativeManagerWindow";
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0));
    RegisterClassExW(&wc);

    const auto initial = wsm::runtime::compute_initial_window_rect(
        get_monitor_work_area(nullptr), get_window_dpi(nullptr));

    HWND hwnd = CreateWindowExW(
        0, L"WsmNativeManagerWindow", L"WSM",
        WS_OVERLAPPEDWINDOW, initial.x, initial.y, initial.width, initial.height,
        nullptr, nullptr, hInstance, nullptr
    );
    if (!hwnd) {
        CoUninitialize();
        return 1;
    }

    // Recompute with exact per-monitor DPI before first show, and apply adaptive Light/Dark + Mica.
    fit_window_to_screen(hwnd);
    apply_window_theme(hwnd);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    std::wstring user_data_dir = utf8_to_wide(wsm::core::resolve_wsm_root() + "\\cache\\webview2");
    // WebView2 keeps its data here; a folder it can't write to (a read-only portable copy) left the
    // window empty. Then it goes to the user's own local folder.
    std::error_code dir_ec;
    std::filesystem::create_directories(user_data_dir, dir_ec);
    const std::wstring probe = user_data_dir + L"\\.wsm-write-test";
    HANDLE probe_file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (probe_file == INVALID_HANDLE_VALUE) {
        PWSTR local = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local) {
            user_data_dir = std::wstring(local) + L"\\WSM\\webview2";
            std::filesystem::create_directories(user_data_dir, dir_ec);
        }
        CoTaskMemFree(local);
    } else {
        CloseHandle(probe_file);
    }

    const HRESULT started = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, user_data_dir.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [hwnd](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result) || !env) {
                    tell_webview_problem(hwnd, L"WSM couldn't start the part of Windows that draws its window.", result);
                    return S_OK;
                }
                env->CreateCoreWebView2Controller(
                    hwnd,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [hwnd](HRESULT res, ICoreWebView2Controller* ctrl) -> HRESULT {
                            if (FAILED(res) || !ctrl) {
                                tell_webview_problem(hwnd, L"WSM couldn't open its window's page.", res);
                                return S_OK;
                            }
                            g_controller = ctrl;
                            g_controller->get_CoreWebView2(&g_webview);

                            ComPtr<ICoreWebView2Settings> settings;
                            if (SUCCEEDED(g_webview->get_Settings(&settings))) {
                                settings->put_AreDefaultContextMenusEnabled(FALSE);
                                settings->put_AreDevToolsEnabled(FALSE);
                                settings->put_IsStatusBarEnabled(FALSE);
                                settings->put_IsZoomControlEnabled(FALSE);
                            }

                            RECT bounds{};
                            GetClientRect(hwnd, &bounds);
                            g_controller->put_Bounds(bounds);
                            // Transparent WebView so the window's Mica backdrop shows through.
                            ComPtr<ICoreWebView2Controller2> c2;
                            if (SUCCEEDED(g_controller.As(&c2))) c2->put_DefaultBackgroundColor({0, 0, 0, 0});
                            apply_window_theme(hwnd);
                            apply_window_zoom(hwnd);
                            if (GetFocus() == hwnd) g_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
                            const bool ready = std::filesystem::exists(wsm::core::resolve_wsm_root() + "\\runtime\\config\\runtime-ready.json");
                            std::wstring url = ready ? L"http://127.0.0.1:17421/" : L"http://127.0.0.1:17421/setup";
                            if (ready && wcsstr(GetCommandLineW(), L"--settings")) url += L"#settings";
                            // Drag and drop: the page posts dropped files ("install"); a web page
                            // can't see file paths, so the host reads them and hands them back.
                            g_webview->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [hwnd](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                        LPWSTR raw_source = nullptr;
                                        std::wstring source;
                                        if (SUCCEEDED(args->get_Source(&raw_source)) && raw_source) source = raw_source;
                                        CoTaskMemFree(raw_source);
                                        const std::wstring allowed = L"http://127.0.0.1:17421/";
                                        const bool trusted = source == allowed || source.rfind(allowed + L"#", 0) == 0;
                                        const bool same_origin = trusted || source == allowed + L"setup" ||
                                            source.rfind(allowed + L"setup#", 0) == 0 ||
                                            source.rfind(allowed + L"setup?", 0) == 0;
                                        LPWSTR raw_message = nullptr;
                                        if (same_origin && SUCCEEDED(args->TryGetWebMessageAsString(&raw_message)) && raw_message) {
                                            std::wstring message(raw_message); CoTaskMemFree(raw_message);
                                            if (message == L"appearance:get") {
                                                send_host_appearance(hwnd);
                                                return S_OK;
                                            }
                                            const std::wstring theme_prefix = L"appearance:theme:";
                                            if (message.rfind(theme_prefix, 0) == 0) {
                                                const std::string want = wide_to_utf8(message.substr(theme_prefix.size()));
                                                if (wsm::runtime::is_valid_theme_mode(want)) {
                                                    g_theme_mode = wsm::runtime::parse_theme_mode(want);
                                                    wsm::runtime::write_manager_theme_mode(wsm::core::resolve_wsm_root(), g_theme_mode);
                                                    apply_window_theme(hwnd);
                                                }
                                                send_host_appearance(hwnd);
                                                return S_OK;
                                            }
                                            const std::wstring zoom_prefix = L"appearance:zoom:";
                                            if (message.rfind(zoom_prefix, 0) == 0) {
                                                const std::string want = wide_to_utf8(message.substr(zoom_prefix.size()));
                                                wsm::runtime::ManagerZoomSetting parsed{};
                                                if (wsm::runtime::parse_zoom_setting(want, parsed)) {
                                                    g_zoom_setting = parsed;
                                                    wsm::runtime::write_manager_zoom_setting(wsm::core::resolve_wsm_root(), g_zoom_setting);
                                                    apply_window_zoom(hwnd);
                                                }
                                                send_host_appearance(hwnd);
                                                return S_OK;
                                            }
                                            if (message == L"appearance:fit") {
                                                fit_window_to_screen(hwnd);
                                                apply_window_zoom(hwnd);
                                                send_host_appearance(hwnd);
                                                return S_OK;
                                            }
                                            if (!trusted) return S_OK;
                                            if (message == L"runtime-password:capabilities") {
                                                send_password_result(L"capabilities", true, "");
                                                return S_OK;
                                            }
                                            if (message == L"runtime-password:get" &&
                                                wsm::runtime::runtime_password_pending(wsm::core::resolve_wsm_root())) {
                                                // An earlier change was interrupted: ask macOS which password it
                                                // accepts before showing one (off the UI thread; needs SSH).
                                                if (g_password_busy.exchange(true)) { send_password_result(L"get", false, "A password change is in progress."); return S_OK; }
                                                const std::string root = wsm::core::resolve_wsm_root();
                                                std::thread([hwnd, root] {
                                                    auto* result = new PasswordResult{};
                                                    result->get = true;
                                                    wake_runtime();
                                                    std::string error, password;
                                                    if (wsm::runtime::reconcile_runtime_password(root, error) &&
                                                        wsm::runtime::read_runtime_password(root, password, error)) {
                                                        result->ok = true; result->error = password;
                                                    } else {
                                                        result->ok = false; result->error = error;
                                                    }
                                                    if (!PostMessageW(hwnd, kPasswordResult, 0, reinterpret_cast<LPARAM>(result))) delete result;
                                                }).detach();
                                                return S_OK;
                                            }
                                            if (message == L"runtime-password:get") {
                                                std::string password, error;
                                                bool ok = !g_password_busy && wsm::runtime::read_runtime_password(wsm::core::resolve_wsm_root(), password, error);
                                                if (g_password_busy) error = "A password change is in progress.";
                                                send_password_result(L"get", ok, ok ? password : error);
                                                return S_OK;
                                            }
                                            const std::wstring prefix = L"runtime-password:set:";
                                            if (message.rfind(prefix, 0) == 0) {
                                                std::wstring proposed = message.substr(prefix.size());
                                                std::string password;
                                                for (wchar_t c : proposed) {
                                                    if (c < 32 || c > 126) { send_password_result(L"set", false, "Use standard printable characters without line breaks."); return S_OK; }
                                                    password.push_back(static_cast<char>(c));
                                                }
                                                if (g_password_busy.exchange(true)) { send_password_result(L"set", false, "A password change is already in progress."); return S_OK; }
                                                const std::string root = wsm::core::resolve_wsm_root();
                                                std::thread([hwnd, root, password] {
                                                    auto* result = new PasswordResult{};
                                                    try {
                                                        wake_runtime();
                                                        result->ok = wsm::runtime::change_runtime_password(root, password, result->error);
                                                    } catch (...) {
                                                        result->ok = false;
                                                        result->error = "The password change stopped unexpectedly. Check the runtime and any pending password file before retrying.";
                                                    }
                                                    if (!PostMessageW(hwnd, kPasswordResult, 0, reinterpret_cast<LPARAM>(result))) delete result;
                                                }).detach();
                                                return S_OK;
                                            }
                                        } else if (raw_message) CoTaskMemFree(raw_message);
                                        ComPtr<ICoreWebView2WebMessageReceivedEventArgs2> a2;
                                        ComPtr<ICoreWebView2ObjectCollectionView> objs;
                                        if (FAILED(ComPtr<ICoreWebView2WebMessageReceivedEventArgs>(args).As(&a2)) ||
                                            FAILED(a2->get_AdditionalObjects(&objs)) || !objs) return S_OK;
                                        UINT32 n = 0;
                                        objs->get_Count(&n);
                                        for (UINT32 i = 0; i < n; ++i) {
                                            ComPtr<IUnknown> o;
                                            ComPtr<ICoreWebView2File> file;
                                            LPWSTR path = nullptr;
                                            if (FAILED(objs->GetValueAtIndex(i, &o)) || FAILED(o.As(&file)) ||
                                                FAILED(file->get_Path(&path)) || !path) continue;
                                            std::wstring json = L"{\"installPath\":\"";
                                            for (const wchar_t* c = path; *c; ++c) {
                                                if (*c == L'\\' || *c == L'"') json += L'\\';
                                                json += *c;
                                            }
                                            json += L"\"}";
                                            CoTaskMemFree(path);
                                            if (g_webview) g_webview->PostWebMessageAsJson(json.c_str());
                                        }
                                        return S_OK;
                                    }).Get(),
                                nullptr);
                            // wsmd may still be starting (or was just restarted): try again for a
                            // minute instead of leaving an empty window.
                            g_webview->add_NavigationCompleted(
                                Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                    [hwnd](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                                        BOOL ok = FALSE;
                                        args->get_IsSuccess(&ok);
                                        if (ok) {
                                            g_nav_failures = 0;
                                            apply_window_zoom(hwnd);
                                            send_host_appearance(hwnd);
                                            return S_OK;
                                        }
                                        COREWEBVIEW2_WEB_ERROR_STATUS status{};
                                        args->get_WebErrorStatus(&status);
                                        if (status == COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED) return S_OK;
                                        if (++g_nav_failures <= 30) {
                                            if (g_nav_failures == 1) ensure_wsmd_running();   // once: it may show a message
                                            SetTimer(hwnd, kRetryTimer, 2000, nullptr);
                                        } else {
                                            tell_webview_problem(hwnd, L"WSM's service didn't answer, so its window has nothing to show.",
                                                                 HRESULT_FROM_WIN32(static_cast<DWORD>(status)));
                                        }
                                        return S_OK;
                                    }).Get(),
                                nullptr);
                            // The page's own process can end (a graphics driver reset, low memory):
                            // load it again rather than stay black.
                            g_webview->add_ProcessFailed(
                                Callback<ICoreWebView2ProcessFailedEventHandler>(
                                    [hwnd](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* args) -> HRESULT {
                                        COREWEBVIEW2_PROCESS_FAILED_KIND kind{};
                                        args->get_ProcessFailedKind(&kind);
                                        if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED)
                                            tell_webview_problem(hwnd, L"The part of Windows that draws WSM's window stopped. Close WSM and open it again.", E_FAIL);
                                        else if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED ||
                                                 kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE)
                                            SetTimer(hwnd, kRetryTimer, 1000, nullptr);
                                        return S_OK;
                                    }).Get(),
                                nullptr);
                            g_url = url;
                            g_webview->Navigate(url.c_str());
                            return S_OK;
                        }
                    ).Get()
                );
                return S_OK;
            }
        ).Get()
    );

    if (FAILED(started)) tell_webview_problem(hwnd, L"WSM couldn't start the part of Windows that draws its window.", started);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_webview.Reset();
    g_controller.Reset();
    CoUninitialize();
    return 0;
}
