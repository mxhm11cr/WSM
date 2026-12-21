#pragma once
#include "wsm/paths.hpp"
#include <fstream>
#include <iterator>
#include <string>

namespace wsm::runtime {
inline std::string qemu_extra_arg(const std::string& value) {
    std::string quoted = "'";
    for (char c : value) quoted += c == '\'' ? "'\\''" : std::string(1, c);
    return quoted + "'";
}
inline std::string qemu_option_path(std::string value) {
    std::string result;
    for (char c : value) {
        if (c == '\\') c = '/';
        result += c;
        if (c == ',') result += ',';
    }
    return result;
}
// The value of a -qmp option for a socket of WSM's at <vm_dir>\<name>, as it also stands in vm.toml.
// (A folder QEMU can't use is refused before this, by qemu_folder_problem.)
inline std::string qmp_socket_option(const std::string& vm_dir, const std::string& name) {
    const std::string dir = wsm::core::qemu_path(vm_dir);
    return "unix:" + qemu_option_path(dir.empty() ? vm_dir : dir) + "/" + name + ",server=on,wait=off";
}
// What to tell the user when QEMU can't use WSM's folder; "" when it can.
inline std::string qemu_folder_problem(const std::string& root) {
    if (!wsm::core::qemu_path(root).empty()) return {};
    return "macOS can't run from WSM's folder: its path has characters other than English letters, and this drive "
           "keeps no short (8.3) names for such folders. Install WSM in a folder with only English letters, for "
           "example C:\\WSM, and try again.";
}
// reims-ctl's XDG_DATA_HOME. It starts QEMU from there, and QEMU looks for its BIOS, ROMs and keymaps
// next to itself, where it can't open them under a folder with non-ASCII characters either.
inline std::string reims_data_home(const std::string& root) {
    const std::string dir = wsm::core::qemu_path(root);
    return (dir.empty() ? root : dir) + "\\runtime";
}
// The QMP socket WSM needs in every extra-args set it gives reims-ctl, at <vm_dir>\qmp.sock:
// reims-ctl since 2026-12-14 keeps its own in %TEMP%, and WSM's status, pause, shutdown, setup
// screenshots and clicks all use this one. (A one-display VM's device, displays=1 without a
// connected state, is WSM's patch in reims-ctl's qemu.rs.)
inline std::string wsm_base_extra_args(const std::string& vm_dir) {
    return " -qmp " + qemu_extra_arg(qmp_socket_option(vm_dir, "qmp.sock"));
}
// The runtime's own options, from the 96 % first boot on (RuntimeHost keeps them up to date later).
inline std::string first_boot_extra_args(const std::string& vm_dir) {
    return "-vnc 127.0.0.1:15,display=gfx -set drive.disk.detect-zeroes=on -set drive.disk.l2-cache-size=32M"
           " -qmp " + qemu_extra_arg(qmp_socket_option(vm_dir, "wsm-in.sock")) +
           " -qmp " + qemu_extra_arg(qmp_socket_option(vm_dir, "wsm-cap.sock")) +
           wsm_base_extra_args(vm_dir);
}
// Does vm.toml give QEMU the QMP socket WSM talks to? One written by WSM 0.2.7 or older doesn't:
// reims-ctl made that socket itself then. Without it setup can't see a runtime that is running.
inline bool has_wsm_qmp(const std::string& toml, const std::string& vm_dir) {
    return toml.find(qmp_socket_option(vm_dir, "qmp.sock")) != std::string::npos;
}
// The extra args to set before setup starts the VM, or "" when vm.toml's are right already.
inline std::string setup_extra_args(const std::string& toml, const std::string& vm_dir) {
    const bool account_stage = toml.find("wsmpayload") != std::string::npos || toml.find("wsm-cap.sock") != std::string::npos;
    const bool installing = toml.find("cache.no-flush=on") != std::string::npos;
    if ((account_stage || installing) && has_wsm_qmp(toml, vm_dir)) return {};
    // Past the install the disk holds macOS: options that flush, never the install's no-flush.
    if (account_stage) return first_boot_extra_args(vm_dir);
    return "-set drive.disk.l2-cache-size=32M -set drive.disk.cache.no-flush=on" + wsm_base_extra_args(vm_dir);
}
inline std::string payload_extra_args(const std::string& directory) {
    return "-drive " + qemu_extra_arg("if=none,id=wsmpayload,driver=vvfat,dir=" + qemu_option_path(directory) +
        ",fat-type=16,label=WSMPAYLOAD,read-only=on") +
        " -device usb-storage,bus=xhci.0,drive=wsmpayload,removable=on";
}
}
