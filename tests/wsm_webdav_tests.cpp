// WebDAV share (~/Windows in macOS): requests that must never lose the user's Windows files.
#include "wsm/webdav_server.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <cctype>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

uint16_t test_port = 0;
const std::string kToken = "test-token-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64());

// Ask Windows for an unused loopback port. WebDavServer then exclusively binds
// it; if another process wins the race, startup fails before any request is sent.
uint16_t unused_port() {
    WSADATA w{};
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return 0;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof(a);
    uint16_t port = 0;
    if (s != INVALID_SOCKET && bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) == 0 &&
        getsockname(s, reinterpret_cast<sockaddr*>(&a), &len) == 0)
        port = ntohs(a.sin_port);
    if (s != INVALID_SOCKET) closesocket(s);
    WSACleanup();
    return port;
}

// "/<test-token>/C/Users/..." for a Windows path, each segment percent-encoded.
std::string url_for(const fs::path& p) {
    const auto u8 = p.u8string();
    const std::string s(u8.begin(), u8.end());
    std::string out = "/" + kToken + "/" + std::string(1, s[0]);
    for (size_t i = 2; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '\\') out += '/';
        else if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else { char hex[4]; std::snprintf(hex, sizeof(hex), "%%%02X", c); out += hex; }
    }
    return out;
}

// Sends raw bytes; with close_early the connection ends without reading an answer.
std::string send_request(const std::string& raw, bool close_early = false) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(test_port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) { closesocket(s); return {}; }
    DWORD timeout = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    size_t sent = 0;
    while (sent < raw.size()) {
        int n = send(s, raw.data() + sent, static_cast<int>(raw.size() - sent), 0);
        if (n <= 0) { closesocket(s); check(false, "send complete request"); return {}; }
        sent += static_cast<size_t>(n);
    }
    std::string reply;
    if (!close_early) {
        char buf[4096];
        int n;
        while ((n = recv(s, buf, sizeof(buf), 0)) > 0) reply.append(buf, n);
        check(n == 0, "read complete response without timeout or socket error");
    }
    closesocket(s);
    return reply;
}

std::string read_all(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}
// Use native FILETIME so the failing date really passes through filesystem
// metadata, rather than calling a replacement formatter or mocking the server.
bool set_timestamp(const fs::path& path, std::time_t seconds) {
    ULARGE_INTEGER ticks{};
    // Half a second avoids boundary rounding in the server's clock conversion.
    ticks.QuadPart = static_cast<ULONGLONG>(seconds + 11644473600LL) * 10000000ULL + 5000000ULL;
    FILETIME ft{ticks.LowPart, ticks.HighPart};
    HANDLE f = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES | FILE_READ_ATTRIBUTES,
                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    FILETIME actual{};
    bool ok = SetFileTime(f, nullptr, nullptr, &ft) != 0 &&
              GetFileTime(f, nullptr, nullptr, &actual) != 0 && CompareFileTime(&ft, &actual) == 0;
    CloseHandle(f);
    return ok;
}

bool timestamp_unchanged(const fs::path& path, std::time_t seconds) {
    HANDLE f = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    FILETIME ft{};
    const bool read = GetFileTime(f, nullptr, nullptr, &ft) != 0;
    CloseHandle(f);
    ULARGE_INTEGER actual{};
    actual.LowPart = ft.dwLowDateTime; actual.HighPart = ft.dwHighDateTime;
    const auto expected = static_cast<ULONGLONG>(seconds + 11644473600LL) * 10000000ULL + 5000000ULL;
    return read && actual.QuadPart == expected;
}

bool property_dates(const std::string& reply, const fs::path& path, const char* http, const char* iso) {
    const size_t begin = reply.find("<D:href>" + url_for(path) + "</D:href>");
    if (begin == std::string::npos) return false;
    const size_t end = reply.find("</D:response>", begin);
    if (end == std::string::npos) return false;
    const std::string entry = reply.substr(begin, end - begin);
    return entry.find(std::string("<D:getlastmodified>") + http + "</D:getlastmodified>") != std::string::npos &&
           entry.find(std::string("<D:creationdate>") + iso + "</D:creationdate>") != std::string::npos;
}
} // namespace

