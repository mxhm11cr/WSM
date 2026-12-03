#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Building blocks for running a command in macOS Recovery's Terminal when the only way in is
// typed keystrokes. Keystrokes can be lost on the way (usb-kbd under WHPX), and one lost
// character in a long command turns it into a syntax error or, worse, a different command.
// So a command is never typed as-is: it is written to a guest file in small chunks, each
// checked with cksum(1) in the guest before it is kept, and the finished file is checked
// again before it runs. Every typed line paints its result (green/red, or blue for "the
// verified script has started") so the host can read it from a screendump.
namespace wsm::core {

// POSIX cksum(1): CRC-32/CKSUM of the bytes followed by their length.
uint32_t posix_cksum(const std::string& data);

// "<crc> <length>", exactly as cksum prints it for stdin.
std::string posix_cksum_line(const std::string& data);

// 'text' as one single-quoted shell word ('\'' for embedded quotes).
std::string shell_single_quote(const std::string& text);

// The file the verified script is assembled in, and its scratch chunk file.
inline constexpr const char* kRecoveryScriptPath = "/tmp/wsm-cmd.sh";
inline constexpr const char* kRecoveryChunkPath = "/tmp/wsm-chunk";

// The whole script run in the guest: paints blue (started), runs cmd in a subshell, then
// paints green on success or red on failure.
std::string build_recovery_script(const std::string& cmd);

// Splits the script into chunks of at most max_chunk bytes. Each chunk is quoted on its
// own, so any split point is safe.
std::vector<std::string> split_recovery_chunks(const std::string& script, size_t max_chunk);

// Typed line that writes one chunk: green when the chunk arrived intact and was added to
// the script (first = start a new script), red otherwise.
std::string build_recovery_chunk_line(const std::string& chunk, bool first);

// Typed line that runs the assembled script only when the whole file is intact; when it
// isn't, it paints red without running anything.
std::string build_recovery_run_line(const std::string& script);

} // namespace wsm::core
