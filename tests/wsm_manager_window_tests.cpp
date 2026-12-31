#include "wsm/manager_window.hpp"

#include <windows.h>

#include <filesystem>
#include <iostream>
#include <string>

#define CHECK(expr) do { \
    if (!(expr)) { \
        std::cerr << "FAIL at line " << __LINE__ << ": " #expr "\n"; \
        return 1; \
    } \
} while (0)

int main() {
    using namespace wsm::runtime;

    // 1. Theme mode parsing & resolution
    CHECK(is_valid_theme_mode("auto"));
    CHECK(is_valid_theme_mode("Light"));
    CHECK(is_valid_theme_mode(" DARK \r\n"));
    CHECK(!is_valid_theme_mode("sepia"));
    CHECK(!is_valid_theme_mode(""));

    CHECK(parse_theme_mode("") == ThemeMode::Auto);
    CHECK(parse_theme_mode("auto") == ThemeMode::Auto);
    CHECK(parse_theme_mode("LIGHT\n") == ThemeMode::Light);
    CHECK(parse_theme_mode("  dark ") == ThemeMode::Dark);
    CHECK(parse_theme_mode("unknown") == ThemeMode::Auto);

    CHECK(resolve_effective_theme(ThemeMode::Auto, true) == EffectiveTheme::Light);
    CHECK(resolve_effective_theme(ThemeMode::Auto, false) == EffectiveTheme::Dark);
    CHECK(resolve_effective_theme(ThemeMode::Light, false) == EffectiveTheme::Light);
    CHECK(resolve_effective_theme(ThemeMode::Dark, true) == EffectiveTheme::Dark);

    // 2. Zoom setting parsing & validation
    ManagerZoomSetting z{};
    CHECK(parse_zoom_setting("auto", z) && z.is_auto);
    CHECK(parse_zoom_setting("  AUTO\n", z) && z.is_auto);
    CHECK(parse_zoom_setting("125", z) && !z.is_auto && z.percent == 125);
    CHECK(parse_zoom_setting("75", z) && !z.is_auto && z.percent == 75);
    CHECK(parse_zoom_setting("200", z) && !z.is_auto && z.percent == 200);
    CHECK(!parse_zoom_setting("50", z));
    CHECK(!parse_zoom_setting("250", z));
    CHECK(!parse_zoom_setting("125%", z));
    CHECK(!parse_zoom_setting("abc", z));
    CHECK(zoom_setting_to_string({true, 150}) == "auto");
    CHECK(zoom_setting_to_string({false, 125}) == "125");

    // 3. Adaptive zoom recommendations across Windows resolutions & DPI scales
    CHECK(recommend_manager_zoom_percent(1920, 1032, 96) == 100);   // 1080p @ 100%
    CHECK(recommend_manager_zoom_percent(1920, 1020, 144) == 90);   // 1080p @ 150% (logical 1280x680)
    CHECK(recommend_manager_zoom_percent(1920, 1010, 168) == 85);   // 1080p @ 175% (logical 1097x577)
    CHECK(recommend_manager_zoom_percent(1280, 680, 96) == 90);     // 720p @ 100%
    CHECK(recommend_manager_zoom_percent(1366, 728, 120) == 85);    // 1366x768 @ 125% (logical 1093x582)
    CHECK(recommend_manager_zoom_percent(2560, 1392, 96) == 110);   // 1440p @ 100%
    CHECK(recommend_manager_zoom_percent(2560, 1380, 120) == 100);  // 1440p @ 125%
    CHECK(recommend_manager_zoom_percent(3840, 2112, 96) == 125);   // 4K @ 100%
    CHECK(recommend_manager_zoom_percent(3840, 2064, 192) == 100);  // 4K @ 200%
    CHECK(resolve_effective_zoom_percent({false, 150}, 1920, 1032, 96) == 150);
    CHECK(resolve_effective_zoom_percent({true, 150}, 1280, 680, 96) == 90);

    // 4. Initial window geometry adapts to resolution, DPI, and multi-monitor offsets
    {
        // Standard 1080p @ 100%
        const RECT work{0, 0, 1920, 1032};
        const auto r = compute_initial_window_rect(work, 96);
        CHECK(r.width == 1180 && r.height == 760);
        CHECK(r.x >= work.left && r.y >= work.top);
        CHECK(r.x + r.width <= work.right && r.y + r.height <= work.bottom);
    }
    {
        // Small laptop 1366x768 @ 100% (work area 1366x728): old 1280x820 overflowed!
        const RECT work{0, 0, 1366, 728};
        const auto r = compute_initial_window_rect(work, 96);
        CHECK(r.width <= 1366 && r.height <= 728);
        CHECK(r.x >= 0 && r.y >= 0);
        CHECK(r.x + r.width <= work.right && r.y + r.height <= work.bottom);
    }
    {
        // 4K @ 200% DPI: must scale up in physical pixels instead of looking tiny
        const RECT work{0, 0, 3840, 2064};
        const auto r = compute_initial_window_rect(work, 192);
        CHECK(r.width >= 2000 && r.height >= 1400);
        CHECK(r.x >= 0 && r.y >= 0);
        CHECK(r.x + r.width <= work.right && r.y + r.height <= work.bottom);
    }
    {
        // Secondary monitor on the left with negative coordinates
        const RECT work{-1920, 0, 0, 1040};
        const auto r = compute_initial_window_rect(work, 96);
        CHECK(r.x >= work.left && r.x + r.width <= work.right);
        CHECK(r.y >= work.top && r.y + r.height <= work.bottom);
    }
    {
        // Tiny display: min track size must never exceed work area
        const RECT work{0, 0, 800, 560};
        const auto min_sz = compute_min_track_size(work, 144);
        CHECK(min_sz.width <= 800 && min_sz.height <= 560);
        const auto r = compute_initial_window_rect(work, 144);
        CHECK(r.width <= 800 && r.height <= 560);
    }

    // 5. Clamping existing window rect after WM_DISPLAYCHANGE
    {
        const RECT work{0, 0, 1366, 728};
        const RECT offscreen{900, 400, 2200, 1250}; // 1300x850, extends past both edges
        const auto clamped = clamp_rect_to_work_area(offscreen, work);
        CHECK(clamped.width == 1300 && clamped.height == 728);
        CHECK(clamped.x == 66 && clamped.y == 0);
        CHECK(clamped.x + clamped.width <= work.right && clamped.y + clamped.height <= work.bottom);

        const RECT fitting{100, 50, 900, 650};
        const auto kept = clamp_rect_to_work_area(fitting, work);
        CHECK(kept.x == 100 && kept.y == 50 && kept.width == 800 && kept.height == 600);
    }

    // 6. Config persistence round-trip in %TEMP%
    {
        namespace fs = std::filesystem;
        const fs::path temp_root = fs::temp_directory_path() /
            ("wsm-manager-window-test-" + std::to_string(GetCurrentProcessId()));
        std::error_code ec;
        fs::remove_all(temp_root, ec);

        // Defaults when config does not exist yet
        CHECK(read_manager_theme_mode(temp_root.string()) == ThemeMode::Auto);
        CHECK(read_manager_zoom_setting(temp_root.string()).is_auto);

        CHECK(write_manager_theme_mode(temp_root.string(), ThemeMode::Light));
        CHECK(read_manager_theme_mode(temp_root.string()) == ThemeMode::Light);
        CHECK(write_manager_theme_mode(temp_root.string(), ThemeMode::Dark));
        CHECK(read_manager_theme_mode(temp_root.string()) == ThemeMode::Dark);

        CHECK(write_manager_zoom_setting(temp_root.string(), {false, 125}));
        const auto saved_zoom = read_manager_zoom_setting(temp_root.string());
        CHECK(!saved_zoom.is_auto && saved_zoom.percent == 125);

        CHECK(write_manager_zoom_setting(temp_root.string(), {true, 100}));
        CHECK(read_manager_zoom_setting(temp_root.string()).is_auto);

        fs::remove_all(temp_root, ec);
    }

    // 7. Appearance API patch parsing & JSON formatting
    {
        AppearancePatch p{};
        CHECK(parse_appearance_patch("{\"theme\":\"light\"}", p));
        CHECK(p.has_theme && p.theme == ThemeMode::Light && !p.has_zoom);

        CHECK(parse_appearance_patch("{\"zoom\":\"125\"}", p));
        CHECK(!p.has_theme && p.has_zoom && !p.zoom.is_auto && p.zoom.percent == 125);

        CHECK(parse_appearance_patch("{\"theme\":\"dark\",\"zoom\":\"auto\"}", p));
        CHECK(p.has_theme && p.theme == ThemeMode::Dark && p.has_zoom && p.zoom.is_auto);

        CHECK(!parse_appearance_patch("{\"theme\":\"neon\"}", p));
        CHECK(!parse_appearance_patch("{\"zoom\":\"999\"}", p));
        CHECK(!parse_appearance_patch("{}", p));

        const std::string json = format_appearance_json(ThemeMode::Auto, true, {true, 100}, 2560, 1392, 96);
        CHECK(json.find("\"theme_mode\":\"auto\"") != std::string::npos);
        CHECK(json.find("\"system_theme\":\"light\"") != std::string::npos);
        CHECK(json.find("\"effective_theme\":\"light\"") != std::string::npos);
        CHECK(json.find("\"zoom_mode\":\"auto\"") != std::string::npos);
        CHECK(json.find("\"zoom_percent\":110") != std::string::npos);
        CHECK(json.find("\"dpi_scale\":100") != std::string::npos);
    }

    std::cout << "PASS: adaptive manager window geometry, DPI scaling, light/dark theme, and config persistence\n";
    return 0;
}