int main() {
    const fs::path dir = fs::temp_directory_path() / ("wsm-webdav-tests-" + kToken);
    if (!fs::create_directory(dir)) { std::printf("FAIL create isolated directory\n"); return 1; }
    test_port = unused_port();
    if (!test_port) { std::printf("FAIL allocate test port\n"); fs::remove_all(dir); return 1; }

    wsm::runtime::WebDavServer server(test_port, kToken);
    std::string err;
    if (!server.start(err)) { std::printf("FAIL server: %s\n", err.c_str()); return 1; }

    {   // Finder renames "photos" to "Photos": NTFS sees one folder, which must survive.
        fs::create_directories(dir / "photos");
        std::ofstream(dir / "photos" / "a.txt") << "keep me";
        std::string reply = send_request("MOVE " + url_for(dir / "photos") + " HTTP/1.1\r\nHost: x\r\n"
                                         "Destination: http://x" + url_for(dir / "Photos") + "\r\nConnection: close\r\n\r\n");
        check(read_all(dir / "Photos" / "a.txt") == "keep me", "case-only rename keeps the folder's files");
        bool renamed = false;
        for (const auto& e : fs::directory_iterator(dir)) renamed |= e.path().filename() == L"Photos";
        check(renamed, "case-only rename changes the name's case");
        check(reply.rfind("HTTP/1.1 2", 0) == 0, "case-only rename answers 2xx");
    }
    {   // A MOVE onto its own path changes nothing.
        std::ofstream(dir / "same.txt") << "same";
        send_request("MOVE " + url_for(dir / "same.txt") + " HTTP/1.1\r\nHost: x\r\n"
                     "Destination: http://x" + url_for(dir / "same.txt") + "\r\nConnection: close\r\n\r\n");
        check(read_all(dir / "same.txt") == "same", "MOVE onto itself keeps the file");
    }
    {   // An upload that stops halfway leaves the Windows file as it was.
        std::ofstream(dir / "doc.txt") << "original";
        send_request("PUT " + url_for(dir / "doc.txt") + " HTTP/1.1\r\nHost: x\r\nContent-Length: 100\r\n\r\npartial", true);
        for (int i = 0; i < 50 && read_all(dir / "doc.txt") != "original"; ++i) Sleep(100);
        Sleep(500);
        check(read_all(dir / "doc.txt") == "original", "interrupted PUT keeps the old file");
        size_t left = 0;
        for (const auto& e : fs::directory_iterator(dir)) left += e.path().filename() != L"doc.txt" &&
                                                                 e.path().filename().wstring().find(L"doc.txt") != std::wstring::npos;
        check(left == 0, "interrupted PUT leaves no partial file");
    }
    {   // A complete upload replaces the file.
        std::string reply = send_request("PUT " + url_for(dir / "doc.txt") + " HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n"
                                         "Connection: close\r\n\r\nnew");
        check(read_all(dir / "doc.txt") == "new", "complete PUT replaces the file");
        check(reply.rfind("HTTP/1.1 204", 0) == 0, "complete PUT over a file answers 204");
    }

    {   // A range that starts past the end: 416, never a Content-Length that wrapped around.
        std::ofstream(dir / "small.txt") << std::string(100, 'x');
        std::string reply = send_request("GET " + url_for(dir / "small.txt") + " HTTP/1.1\r\nHost: x\r\nRange: bytes=500-\r\n"
                                         "Connection: close\r\n\r\n");
        check(reply.rfind("HTTP/1.1 416", 0) == 0, "range past the end answers 416");
        check(reply.find("Content-Range: bytes */100") != std::string::npos, "416 names the file size");
        // A reversed range is ignored: the whole file, 200.
        reply = send_request("GET " + url_for(dir / "small.txt") + " HTTP/1.1\r\nHost: x\r\nRange: bytes=50-10\r\n"
                             "Connection: close\r\n\r\n");
        check(reply.rfind("HTTP/1.1 200", 0) == 0 && reply.find("Content-Length: 100\r\n") != std::string::npos,
              "reversed range sends the whole file");
        // A normal range still works.
        reply = send_request("GET " + url_for(dir / "small.txt") + " HTTP/1.1\r\nHost: x\r\nRange: bytes=10-19\r\n"
                             "Connection: close\r\n\r\n");
        check(reply.rfind("HTTP/1.1 206", 0) == 0 && reply.find("Content-Length: 10\r\n") != std::string::npos,
              "range inside the file answers 206 with its length");
    }

    {   // Real requests in this test process only: no installed WSM or guest.
        struct DateCase { const char* name; std::time_t seconds; const char* http; const char* iso; bool supported; };
        const DateCase cases[] = {
            {"normal.txt", 1700000000LL, "Tue, 14 Nov 2023 22:13:20 GMT", "2023-11-14T22:13:20Z", true},
            {"epoch.txt", 0, "Thu, 01 Jan 1970 00:00:00 GMT", "1970-01-01T00:00:00Z", true},
            {"year-3000.txt", 32535215999LL, "Wed, 31 Dec 3000 23:59:59 GMT", "3000-12-31T23:59:59Z", true},
            // UCRT permits an extra local-time margin beyond year 3000.
            {"year-3001-margin.txt", 32535216000LL, "Thu, 01 Jan 3001 00:00:00 GMT", "3001-01-01T00:00:00Z", true},
            {"dump-date.txt", 199715418909LL, "Thu, 01 Jan 1970 00:00:00 GMT", "1970-01-01T00:00:00Z", false},
            {"pre-epoch.txt", -86400LL, "Thu, 01 Jan 1970 00:00:00 GMT", "1970-01-01T00:00:00Z", false},
        };
        for (const auto& date : cases) {
            std::printf("date case: %s (%lld)\n", date.name, static_cast<long long>(date.seconds));
            const fs::path file = dir / date.name;
            const std::string content = "date regression payload";
            std::ofstream(file, std::ios::binary) << content;
            std::tm probe{};
            check((gmtime_s(&probe, &date.seconds) == 0) == date.supported, "fixture exercises intended CRT range");
            bool stamped = set_timestamp(file, date.seconds);
            check(stamped, "set and read back exact native file timestamp");
            if (!stamped) continue;

            const std::string url = url_for(file);
            for (const char* method : {"HEAD", "GET"}) {
                const std::string reply = send_request(std::string(method) + " " + url +
                    " HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n");
                check(reply.rfind("HTTP/1.1 200", 0) == 0, "dated file answers 200");
                check(reply.find(std::string("\r\nLast-Modified: ") + date.http + "\r\n") != std::string::npos,
                      "HTTP date is preserved or safely falls back to epoch");
                const size_t headers = reply.find("\r\n\r\n");
                check(headers != std::string::npos && reply.substr(headers + 4) ==
                      (std::string(method) == "GET" ? content : std::string()), "GET body intact / HEAD has no body");
            }
            for (bool listing : {false, true}) {
                const std::string reply = send_request("PROPFIND " + (listing ? url_for(dir) : url) +
                    " HTTP/1.1\r\nHost: x\r\nDepth: " + (listing ? "1" : "0") +
                    "\r\nConnection: close\r\n\r\n");
                check(reply.rfind("HTTP/1.1 207", 0) == 0, "PROPFIND answers 207 for file and directory listing");
                check(property_dates(reply, file, date.http, date.iso), "both WebDAV dates match the requested file");
            }
            check(read_all(file) == content, "date handling does not modify file contents");
            check(timestamp_unchanged(file, date.seconds), "date fallback does not rewrite the original file timestamp");
        }
        const std::string reply = send_request("GET " + url_for(dir / "normal.txt") +
            " HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n");
        check(reply.rfind("HTTP/1.1 200", 0) == 0 && reply.find("date regression payload") != std::string::npos,
              "server still serves normal files after unsupported dates");
    }

    server.stop();
    std::error_code ec;
    fs::remove_all(dir, ec);
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
