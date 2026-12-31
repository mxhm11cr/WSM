#pragma once

#include <windows.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace wsm::runtime {

enum class ThemeMode {
    Auto,
    Light,
    Dark,
};

enum class EffectiveTheme {
    Light,
    Dark,
};

struct ManagerWindowRect {
    int x = 0;
    int y = 0;
    int width = 1180;
    int height = 760;
};

struct ManagerWindowSize {
    int width = 640;
    int height = 480;
};

struct ManagerZoomSetting {
    bool is_auto = true;
    int percent = 100;
};

inline constexpr int kMinManagerZoomPercent = 75;
inline constexpr int kMaxManagerZoomPercent = 200;
inline constexpr std::array<int, 9> kManagerZoomSteps = {75, 85, 90, 100, 110, 125, 150, 175, 200};

inline std::string trim_ascii(std::string_view value) {
    size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
    size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return std::string(value.substr(start, end - start));
}

inline std::string lower_ascii(std::string_view value) {
    std::string out = trim_ascii(value);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

inline ThemeMode parse_theme_mode(std::string_view value) {
    const std::string lower = lower_ascii(value);
    if (lower == "light") return ThemeMode::Light;
    if (lower == "dark") return ThemeMode::Dark;
    return ThemeMode::Auto;
}

inline bool is_valid_theme_mode(std::string_view value) {
    const std::string lower = lower_ascii(value);
    return lower == "auto" || lower == "light" || lower == "dark";
}

inline const char* theme_mode_name(ThemeMode mode) {
    switch (mode) {
        case ThemeMode::Light: return "light";
        case ThemeMode::Dark:  return "dark";
        case ThemeMode::Auto:
        default:               return "auto";
    }
}

inline const char* effective_theme_name(EffectiveTheme theme) {
    return theme == EffectiveTheme::Light ? "light" : "dark";
}

inline EffectiveTheme resolve_effective_theme(ThemeMode mode, bool windows_apps_use_light_theme) {
    if (mode == ThemeMode::Light) return EffectiveTheme::Light;
    if (mode == ThemeMode::Dark) return EffectiveTheme::Dark;
    return windows_apps_use_light_theme ? EffectiveTheme::Light : EffectiveTheme::Dark;
}

// Reads Windows' app theme setting (Settings > Personalization > Colors > Choose your default app mode).
// 1 = Light, 0 = Dark. Falls back to dark if the registry value is unavailable.
inline bool read_windows_apps_use_light_theme() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    const LSTATUS status = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",
        RRF_RT_REG_DWORD,
        &type,
        &value,
        &size);
    if (status == ERROR_SUCCESS && type == REG_DWORD) {
        return value != 0;
    }
    return false;
}

inline unsigned normalize_dpi(unsigned dpi) {
    return (dpi >= 48 && dpi <= 480) ? dpi : 96;
}

inline int dpi_to_scale_percent(unsigned dpi) {
    return static_cast<int>(std::lround(static_cast<double>(normalize_dpi(dpi)) * 100.0 / 96.0));
}

inline int clamp_manager_zoom_percent(int percent) {
    return std::clamp(percent, kMinManagerZoomPercent, kMaxManagerZoomPercent);
}

inline bool parse_zoom_setting(std::string_view value, ManagerZoomSetting& out) {
    const std::string lower = lower_ascii(value);
    if (lower.empty() || lower == "auto") {
        out = {true, 100};
        return true;
    }
    if (lower.size() > 4) return false;
    for (char c : lower) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    const int pct = std::atoi(lower.c_str());
    if (pct < kMinManagerZoomPercent || pct > kMaxManagerZoomPercent) return false;
    out = {false, pct};
    return true;
}

inline ManagerZoomSetting parse_zoom_setting_or_default(std::string_view value) {
    ManagerZoomSetting setting{};
    if (!parse_zoom_setting(value, setting)) return {true, 100};
    return setting;
}

inline std::string zoom_setting_to_string(const ManagerZoomSetting& setting) {
    return setting.is_auto ? std::string("auto") : std::to_string(clamp_manager_zoom_percent(setting.percent));
}

