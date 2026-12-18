#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace wsm::runtime {
namespace detail {
// Normalized cubic Bezier segments for Apple's continuous corner curve
// (CALayerCornerCurveContinuous, R = 1.0), from (1.52866483, 0) to (0, 1.52866483).
inline constexpr double kContinuousExtent = 1.52866483;

inline double eval_cubic(double a, double b, double c, double d, double t) {
    const double u = 1.0 - t;
    return u * u * u * a + 3.0 * u * u * t * b + 3.0 * u * t * t * c + t * t * t * d;
}

inline double continuous_corner_x(double y_norm) {
    if (y_norm <= 0.0) return kContinuousExtent;
    if (y_norm >= kContinuousExtent) return 0.0;
    struct Seg { double x0, y0, x1, y1, x2, y2, x3, y3; };
    static constexpr Seg kSegs[3] = {
        {1.52866483, 0.0,        1.08849323, 0.0,        0.86840689, 0.0,        0.63149399, 0.07491100},
        {0.63149399, 0.07491100, 0.37282392, 0.16906013, 0.16906013, 0.37282392, 0.07491100, 0.63149399},
        {0.07491100, 0.63149399, 0.0,        0.86840689, 0.0,        1.08849323, 0.0,        1.52866483},
    };
    for (const auto& s : kSegs) {
        if (y_norm >= s.y0 && y_norm <= s.y3) {
            double lo = 0.0, hi = 1.0;
            for (int i = 0; i < 18; ++i) {
                const double mid = 0.5 * (lo + hi);
                if (eval_cubic(s.y0, s.y1, s.y2, s.y3, mid) < y_norm) lo = mid;
                else hi = mid;
            }
            return eval_cubic(s.x0, s.x1, s.x2, s.x3, 0.5 * (lo + hi));
        }
    }
    return 0.0;
}

struct CornerRowMask {
    uint16_t zero_end = 0;   // [0, zero_end): fully transparent (write 0)
    uint16_t aa_offset = 0;  // start index in aa_cov_q15
    uint16_t aa_count = 0;   // [zero_end, zero_end + aa_count): anti-aliased pixels
};

struct CornerMask {
    double radius = 0.0;
    int extent = 0;
    std::vector<CornerRowMask> rows;
    std::vector<uint16_t> aa_cov_q15;  // fixed-point Q15 coverage [1..32767]
};

inline const CornerMask& cached_corner_mask(double radius, int extent) {
    struct CacheSlot {
        CornerMask mask;
        uint64_t stamp = 0;
    };
    thread_local CacheSlot cache[4];
    thread_local uint64_t clock = 0;
    ++clock;
    int victim = 0;
    for (int i = 0; i < 4; ++i) {
        if (cache[i].mask.extent == extent && cache[i].mask.radius == radius) {
            cache[i].stamp = clock;
            return cache[i].mask;
        }
        if (cache[i].stamp < cache[victim].stamp) victim = i;
    }

    CornerMask& m = cache[victim].mask;
    m.radius = radius;
    m.extent = extent;
    m.rows.assign(static_cast<size_t>(extent), CornerRowMask{});
    m.aa_cov_q15.clear();
    m.aa_cov_q15.reserve(static_cast<size_t>(extent) * 4);

    // 4x vertical subpixel sampling along the corner curve for smooth anti-aliasing.
    std::vector<double> bx(static_cast<size_t>(extent) * 4);
    for (int i = 0; i < extent * 4; ++i) {
        const double y_sub = (i + 0.5) / 4.0;
        bx[static_cast<size_t>(i)] = radius * continuous_corner_x(y_sub / radius);
    }

    for (int y = 0; y < extent; ++y) {
        const double b0 = bx[static_cast<size_t>(y) * 4 + 0];
        const double b1 = bx[static_cast<size_t>(y) * 4 + 1];
        const double b2 = bx[static_cast<size_t>(y) * 4 + 2];
        const double b3 = bx[static_cast<size_t>(y) * 4 + 3];
        const int x_end = std::min(extent, static_cast<int>(std::ceil(b0)) + 1);
        CornerRowMask rm{};
        rm.aa_offset = static_cast<uint16_t>(m.aa_cov_q15.size());
        int x = 0;
        for (; x < x_end; ++x) {
            const double c0 = std::clamp(x + 1.0 - b0, 0.0, 1.0);
            const double c1 = std::clamp(x + 1.0 - b1, 0.0, 1.0);
            const double c2 = std::clamp(x + 1.0 - b2, 0.0, 1.0);
            const double c3 = std::clamp(x + 1.0 - b3, 0.0, 1.0);
            const double coverage = 0.25 * (c0 + c1 + c2 + c3);
            if (coverage <= 0.0) {
                rm.zero_end = static_cast<uint16_t>(x + 1);
                continue;
            }
            if (coverage >= 1.0) break;
            const auto q15 = static_cast<uint16_t>(std::clamp<long long>(std::llround(coverage * 32768.0), 1, 32767));
            m.aa_cov_q15.push_back(q15);
            ++rm.aa_count;
        }
        m.rows[static_cast<size_t>(y)] = rm;
    }
    cache[victim].stamp = clock;
    return m;
}

inline void apply_corner_row(uint8_t* row_ptr, int width, const CornerRowMask& rm, const uint16_t* aa) {
    const int z = rm.zero_end;
    if (z > 0) {
        std::fill_n(reinterpret_cast<uint32_t*>(row_ptr), z, 0u);
        std::fill_n(reinterpret_cast<uint32_t*>(row_ptr) + (width - z), z, 0u);
    }
    for (int i = 0; i < rm.aa_count; ++i) {
        const uint32_t q15 = aa[rm.aa_offset + i];
        const int x = z + i;
        uint8_t* pl = row_ptr + static_cast<size_t>(x) * 4;
        uint8_t* pr = row_ptr + static_cast<size_t>(width - 1 - x) * 4;
        pl[0] = static_cast<uint8_t>((pl[0] * q15 + 16384u) >> 15);
        pl[1] = static_cast<uint8_t>((pl[1] * q15 + 16384u) >> 15);
        pl[2] = static_cast<uint8_t>((pl[2] * q15 + 16384u) >> 15);
        pl[3] = static_cast<uint8_t>((pl[3] * q15 + 16384u) >> 15);
        pr[0] = static_cast<uint8_t>((pr[0] * q15 + 16384u) >> 15);
        pr[1] = static_cast<uint8_t>((pr[1] * q15 + 16384u) >> 15);
        pr[2] = static_cast<uint8_t>((pr[2] * q15 + 16384u) >> 15);
        pr[3] = static_cast<uint8_t>((pr[3] * q15 + 16384u) >> 15);
    }
}
}  // namespace detail

