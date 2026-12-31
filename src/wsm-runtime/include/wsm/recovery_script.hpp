#pragma once
#include "wsm/guest_app_path.hpp"
#include <algorithm>
#include <cstdint>
#include <string>

namespace wsm::runtime {
inline uint32_t recovery_script_cksum(const std::string& text) {
    uint32_t crc = 0;
    auto byte = [&](uint8_t value) {
        crc ^= static_cast<uint32_t>(value) << 24;
        for (int i = 0; i < 8; ++i) crc = (crc << 1) ^ ((crc & 0x80000000u) ? 0x04c11db7u : 0);
    };
    for (unsigned char c : text) byte(c);
    for (size_t n = text.size(); n; n >>= 8) byte(static_cast<uint8_t>(n));
    return ~crc;
}

// Exit status of a transfer whose text arrived different from what was typed: nothing of it ran.
inline constexpr int kTransferGarbledStatus = 87;

// Colour-coded result channel. Recovery has no network and no shared disk, so a command's
// outcome is reported by painting Terminal's window green (success) or red (failure), which
// the host reads from a QMP screendump. Robust across fonts, languages and resolutions.
// Typed before every Recovery command (Terminal may have been reopened), so kept short: each
// character is a keystroke through the virtual USB keyboard.
inline constexpr const char* kColourFns =
    "F(){ printf \"\\033[$1m\\033[2J\\033[3J\\033[H\";i=0;while [ $i -lt 40 ];do printf '%130s\\n' '';i=$((i+1));done;printf '\\033[0m';};"
    "G(){ F 42;};R(){ F 41;};";

// What is typed to run `cmd` and paint its verdict: green, red, or magenta when the text
// arrived garbled and the command never ran.
inline std::string recovery_command_line(const std::string& cmd, const std::string& failure_log) {
    // Paint neutral first so a stale green from a previous command can't be misread.
    const std::string failure = failure_log.empty() ? "R" :
        "{ R; printf '\\033[H'; tail -n 20 '" + failure_log + "'; }";
    // Bash parses the whole line, subshell included, before it runs any of it, so WSM_RAN is set only
    // when every keystroke arrived well enough to parse. The check typed after it paints
    // magenta when it wasn't: setup retypes the command slower instead of waiting out the
    // timeout for a verdict that never comes (#170). The check waits in the terminal's input
    // until the command ends, so the command reads /dev/null rather than the terminal.
    // A wrong character inside quotes still parses: the script transfer finds it by its checksum,
    // and that is magenta too, not a failed command (#320, #346).
    return std::string(kColourFns) + " printf '\\033[0m'; printf '\\033[2J\\033[3J\\033[H'; WSM_RAN=1 &&\n( " +
           cmd + "\n) </dev/null && G || if [ $? = " + std::to_string(kTransferGarbledStatus) + " ]; then F 45; else " + failure +
           "; fi\n[ -n \"$WSM_RAN\" ] || F 45";
}

// Uses only Bash 3.2 builtins: Recovery may omit both base64 and cksum executables.
// Keep physical input lines short and verify POSIX CRC/length before execution.
inline std::string recovery_script_transfer(const std::string& script, const std::string& path) {
    const auto destination = guest_shell_quote(path);
    std::string command =
        "wsm_crc(){\n"
        "local LC_ALL=C c b i n=0 v=0 l;\n"
        "while IFS= read -r -n 1 c; do\n"
        "if [ -z \"$c\" ]; then b=10; else printf -v b '%d' \"'$c\"; fi;\n"
        "v=$((v^(b<<24)));\n"
        "for ((i=0;i<8;i++)); do v=$((((v<<1)^((v&2147483648)?79764919:0))&4294967295)); done;\n"
        "n=$((n+1)); done;\n"
        "l=$n; while [ \"$l\" -gt 0 ]; do\n"
        "v=$((v^((l&255)<<24)));\n"
        "for ((i=0;i<8;i++)); do v=$((((v<<1)^((v&2147483648)?79764919:0))&4294967295)); done;\n"
        "l=$((l>>8)); done; printf '%u %u' \"$((~v&4294967295))\" \"$n\";\n"
        "};\n{\n";
    // Open the destination once instead of typing its path for every chunk.
    // Bound the escaped line length as well as the original payload length.
    for (size_t i = 0; i < script.size();) {
        size_t count = std::min<size_t>(320, script.size() - i);
        auto quoted = guest_shell_quote(script.substr(i, count));
        while (quoted.size() > 384) quoted = guest_shell_quote(script.substr(i, --count));
        command += "printf %s " + quoted + " &&\n";
        i += count;
    }
    command += ":\n} > " + destination + " &&\n";
    command += "set -- $(wsm_crc < " + destination + ") &&\n";
    command += "[ \"$1:$2\" = \"" + std::to_string(recovery_script_cksum(script)) + ":" + std::to_string(script.size()) + "\" ] || "
               "{ echo 'Recovery script transfer verification failed; no installer commands were executed.' >&2; exit " +
               std::to_string(kTransferGarbledStatus) + "; }";
    return command;
}
}
