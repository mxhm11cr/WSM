#pragma once
// The host port QEMU forwards to the guest's SSH server (127.0.0.1:<port> -> guest :22).
//
// The port is saved in runtime\config\ssh-port (one number; 2222 when the file is missing), so
// it can be changed by hand. Windows can reserve ranges of ports that nobody listens on (Hyper-V
// and WinNAT take blocks of 100 from the dynamic range, see `netsh int ipv4 show
// excludedportrange protocol=tcp`), and QEMU then can't start at all. Before each start of the
// runtime, prepare_runtime_ssh_port moves it to a port that can be opened.
#include <fstream>
#include <functional>
#include <iterator>
#include <string>

namespace wsm::runtime {

constexpr int kDefaultSshPort = 2222;

inline std::string ssh_port_file(const std::string& root) { return root + "\\runtime\\config\\ssh-port"; }

// 0 when the text isn't a port WSM uses (1024-65535, digits with optional surrounding spaces).
inline int parse_ssh_port(const std::string& text) {
    size_t b = text.find_first_not_of(" \t\r\n"), e = text.find_last_not_of(" \t\r\n");
    if (b == std::string::npos || e - b > 4) return 0;
    int v = 0;
    for (size_t i = b; i <= e; ++i) {
        if (text[i] < '0' || text[i] > '9') return 0;
        v = v * 10 + (text[i] - '0');
    }
    return v >= 1024 && v <= 65535 ? v : 0;
}

inline int read_ssh_port(const std::string& root) {
    std::ifstream in(ssh_port_file(root));
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const int v = parse_ssh_port(text);
    return v ? v : kDefaultSshPort;
}

// The `ssh_port = N` reims-ctl keeps in vm.toml's [network] table; 0 when absent.
inline int vm_toml_ssh_port(const std::string& toml) {
    size_t pos = 0;
    while ((pos = toml.find("ssh_port", pos)) != std::string::npos) {
        const bool line_start = pos == 0 || toml[pos - 1] == '\n';
        pos += 8;
        if (!line_start) continue;
        size_t i = toml.find_first_not_of(" \t", pos);
        if (i == std::string::npos || toml[i] != '=') continue;
        const size_t end = toml.find('\n', i);
        return parse_ssh_port(toml.substr(i + 1, end == std::string::npos ? std::string::npos : end - i - 1));
    }
    return 0;
}

// Whether 127.0.0.1:port can be listened on right now.
bool loopback_port_free(int port);

// `preferred` when it can be opened, else the first that can of 2222, 2822, 3022, ... (steps of
// 100 leave a reserved block of 100 in one try); 0 when none can.
int choose_ssh_port(int preferred, const std::function<bool(int)>& is_free = loopback_port_free);

// For a stopped runtime: picks the port (choose_ssh_port from the saved one), saves it, and, when
// vm.toml names another, calls set_vm_port (reims-ctl set <vm> --ssh-port N). Returns the port,
// or 0 when none can be opened or the VM couldn't be changed. `note` explains a move.
int prepare_runtime_ssh_port(const std::string& root, const std::string& vm_dir,
                             const std::function<bool(int)>& set_vm_port, std::string* note = nullptr,
                             const std::function<bool(int)>& is_free = loopback_port_free);

} // namespace wsm::runtime