// Copy `pixel_count` BGRX pixels into BGRA with alpha forced to 255 in a single pass.
// Auto-vectorizes to SSE2/AVX2 bitwise OR instead of memcpy + byte-strided alpha write.
inline void copy_bgrx_to_bgra_opaque(uint8_t* dst, const uint8_t* src, int pixel_count) {
    auto* d32 = reinterpret_cast<uint32_t*>(dst);
    const auto* s32 = reinterpret_cast<const uint32_t*>(src);
    for (int i = 0; i < pixel_count; ++i) d32[i] = s32[i] | 0xFF000000u;
}

// Clip premultiplied BGRA to macOS's continuous corner curve for a compact row strip
// representing window rows [strip_y0, strip_y0 + strip_h) inside a (width x full_height) window.
inline void round_window_pixels_strip(uint8_t* strip_pixels, int width, int full_height, double radius,
                                      int strip_y0, int strip_h) {
    if (!strip_pixels || width <= 0 || full_height <= 0 || strip_h <= 0) return;
    const int dirty_y0 = std::max(0, strip_y0);
    const int dirty_y1 = std::min(full_height, strip_y0 + strip_h);
    if (dirty_y0 >= dirty_y1) return;
    const double max_r = (std::min(width, full_height) / 2.0) / detail::kContinuousExtent;
    radius = std::clamp(radius, 0.0, max_r);
    if (radius < 1.0) return;
    const int extent = std::min(static_cast<int>(std::ceil(radius * detail::kContinuousExtent)),
                                std::min(width, full_height) / 2);
    if (extent <= 0) return;
    const bool do_top = dirty_y0 < extent;
    const bool do_bot = dirty_y1 > full_height - extent;
    if (!do_top && !do_bot) return;

    const auto& mask = detail::cached_corner_mask(radius, extent);
    const size_t stride = static_cast<size_t>(width) * 4;
    const uint16_t* aa = mask.aa_cov_q15.data();

    if (do_top) {
        const int y_end = std::min(extent, dirty_y1);
        for (int y = dirty_y0; y < y_end; ++y) {
            detail::apply_corner_row(strip_pixels + static_cast<size_t>(y - strip_y0) * stride, width,
                                     mask.rows[static_cast<size_t>(y)], aa);
        }
    }
    if (do_bot) {
        const int y_start = std::max(full_height - extent, dirty_y0);
        for (int yy = y_start; yy < dirty_y1; ++yy) {
            const int y = full_height - 1 - yy;
            detail::apply_corner_row(strip_pixels + static_cast<size_t>(yy - strip_y0) * stride, width,
                                     mask.rows[static_cast<size_t>(y)], aa);
        }
    }
}

// Clip premultiplied BGRA to macOS's continuous corner curve for rows in [dirty_y0, dirty_y1).
// Skips all work when the dirty range does not intersect the top or bottom corner bands.
inline void round_window_pixels_rows(uint8_t* pixels, int width, int height, double radius,
                                     int dirty_y0, int dirty_y1) {
    if (!pixels || width <= 0 || height <= 0) return;
    dirty_y0 = std::max(0, dirty_y0);
    dirty_y1 = std::min(height, dirty_y1);
    if (dirty_y0 >= dirty_y1) return;
    const size_t stride = static_cast<size_t>(width) * 4;
    round_window_pixels_strip(pixels + static_cast<size_t>(dirty_y0) * stride, width, height, radius,
                              dirty_y0, dirty_y1 - dirty_y0);
}

// Clip premultiplied BGRA to macOS's continuous corner curve. The pixels outside
// a Mac window can belong to another app, so a desktop-colour key cannot identify
// its corners, and a plain circular arc leaves a dark backdrop crescent along the
// continuous squircle transition on macOS Tahoe.
inline void round_window_pixels(uint8_t* pixels, int width, int height, double radius) {
    round_window_pixels_rows(pixels, width, height, radius, 0, height);
}
}
