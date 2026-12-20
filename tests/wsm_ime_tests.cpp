// A Windows input method (Microsoft Pinyin, Japanese, Korean ...) on an app window takes every key:
// Windows then sends VK_PROCESSKEY, which names no key, and nothing reached macOS (#271, #125).
#include "wsm/compositor.hpp"
#include <windows.h>
#include <imm.h>
#include <iostream>
#include <string>

#define CHECK(x) do { if (!(x)) { std::cerr << "IME test failed at " << __LINE__ << ": " #x "\n"; return 1; } } while (0)

int main() {
    using namespace wsm::compositor;
    // A plain window has an input context, so the check below means something on this PC.
    HWND plain = CreateWindowExW(0, L"STATIC", L"plain", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(plain != nullptr);
    HIMC plain_context = ImmGetContext(plain);
    if (!plain_context) { std::cout << "SKIP: this session gives windows no input context\n"; return 77; }
    ImmReleaseContext(plain, plain_context);
    DestroyWindow(plain);

    RootlessCompositor compositor;
    std::string error;
    CHECK(compositor.start({}, error));
    const auto title = "WSM IME test " + std::to_string(GetCurrentProcessId());
    wsm::proto::WindowDescriptor descriptor{};
    descriptor.window_id = 91; descriptor.pid = GetCurrentProcessId(); descriptor.visible = 1;
    descriptor.style_flags = 1u << 3; descriptor.bounds = {80, 70, 400, 300};
    CHECK(compositor.create_or_update_window(descriptor, title));
    HWND hwnd = nullptr;
    for (int i = 0; i < 100 && !hwnd; ++i) { Sleep(10); hwnd = FindWindowA("WsmRootlessWindowClass", title.c_str()); }
    CHECK(hwnd != nullptr);
    Sleep(100);   // created, then set up, on the window thread
    HIMC context = ImmGetContext(hwnd);
    if (context) ImmReleaseContext(hwnd, context);
    CHECK(context == nullptr);
    compositor.stop();
    std::cout << "PASS: app windows take raw keys, whatever Windows input method is on\n";
}
