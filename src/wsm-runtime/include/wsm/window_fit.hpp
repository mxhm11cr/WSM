#pragma once
// Keeps non-fullscreen macOS windows fitted inside the Windows monitor's work area.
// When macOS zooms or grows a window (e.g. double-clicking the title bar or Window > Fill),
// its stale per-app Windows offset can push it off-screen and its height (screen_h - menubar_h)
// can exceed the Windows work area above the taskbar.

#include <algorithm>
#include <cmath>

namespace wsm::runtime {

struct WorkAreaRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    int width() const { return right - left; }
    int height() const { return bottom - top; }
};

struct HostOffset {
    int x = 0;
    int y = 0;
};

struct WorkAreaFit {
    bool needed = false;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int host_x = 0;
    int host_y = 0;
};

// Clamp a per-app host offset so the guest window (gx, gy, gw, gh) stays inside `wa`
// (in guest points). If the window is wider/taller than `wa`, align its top-left corner
// with `wa.left`/`wa.top` so the title bar and traffic lights remain reachable.
inline HostOffset clamp_host_offset_to_work_area(int gx, int gy, int gw, int gh,
                                                 HostOffset current, WorkAreaRect wa) {
    if (wa.width() <= 0 || wa.height() <= 0) return current;
    int hx = gx + current.x;
    int hy = gy + current.y;
    if (hx + gw > wa.right) hx = wa.right - gw;
    if (hy + gh > wa.bottom) hy = wa.bottom - gh;
    if (hx < wa.left) hx = wa.left;
    if (hy < wa.top) hy = wa.top;
    return {hx - gx, hy - gy};
}

// Compute a target guest rect when a non-fullscreen macOS window exceeds the Windows monitor's
// work area (for example macOS Zoom/Fill expands to 1920x1049 while Windows' work area above
// the taskbar is 1920x1032). Returns needed=false when the window already fits within tolerance.
inline WorkAreaFit fit_guest_window_to_work_area(int gx, int gy, int gw, int gh,
                                                 int screen_w, int screen_h, int menubar_h,
                                                 WorkAreaRect wa, HostOffset clamped_off) {
    WorkAreaFit fit{};
    const int wa_w = wa.width();
    const int wa_h = wa.height();
    if (wa_w <= 0 || wa_h <= 0 || screen_w <= 0 || screen_h <= 0) return fit;

    constexpr int kTolerance = 4;
    if (gw <= wa_w + kTolerance && gh <= wa_h + kTolerance) return fit;

    const int top = menubar_h > 0 ? menubar_h : 30;
    const int max_w = std::min(screen_w, wa_w);
    const int max_h = std::min(screen_h - top, wa_h);
    if (max_w < 80 || max_h < 80) return fit;

    fit.needed = true;
    fit.w = std::min(gw, max_w);
    fit.h = std::min(gh, max_h);
    fit.x = std::clamp(gx, 0, std::max(0, screen_w - fit.w));
    fit.y = std::clamp(gy, top, std::max(top, screen_h - fit.h));

    int hx = gx + clamped_off.x;
    int hy = gy + clamped_off.y;
    if (hx + fit.w > wa.right) hx = wa.right - fit.w;
    if (hy + fit.h > wa.bottom) hy = wa.bottom - fit.h;
    if (hx < wa.left) hx = wa.left;
    if (hy < wa.top) hy = wa.top;
    fit.host_x = hx;
    fit.host_y = hy;
    return fit;
}

} // namespace wsm::runtime
