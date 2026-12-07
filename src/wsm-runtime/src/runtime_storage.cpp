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
// A link WSM made for an earlier choice that nothing has been written to yet.
bool unused_link(const fs::path& link, const fs::path& target) {
    const auto attrs = GetFileAttributesW(link.c_str());
    std::error_code ec;
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT) &&
        fs::equivalent(link, target, ec) && fs::is_empty(target, ec) && !ec;
}
std::wstring folded(const fs::path& path) {
    auto value = fs::absolute(path).lexically_normal().make_preferred().wstring();
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}
// Empty, or holding nothing but the empty folders an earlier choice left behind.
bool free_for_runtime(const fs::path& target) {
    for (const auto& entry : fs::directory_iterator(target)) {
        const auto name = folded(entry.path()).substr(folded(target).size() + 1);
        if ((name != L"vms" && name != L"installers" && name != L"tmp") || !empty_plain_directory(entry.path())) return false;
    }
    return true;
}
}

fs::path runtime_storage_path(const fs::path& root) {
    std::ifstream f(root / "runtime/config/storage-path.txt", std::ios::binary);
    std::string value; std::getline(f, value);
    return value.empty() ? root / "runtime/reims-ctl" : fs::u8path(value);
}

fs::path storage_destination(const fs::path& selected) {
    return _wcsicmp(selected.filename().c_str(), L"WSM-Runtime") == 0 ? selected : selected / "WSM-Runtime";
}

bool select_runtime_storage(const fs::path& root, const fs::path& destination, std::string& error) {
    const char* names[] = {"vms", "installers", "tmp"};
    const fs::path sources[] = {root / "runtime/reims-ctl/vms", root / "runtime/reims-ctl/installers", root / "cache/tmp"};
    fs::path previous;
    bool replaced[3] = {}, created[3] = {};
    try {
        auto target = fs::absolute(destination).lexically_normal();
        if (!target.has_root_name() || target.native().rfind(L"\\\\", 0) == 0 || target == target.root_path()) {
            error = "Choose a folder on a local drive, rather than a drive root or network share."; return false;
        }
        previous = runtime_storage_path(root);
        for (size_t i = 0; i < 3; ++i) {
            const auto source_name = folded(sources[i]), target_name = folded(target);
            if (target_name == source_name || target_name.rfind(source_name + L"\\", 0) == 0) {
                error = "Choose a folder outside WSM's current runtime and temporary folders."; return false;
            }
            replaced[i] = unused_link(sources[i], previous / names[i]);
            if (!replaced[i] && !empty_plain_directory(sources[i])) {
                error = "Choose the storage location before downloading or creating a runtime. Existing runtime files have been kept."; return false;
            }
        }
        if (replaced[0] && replaced[1] && replaced[2] && folded(target) == folded(previous)) return true;
        fs::create_directories(target);
        if (!free_for_runtime(target)) { error = "Choose an empty folder for the new runtime."; return false; }
        const auto space = fs::space(target);
        if (space.available < 59700000000ull) { error = "The selected drive needs about 59.7 GB of free space."; return false; }
        for (size_t i = 0; i < 3; ++i) {
            fs::create_directories(target / names[i]);
            // Removes only the earlier link, never what it points to.
            if (replaced[i] && !RemoveDirectoryW(sources[i].c_str())) throw std::runtime_error("unlink");
            fs::create_directories(sources[i]);
            created[i] = true;
            if (!junction(sources[i], target / names[i])) throw std::runtime_error("junction");
        }
        fs::create_directories(root / "runtime/config");
        // Write beside the setting and swap it in, so a failed write keeps the earlier one.
        const auto setting = root / "runtime/config/storage-path.txt";
        const auto pending = root / "runtime/config/storage-path.txt.tmp";
        std::ofstream out(pending, std::ios::binary);
        const auto utf8 = target.u8string();
        out.write(reinterpret_cast<const char*>(utf8.data()), static_cast<std::streamsize>(utf8.size()));
        out << '\n'; out.close();
        if (!out || !MoveFileExW(pending.c_str(), setting.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("config");
        // Drop the earlier choice's folders; RemoveDirectory leaves anything that isn't empty.
        if ((replaced[0] || replaced[1] || replaced[2]) && folded(previous) != folded(target)) {
            for (const char* name : names) RemoveDirectoryW((previous / name).c_str());
            RemoveDirectoryW(previous.c_str());
        }
        return true;
    } catch (...) {
        // Remove only the junction itself; never traverse or remove its destination.
        for (size_t i = 0; i < 3; ++i) {
            if (!created[i]) continue;
            RemoveDirectoryW(sources[i].c_str());
            if (replaced[i] && CreateDirectoryW(sources[i].c_str(), nullptr)) junction(sources[i], previous / names[i]);
        }
        error = "WSM could not use this folder. Choose a writable local folder on another drive. Existing runtime files have been kept.";
        return false;
    }
}
}
