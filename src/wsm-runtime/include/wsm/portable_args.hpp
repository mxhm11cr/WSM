#pragma once
// Reading and rewriting the QEMU options saved in a VM's vm.toml, so that WSM can take its own
// out of the list while another frontend's or the user's stay.
#include <cstdint>
#include <string>
#include <vector>

namespace wsm::runtime {

// Decodes one UTF-8 character from a \uXXXX or \UXXXXXXXX escape.
inline bool append_codepoint(std::string& out, uint32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    return true;
}

// Decodes one escape, its backslash already taken; false on an unknown one.
inline bool read_escape(const std::string& t, size_t& i, std::string& out) {
    if (i >= t.size()) return false;
    const char e = t[i++];
    switch (e) {
        case 'b': out += '\b'; break;
        case 't': out += '\t'; break;
        case 'n': out += '\n'; break;
        case 'f': out += '\f'; break;
        case 'r': out += '\r'; break;
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case 'u':
        case 'U': {
            const size_t digits = e == 'u' ? 4 : 8;
            if (i + digits > t.size()) return false;
            uint32_t cp = 0;
            for (size_t d = 0; d < digits; ++d) {
                const char h = t[i++];
                cp <<= 4;
                if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(h - 'a' + 10);
                else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(h - 'A' + 10);
                else return false;
            }
            if (!append_codepoint(out, cp)) return false;
            break;
        }
        default: return false;
    }
    return true;
}

// Parses a TOML basic string body after the opening quote; false on an unknown escape.
inline bool read_basic_string(const std::string& t, size_t& i, std::string& out) {
    out.clear();
    while (i < t.size()) {
        const char c = t[i++];
        if (c == '"') return true;
        if (c != '\\') { out += c; continue; }
        if (!read_escape(t, i, out)) return false;
    }
    return false;
}

// Trims a newline right after an opening multi-line quote, as TOML does.
inline void trim_opening_newline(const std::string& t, size_t& i) {
    if (i < t.size() && t[i] == '\n') ++i;
    else if (i + 1 < t.size() && t[i] == '\r' && t[i + 1] == '\n') i += 2;
}

// Parses a TOML multi-line basic string body after the opening `"""`: a newline right after
// the opening is trimmed, a backslash at a line's end trims the newline and the whitespace
// after it, and up to two quotes may stand before the closing `"""`. False on an unknown
// escape or without a close.
inline bool read_ml_basic_string(const std::string& t, size_t& i, std::string& out) {
    out.clear();
    trim_opening_newline(t, i);
    while (i < t.size()) {
        const char c = t[i];
        if (c == '"') {
            size_t n = 0;
            while (i + n < t.size() && t[i + n] == '"') ++n;
            if (n >= 3) {
                if (n > 5) return false;   // not a valid close (three quotes and a stray run)
                out.append(n - 3, '"');
                i += n;
                return true;
            }
            out.append(n, '"');
            i += n;
            continue;
        }
        if (c != '\\') { out += c; ++i; continue; }
        ++i;
        // A backslash that ends a line, the whitespace before the newline aside, takes the
        // newline and the whitespace after it out.
        size_t j = i;
        while (j < t.size() && (t[j] == ' ' || t[j] == '\t')) ++j;
        if (j < t.size() && (t[j] == '\n' || (t[j] == '\r' && j + 1 < t.size() && t[j + 1] == '\n'))) {
            i = j;
            while (i < t.size() && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\n')) ++i;
            continue;
        }
        if (!read_escape(t, i, out)) return false;
    }
    return false;
}

// Parses a TOML multi-line literal string body after the opening `'''`: no escapes, a newline
// right after the opening trimmed, and up to two quotes before the closing `'''`.
inline bool read_ml_literal_string(const std::string& t, size_t& i, std::string& out) {
    out.clear();
    trim_opening_newline(t, i);
    while (i < t.size()) {
        if (t[i] == '\'') {
            size_t n = 0;
            while (i + n < t.size() && t[i + n] == '\'') ++n;
            if (n >= 3) {
                if (n > 5) return false;
                out.append(n - 3, '\'');
                i += n;
                return true;
            }
            out.append(n, '\'');
            i += n;
            continue;
        }
        out += t[i++];
    }
    return false;
}

// Whether a table header starts before `end` (a top-level key cannot follow one).
inline bool table_before(const std::string& t, size_t begin, size_t end) {
    for (size_t i = begin; i < end;) {
        while (i < end && (t[i] == ' ' || t[i] == '\t')) ++i;
        if (i < end && t[i] == '[') return true;
        while (i < end && t[i] != '\n') ++i;
        if (i < end) ++i;
    }
    return false;
}

// Reads vm.toml's top-level `extra_args` array of strings. False where it is absent or cannot
// be read exactly, so a caller never rewrites a list it does not understand; `present` tells
// the two apart (the key is there, but its value is not a list this reader understands).
inline bool read_extra_args(const std::string& toml, std::vector<std::string>& out, bool* present = nullptr) {
    out.clear();
    if (present) *present = false;
    const size_t begin = toml.size() >= 3 && static_cast<unsigned char>(toml[0]) == 0xEF &&
                                 static_cast<unsigned char>(toml[1]) == 0xBB &&
                                 static_cast<unsigned char>(toml[2]) == 0xBF
                             ? 3
                             : 0;
    size_t at = begin;
    for (;;) {
        at = toml.find("extra_args", at);
        if (at == std::string::npos) return false;
        size_t line = at;
        while (line > begin && (toml[line - 1] == ' ' || toml[line - 1] == '\t')) --line;
        const bool line_start = line == begin || toml[line - 1] == '\n';
        size_t p = at + std::string("extra_args").size();
        auto skip = [&] { while (p < toml.size() && (toml[p] == ' ' || toml[p] == '\t')) ++p; };
        skip();
        if (line_start && p < toml.size() && toml[p] == '=') {
            if (table_before(toml, begin, line)) return false;   // a table's key, not vm.toml's
            if (present) *present = true;
            break;
        }
        at += 1;
    }
    size_t p = toml.find('=', at);
    if (p == std::string::npos) return false;
    ++p;
    while (p < toml.size() && (toml[p] == ' ' || toml[p] == '\t')) ++p;
    // The value itself, not the next array anywhere in the file: a scalar here is not the list
    // this reader understands, and taking another key's array for it could rewrite that one.
    if (p >= toml.size() || toml[p] != '[') return false;
    ++p;
    const auto skip = [&] {
        for (;;) {
            while (p < toml.size() &&
                   (toml[p] == ' ' || toml[p] == '\t' || toml[p] == '\r' || toml[p] == '\n'))
                ++p;
            if (p < toml.size() && toml[p] == '#') {
                while (p < toml.size() && toml[p] != '\n') ++p;
                continue;
            }
            break;
        }
    };
    for (;;) {
        skip();
        if (p >= toml.size()) return false;
        if (toml[p] == ']') return true;
        std::string token;
        if (toml[p] == '"' || toml[p] == '\'') {
            const char quote = toml[p];
            if (p + 2 < toml.size() && toml[p + 1] == quote && toml[p + 2] == quote) {
                p += 3;
                const bool ok = quote == '"' ? read_ml_basic_string(toml, p, token)
                                             : read_ml_literal_string(toml, p, token);
                if (!ok) return false;
            } else if (quote == '"') {
                ++p;
                if (!read_basic_string(toml, p, token)) return false;
            } else {
                ++p;
                const size_t end = toml.find('\'', p);
                if (end == std::string::npos) return false;
                token = toml.substr(p, end - p);
                p = end + 1;
            }
        } else {
            return false;
        }
        out.push_back(std::move(token));
        skip();
        if (p >= toml.size()) return false;
        if (toml[p] == ']') { ++p; return true; }
        if (toml[p] != ',') return false;   // one comma between values; a missing one is refused
        ++p;
    }
}

// Whether a top-level key of vm.toml's settings carries an env value, basic- or literal-quoted
// (`KEY = "0"` is what reims-ctl writes; a hand-written file may omit the spaces). A commented-out
// key or one named mid-line does not count.
inline bool has_saved_env(const std::string& toml, const std::string& key) {
    const size_t begin = toml.size() >= 3 && static_cast<unsigned char>(toml[0]) == 0xEF &&
                                 static_cast<unsigned char>(toml[1]) == 0xBB &&
                                 static_cast<unsigned char>(toml[2]) == 0xBF
                             ? 3
                             : 0;
    for (size_t at = toml.find(key); at != std::string::npos; at = toml.find(key, at + 1)) {
        size_t line = at;
        while (line > begin && (toml[line - 1] == ' ' || toml[line - 1] == '\t')) --line;
        if (line != begin && toml[line - 1] != '\n') continue;
        size_t p = at + key.size();
        while (p < toml.size() && (toml[p] == ' ' || toml[p] == '\t')) ++p;
        if (p >= toml.size() || toml[p] != '=') continue;
        ++p;
        while (p < toml.size() && (toml[p] == ' ' || toml[p] == '\t')) ++p;
        if (p < toml.size() && (toml[p] == '"' || toml[p] == '\'')) return true;
    }
    return false;
}

// Whether a -qmp value is exactly the one WSM writes: a separator, the socket's name and its
// options, and nothing after them (`mywsm-in.sock`, `wsm-in.sock2` or extra options are the
// user's). The path is not compared, so a VM moved since WSM last saved its options still
// sheds its stale sockets.
inline bool has_socket_name(const std::string& value, const char* name) {
    const std::string tail = std::string(name) + ",server=on,wait=off";
    for (const char* sep : {"/", "\\"}) {
        const std::string needle = sep + tail;
        if (value.size() >= needle.size() &&
            value.compare(value.size() - needle.size(), needle.size(), needle) == 0)
            return true;
    }
    return false;
}

// Whether a QEMU option value holds `prefix` + id as a whole comma-separated entry (not a
// longer id that starts with it).
inline bool has_key_value(const std::string& value, const char* prefix, const char* id) {
    const std::string needle = std::string(prefix) + id;
    for (size_t p = value.find(needle); p != std::string::npos; p = value.find(needle, p + 1)) {
        const size_t end = p + needle.size();
        if (end == value.size() || value[end] == ',') return true;
    }
    return false;
}

inline bool has_drive_id(const std::string& value, const char* id) { return has_key_value(value, "id=", id); }
inline bool has_drive_ref(const std::string& value, const char* id) { return has_key_value(value, "drive=", id); }

inline bool is_wsm_extra(const std::vector<std::string>& t, size_t i) {
    const std::string& o = t[i];
    const auto next = [&](const char* value) { return i + 1 < t.size() && t[i + 1] == value; };
    const auto next_id = [&](const char* id) { return i + 1 < t.size() && has_drive_id(t[i + 1], id); };
    const auto next_ref = [&](const char* id) { return i + 1 < t.size() && has_drive_ref(t[i + 1], id); };
    if (o == "-vnc" && next("127.0.0.1:15,display=gfx")) return true;
    if (o == "-qmp" && i + 1 < t.size() && t[i + 1].rfind("unix:", 0) == 0 &&
        (has_socket_name(t[i + 1], "wsm-in.sock") || has_socket_name(t[i + 1], "wsm-cap.sock")))
        return true;
    if (o == "-set" && (next("drive.disk.detect-zeroes=on") || next("drive.disk.l2-cache-size=32M") ||
                        next("drive.disk.cache.no-flush=on")))
        return true;
    if (o == "-drive" && (next_id("wsmwork") || next_id("wsmpayload"))) return true;
    // A device is WSM's where it uses WSM's drive, so a pair is stripped together whatever
    // options either side carries.
    if (o == "-device" && (next_ref("wsmwork") || next_ref("wsmpayload"))) return true;
    return false;
}

// The options without WSM's own: its VNC display, its two QMP sockets, the qcow2 cache hints,
// the install-time profile, the work disk and the setup payload. Another frontend's options
// and the user's stay, in their order.
inline std::vector<std::string> without_wsm_extras(const std::vector<std::string>& in) {
    std::vector<std::string> kept;
    for (size_t i = 0; i < in.size();) {
        if (is_wsm_extra(in, i)) { i += 2; continue; }
        kept.push_back(in[i]);
        ++i;
    }
    return kept;
}

// One --extra-args value for a Windows command line's double-quoted argument: each token
// single-quoted as reims-ctl's shell splitting reads it ('...' kept as written; an embedded '
// as '\''), and the whole escaped for the quotes the caller puts around it.
inline std::string quote_extra_args(const std::vector<std::string>& tokens) {
    std::string out;
    for (const auto& t : tokens) {
        if (!out.empty()) out += ' ';
        out += '\'';
        for (const char c : t) {
            if (c == '\'') out += "'\\''";
            else out += c;
        }
        out += '\'';
    }
    // Inside the caller's "..." a backslash before a quote escapes it: double a run of
    // backslashes and emit one before the quote, as argv splitting takes it back.
    std::string quoted;
    size_t backslashes = 0;
    for (const char c : out) {
        if (c == '\\') { ++backslashes; continue; }
        if (c == '"') { quoted.append(backslashes * 2 + 1, '\\'); quoted += '"'; }
        else { quoted.append(backslashes, '\\'); quoted += c; }
        backslashes = 0;
    }
    quoted.append(backslashes * 2, '\\');
    return quoted;
}

} // namespace wsm::runtime
