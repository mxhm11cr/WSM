#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace wsm::runtime::webdav {

inline std::string_view trim_ows(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

inline int hex_digit(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

inline std::string url_decode(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int hi = hex_digit(static_cast<unsigned char>(s[i + 1]));
            int lo = hex_digit(static_cast<unsigned char>(s[i + 2]));
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(s[i]);
    }
    return out;
}

inline bool parse_u64_strict(std::string_view s, uint64_t& out) {
    if (s.empty()) return false;
    uint64_t v = 0;
    for (char ch : s) {
        if (ch < '0' || ch > '9') return false;
        uint64_t d = static_cast<uint64_t>(ch - '0');
        if (v > (std::numeric_limits<uint64_t>::max() - d) / 10) return false;
        v = v * 10 + d;
    }
    out = v;
    return true;
}

// RFC 9112 §6.3: Content-Length is a single non-negative decimal integer.
// An empty header value (absent header) parses as 0.
inline bool parse_content_length(std::string_view header_value, uint64_t& len_out) {
    std::string_view s = trim_ows(header_value);
    if (s.empty()) {
        len_out = 0;
        return true;
    }
    return parse_u64_strict(s, len_out);
}

// RFC 9112 §7.1: chunk-size = 1*HEXDIG [ chunk-ext ]
inline bool parse_chunk_size(std::string_view line, uint64_t& size_out) {
    if (line.empty()) return false;
    size_t i = 0;
    uint64_t v = 0;
    while (i < line.size()) {
        int d = hex_digit(static_cast<unsigned char>(line[i]));
        if (d < 0) break;
        uint64_t ud = static_cast<uint64_t>(d);
        if (v > (std::numeric_limits<uint64_t>::max() - ud) / 16) return false;
        v = (v << 4) | ud;
        ++i;
    }
    if (i == 0) return false;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i < line.size() && line[i] != ';') return false;
    size_out = v;
    return true;
}

// RFC 9110 §14.1.2 & §15.5.17 single byte-range parser.
enum class ByteRangeStatus {
    None,           // Absent, unsupported (e.g. multi-range), or syntactically invalid -> serve 200 OK.
    Satisfiable,    // Valid range intersecting [0, file_size - 1] -> serve 206 Partial Content.
    Unsatisfiable,  // Valid byte-range syntax with no overlap -> serve 416 Range Not Satisfiable.
};

struct ByteRangeResult {
    ByteRangeStatus status = ByteRangeStatus::None;
    uint64_t from = 0;
    uint64_t to = 0;
};

inline ByteRangeResult parse_byte_range(std::string_view range_header, uint64_t file_size) {
    std::string_view h = trim_ows(range_header);
    if (h.size() < 6) return {};
    // Range unit "bytes=" is case-insensitive per RFC 9110 §14.1.
    const char expected[] = "bytes=";
    for (size_t i = 0; i < 6; ++i) {
        if (std::tolower(static_cast<unsigned char>(h[i])) != expected[i]) return {};
    }
    std::string_view spec = trim_ows(h.substr(6));
    if (spec.empty() || spec.find(',') != std::string_view::npos) return {};
    size_t dash = spec.find('-');
    if (dash == std::string_view::npos) return {};

    std::string_view first_s = spec.substr(0, dash);
    std::string_view last_s = spec.substr(dash + 1);

    if (first_s.empty()) {
        // suffix-range: "-<suffix-length>"
        uint64_t suffix = 0;
        if (!parse_u64_strict(last_s, suffix)) return {};
        if (file_size == 0 || suffix == 0) return {ByteRangeStatus::Unsatisfiable, 0, 0};
        uint64_t from = suffix >= file_size ? 0 : file_size - suffix;
        return {ByteRangeStatus::Satisfiable, from, file_size - 1};
    }

    uint64_t first = 0;
    if (!parse_u64_strict(first_s, first)) return {};

    if (last_s.empty()) {
        // open-ended int-range: "<first-pos>-"
        if (file_size == 0 || first >= file_size) return {ByteRangeStatus::Unsatisfiable, 0, 0};
        return {ByteRangeStatus::Satisfiable, first, file_size - 1};
    }

    // closed int-range: "<first-pos>-<last-pos>"
    uint64_t last = 0;
    if (!parse_u64_strict(last_s, last)) return {};
    if (last < first) return {};  // RFC 9110 §14.1.2: invalid range -> ignore header
    if (file_size == 0 || first >= file_size) return {ByteRangeStatus::Unsatisfiable, 0, 0};
    return {ByteRangeStatus::Satisfiable, first, std::min<uint64_t>(last, file_size - 1)};
}

// Extracts the URL-decoded path below "/<token>" from either a request target
// or an absolute/relative WebDAV Destination header. Strips #fragment and ?query
// before decoding and enforces a strict '/' segment boundary after the token.
inline bool extract_token_subpath(std::string_view raw_target, std::string_view token, std::string& subpath_out) {
    std::string_view p = trim_ows(raw_target);
    if (p.empty()) return false;

    // Strip scheme + authority if present (e.g. "http://127.0.0.1:8080/tok/C/a").
    size_t scheme = p.find("://");
    if (scheme != std::string_view::npos) {
        size_t first_sep = p.find_first_of("/?#");
        if (first_sep == std::string_view::npos || scheme < first_sep) {
            size_t path_start = p.find_first_of("/?#", scheme + 3);
            if (path_start == std::string_view::npos || p[path_start] != '/') {
                p = "/";
            } else {
                p = p.substr(path_start);
            }
        }
    }

    size_t cut = p.find_first_of("?#");
    if (cut != std::string_view::npos) p = p.substr(0, cut);

    std::string decoded = url_decode(p);
    if (token.empty()) {
        if (decoded.empty() || decoded[0] != '/') return false;
        subpath_out = std::move(decoded);
        return true;
    }

    const std::string pre = "/" + std::string(token);
    if (decoded.size() < pre.size() || decoded.compare(0, pre.size(), pre) != 0) return false;
    if (decoded.size() > pre.size() && decoded[pre.size()] != '/') return false;
    subpath_out = decoded.substr(pre.size());
    return true;
}

inline bool ascii_iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

enum class PathRelation {
    Disjoint,
    SameExact,
    SameCaseInsensitive,
    DestInsideSource,
};

// Compares two normalized path-segment vectors (e.g. {"C", "Users", "doc.txt"})
// using Windows NTFS case-insensitive semantics for MOVE/COPY validation.
inline PathRelation classify_path_relation(const std::vector<std::string>& src,
                                           const std::vector<std::string>& dst) {
    if (src.empty() || dst.empty() || dst.size() < src.size()) return PathRelation::Disjoint;
    bool all_exact = true;
    for (size_t i = 0; i < src.size(); ++i) {
        if (!ascii_iequals(src[i], dst[i])) return PathRelation::Disjoint;
        if (src[i] != dst[i]) all_exact = false;
    }
    if (dst.size() > src.size()) return PathRelation::DestInsideSource;
    return all_exact ? PathRelation::SameExact : PathRelation::SameCaseInsensitive;
}

} // namespace wsm::runtime::webdav
