// WSM in a folder with non-ASCII characters (a Russian Windows user name, #304): the QMP socket
// QEMU is told to make, WSM's clients, and the file QEMU is told to write a screendump to.
#include "wsm/qemu_extra_args.hpp"
#include "wsm/qmp_unix.hpp"
#include <winsock2.h>
#include <afunix.h>
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

namespace fs = std::filesystem;

#define CHECK(x) do { if (!(x)) { std::cerr << "FAILED line " << __LINE__ << ": " #x "\n"; return false; } } while (0)

static bool ascii(const std::string& s) {
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x80; });
}
static std::string narrow(const std::wstring& w, UINT cp) {
    BOOL lost = FALSE;
    const bool utf8 = cp == CP_UTF8;
    const DWORD flags = utf8 ? 0 : WC_NO_BEST_FIT_CHARS;
    std::string s(w.size() * 4, '\0');
    const int n = WideCharToMultiByte(cp, flags, w.data(), static_cast<int>(w.size()), s.data(),
                                      static_cast<int>(s.size()), nullptr, utf8 ? nullptr : &lost);
    s.resize(lost || n < 0 ? 0 : n);
    return s;
}
static bool read_line(SOCKET s, std::string& out) {
    out.clear(); char c;
    while (recv(s, &c, 1, 0) == 1) { if (c == '\n') return true; out += c; }
    return false;
}

// Plays QEMU: binds exactly the bytes `server_path`, answers one command, returns it in `request`.
template <class Client>
static bool serve_one(const std::string& server_path, std::string& request, Client client) {
    SOCKADDR_UN address{}; address.sun_family = AF_UNIX;
    CHECK(server_path.size() < sizeof(address.sun_path));
    std::memcpy(address.sun_path, server_path.c_str(), server_path.size() + 1);
    SOCKET listener = socket(AF_UNIX, SOCK_STREAM, 0);
    CHECK(listener != INVALID_SOCKET);
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) || listen(listener, 1)) {
        std::cerr << "bind/listen: " << WSAGetLastError() << "\n";
        closesocket(listener);
        return false;
    }
    std::thread server([&] {
        // A client that can't reach the socket must fail the test, not hang it.
        fd_set ready; FD_ZERO(&ready); FD_SET(listener, &ready);
        timeval wait{5, 0};
        if (select(0, &ready, nullptr, nullptr, &wait) != 1) return;
        SOCKET c = accept(listener, nullptr, nullptr);
        DWORD timeout = 3000;
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        send(c, "{\"QMP\":{}}\n", 11, 0);
        std::string line;
        if (read_line(c, line)) send(c, "{\"return\":{}}\n", 14, 0);
        if (read_line(c, request)) send(c, "{\"return\":{}}\n", 14, 0);
        closesocket(c);
    });
    const bool ok = client();
    server.join(); closesocket(listener);
    return ok;
}

static std::string between(const std::string& s, const std::string& a, const std::string& b) {
    const auto from = s.find(a);
    if (from == std::string::npos) return {};
    const auto to = s.find(b, from + a.size());
    return to == std::string::npos ? std::string{} : s.substr(from + a.size(), to - from - a.size());
}

// False where Windows makes no 8.3 names (turned off per drive): nothing ASCII names the folder.
static bool has_ascii_name(const fs::path& dir) {
    WIN32_FIND_DATAW found{};
    HANDLE h = FindFirstFileW(dir.c_str(), &found);
    if (h == INVALID_HANDLE_VALUE) return false;
    FindClose(h);
    const std::wstring name = found.cAlternateFileName;
    return !name.empty() && std::all_of(name.begin(), name.end(), [](wchar_t c) { return c < 0x80; });
}

