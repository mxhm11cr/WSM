#pragma once

#include <cctype>
#include <string>
#include <string_view>

namespace wsm::runtime {

inline std::string ascii_lower(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

// macOS system chrome windows that should never be projected as rootless user app windows.
// kCGWindowOwnerName is localized on non-English macOS (for example Notification Center or Dock
// under Simplified Chinese, Japanese, or German), so matching by bundle ID is required in addition
// to the English owner-name fallback (for processes such as Window Server that have no bundle ID).
inline bool is_system_chrome_window(std::string_view owner, std::string_view bundle) {
    if (!bundle.empty()) {
        if (bundle == "__WSM_RESTORE_PLACEHOLDER__") return true;
        const std::string bl = ascii_lower(bundle);
        if (bl.rfind("com.apple.wallpaper.", 0) == 0) return true;
        static constexpr std::string_view kSkipBundles[] = {
            "com.apple.dock",
            "com.apple.systemuiserver",
            "com.apple.controlcenter",
            "com.apple.spotlight",
            "com.apple.notificationcenterui",
            "com.apple.windowmanager",
            "com.apple.wallpaper.agent",
            "com.apple.loginwindow",
            "com.apple.textinputmenuagent",
            "com.apple.textinputswitcher",
            "com.apple.universalaccessauthwarn",
            "com.apple.textinputui.xpc.cursoruiviewservice",
            "com.apple.keyboardsetupassistant",
            "com.apple.installer-progress",
        };
        for (const std::string_view b : kSkipBundles) {
            if (bl == b) return true;
        }
    }

    static constexpr std::string_view kSkipOwners[] = {
        "Window Server",
        "Dock",
        "SystemUIServer",
        "Control Center",
        "Spotlight",
        "Notification Center",
        "NotificationCenter",
        "WindowManager",
        "Wallpaper",
        "loginwindow",
        "TextInputMenuAgent",
        "TextInputSwitcher",
        "universalAccessAuthWarn",
        "CursorUIViewService",
        "KeyboardSetupAssistant",
        "Installer Progress",
    };
    for (const std::string_view o : kSkipOwners) {
        if (owner == o) return true;
    }
    return false;
}

} // namespace wsm::runtime
