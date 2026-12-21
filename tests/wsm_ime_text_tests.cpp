#include "wsm/compositor.hpp"
#include "wsm/ime_mode.hpp"
#include "wsm/window_viewport.hpp"
#include <iostream>
#include <string>

#define CHECK(x) do { if (!(x)) { std::cerr << "IME text test failed at " << __LINE__ << ": " #x "\n"; return 1; } } while (0)

int main() {
    using namespace wsm::compositor;

    CHECK(wide_to_utf8(L"").empty());
    CHECK(wide_to_utf8(L"hello") == "hello");

    // "你好，WSM！" in UTF-8
    const std::string expected_zh = "\xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8CWSM\xEF\xBC\x81";
    CHECK(wide_to_utf8(L"\u4F60\u597D\uFF0CWSM\uFF01") == expected_zh);

    // Surrogate pair (U+1F600) -> 4-byte UTF-8
    const std::string expected_emoji = "\xF0\x9F\x98\x80";
    CHECK(wide_to_utf8(L"\U0001F600") == expected_emoji);

    // Verify InputCallbacks::on_text signature and invocation
    InputCallbacks cbs{};
    uint64_t got_wid = 0;
    std::string got_text;
    cbs.on_text = [&](uint64_t wid, const std::string& text) {
        got_wid = wid;
        got_text = text;
    };
    cbs.on_text(42, expected_zh);
    CHECK(got_wid == 42);
    CHECK(got_text == expected_zh);

    // Verify runtime_point_to_client in normal (1.5x scale) and fullscreen letterboxed modes
    int cx = 0, cy = 0;
    runtime_point_to_client(1200, 900, 800, 600, false, 1.5f, 100, 200, cx, cy);
    CHECK(cx == 150 && cy == 300);

    runtime_point_to_client(1920, 1080, 1280, 1080, true, 1.0f, 100, 200, cx, cy);
    CHECK(cx == 420 && cy == 200);

    // Verify ShiftTapDetector behavior across macOS IME mode and Windows host IME mode
    wsm::runtime::ShiftTapDetector tap;
    // 1. Clean Shift tap with host IME off -> triggers macOS input source toggle
    CHECK(!tap.on_key("shift", true, false, 1000, false, false));
    CHECK(tap.on_key("shift", false, false, 1120, false, false));

    // 2. Shift + 'a' (uppercase typing) -> must NOT trigger
    CHECK(!tap.on_key("shift", true, false, 2000, false, false));
    CHECK(!tap.on_key("a", true, false, 2050, false, true));
    CHECK(!tap.on_key("a", false, false, 2100, false, true));
    CHECK(!tap.on_key("shift", false, false, 2150, false, false));

    // 3. Other key held before Shift (e.g. Ctrl+Shift) -> must NOT trigger
    CHECK(!tap.on_key("shift", true, false, 3000, false, true));
    CHECK(!tap.on_key("shift", false, false, 3100, false, false));

    // 4. Mouse click while Shift held -> must NOT trigger
    CHECK(!tap.on_key("shift", true, false, 4000, false, false));
    tap.on_other_input();
    CHECK(!tap.on_key("shift", false, false, 4100, false, false));

    // 5. Long hold (> 600ms) -> must NOT trigger
    CHECK(!tap.on_key("shift", true, false, 5000, false, false));
    CHECK(!tap.on_key("shift", false, false, 5800, false, false));

    // 6. Host IME enabled -> Shift tap must NOT trigger macOS switch
    CHECK(!tap.on_key("shift", true, false, 6000, true, false));
    CHECK(!tap.on_key("shift", false, false, 6100, true, false));

    std::cout << "PASS: wide_to_utf8, InputCallbacks::on_text, runtime_point_to_client, and ShiftTapDetector\n";
    return 0;
}
