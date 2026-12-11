#include "wsm/runtime_storage.hpp"
#include <windows.h>
#include <winioctl.h>
#include <fstream>
#include <vector>
#include <cstring>
#include <algorithm>
#include <cwctype>

namespace wsm::runtime {
namespace fs = std::filesystem;
namespace {
bool junction(const fs::path& link, const fs::path& target) {
    const std::wstring substitute = L"\\??\\" + fs::absolute(target).wstring();
    const std::wstring print = fs::absolute(target).wstring();
    const size_t substitute_bytes = substitute.size() * sizeof(wchar_t);
    const size_t print_bytes = print.size() * sizeof(wchar_t);
    const size_t path_bytes = substitute_bytes + print_bytes + 4;
    if (path_bytes + 16 > MAXIMUM_REPARSE_DATA_BUFFER_SIZE) return false;
    std::vector<unsigned char> buffer(16 + path_bytes, 0);
    const DWORD tag = IO_REPARSE_TAG_MOUNT_POINT;
    const WORD fields[] = {static_cast<WORD>(8 + path_bytes), 0, 0,
        static_cast<WORD>(substitute_bytes), static_cast<WORD>(substitute_bytes + 2),
        static_cast<WORD>(print_bytes)};
    std::memcpy(buffer.data(), &tag, 4);
    std::memcpy(buffer.data() + 4, fields, sizeof(fields));
    std::memcpy(buffer.data() + 16, substitute.c_str(), substitute_bytes + 2);
    std::memcpy(buffer.data() + 18 + substitute_bytes, print.c_str(), print_bytes + 2);
    HANDLE h = CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD returned = 0;
    const bool ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, buffer.data(),
        static_cast<DWORD>(buffer.size()), nullptr, 0, &returned, nullptr) != FALSE;
    CloseHandle(h);
    return ok;
}
bool empty_plain_directory(const fs::path& path) {
    const auto attrs = GetFileAttributesW(path.c_str());
    return attrs == INVALID_FILE_ATTRIBUTES ||
        (!(attrs & FILE_ATTRIBUTE_REPARSE_POINT) && fs::is_directory(path) && fs::is_empty(path));
}
// The link (or folder) at `path` can be opened through: false for a link whose folder is gone.
bool reachable(const fs::path& path) {
    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}
bool is_link(const fs::path& path) {
    const auto attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT);
}
// A small file can be written, read back and removed in `dir`.
bool writable(const fs::path& dir) {
    const auto probe = dir / L".wsm-write-test";
    {
        std::ofstream f(probe, std::ios::binary | std::ios::trunc);
        if (!(f << "wsm")) return false;
    }
    std::ifstream in(probe, std::ios::binary);
    std::string back; in >> back; in.close();
    std::error_code ec;
    fs::remove(probe, ec);
    return back == "wsm" && !ec;
}
const char* kNames[] = {"vms", "installers", "tmp"};
std::vector<fs::path> link_sources(const fs::path& root) {
    return {root / "runtime/reims-ctl/vms", root / "runtime/reims-ctl/installers", root / "cache/tmp"};
}
// The location stops being the selected one; the file is kept (renamed) for diagnostics.
void forget_selected_location(const fs::path& root) {
    std::error_code ec;
    const auto file = root / "runtime/config/storage-path.txt";
    if (fs::exists(file, ec)) fs::rename(file, root / ("runtime/config/storage-path.txt.unused-" + std::to_string(GetTickCount64())), ec);
}
std::wstring folded(const fs::path& path) {
    auto value = fs::absolute(path).lexically_normal().make_preferred().wstring();
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}
}

fs::path runtime_storage_path(const fs::path& root) {
    std::ifstream f(root / "runtime/config/storage-path.txt", std::ios::binary);
    std::string value; std::getline(f, value);
    return value.empty() ? root / "runtime/reims-ctl" : fs::u8path(value);
}

