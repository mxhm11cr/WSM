#include <winsock2.h>
#include <ws2tcpip.h>

#include "wsm/ssh_port.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace wsm::runtime {

bool loopback_port_free(int port) {
    if (port <= 0 || port > 65535) return false;
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
    bool ok = false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s != INVALID_SOCKET) {
        // Exclusive, so a listener already on the port (even on 0.0.0.0) counts as taken.
        BOOL on = TRUE;
        setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&on), sizeof(on));
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(static_cast<u_short>(port));
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        ok = bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) == 0 && listen(s, 1) == 0;
        closesocket(s);
    }
    WSACleanup();
    return ok;
}

int choose_ssh_port(int preferred, const std::function<bool(int)>& is_free) {
    if (preferred > 0 && is_free(preferred)) return preferred;
    if (preferred != kDefaultSshPort && is_free(kDefaultSshPort)) return kDefaultSshPort;
    for (int p = kDefaultSshPort + 600; p < 49152; p += 100)
        if (p != preferred && is_free(p)) return p;
    return 0;
}

int prepare_runtime_ssh_port(const std::string& root, const std::string& vm_dir,
                             const std::function<bool(int)>& set_vm_port, std::string* note,
                             const std::function<bool(int)>& is_free) {
    namespace fs = std::filesystem;
    const int saved = read_ssh_port(root);
    const int port = choose_ssh_port(saved, is_free);
    if (!port) {
        if (note) *note = "no local port could be opened for SSH (tried " + std::to_string(saved) + " and 2222-49100)";
        return 0;
    }
    if (port != saved && note)
        *note = "SSH port " + std::to_string(saved) + " can't be opened on this PC (in use or reserved by Windows); using " +
                std::to_string(port);
    std::string toml;
    {
        std::ifstream in(vm_dir + "\\vm.toml");   // closed before reims-ctl rewrites it
        toml.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (!toml.empty() && vm_toml_ssh_port(toml) != port && !set_vm_port(port)) {
        if (note) *note = "couldn't move the runtime's SSH port to " + std::to_string(port);
        return 0;
    }
    if (port != saved) {
        std::error_code ec;
        fs::create_directories(fs::path(ssh_port_file(root)).parent_path(), ec);
        std::ofstream(ssh_port_file(root), std::ios::trunc) << port << "\n";
    }
    return port;
}

} // namespace wsm::runtime