// The options for QEMU and WSM's clients, as WSM uses them: a path in this PC's ANSI code page.
static bool test_sockets_and_screendump(const fs::path& base) {
    std::wstring name; std::string vm_dir;
    for (const wchar_t* candidate : {L"\u0422\u0435\u0441\u0442", L"Zo\u00EB", L"\u0E01\u0E02", L"\u7528\u6237", L"\u30E6\u30FC"}) {
        vm_dir = narrow((base / candidate).wstring(), CP_ACP);
        if (!vm_dir.empty()) { name = candidate; break; }
    }
    CHECK(!vm_dir.empty());
    CHECK(!ascii(vm_dir));
    const fs::path dir = base / name;
    fs::create_directories(dir);
    if (!has_ascii_name(dir) && GetACP() != CP_UTF8) {
        std::cout << "No 8.3 names on this drive: checking that WSM says so instead of starting QEMU.\n";
        std::string err;
        CHECK(!wsm::runtime::qemu_folder_problem(vm_dir).empty());
        CHECK(!wsm::core::QmpUnixClient(vm_dir + "\\qmp.sock").capture_screendump_ppm(vm_dir + "\\screen.ppm", err) && !err.empty());
        return true;
    }
    CHECK(wsm::runtime::qemu_folder_problem(vm_dir).empty());
    CHECK(GetACP() == CP_UTF8 || ascii(wsm::runtime::reims_data_home(vm_dir)));
    const std::string server = between(wsm::runtime::wsm_base_extra_args(vm_dir), "unix:", ",server=on");
    std::string request, response;
    CHECK(serve_one(server, request, [&] {
        return wsm::core::QmpUnixClient(vm_dir + "\\qmp.sock").execute("{\"execute\":\"query-status\"}", response);
    }));
    CHECK(fs::remove(dir / "qmp.sock"));   // made in this folder, not next to it
    CHECK(serve_one(server, request, [&] {
        return wsm::core::QmpSession(vm_dir + "\\qmp.sock").execute("{\"execute\":\"query-status\"}", response);
    }));
    fs::remove(dir / "qmp.sock");
    // QEMU reads the name as JSON (UTF-8 only) and opens it in the ANSI code page: only ASCII is both.
    for (const bool session : {false, true}) {
        CHECK(serve_one(server, request, [&] {
            std::string err;
            return session ? wsm::core::QmpSession(vm_dir + "\\qmp.sock").capture_screendump_ppm(vm_dir + "\\screen.ppm", err)
                           : wsm::core::QmpUnixClient(vm_dir + "\\qmp.sock").capture_screendump_ppm(vm_dir + "\\screen.ppm", err);
        }));
        fs::remove(dir / "qmp.sock");
        const std::string file = between(request, "\"filename\":\"", "\"");
        CHECK(!file.empty());
        CHECK(GetACP() == CP_UTF8 || ascii(file));
        std::ofstream(file) << "P6";
        CHECK(fs::remove(dir / "screen.ppm"));
    }
    return true;
}

// The reporter's case on any PC: a Cyrillic folder, in the bytes a Russian Windows gives WSM.
static bool test_cyrillic(const fs::path& base) {
    const std::wstring name = L"\u0422\u0435\u0441\u0442 \u0418\u0433\u0440\u044B";
    fs::create_directories(base / name / "vms");
    const std::string prefix = narrow(base.wstring(), 1251);
    if (prefix.empty()) { std::cout << "SKIPPED Cyrillic: the temp folder isn't in code page 1251.\n"; return true; }
    const std::string path = prefix + "\\" + narrow(name, 1251) + "\\vms";
    const std::string used = wsm::core::qemu_path(path, 1251);
    if (!has_ascii_name(base / name)) { CHECK(used.empty()); return true; }
    CHECK(!used.empty() && ascii(used));
    CHECK(fs::equivalent(used, base / name / "vms"));
    std::string request, response;
    CHECK(serve_one(used + "\\qmp.sock", request, [&] {
        return wsm::core::QmpUnixClient(used + "\\qmp.sock").execute("{\"execute\":\"query-status\"}", response);
    }));
    CHECK(fs::remove(base / name / "vms" / "qmp.sock"));
    return true;
}

static bool test_unchanged_paths() {
    // Byte for byte: existing vm.toml files hold these.
    const std::string dir = "C:\\Program Files\\WSM, x\\vms\\wsm-default";   // needn't exist
    CHECK(wsm::core::qemu_path(dir) == dir);
    CHECK(wsm::core::qemu_path("D:/WSM/qmp.sock") == "D:/WSM/qmp.sock");
    CHECK(wsm::core::qemu_path("").empty());
    CHECK(wsm::runtime::wsm_base_extra_args("D:\\WSM\\runtime\\reims-ctl\\vms\\wsm-default") ==
          " -qmp 'unix:D:/WSM/runtime/reims-ctl/vms/wsm-default/qmp.sock,server=on,wait=off'");
    CHECK(wsm::runtime::qemu_folder_problem(dir).empty());
    CHECK(wsm::runtime::reims_data_home("D:\\WSM") == "D:\\WSM\\runtime");
    // Windows set to UTF-8: QEMU already reads the same bytes both ways.
    CHECK(wsm::core::qemu_path("C:\\\xD0\xAE", CP_UTF8) == "C:\\\xD0\xAE");
    // A folder that isn't there has no short name.
    CHECK(wsm::core::qemu_path("C:\\wsm-missing-\xDE", 1251).empty());
    CHECK(!wsm::runtime::qemu_folder_problem("C:\\wsm-missing-\xDE").empty() || GetACP() == CP_UTF8);
    return true;
}

int main() {
    WSADATA winsock{};
    if (WSAStartup(MAKEWORD(2, 2), &winsock)) return 1;
    const fs::path base = fs::temp_directory_path() / ("wsm-u-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(base);
    const bool ok = test_unchanged_paths() && test_sockets_and_screendump(base) && test_cyrillic(base);
    std::error_code ec; fs::remove_all(base, ec);
    WSACleanup();
    if (!ok) return 1;
    std::cout << "Paths with non-ASCII characters are handled (code page " << GetACP() << ").\n";
}
