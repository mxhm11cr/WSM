#include "wsm/compositor.hpp"
#include "wsm/ime_mode.hpp"
#include "wsm/ime_text.hpp"
#include "wsm/window_viewport.hpp"
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << "IME text test failed at " << __LINE__ << ": " #x "\n"; return 1; } } while (0)

namespace {

std::u16string join_chunks(const std::vector<std::u16string>& chunks) {
    std::u16string combined;
    for (const auto& chunk : chunks) {
        combined.append(chunk);
    }
    return combined;
}

bool all_replacement_chars(std::u16string_view s) {
    if (s.empty()) {
        return false;
    }
    for (char16_t u : s) {
        if (u != char16_t{0xFFFD}) {
            return false;
        }
    }
    return true;
}

int test_utf8_to_utf16() {
    using namespace wsm::runtime;

    // Surrogate classification boundary checks
    CHECK(!is_high_surrogate(char16_t{0xD7FF}));
    CHECK(is_high_surrogate(char16_t{0xD800}));
    CHECK(is_high_surrogate(char16_t{0xDBFF}));
    CHECK(!is_high_surrogate(char16_t{0xDC00}));
    CHECK(!is_low_surrogate(char16_t{0xDBFF}));
    CHECK(is_low_surrogate(char16_t{0xDC00}));
    CHECK(is_low_surrogate(char16_t{0xDFFF}));
    CHECK(!is_low_surrogate(char16_t{0xE000}));

    // Empty string -> empty
    CHECK(utf8_to_utf16("").empty());

    // ASCII
    CHECK(utf8_to_utf16("hello") == u"hello");

    // Chinese CJK BMP ("你好，WSM！")
    const std::string zh_utf8 = "\xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8CWSM\xEF\xBC\x81";
    const std::u16string zh_expected{
        char16_t{0x4F60}, char16_t{0x597D}, char16_t{0xFF0C},
        char16_t{'W'}, char16_t{'S'}, char16_t{'M'}, char16_t{0xFF01}
    };
    CHECK(utf8_to_utf16(zh_utf8) == zh_expected);

    // 4-byte supplementary emoji (U+1F600 -> 0xD83D, 0xDE00)
    const std::string emoji_utf8 = "\xF0\x9F\x98\x80";
    const std::u16string emoji_expected{char16_t{0xD83D}, char16_t{0xDE00}};
    CHECK(utf8_to_utf16(emoji_utf8) == emoji_expected);

    // 4-byte supplementary CJK Extension B (U+20000 -> 0xD840, 0xDC00)
    const std::string extb_utf8 = "\xF0\xA0\x80\x80";
    const std::u16string extb_expected{char16_t{0xD840}, char16_t{0xDC00}};
    CHECK(utf8_to_utf16(extb_utf8) == extb_expected);

    // Malformed UTF-8 sequences must decode safely to U+FFFD without crashing, looping,
    // or emitting raw surrogates / overlong characters.
    const std::vector<std::string> malformed_cases = {
        std::string("\x80", 1),          // lone continuation byte
        std::string("\xC2", 1),          // truncated 2-byte sequence
        std::string("\xE4\xBD", 2),      // truncated 3-byte sequence
        std::string("\xF0\x9F\x98", 3),  // truncated 4-byte sequence
        std::string("\xC0\xAF", 2),      // overlong '/'
        std::string("\xE0\x80\xAF", 3),  // 3-byte overlong '/'
        std::string("\xED\xA0\x80", 3),  // UTF-8-encoded high surrogate U+D800
        std::string("\xED\xBF\xBF", 3),  // UTF-8-encoded low surrogate U+DFFF
        std::string("\xF4\x90\x80\x80", 4) // out-of-range code point U+110000
    };

    for (const auto& bad : malformed_cases) {
        const std::u16string lone = utf8_to_utf16(bad);
        CHECK(all_replacement_chars(lone));

        const std::string wrapped = std::string("a") + bad + "b";
        const std::u16string decoded = utf8_to_utf16(wrapped);
        CHECK(decoded.size() >= 3u);
        CHECK(decoded.front() == char16_t{'a'});
        CHECK(decoded.back() == char16_t{'b'});
        CHECK(all_replacement_chars(std::u16string_view(decoded).substr(1, decoded.size() - 2)));
    }

    return 0;
}

int test_utf16_chunking() {
    using namespace wsm::runtime;

    CHECK(kMaxUnicodeEventUnits == 20u);

    // Empty string -> 0 chunks
    CHECK(chunk_utf16(u"").empty());
    CHECK(utf8_to_utf16_chunks("").empty());

    // Short text (<= 20 code units) -> 1 chunk
    {
        const std::string zh_utf8 = "\xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8CWSM\xEF\xBC\x81";
        const auto chunks = utf8_to_utf16_chunks(zh_utf8);
        CHECK(chunks.size() == 1u);
        CHECK(chunks[0] == utf8_to_utf16(zh_utf8));
    }

    // Exact boundary: 20 BMP units -> 1 chunk; 40 BMP units -> 2 chunks of 20
    {
        const auto chunks20 = utf8_to_utf16_chunks(std::string(20, 'a'));
        CHECK(chunks20.size() == 1u);
        CHECK(chunks20[0].size() == 20u);

        const auto chunks40 = utf8_to_utf16_chunks(std::string(40, 'b'));
        CHECK(chunks40.size() == 2u);
        CHECK(chunks40[0].size() == 20u);
        CHECK(chunks40[1].size() == 20u);
        CHECK(join_chunks(chunks40) == std::u16string(40, char16_t{'b'}));
    }

    // Long CJK text (45 Chinese characters) -> 3 chunks of 20, 20, 5
    {
        std::string long_cjk;
        for (size_t i = 0; i < 45; ++i) {
            long_cjk += "\xE6\xB5\x8B"; // U+6D4B ('测')
        }
        const auto chunks = utf8_to_utf16_chunks(long_cjk);
        CHECK(chunks.size() == 3u);
        CHECK(chunks[0].size() == 20u);
        CHECK(chunks[1].size() == 20u);
        CHECK(chunks[2].size() == 5u);
        CHECK(join_chunks(chunks) == utf8_to_utf16(long_cjk));
    }

    const std::string emoji_utf8 = "\xF0\x9F\x98\x80"; // U+1F600 -> 0xD83D, 0xDE00
    const std::u16string emoji_u16{char16_t{0xD83D}, char16_t{0xDE00}};

    // Surrogate pair straddling default 20-unit boundary:
    // 19 ASCII 'a' + 1 emoji (21 UTF-16 units) -> [19 'a's], [0xD83D, 0xDE00]
    {
        const std::string straddle = std::string(19, 'a') + emoji_utf8;
        const auto chunks = utf8_to_utf16_chunks(straddle);
        CHECK(chunks.size() == 2u);
        CHECK(chunks[0] == std::u16string(19, char16_t{'a'}));
        CHECK(chunks[1] == emoji_u16);
        CHECK(!is_high_surrogate(chunks[0].back()));
        CHECK(!is_low_surrogate(chunks[1].front()));
    }

    // Surrogate pair fitting exactly at 20-unit boundary:
    // 18 ASCII 'a' + 1 emoji (20 UTF-16 units) -> 1 chunk of 20 units
    {
        const std::string exact_fit = std::string(18, 'a') + emoji_utf8;
        const auto chunks = utf8_to_utf16_chunks(exact_fit);
        CHECK(chunks.size() == 1u);
        CHECK(chunks[0].size() == 20u);
        CHECK(chunks[0] == std::u16string(18, char16_t{'a'}) + emoji_u16);
    }

    // Stream of 11 consecutive emojis (22 UTF-16 units) with default max 20 -> 20, 2
    {
        std::string eleven_emojis;
        for (size_t i = 0; i < 11; ++i) {
            eleven_emojis += emoji_utf8;
        }
        const auto chunks = utf8_to_utf16_chunks(eleven_emojis);
        CHECK(chunks.size() == 2u);
        CHECK(chunks[0].size() == 20u);
        CHECK(chunks[1].size() == 2u);
        CHECK(chunks[1] == emoji_u16);
        CHECK(join_chunks(chunks) == utf8_to_utf16(eleven_emojis));
    }

    // Odd chunk size (max_code_units = 5) with consecutive emojis -> 4, 4, 2 (never 5)
    {
        std::string five_emojis;
        for (size_t i = 0; i < 5; ++i) {
            five_emojis += emoji_utf8;
        }
        const auto chunks = utf8_to_utf16_chunks(five_emojis, 5);
        CHECK(chunks.size() == 3u);
        CHECK(chunks[0].size() == 4u);
        CHECK(chunks[1].size() == 4u);
        CHECK(chunks[2].size() == 2u);
        for (const auto& c : chunks) {
            CHECK(!is_low_surrogate(c.front()));
            CHECK(!is_high_surrogate(c.back()));
        }
        CHECK(join_chunks(chunks) == utf8_to_utf16(five_emojis));
    }

    // Extreme max_code_units = 1 with "a" + U+1F600 + "b" -> ["a"], [0xD83D, 0xDE00], ["b"]
    {
        const std::string mixed = std::string("a") + emoji_utf8 + "b";
        const auto chunks = utf8_to_utf16_chunks(mixed, 1);
        CHECK(chunks.size() == 3u);
        CHECK(chunks[0] == u"a");
        CHECK(chunks[1] == emoji_u16);
        CHECK(chunks[2] == u"b");
    }

    // max_code_units = 0 -> defaults safely to kMaxUnicodeEventUnits (20)
    {
        const auto chunks = utf8_to_utf16_chunks(std::string(25, 'x'), 0);
        CHECK(chunks.size() == 2u);
        CHECK(chunks[0].size() == kMaxUnicodeEventUnits);
        CHECK(chunks[1].size() == 5u);
    }

    // Direct chunk_utf16 invariant test across a long mixed string and multiple chunk sizes
    {
        std::u16string mixed;
        for (size_t i = 0; i < 15; ++i) {
            mixed.push_back(static_cast<char16_t>(u'A' + (i % 26)));
            mixed.push_back(char16_t{0x4F60}); // CJK BMP
            mixed.push_back(char16_t{0xD83D}); // U+1F600 high
            mixed.push_back(char16_t{0xDE00}); // U+1F600 low
            if (i % 2 == 0) {
                mixed.push_back(char16_t{0xD840}); // U+20000 high
                mixed.push_back(char16_t{0xDC00}); // U+20000 low
            }
            mixed.push_back(char16_t{'!'});
        }

        const std::vector<size_t> limits = {2, 3, 5, 7, 19, 20, 21};
        for (size_t max_units : limits) {
            const auto chunks = chunk_utf16(mixed, max_units);
            CHECK(!chunks.empty());
            for (const auto& chunk : chunks) {
                CHECK(!chunk.empty());
                CHECK(chunk.size() <= max_units);
                CHECK(!is_low_surrogate(chunk.front()));
                CHECK(!is_high_surrogate(chunk.back()));
            }
            CHECK(join_chunks(chunks) == mixed);
        }
    }

    return 0;
}

int test_payload_and_guest_command() {
    using namespace wsm::runtime;

    // Exact Base64 encoding of UTF-16LE bytes
    CHECK(utf16le_chunk_base64(u"").empty());
    CHECK(utf16le_chunk_base64(u"A") == "QQA="); // 0x41 0x00
    const std::u16string emoji_u16{char16_t{0xD83D}, char16_t{0xDE00}};
    CHECK(utf16le_chunk_base64(emoji_u16) == "PdgA3g=="); // 0x3D 0xD8 0x00 0xDE
    const std::u16string cjk_ni{char16_t{0x4F60}};
    CHECK(utf16le_chunk_base64(cjk_ni) == "YE8="); // 0x60 0x4F

    // Empty chunk list -> empty payload and empty guest command
    CHECK(encode_unicode_chunks_payload({}).empty());
    CHECK(build_guest_unicode_inject_command({}).empty());

    // Multi-chunk payload & guest command verification
    const std::string text = std::string(19, 'a') + "\xF0\x9F\x98\x80" + "\xE4\xBD\xA0\xE5\xA5\xBD";
    const auto chunks = utf8_to_utf16_chunks(text);
    CHECK(chunks.size() == 2u);

    const std::string expected_payload =
        utf16le_chunk_base64(chunks[0]) + "," + utf16le_chunk_base64(chunks[1]);
    const std::string payload = encode_unicode_chunks_payload(chunks);
    CHECK(payload == expected_payload);
    CHECK(payload.find(',') != std::string::npos);

    const std::string cmd = build_guest_unicode_inject_command(chunks);
    CHECK(!cmd.empty());

    // Single-line command (no CR or LF)
    CHECK(cmd.find('\n') == std::string::npos);
    CHECK(cmd.find('\r') == std::string::npos);

    // Must contain required JXA/CoreGraphics primitives
    CHECK(cmd.find("osascript -l JavaScript") != std::string::npos);
    CHECK(cmd.find("CGEventKeyboardSetUnicodeString") != std::string::npos);
    CHECK(cmd.find("CGEventCreateKeyboardEvent") != std::string::npos);
    CHECK(cmd.find("CGEventPost") != std::string::npos);
    CHECK(cmd.find("CGPreflightPostEventAccess") != std::string::npos);
    CHECK(cmd.find("CFDataGetBytePtr") != std::string::npos);
    CHECK(cmd.find("CFRelease") != std::string::npos);

    // Must NOT touch clipboard, AXUIElement, or prompt interactively for permissions
    CHECK(cmd.find("NSPasteboard") == std::string::npos);
    CHECK(cmd.find("pbcopy") == std::string::npos);
    CHECK(cmd.find("AXUIElement") == std::string::npos);
    CHECK(cmd.find("CGRequestPostEventAccess") == std::string::npos);

    // Payload embedded verbatim
    CHECK(cmd.find(payload) != std::string::npos);

    // Timeout scaling & error summary sanity checks
    CHECK(unicode_inject_timeout_ms(1) > 0u);
    CHECK(unicode_inject_timeout_ms(10) >= unicode_inject_timeout_ms(1));
    CHECK(ime_error_summary(-1, "") == "timeout or shell error");
    const std::string perm_summary =
        ime_error_summary(1, "execution error: Error: Error: post_event_access_denied (-2700)\n");
    CHECK(perm_summary.find("post_event_access_denied") != std::string::npos);
    CHECK(perm_summary.find('\n') == std::string::npos);

    return 0;
}

int test_inject_ime_text_orchestration() {
    using namespace wsm::runtime;

    const std::string sample_utf8 = "\xE4\xBD\xA0\xE5\xA5\xBD\xF0\x9F\x98\x80";

    // 1. Empty input -> neither primary nor fallback called, succeeded == true, used_fallback == false
    {
        int primary_calls = 0;
        int fallback_calls = 0;
        int log_calls = 0;
        const ImeInjectResult res = inject_ime_text(
            "",
            [&](const std::string&, uint32_t, std::string&) -> int {
                ++primary_calls;
                return 0;
            },
            [&](const std::string&, std::string&) -> int {
                ++fallback_calls;
                return 0;
            },
            [&](int, const std::string&) {
                ++log_calls;
            });
        CHECK(primary_calls == 0);
        CHECK(fallback_calls == 0);
        CHECK(log_calls == 0);
        CHECK(res.succeeded);
        CHECK(!res.used_fallback);
    }

    // 2. Primary succeeds (rc == 0) -> fallback NOT called, log NOT called
    {
        int primary_calls = 0;
        int fallback_calls = 0;
        int log_calls = 0;
        std::string captured_cmd;
        uint32_t captured_timeout = 0;
        const ImeInjectResult res = inject_ime_text(
            sample_utf8,
            [&](const std::string& cmd, uint32_t timeout_ms, std::string& out) -> int {
                ++primary_calls;
                captured_cmd = cmd;
                captured_timeout = timeout_ms;
                out.clear();
                return 0;
            },
            [&](const std::string&, std::string&) -> int {
                ++fallback_calls;
                return 0;
            },
            [&](int, const std::string&) {
                ++log_calls;
            });
        CHECK(primary_calls == 1);
        CHECK(fallback_calls == 0);
        CHECK(log_calls == 0);
        CHECK(!captured_cmd.empty());
        CHECK(captured_timeout == unicode_inject_timeout_ms(utf8_to_utf16_chunks(sample_utf8).size()));
        CHECK(!res.used_fallback);
        CHECK(res.succeeded);
        CHECK(res.primary_rc == 0);
    }

    // 3. Primary fails with permission error -> log called, clipboard fallback called with original UTF-8
    {
        int primary_calls = 0;
        int fallback_calls = 0;
        int log_calls = 0;
        int logged_rc = 0;
        std::string logged_detail;
        std::string fallback_text;
        const ImeInjectResult res = inject_ime_text(
            sample_utf8,
            [&](const std::string&, uint32_t, std::string& out) -> int {
                ++primary_calls;
                out = "execution error: Error: Error: post_event_access_denied (-2700)\n";
                return 1;
            },
            [&](const std::string& utf8, std::string& out) -> int {
                ++fallback_calls;
                fallback_text = utf8;
                out.clear();
                return 0;
            },
            [&](int primary_rc, const std::string& detail) {
                ++log_calls;
                logged_rc = primary_rc;
                logged_detail = detail;
            });
        CHECK(primary_calls == 1);
        CHECK(log_calls == 1);
        CHECK(logged_rc == 1);
        CHECK(logged_detail.find("post_event_access_denied") != std::string::npos);
        CHECK(fallback_calls == 1);
        CHECK(fallback_text == sample_utf8);
        CHECK(res.used_fallback);
        CHECK(res.succeeded);
        CHECK(res.primary_rc == 1);
        CHECK(res.primary_detail.find("post_event_access_denied") != std::string::npos);
        CHECK(res.fallback_rc == 0);
    }

    // 4. Primary fails with timeout (rc == -1, empty output) -> log detail "timeout or shell error", fallback called
    {
        int log_calls = 0;
        int logged_rc = 0;
        std::string logged_detail;
        int fallback_calls = 0;
        std::string fallback_text;
        const ImeInjectResult res = inject_ime_text(
            sample_utf8,
            [&](const std::string&, uint32_t, std::string& out) -> int {
                out.clear();
                return -1;
            },
            [&](const std::string& utf8, std::string&) -> int {
                ++fallback_calls;
                fallback_text = utf8;
                return 0;
            },
            [&](int primary_rc, const std::string& detail) {
                ++log_calls;
                logged_rc = primary_rc;
                logged_detail = detail;
            });
        CHECK(log_calls == 1);
        CHECK(logged_rc == -1);
        CHECK(logged_detail == "timeout or shell error");
        CHECK(fallback_calls == 1);
        CHECK(fallback_text == sample_utf8);
        CHECK(res.used_fallback);
        CHECK(res.succeeded);
        CHECK(res.primary_rc == -1);
        CHECK(res.primary_detail == "timeout or shell error");
    }

    // 5. Both primary and clipboard fallback fail -> used_fallback == true, succeeded == false, fallback_rc != 0
    {
        int log_calls = 0;
        int fallback_calls = 0;
        std::string fallback_text;
        const ImeInjectResult res = inject_ime_text(
            sample_utf8,
            [&](const std::string&, uint32_t, std::string& out) -> int {
                out = "execution error: Error: Error: post_event_access_denied (-2700)\n";
                return 1;
            },
            [&](const std::string& utf8, std::string& out) -> int {
                ++fallback_calls;
                fallback_text = utf8;
                out = "pbcopy: failed\n";
                return 2;
            },
            [&](int, const std::string&) {
                ++log_calls;
            });
        CHECK(log_calls == 1);
        CHECK(fallback_calls == 1);
        CHECK(fallback_text == sample_utf8);
        CHECK(res.used_fallback);
        CHECK(!res.succeeded);
        CHECK(res.primary_rc == 1);
        CHECK(res.fallback_rc == 2);
        CHECK(!res.fallback_detail.empty());
    }

    // 6. Fallback with omitted on_fallback_log callback still succeeds cleanly
    {
        int fallback_calls = 0;
        const ImeInjectResult res = inject_ime_text(
            sample_utf8,
            [&](const std::string&, uint32_t, std::string& out) -> int {
                out = "error";
                return 1;
            },
            [&](const std::string&, std::string&) -> int {
                ++fallback_calls;
                return 0;
            });
        CHECK(fallback_calls == 1);
        CHECK(res.used_fallback);
        CHECK(res.succeeded);
    }

    return 0;
}

} // namespace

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

    if (int rc = test_utf8_to_utf16(); rc != 0) return rc;
    if (int rc = test_utf16_chunking(); rc != 0) return rc;
    if (int rc = test_payload_and_guest_command(); rc != 0) return rc;
    if (int rc = test_inject_ime_text_orchestration(); rc != 0) return rc;

    std::cout << "PASS: wide_to_utf8, InputCallbacks::on_text, runtime_point_to_client, ShiftTapDetector, and ime_text\n";
    return 0;
}
