#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace wsm::runtime {

// CoreGraphics CGEventKeyboardSetUnicodeString reliably accepts up to 20 UTF-16 code units per event.
inline constexpr size_t kMaxUnicodeEventUnits = 20;

inline constexpr bool is_high_surrogate(char16_t u) noexcept {
    return u >= 0xD800u && u <= 0xDBFFu;
}

inline constexpr bool is_low_surrogate(char16_t u) noexcept {
    return u >= 0xDC00u && u <= 0xDFFFu;
}

// Strict RFC 3629 UTF-8 decoder to UTF-16 (char16_t).
// Malformed, truncated, overlong, or surrogate UTF-8 sequences emit U+FFFD and advance safely.
inline std::u16string utf8_to_utf16(std::string_view utf8) {
    auto is_cont = [](uint8_t b) noexcept -> bool {
        return (b & 0xC0u) == 0x80u;
    };

    std::u16string out;
    out.reserve(utf8.size());
    const size_t n = utf8.size();
    for (size_t i = 0; i < n;) {
        const uint8_t b0 = static_cast<uint8_t>(utf8[i]);
        if (b0 <= 0x7Fu) {
            out.push_back(static_cast<char16_t>(b0));
            i += 1;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 < n) {
                const uint8_t b1 = static_cast<uint8_t>(utf8[i + 1]);
                if (is_cont(b1)) {
                    const uint32_t cp = (static_cast<uint32_t>(b0 & 0x1Fu) << 6) |
                                        static_cast<uint32_t>(b1 & 0x3Fu);
                    out.push_back(static_cast<char16_t>(cp));
                    i += 2;
                    continue;
                }
            }
            out.push_back(static_cast<char16_t>(0xFFFDu));
            i += 1;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            const uint8_t b1_min = (b0 == 0xE0u) ? 0xA0u : 0x80u;
            const uint8_t b1_max = (b0 == 0xEDu) ? 0x9Fu : 0xBFu;
            if (i + 1 < n) {
                const uint8_t b1 = static_cast<uint8_t>(utf8[i + 1]);
                if (b1 >= b1_min && b1 <= b1_max) {
                    if (i + 2 < n) {
                        const uint8_t b2 = static_cast<uint8_t>(utf8[i + 2]);
                        if (is_cont(b2)) {
                            const uint32_t cp = (static_cast<uint32_t>(b0 & 0x0Fu) << 12) |
                                                (static_cast<uint32_t>(b1 & 0x3Fu) << 6) |
                                                static_cast<uint32_t>(b2 & 0x3Fu);
                            if (cp >= 0x800u && (cp < 0xD800u || cp > 0xDFFFu)) {
                                out.push_back(static_cast<char16_t>(cp));
                                i += 3;
                                continue;
                            }
                        }
                    }
                    out.push_back(static_cast<char16_t>(0xFFFDu));
                    i += 2;
                    continue;
                }
            }
            out.push_back(static_cast<char16_t>(0xFFFDu));
            i += 1;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            const uint8_t b1_min = (b0 == 0xF0u) ? 0x90u : 0x80u;
            const uint8_t b1_max = (b0 == 0xF4u) ? 0x8Fu : 0xBFu;
            if (i + 1 < n) {
                const uint8_t b1 = static_cast<uint8_t>(utf8[i + 1]);
                if (b1 >= b1_min && b1 <= b1_max) {
                    if (i + 2 < n) {
                        const uint8_t b2 = static_cast<uint8_t>(utf8[i + 2]);
                        if (is_cont(b2)) {
                            if (i + 3 < n) {
                                const uint8_t b3 = static_cast<uint8_t>(utf8[i + 3]);
                                if (is_cont(b3)) {
                                    const uint32_t cp = (static_cast<uint32_t>(b0 & 0x07u) << 18) |
                                                        (static_cast<uint32_t>(b1 & 0x3Fu) << 12) |
                                                        (static_cast<uint32_t>(b2 & 0x3Fu) << 6) |
                                                        static_cast<uint32_t>(b3 & 0x3Fu);
                                    if (cp >= 0x10000u && cp <= 0x10FFFFu) {
                                        const uint32_t v = cp - 0x10000u;
                                        out.push_back(static_cast<char16_t>(0xD800u + (v >> 10)));
                                        out.push_back(static_cast<char16_t>(0xDC00u + (v & 0x3FFu)));
                                        i += 4;
                                        continue;
                                    }
                                }
                            }
                            out.push_back(static_cast<char16_t>(0xFFFDu));
                            i += 3;
                            continue;
                        }
                    }
                    out.push_back(static_cast<char16_t>(0xFFFDu));
                    i += 2;
                    continue;
                }
            }
            out.push_back(static_cast<char16_t>(0xFFFDu));
            i += 1;
            continue;
        }
        out.push_back(static_cast<char16_t>(0xFFFDu));
        i += 1;
    }
    return out;
}

