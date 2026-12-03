#include "wsm/recovery_shell.hpp"
#include <iostream>
#include <string>

using namespace wsm::core;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::cerr << "FAIL: " << what << "\n"; ++failures; }
}

int main() {
    // Reference values from cksum(1) (POSIX CRC, as macOS and GNU coreutils print them).
    check(posix_cksum_line("") == "4294967295 0", "cksum of empty input");
    check(posix_cksum_line("abc") == "1219131554 3", "cksum of abc");
    check(posix_cksum_line("123456789") == "930766865 9", "cksum of 123456789");

    check(shell_single_quote("it's") == "'it'\\''s'", "single quote is escaped");
    check(shell_single_quote("$(x) \"y\" \\z") == "'$(x) \"y\" \\z'", "everything else stays literal");

    const std::string script = build_recovery_script("diskutil list | grep -q 'x'");
    check(script.find("( diskutil list | grep -q 'x' )") != std::string::npos, "script runs the command in a subshell");
    check(script.find('\n') == std::string::npos, "script is one line");

    const auto chunks = split_recovery_chunks(script, 7);
    std::string joined;
    for (const auto& c : chunks) { check(c.size() <= 7, "chunk size"); joined += c; }
    check(joined == script, "chunks rebuild the script");

    const std::string first = build_recovery_chunk_line("a'b", true);
    check(first.find("printf '%s' 'a'\\''b' > /tmp/wsm-chunk") == 0, "chunk is written literally");
    check(first.find("= \"" + posix_cksum_line("a'b") + "\"") != std::string::npos, "chunk is checked against its cksum");
    check(first.find("cat /tmp/wsm-chunk > /tmp/wsm-cmd.sh") != std::string::npos, "first chunk starts the script");
    check(build_recovery_chunk_line("b", false).find("cat /tmp/wsm-chunk >> /tmp/wsm-cmd.sh") != std::string::npos,
          "later chunks append");

    const std::string run = build_recovery_run_line(script);
    check(run.find(posix_cksum_line(script)) != std::string::npos, "run line verifies the whole script");
    check(run.find("&& /bin/bash /tmp/wsm-cmd.sh") != std::string::npos, "run line runs only after the check");

    if (failures) return 1;
    std::cout << "Recovery shell commands are checksummed, quoted and split correctly.\n";
    return 0;
}
