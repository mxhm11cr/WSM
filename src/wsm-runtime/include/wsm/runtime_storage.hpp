#pragma once
#include <filesystem>
#include <string>

namespace wsm::runtime {
// Select storage before any VM or download exists. Existing data is never moved or deleted.
bool select_runtime_storage(const std::filesystem::path& root,
                            const std::filesystem::path& destination, std::string& error);
std::filesystem::path runtime_storage_path(const std::filesystem::path& root);
// At startup, before anything touches them: a storage link whose folder is gone (the drive was
// removed, reformatted or never kept the folders: #148) has its folder made again, or, where
// that fails, is replaced by an empty local folder and the location goes back to the default.
// Returns what to tell the user ("" when nothing was wrong).
std::string repair_runtime_storage(const std::filesystem::path& root);
// Back to the default location while no runtime or download exists there. Removes only the
// links, never what they point to.
bool reset_runtime_storage(const std::filesystem::path& root, std::string& error);
}