inline std::vector<std::u16string> chunk_utf16(std::u16string_view utf16,
                                               size_t max_code_units = kMaxUnicodeEventUnits) {
    std::vector<std::u16string> chunks;
    if (utf16.empty()) return chunks;
    const size_t limit = (max_code_units == 0) ? kMaxUnicodeEventUnits : max_code_units;
    for (size_t i = 0; i < utf16.size();) {
        size_t end = std::min(utf16.size(), i + limit);
        if (end < utf16.size() && is_high_surrogate(utf16[end - 1]) && is_low_surrogate(utf16[end])) {
            if (end - i > 1) {
                --end;
            } else {
                ++end;
            }
        }
        chunks.emplace_back(utf16.substr(i, end - i));
        i = end;
    }
    return chunks;
}

inline std::vector<std::u16string> utf8_to_utf16_chunks(std::string_view utf8,
                                                        size_t max_code_units = kMaxUnicodeEventUnits) {
    return chunk_utf16(utf8_to_utf16(utf8), max_code_units);
}

inline std::string utf16le_chunk_base64(std::u16string_view chunk) {
    static constexpr char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((chunk.size() * 2 + 2) / 3) * 4);
    uint32_t val = 0;
    int bits = -6;
    auto push_byte = [&](uint8_t byte) {
        val = (val << 8) | byte;
        bits += 8;
        while (bits >= 0) {
            out.push_back(kAlphabet[(val >> bits) & 0x3Fu]);
            bits -= 6;
        }
    };
    for (char16_t u : chunk) {
        push_byte(static_cast<uint8_t>(u & 0xFFu));
        push_byte(static_cast<uint8_t>((u >> 8) & 0xFFu));
    }
    if (bits > -6) {
        out.push_back(kAlphabet[((val << 8) >> (bits + 8)) & 0x3Fu]);
    }
    while (out.size() % 4 != 0) {
        out.push_back('=');
    }
    return out;
}

inline std::string encode_unicode_chunks_payload(const std::vector<std::u16string>& chunks) {
    std::string payload;
    for (const auto& chunk : chunks) {
        if (chunk.empty()) continue;
        if (!payload.empty()) payload.push_back(',');
        payload += utf16le_chunk_base64(chunk);
    }
    return payload;
}

inline std::string build_guest_unicode_inject_command(const std::vector<std::u16string>& chunks) {
    const std::string payload = encode_unicode_chunks_payload(chunks);
    if (payload.empty()) return {};

    // Single-line JXA using double quotes only (zero single quotes, zero newlines) so it can be
    // safely wrapped in single quotes inside a single-line zsh command.
    static constexpr std::string_view kJxa =
        "ObjC.import(\"Foundation\");"
        "ObjC.import(\"CoreGraphics\");"
        "ObjC.bindFunction(\"CFDataGetBytePtr\",[\"void *\",[\"id\"]]);"
        "ObjC.bindFunction(\"CGPreflightPostEventAccess\",[\"bool\",[]]);"
        "ObjC.bindFunction(\"CGEventCreateKeyboardEvent\",[\"void *\",[\"void *\",\"unsigned short\",\"bool\"]]);"
        "ObjC.bindFunction(\"CGEventKeyboardSetUnicodeString\",[\"void\",[\"void *\",\"unsigned long\",\"void *\"]]);"
        "ObjC.bindFunction(\"CGEventSetFlags\",[\"void\",[\"void *\",\"unsigned long long\"]]);"
        "ObjC.bindFunction(\"CGEventPost\",[\"void\",[\"unsigned int\",\"void *\"]]);"
        "ObjC.bindFunction(\"CFRelease\",[\"void\",[\"void *\"]]);"
        "if(!$.CGPreflightPostEventAccess()){throw new Error(\"post_event_access_denied\");}"
        "var raw=$.NSFileHandle.fileHandleWithStandardInput.readDataToEndOfFile;"
        "var ns=(raw&&!raw.isNil())?$.NSString.alloc.initWithDataEncoding(raw,$.NSUTF8StringEncoding):null;"
        "var payload=(ns&&!ns.isNil())?ObjC.unwrap(ns):\"\";"
        "if(!payload){throw new Error(\"empty_payload\");}"
        "var parts=payload.split(\",\"),sent=0;"
        "for(var i=0;i<parts.length;i++){"
        "if(!parts[i])continue;"
        "var d=$.NSData.alloc.initWithBase64EncodedStringOptions($(parts[i]),0);"
        "if(!d||d.isNil()){throw new Error(\"invalid_base64\");}"
        "var n=Number(d.length);"
        "if(!(n>0)||(n&1)!==0){throw new Error(\"invalid_utf16_length\");}"
        "var ptr=$.CFDataGetBytePtr(d);"
        "if(!ptr){throw new Error(\"null_data_ptr\");}"
        "var units=n>>>1;"
        "var down=$.CGEventCreateKeyboardEvent(null,0,true);"
        "var up=$.CGEventCreateKeyboardEvent(null,0,false);"
        "if(!down||!up){if(down)$.CFRelease(down);if(up)$.CFRelease(up);throw new Error(\"create_event_failed\");}"
        "try{"
        "$.CGEventSetFlags(down,0);"
        "$.CGEventSetFlags(up,0);"
        "$.CGEventKeyboardSetUnicodeString(down,units,ptr);"
        "$.CGEventKeyboardSetUnicodeString(up,units,ptr);"
        "$.CGEventPost(1,down);"
        "$.CGEventPost(1,up);"
        "}finally{$.CFRelease(down);$.CFRelease(up);}"
        "sent++;"
        "if(i+1<parts.length){delay(0.002);}"
        "}"
        "if(sent===0){throw new Error(\"no_chunks_sent\");}";

    std::string cmd;
    cmd.reserve(payload.size() + kJxa.size() + 64);
    cmd += "printf %s '";
    cmd += payload;
    cmd += "' | osascript -l JavaScript -e '";
    cmd += kJxa;
    cmd += "'";
    return cmd;
}