bool select_runtime_storage(const fs::path& root, const fs::path& destination, std::string& error) {
    std::vector<fs::path> created_links;
    try {
        auto target = fs::absolute(destination).lexically_normal();
        if (!target.has_root_name() || target.native().rfind(L"\\\\", 0) == 0 || target == target.root_path()) {
            error = "Choose a folder on a local drive, rather than a drive root or network share."; return false;
        }
        const fs::path sources[] = {root / "runtime/reims-ctl/vms", root / "runtime/reims-ctl/installers", root / "cache/tmp"};
        for (const auto& source : sources) {
            const auto source_name = folded(source), target_name = folded(target);
            if (target_name == source_name || target_name.rfind(source_name + L"\\", 0) == 0) {
                error = "Choose a folder outside WSM's current runtime and temporary folders."; return false;
            }
            if (!empty_plain_directory(source)) {
                error = "Choose the storage location before downloading or creating a runtime. Existing runtime files have been kept."; return false;
            }
        }
        // macOS' disk is one file of up to ~140 GB that grows while macOS runs: only a fixed
        // drive with NTFS or ReFS keeps it (FAT32 stops at 4 GB; exFAT and removable drives lost
        // the folders and left WSM unable to start, #148).
        const auto volume = target.root_path();
        if (GetDriveTypeW(volume.c_str()) != DRIVE_FIXED) {
            error = "Choose a folder on an internal drive. Removable and network drives can't hold the macOS runtime."; return false;
        }
        wchar_t fs_name[MAX_PATH + 1] = {};
        if (GetVolumeInformationW(volume.c_str(), nullptr, 0, nullptr, nullptr, nullptr, fs_name, MAX_PATH) &&
            _wcsicmp(fs_name, L"NTFS") != 0 && _wcsicmp(fs_name, L"ReFS") != 0) {
            error = "Choose a folder on an NTFS drive. This drive is formatted " + fs::path(fs_name).string() +
                    ", which can't hold the macOS runtime's disk."; return false;
        }
        fs::create_directories(target);
        if (!fs::is_empty(target)) { error = "Choose an empty folder for the new runtime."; return false; }
        if (!writable(target)) { error = "WSM can't write to this folder. Choose a writable folder on an internal drive."; return false; }
        const auto space = fs::space(target);
        if (space.available < 59700000000ull) { error = "The selected drive needs about 59.7 GB of free space."; return false; }
        const char* names[] = {"vms", "installers", "tmp"};
        for (size_t i = 0; i < 3; ++i) {
            fs::create_directories(target / names[i]);
            fs::create_directories(sources[i]);
            if (!junction(sources[i], target / names[i])) throw std::runtime_error("junction");
            created_links.push_back(sources[i]);
            // The link must lead to a folder that keeps what is written through it.
            if (!reachable(sources[i]) || !writable(sources[i])) throw std::runtime_error("link");
        }
        fs::create_directories(root / "runtime/config");
        std::ofstream out(root / "runtime/config/storage-path.txt", std::ios::binary);
        const auto utf8 = target.u8string();
        out.write(reinterpret_cast<const char*>(utf8.data()), static_cast<std::streamsize>(utf8.size()));
        out << '\n'; out.close();
        if (!out) throw std::runtime_error("config");
        return true;
    } catch (...) {
        // Remove only the junction itself; never traverse or remove its destination.
        for (const auto& link : created_links) RemoveDirectoryW(link.c_str());
        error = "WSM could not use this folder. Choose a writable local folder on another drive. Existing runtime files have been kept.";
        return false;
    }
}

std::string repair_runtime_storage(const fs::path& root) {
    std::string notice;
    try {
        const auto sources = link_sources(root);
        const auto selected = runtime_storage_path(root);
        bool reset = false;
        for (size_t i = 0; i < sources.size(); ++i) {
            if (!is_link(sources[i]) || reachable(sources[i])) continue;
            // The drive may be back with the folder missing: make it again first.
            std::error_code ec;
            if (selected != root / "runtime/reims-ctl") fs::create_directories(selected / kNames[i], ec);
            if (reachable(sources[i]) && writable(sources[i])) continue;
            // Remove the link itself (never what it points to) and use a local folder.
            if (!RemoveDirectoryW(sources[i].c_str())) continue;
            fs::create_directories(sources[i], ec);
            reset = true;
        }
        if (reset) {
            forget_selected_location(root);
            const auto shown = selected.u8string();
            notice = "The storage location " + std::string(reinterpret_cast<const char*>(shown.data()), shown.size()) +
                     " is no longer available, so WSM went back to its default location. Choose another location on an "
                     "internal drive, or install there.";
        }
    } catch (...) {
        notice = "WSM couldn't check its storage location. If setup doesn't start, save a diagnostic report in Settings.";
    }
    return notice;
}

bool reset_runtime_storage(const fs::path& root, std::string& error) {
    try {
        const auto sources = link_sources(root);
        if (fs::exists(root / "runtime/reims-ctl/vms/wsm-default/vm.toml") ||
            (reachable(sources[0]) && fs::exists(sources[0]) && !fs::is_empty(sources[0]))) {
            error = "A macOS runtime already exists at this location. Its files have been kept.";
            return false;
        }
        for (const auto& source : sources) {
            if (!is_link(source)) continue;
            if (!RemoveDirectoryW(source.c_str())) { error = "WSM couldn't change its storage location."; return false; }
            fs::create_directories(source);
        }
        forget_selected_location(root);
        return true;
    } catch (...) {
        error = "WSM couldn't change its storage location.";
        return false;
    }
}
}
