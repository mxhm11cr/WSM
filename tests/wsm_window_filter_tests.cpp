#include "wsm/window_filter.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using wsm::runtime::is_system_chrome_window;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
} // namespace

int main() {
    try {
        // Non-English localized owner names must still be filtered via bundle ID.
        require(is_system_chrome_window("\xE9\x80\x9A\xE7\x9F\xA5\xE4\xB8\xAD\xE5\xBF\x83", "com.apple.notificationcenterui"),
                "Simplified Chinese Notification Center must be skipped");
        require(is_system_chrome_window("\xE7\xA8\x8B\xE5\xBA\x8F\xE5\x9D\x9E", "com.apple.dock"),
                "Simplified Chinese Dock must be skipped");
        require(is_system_chrome_window("\xE6\x8E\xA7\xE5\x88\xB6\xE4\xB8\xAD\xE5\xBF\x83", "com.apple.controlcenter"),
                "Simplified Chinese Control Center must be skipped");
        require(is_system_chrome_window("\xE8\x81\x9A\xE7\x84\xA6", "com.apple.Spotlight"),
                "Simplified Chinese Spotlight must be skipped");
        require(is_system_chrome_window("\xE5\xA2\x99\xE7\xBA\xB8", "com.apple.wallpaper.agent"),
                "Simplified Chinese Wallpaper must be skipped");
        require(is_system_chrome_window("Wallpaper", "com.apple.wallpaper.extension.video"),
                "Wallpaper extensions must be skipped");
        require(is_system_chrome_window("Mitteilungszentrale", "com.apple.NotificationCenterUI"),
                "German Notification Center (mixed-case bundle ID) must be skipped");
        require(is_system_chrome_window("CursorUIViewService", "com.apple.TextInputUI.xpc.CursorUIViewService"),
                "CursorUIViewService must be skipped");
        require(is_system_chrome_window("talagentd", "__WSM_RESTORE_PLACEHOLDER__"),
                "Restore placeholder must be skipped");

        // Processes without a bundle ID still fall back to English owner names.
        require(is_system_chrome_window("Window Server", ""),
                "Window Server without bundle ID must be skipped");
        require(is_system_chrome_window("Notification Center", ""),
                "English Notification Center without bundle ID must be skipped");

        // Real user apps (including localized names) must never be skipped.
        require(!is_system_chrome_window("Safari\xE6\xB5\x8F\xE8\xA7\x88\xE5\x99\xA8", "com.apple.Safari"),
                "Localized Safari must not be skipped");
        require(!is_system_chrome_window("\xE8\xAE\xBF\xE8\xBE\xBE", "com.apple.finder"),
                "Localized Finder must not be skipped");
        require(!is_system_chrome_window("\xE7\xB3\xBB\xE7\xBB\x9F\xE8\xAE\xBE\xE7\xBD\xAE", "com.apple.systempreferences"),
                "Localized System Settings must not be skipped");
        require(!is_system_chrome_window("Xcode", "com.apple.dt.Xcode"),
                "Xcode must not be skipped");
        require(!is_system_chrome_window("Custom App", ""),
                "Launching user app with empty bundle ID must not be skipped");

        std::cout << "All window filter checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