// Suggests a comfortable WebView2 zoom percentage for the current monitor's logical work area.
// WebView2 already scales by Windows DPI, so 100% is ideal on standard desktops; compact logical
// spaces (e.g. 720p or 1080p at 175% DPI) gently scale down so controls fit, and ultra-large 100%
// displays (e.g. 1440p/4K at 100% DPI) gently scale up for readability.
inline int recommend_manager_zoom_percent(int work_width, int work_height, unsigned dpi) {
    if (work_width <= 0 || work_height <= 0) return 100;
    const double d = static_cast<double>(normalize_dpi(dpi));
    const double logical_w = static_cast<double>(work_width) * 96.0 / d;
    const double logical_h = static_cast<double>(work_height) * 96.0 / d;

    if (logical_w < 960.0 || logical_h < 600.0) return 85;
    if (logical_w < 1120.0 || logical_h < 700.0) return 90;
    if (logical_w >= 3200.0 && logical_h >= 1700.0) return 125;
    if (logical_w >= 2400.0 && logical_h >= 1300.0) return 110;
    return 100;
}

inline int resolve_effective_zoom_percent(const ManagerZoomSetting& setting,
                                          int work_width,
                                          int work_height,
                                          unsigned dpi) {
    if (setting.is_auto) return recommend_manager_zoom_percent(work_width, work_height, dpi);
    return clamp_manager_zoom_percent(setting.percent);
}

inline ManagerWindowSize compute_min_track_size(RECT work_area, unsigned dpi) {
    const int work_w = std::max<int>(320, static_cast<int>(work_area.right - work_area.left));
    const int work_h = std::max<int>(240, static_cast<int>(work_area.bottom - work_area.top));
    const double scale = static_cast<double>(normalize_dpi(dpi)) / 96.0;
    const int min_w = static_cast<int>(std::lround(640.0 * scale));
    const int min_h = static_cast<int>(std::lround(480.0 * scale));
    return {
        std::min(min_w, work_w),
        std::min(min_h, work_h),
    };
}

// Computes an initial centered window rect that scales cleanly with Windows DPI while staying
// comfortably inside the monitor's work area (never clipped by small resolutions or the taskbar).
inline ManagerWindowRect compute_initial_window_rect(RECT work_area, unsigned dpi) {
    const int work_w = std::max<int>(320, static_cast<int>(work_area.right - work_area.left));
    const int work_h = std::max<int>(240, static_cast<int>(work_area.bottom - work_area.top));
    const double scale = static_cast<double>(normalize_dpi(dpi)) / 96.0;
    const auto min_size = compute_min_track_size(work_area, dpi);

    const int desired_w = static_cast<int>(std::lround(1180.0 * scale));
    const int desired_h = static_cast<int>(std::lround(760.0 * scale));
    const int max_w = std::min(work_w, std::max(min_size.width, static_cast<int>(std::lround(work_w * 0.92))));
    const int max_h = std::min(work_h, std::max(min_size.height, static_cast<int>(std::lround(work_h * 0.90))));

    const int w = std::clamp(desired_w, min_size.width, max_w);
    const int h = std::clamp(desired_h, min_size.height, max_h);
    const int x = static_cast<int>(work_area.left) + (work_w - w) / 2;
    const int y = static_cast<int>(work_area.top) + (work_h - h) / 2;
    return {x, y, w, h};
}

// Keeps an existing window inside the monitor work area after a resolution or display layout change.
inline ManagerWindowRect clamp_rect_to_work_area(RECT rect, RECT work_area) {
    const int work_w = std::max<int>(320, static_cast<int>(work_area.right - work_area.left));
    const int work_h = std::max<int>(240, static_cast<int>(work_area.bottom - work_area.top));
    int w = std::clamp(static_cast<int>(rect.right - rect.left), 1, work_w);
    int h = std::clamp(static_cast<int>(rect.bottom - rect.top), 1, work_h);
    int x = static_cast<int>(rect.left);
    int y = static_cast<int>(rect.top);
    if (x + w > work_area.right) x = static_cast<int>(work_area.right) - w;
    if (y + h > work_area.bottom) y = static_cast<int>(work_area.bottom) - h;
    if (x < work_area.left) x = static_cast<int>(work_area.left);
    if (y < work_area.top) y = static_cast<int>(work_area.top);
    return {x, y, w, h};
}

inline ThemeMode read_manager_theme_mode(const std::string& wsm_root) {
    std::ifstream f(wsm_root + "\\runtime\\config\\manager-theme");
    std::string line;
    std::getline(f, line);
    return parse_theme_mode(line);
}

