#include "wsm/ssh_port.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

int main() {
    namespace fs = std::filesystem;
    using namespace wsm::runtime;
    if (parse_ssh_port(" 2822\r\n") != 2822 || parse_ssh_port("22") || parse_ssh_port("70000") ||
        parse_ssh_port("28x2") || parse_ssh_port("")) return 1;
    if (vm_toml_ssh_port("[network]\nenabled = true\nssh_port = 2222\n") != 2222 ||
        vm_toml_ssh_port("[network]\nold_ssh_port = 3000\n") != 0) return 2;

    // 2180-2279 reserved, as on a PC whose dynamic range starts at 1024.
    auto reserved = [](int p) { return p < 2180 || p > 2279; };
    if (choose_ssh_port(2222, reserved) != 2822) return 3;
    if (choose_ssh_port(4022, [](int) { return true; }) != 4022) return 4;
    if (choose_ssh_port(4022, reserved) != 4022) return 5;
    if (choose_ssh_port(2222, [](int) { return false; }) != 0) return 6;

    const auto root = fs::current_path() / ("wsm-ssh-port-test-" + std::to_string(GetCurrentProcessId()));
    const auto vm_dir = root / "runtime/reims-ctl/vms/wsm-default";
    fs::create_directories(vm_dir);
    if (read_ssh_port(root.string()) != kDefaultSshPort) return 7;

    // Existing runtime on a reserved port: moved, saved, and SSH callers follow it.
    std::ofstream(vm_dir / "vm.toml") << "[network]\nenabled = true\nssh_port = 2222\n";
    std::set<int> set_calls;
    std::string note;
    int port = prepare_runtime_ssh_port(root.string(), vm_dir.string(),
        [&](int p) { set_calls.insert(p); return true; }, &note, reserved);
    if (port != 2822 || set_calls != std::set<int>{2822} || read_ssh_port(root.string()) != 2822 || note.empty()) return 8;

    // Already matching: no reims-ctl call.
    std::ofstream(vm_dir / "vm.toml", std::ios::trunc) << "[network]\nssh_port = 2822\n";
    set_calls.clear();
    port = prepare_runtime_ssh_port(root.string(), vm_dir.string(),
        [&](int p) { set_calls.insert(p); return true; }, nullptr, reserved);
    if (port != 2822 || !set_calls.empty()) return 9;

    // reims-ctl refuses: no port, and the saved one isn't changed.
    std::ofstream(ssh_port_file(root.string()), std::ios::trunc) << "2250\n";
    std::ofstream(vm_dir / "vm.toml", std::ios::trunc) << "[network]\nssh_port = 2250\n";
    port = prepare_runtime_ssh_port(root.string(), vm_dir.string(), [](int) { return false; }, nullptr, reserved);
    if (port != 0 || read_ssh_port(root.string()) != 2250) return 10;

    std::error_code ec;
    fs::remove_all(root, ec);
    std::cout << "ssh port tests passed\n";
    return 0;
}
