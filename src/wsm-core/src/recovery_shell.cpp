#include "wsm/recovery_shell.hpp"

namespace wsm::core {

namespace {

void crc_feed(uint32_t& crc, uint8_t byte) {
    crc ^= static_cast<uint32_t>(byte) << 24;
    for (int i = 0; i < 8; ++i)
        crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : (crc << 1);
}

// Painting is done with "erase display" in the chosen background colour, which Terminal
// fills edge to edge. Each colour ends with a reset so the prompt afterwards stays readable.
constexpr const char* kPaintBlue  = "printf '\\033[44m\\033[2J\\033[H\\033[0m'";
constexpr const char* kPaintGreen = "printf '\\033[42m\\033[2J\\033[H\\033[0m'";
constexpr const char* kPaintRed   = "printf '\\033[41m\\033[2J\\033[H\\033[0m'";

} // namespace

uint32_t posix_cksum(const std::string& data) {
    uint32_t crc = 0;
    for (unsigned char c : data) crc_feed(crc, c);
    for (uint64_t n = data.size(); n; n >>= 8) crc_feed(crc, static_cast<uint8_t>(n & 0xFF));
    return ~crc;
}

std::string posix_cksum_line(const std::string& data) {
    return std::to_string(posix_cksum(data)) + " " + std::to_string(data.size());
}

std::string shell_single_quote(const std::string& text) {
    std::string out = "'";
    for (char c : text) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out += "'";
    return out;
}

std::string build_recovery_script(const std::string& cmd) {
    return std::string(kPaintBlue) + "; ( " + cmd + " ) && " + kPaintGreen + " || " + kPaintRed;
}

std::vector<std::string> split_recovery_chunks(const std::string& script, size_t max_chunk) {
    std::vector<std::string> chunks;
    if (max_chunk == 0) max_chunk = 1;
    for (size_t i = 0; i < script.size(); i += max_chunk)
        chunks.push_back(script.substr(i, max_chunk));
    return chunks;
}

std::string build_recovery_chunk_line(const std::string& chunk, bool first) {
    const std::string chunk_file = kRecoveryChunkPath;
    return std::string("printf '%s' ") + shell_single_quote(chunk) + " > " + chunk_file +
           "; if [ \"$(cksum < " + chunk_file + ")\" = \"" + posix_cksum_line(chunk) + "\" ]; then cat " +
           chunk_file + (first ? " > " : " >> ") + kRecoveryScriptPath + " && " + kPaintGreen +
           "; else " + kPaintRed + "; fi";
}

std::string build_recovery_run_line(const std::string& script) {
    return std::string("[ \"$(cksum < ") + kRecoveryScriptPath + ")\" = \"" + posix_cksum_line(script) +
           "\" ] && /bin/bash " + kRecoveryScriptPath;
}

} // namespace wsm::core
