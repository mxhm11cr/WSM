#pragma once
#include <cstdint>
#include <string>

namespace wsm::runtime {

// Detects a standalone Shift key tap (pressed and released with no intervening keys/clicks
// within kMaxTapMs) so macOS IME mode can toggle input sources with Control+Space.
class ShiftTapDetector {
public:
    static constexpr int64_t kMaxTapMs = 600;

    void reset() noexcept {
        candidate_ = false;
        down_ms_ = 0;
    }

    void on_other_input() noexcept {
        candidate_ = false;
    }

    // Returns true when a Shift release completes a clean tap while host IME is disabled.
    bool on_key(const std::string& qcode, bool pressed, bool repeat, int64_t now_ms,
                bool host_ime_enabled, bool any_other_key_held) noexcept {
        if (host_ime_enabled) {
            reset();
            return false;
        }
        if (qcode == "shift" || qcode == "shift_r") {
            if (pressed) {
                if (!repeat) {
                    if (!any_other_key_held && !candidate_) {
                        candidate_ = true;
                        down_ms_ = now_ms;
                    } else {
                        candidate_ = false;
                    }
                }
                return false;
            }
            const bool trigger = candidate_ && !any_other_key_held &&
                                 now_ms >= down_ms_ && (now_ms - down_ms_) <= kMaxTapMs;
            reset();
            return trigger;
        }
        candidate_ = false;
        return false;
    }

private:
    bool candidate_ = false;
    int64_t down_ms_ = 0;
};

} // namespace wsm::runtime
