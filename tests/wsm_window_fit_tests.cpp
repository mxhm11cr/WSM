#include "wsm/window_fit.hpp"
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Window fit test failed at " << __LINE__ << ": " #x "\n"; return 1; } } while (0)

int main() {
    using namespace wsm::runtime;

    // 1. Zoomed macOS window (1920x1049 at guest y=31) with stale host offset (+37, -31)
    //    on a 1920x1080 monitor whose work area above the 48 px taskbar is 1920x1032.
    const WorkAreaRect primary{0, 0, 1920, 1032};
    const auto clamped = clamp_host_offset_to_work_area(0, 31, 1920, 1049, {37, -31}, primary);
    CHECK(0 + clamped.x == 0);
    CHECK(31 + clamped.y == 0);

    // 2. Fit target shrinks height from 1049 to 1032 so the bottom doesn't hide behind the taskbar.
    const auto fit = fit_guest_window_to_work_area(0, 31, 1920, 1049, 1920, 1080, 31, primary, clamped);
    CHECK(fit.needed);
    CHECK(fit.w == 1920 && fit.h == 1032);
    CHECK(fit.x == 0 && fit.y == 31);
    CHECK(fit.host_x == 0 && fit.host_y == 0);

    // 3. Once fitted to 1920x1032, no further fit is requested.
    const auto already_fit = fit_guest_window_to_work_area(0, 31, 1920, 1032, 1920, 1080, 31, primary, clamped);
    CHECK(!already_fit.needed);

    // 4. Secondary monitor to the left (-1920..0, 0..1032) stays on that monitor when clamped.
    const WorkAreaRect left_monitor{-1920, 0, 0, 1032};
    const auto left_clamped = clamp_host_offset_to_work_area(0, 31, 1920, 1049, {-1850, -31}, left_monitor);
    CHECK(0 + left_clamped.x == -1920);
    CHECK(31 + left_clamped.y == 0);
    const auto left_fit = fit_guest_window_to_work_area(0, 31, 1920, 1049, 1920, 1080, 31, left_monitor, left_clamped);
    CHECK(left_fit.needed);
    CHECK(left_fit.host_x == -1920 && left_fit.host_y == 0);
    CHECK(left_fit.w == 1920 && left_fit.h == 1032);

    // 5. Normal-sized window inside the work area keeps its exact offset and needs no resize.
    const auto normal = clamp_host_offset_to_work_area(200, 150, 800, 600, {50, -20}, primary);
    CHECK(normal.x == 50 && normal.y == -20);
    const auto normal_fit = fit_guest_window_to_work_area(200, 150, 800, 600, 1920, 1080, 31, primary, normal);
    CHECK(!normal_fit.needed);

    // 6. Scaled display (e.g. 150% UI scale -> 1280x688 work area in guest points):
    //    both width and height are fitted into the scaled work area.
    const WorkAreaRect scaled_wa{0, 0, 1280, 688};
    const auto scaled_off = clamp_host_offset_to_work_area(0, 31, 1920, 1049, {100, 0}, scaled_wa);
    CHECK(0 + scaled_off.x == 0 && 31 + scaled_off.y == 0);
    const auto scaled_fit = fit_guest_window_to_work_area(0, 31, 1920, 1049, 1920, 1080, 31, scaled_wa, scaled_off);
    CHECK(scaled_fit.needed);
    CHECK(scaled_fit.w == 1280 && scaled_fit.h == 688);
    CHECK(scaled_fit.host_x == 0 && scaled_fit.host_y == 0);

    std::cout << "PASS: window work-area clamping and auto-fit\n";
    return 0;
}