inline uint32_t unicode_inject_timeout_ms(size_t chunk_count) noexcept {
    constexpr size_t kBaseMs = 5000;
    constexpr size_t kMaxExtraMs = 10000;
    const size_t extra = (chunk_count >= kMaxExtraMs / 5) ? kMaxExtraMs : (chunk_count * 5);
    return static_cast<uint32_t>(kBaseMs + extra);
}

inline std::string ime_error_summary(int rc, std::string_view output) {
    auto is_space = [](unsigned char c) noexcept -> bool {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
    };

    size_t end = output.size();
    while (end > 0) {
        const size_t nl = output.rfind('\n', end - 1);
        const size_t start = (nl == std::string_view::npos) ? 0 : (nl + 1);
        std::string_view line = output.substr(start, end - start);
        while (!line.empty() && is_space(static_cast<unsigned char>(line.front()))) {
            line.remove_prefix(1);
        }
        while (!line.empty() && is_space(static_cast<unsigned char>(line.back()))) {
            line.remove_suffix(1);
        }
        if (!line.empty()) {
            if (line.size() > 240) {
                line = line.substr(0, 240);
            }
            return std::string(line);
        }
        if (nl == std::string_view::npos) break;
        end = nl;
    }

    if (rc == -1) return "timeout or shell error";
    return "exit code " + std::to_string(rc);
}

struct ImeInjectResult {
    bool used_fallback = false;
    bool succeeded = false;
    int primary_rc = 0;
    std::string primary_detail;
    int fallback_rc = 0;
    std::string fallback_detail;
};

inline ImeInjectResult inject_ime_text(
    const std::string& utf8_text,
    const std::function<int(const std::string& cmd, uint32_t timeout_ms, std::string& out)>& run_unicode_cmd,
    const std::function<int(const std::string& utf8_text, std::string& out)>& run_clipboard_fallback,
    const std::function<void(int primary_rc, const std::string& detail)>& on_fallback_log = {}) {
    ImeInjectResult res{};
    if (utf8_text.empty()) {
        res.succeeded = true;
        return res;
    }

    const auto chunks = utf8_to_utf16_chunks(utf8_text);
    const std::string cmd = build_guest_unicode_inject_command(chunks);
    if (!cmd.empty()) {
        std::string primary_out;
        res.primary_rc = run_unicode_cmd
            ? run_unicode_cmd(cmd, unicode_inject_timeout_ms(chunks.size()), primary_out)
            : -1;
        if (res.primary_rc == 0) {
            res.succeeded = true;
            return res;
        }
        res.primary_detail = ime_error_summary(res.primary_rc, primary_out);
    } else {
        res.primary_rc = -2;
        res.primary_detail = "empty unicode payload";
    }

    res.used_fallback = true;
    if (on_fallback_log) {
        on_fallback_log(res.primary_rc, res.primary_detail);
    }
    std::string fallback_out;
    res.fallback_rc = run_clipboard_fallback ? run_clipboard_fallback(utf8_text, fallback_out) : -1;
    res.succeeded = (res.fallback_rc == 0);
    if (!res.succeeded) {
        res.fallback_detail = ime_error_summary(res.fallback_rc, fallback_out);
    }
    return res;
}

} // namespace wsm::runtime
