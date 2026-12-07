#include "wsm/runtime_storage.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>

int main() {
    namespace fs = std::filesystem;
    const auto parent = fs::current_path();
    const auto base = parent / ("wsm-storage-test-" + std::to_string(GetCurrentProcessId()));
    const auto root = base / "app", target = base / "data with spaces";
    fs::create_directories(root);
    std::string error;
    if (!wsm::runtime::select_runtime_storage(root, target, error)) {
        std::cerr << error << '\n'; return 1;
    }
    const auto vms = root / "runtime/reims-ctl/vms";
    // Changing the choice before anything is downloaded: same folder, another one, and back.
    const auto second = base / "second choice";
    if (!wsm::runtime::select_runtime_storage(root, target, error)) return 15;
    if (!wsm::runtime::select_runtime_storage(root, second, error)) { std::cerr << error; return 16; }
    std::ofstream(vms / "probe.txt") << "probe";
    if (!fs::exists(second / "vms/probe.txt") || fs::exists(target) || wsm::runtime::runtime_storage_path(root) != second) return 17;
    if (wsm::runtime::select_runtime_storage(root, target, error)) return 18;
    fs::remove(vms / "probe.txt");
    if (!wsm::runtime::select_runtime_storage(root, target, error) || fs::exists(second)) return 19;
    std::ofstream(vms / "disk-test.txt") << "preserve";
    std::ofstream(root / "runtime/reims-ctl/installers/download-test.txt") << "download";
    std::ofstream(root / "cache/tmp/temporary-test.txt") << "temporary";
    if (!fs::exists(target / "vms/disk-test.txt") || !fs::exists(target / "installers/download-test.txt") ||
        !fs::exists(target / "tmp/temporary-test.txt") || wsm::runtime::runtime_storage_path(root) != target) return 2;
    if (wsm::runtime::select_runtime_storage(root, base / "other", error)) return 3;
    if (!fs::exists(target / "vms/disk-test.txt")) return 4;
    const auto other_root = base / "existing-app";
    fs::create_directories(other_root / "runtime/reims-ctl/vms");
    std::ofstream(other_root / "runtime/reims-ctl/vms/existing.qcow2") << "untouched";
    if (wsm::runtime::select_runtime_storage(other_root, base / "refused", error)) return 5;
    if (!fs::exists(other_root / "runtime/reims-ctl/vms/existing.qcow2")) return 6;
    if (wsm::runtime::select_runtime_storage(base / "unsafe", base / "unsafe/cache/tmp/child", error)) return 7;
    // A failed write of the setting keeps the earlier one and its links.
    const auto keep_root = base / "keep-app", kept = base / "kept", refused_choice = base / "unwritable";
    if (!wsm::runtime::select_runtime_storage(keep_root, kept, error)) return 29;
    const auto blocker = keep_root / "runtime/config/storage-path.txt.tmp";
    fs::create_directories(blocker);
    if (wsm::runtime::select_runtime_storage(keep_root, refused_choice, error)) return 30;
    std::ofstream(keep_root / "runtime/reims-ctl/vms/still-here.txt") << "still";
    if (wsm::runtime::runtime_storage_path(keep_root) != kept || !fs::exists(kept / "vms/still-here.txt")) return 31;
    for (auto suffix : {"runtime/reims-ctl/vms", "runtime/reims-ctl/installers", "cache/tmp"})
        if (!RemoveDirectoryW((keep_root / suffix).c_str())) return 32;
    // A folder left over from an earlier attempt, with only WSM's empty subfolders, is reusable.
    using wsm::runtime::storage_destination;
    if (storage_destination(base / "x") != base / "x" / "WSM-Runtime" ||
        storage_destination(base / "wsm-runtime") != base / "wsm-runtime") return 20;
    const auto again_root = base / "again-app", leftover = base / "WSM-Runtime";
    for (auto name : {"vms", "installers", "tmp"}) fs::create_directories(leftover / name);
    if (!wsm::runtime::select_runtime_storage(again_root, leftover, error)) { std::cerr << error; return 21; }
    // Reselecting it after one link went missing must keep the folders the links point to.
    if (!RemoveDirectoryW((again_root / "cache/tmp").c_str())) return 22;
    if (!wsm::runtime::select_runtime_storage(again_root, leftover, error)) { std::cerr << error; return 23; }
    for (auto name : {"vms", "installers", "tmp"}) if (!fs::is_directory(leftover / name)) return 24;
    for (auto suffix : {"runtime/reims-ctl/vms", "runtime/reims-ctl/installers", "cache/tmp"})
        if (!RemoveDirectoryW((again_root / suffix).c_str())) return 25;
    std::ofstream(leftover / "vms/disk.qcow2") << "keep";
    if (wsm::runtime::select_runtime_storage(base / "third-app", leftover, error)) return 26;
    fs::create_directories(base / "other-content/photos");
    if (wsm::runtime::select_runtime_storage(base / "third-app", base / "other-content", error)) return 27;
    if (!fs::exists(leftover / "vms/disk.qcow2") || !fs::exists(base / "other-content/photos")) return 28;
    // Exercise a genuinely different volume, rather than only two folders on the same drive.
    for (auto drive : {"D:\\", "E:\\"}) {
        std::error_code ec;
        if (!fs::exists(drive, ec) || fs::space(drive, ec).available < 59700000000ull || ec || fs::path(drive).root_name() == parent.root_name()) continue;
        const auto external = fs::path(drive) / ("WSM-Storage-Test-" + std::to_string(GetCurrentProcessId()));
        if (fs::exists(external)) return 10;
        const auto cross_root = base / "cross-volume";
        if (!wsm::runtime::select_runtime_storage(cross_root, external, error)) { std::cerr << error; return 11; }
        std::ofstream(cross_root / "runtime/reims-ctl/vms/cross-volume.txt") << "cross-volume";
        if (!fs::exists(external / "vms/cross-volume.txt")) return 12;
        for (auto suffix : {"runtime/reims-ctl/vms", "runtime/reims-ctl/installers", "cache/tmp"})
            if (!RemoveDirectoryW((cross_root / suffix).c_str())) return 13;
        if (external.parent_path() != fs::path(drive) || external.filename().string().rfind("WSM-Storage-Test-", 0) != 0) return 14;
        fs::remove_all(external);
        break;
    }
    // Delete the test junctions themselves before recursively cleaning this verified unique test directory.
    for (auto suffix : {"runtime/reims-ctl/vms", "runtime/reims-ctl/installers", "cache/tmp"})
        if (!RemoveDirectoryW((root / suffix).c_str())) return 8;
    if (base.parent_path() != parent || base.filename().string().rfind("wsm-storage-test-", 0) != 0) return 9;
    fs::remove_all(base);
    std::cout << "PASS: VM, installer and temporary files redirected; existing runtime and unsafe targets protected\n";
}