inline bool write_manager_theme_mode(const std::string& wsm_root, ThemeMode mode) {
    std::error_code ec;
    std::filesystem::create_directories(wsm_root + "\\runtime\\config", ec);
    if (ec) return false;
    std::ofstream f(wsm_root + "\\runtime\\config\\manager-theme", std::ios::trunc);
    f << theme_mode_name(mode) << "\n";
    return static_cast<bool>(f);
}

inline ManagerZoomSetting read_manager_zoom_setting(const std::string& wsm_root) {
    std::ifstream f(wsm_root + "\\runtime\\config\\manager-zoom");
    std::string line;
    std::getline(f, line);
    return parse_zoom_setting_or_default(line);
}

inline bool write_manager_zoom_setting(const std::string& wsm_root, const ManagerZoomSetting& setting) {
    std::error_code ec;
    std::filesystem::create_directories(wsm_root + "\\runtime\\config", ec);
    if (ec) return false;
    std::ofstream f(wsm_root + "\\runtime\\config\\manager-zoom", std::ios::trunc);
    f << zoom_setting_to_string(setting) << "\n";
    return static_cast<bool>(f);
}

struct AppearancePatch {
    bool has_theme = false;
    ThemeMode theme = ThemeMode::Auto;
    bool has_zoom = false;
    ManagerZoomSetting zoom{};
};

inline bool extract_simple_json_string(std::string_view body, std::string_view key, std::string& out) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const size_t pos = body.find(needle);
    if (pos == std::string_view::npos) return false;
    const size_t colon = body.find(':', pos + needle.size());
    if (colon == std::string_view::npos) return false;
    const size_t q1 = body.find('"', colon + 1);
    if (q1 == std::string_view::npos) return false;
    const size_t q2 = body.find('"', q1 + 1);
    if (q2 == std::string_view::npos) return false;
    out = std::string(body.substr(q1 + 1, q2 - q1 - 1));
    return true;
}

inline bool parse_appearance_patch(std::string_view body, AppearancePatch& patch) {
    patch = {};
    std::string theme_val, zoom_val;
    if (extract_simple_json_string(body, "theme", theme_val)) {
        if (!is_valid_theme_mode(theme_val)) return false;
        patch.has_theme = true;
        patch.theme = parse_theme_mode(theme_val);
    }
    if (extract_simple_json_string(body, "zoom", zoom_val)) {
        ManagerZoomSetting parsed{};
        if (!parse_zoom_setting(zoom_val, parsed)) return false;
        patch.has_zoom = true;
        patch.zoom = parsed;
    }
    return patch.has_theme || patch.has_zoom;
}

inline std::string format_appearance_json(ThemeMode theme_mode,
                                          bool system_light,
                                          const ManagerZoomSetting& zoom_setting,
                                          int work_width,
                                          int work_height,
                                          unsigned dpi) {
    const unsigned norm_dpi = normalize_dpi(dpi);
    const int safe_w = std::max(1, work_width);
    const int safe_h = std::max(1, work_height);
    const int dpi_scale = dpi_to_scale_percent(norm_dpi);
    const int logical_w = static_cast<int>(std::lround(static_cast<double>(safe_w) * 96.0 / norm_dpi));
    const int logical_h = static_cast<int>(std::lround(static_cast<double>(safe_h) * 96.0 / norm_dpi));
    const int recommended = recommend_manager_zoom_percent(safe_w, safe_h, norm_dpi);
    const int effective_zoom = resolve_effective_zoom_percent(zoom_setting, safe_w, safe_h, norm_dpi);
    const auto eff_theme = resolve_effective_theme(theme_mode, system_light);
    return std::string("{\"theme_mode\":\"") + theme_mode_name(theme_mode) +
           "\",\"system_theme\":\"" + (system_light ? "light" : "dark") +
           "\",\"effective_theme\":\"" + effective_theme_name(eff_theme) +
           "\",\"zoom_mode\":\"" + (zoom_setting.is_auto ? "auto" : "custom") +
           "\",\"zoom_percent\":" + std::to_string(effective_zoom) +
           ",\"recommended_zoom\":" + std::to_string(recommended) +
           ",\"dpi\":" + std::to_string(norm_dpi) +
           ",\"dpi_scale\":" + std::to_string(dpi_scale) +
           ",\"work_width\":" + std::to_string(safe_w) +
           ",\"work_height\":" + std::to_string(safe_h) +
           ",\"logical_width\":" + std::to_string(logical_w) +
           ",\"logical_height\":" + std::to_string(logical_h) + "}";
}

} // namespace wsm::runtime
