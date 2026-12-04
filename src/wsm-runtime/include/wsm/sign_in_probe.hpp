#pragma once
// Why WSM could not finish the first sign-in.
//
// ssh_ok() answers only yes or no. When it kept answering no, the setup wizard ended with one
// sentence twenty minutes later and provision.log had nothing else to offer, so
// "macOS started, but WSM couldn't sign in to it" covered six different faults: a missing key, a
// missing ssh client, a port nothing answers on, a key the guest rejected, an account without
// passwordless sudo, or an account that never reached its own desktop.
//
// These helpers name the fault that actually happened. OpenSSH already says which one it is; the
// host simply never looked, because it discarded ssh's output and kept only the exit code.
#include <cstddef>
#include <string>

namespace wsm::runtime {

enum class SignInBlocker {
    None,
    NoKey,        // runtime\config\guest\id_ed25519 is missing or not protected
    NoSshClient,  // Windows' OpenSSH client is absent: no sign-in is possible at all
    Unreachable,  // sshd is not answering (runtime network or sshd down, guest still booting)
    AuthFailed,   // sshd answered and rejected WSM's key
    NoSudo,       // signed in, but `sudo -n` needs a password
    NoDesktop,    // signed in, but macOS is not at WSM's desktop yet
};

inline const char* sign_in_blocker_name(SignInBlocker b) noexcept {
    switch (b) {
        case SignInBlocker::None: return "none";
        case SignInBlocker::NoKey: return "no-key";
        case SignInBlocker::NoSshClient: return "no-ssh-client";
        case SignInBlocker::Unreachable: return "unreachable";
        case SignInBlocker::AuthFailed: return "auth-failed";
        case SignInBlocker::NoSudo: return "no-sudo";
        case SignInBlocker::NoDesktop: return "no-desktop";
    }
    return "unknown";
}

// Reasons waiting longer cannot fix. Everything else may still resolve itself while macOS boots,
// so the wizard keeps waiting for those.
inline bool sign_in_blocker_permanent(SignInBlocker b) noexcept {
    return b == SignInBlocker::NoKey || b == SignInBlocker::NoSshClient;
}

// OpenSSH reports a rejected key as "Permission denied (publickey)" and a port that nothing
// answers on as "Connection refused" / "Connection timed out" / "No route to host". Anything
// else stays Unreachable: guessing a cause is worse than reporting that the connection failed.
inline SignInBlocker classify_ssh_output(const std::string& output) noexcept {
    const auto has = [&output](const char* needle) { return output.find(needle) != std::string::npos; };
    if (has("Permission denied") || has("no supported authentication") ||
        has("Too many authentication failures")) return SignInBlocker::AuthFailed;
    return SignInBlocker::Unreachable;
}

// First non-empty line of an ssh transcript, trimmed and capped, safe for provision.log and the
// wizard: carriage returns are dropped so Windows text controls don't print stray glyphs.
inline std::string first_output_line(const std::string& output, std::size_t max_len = 160) {
    const std::size_t begin = output.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return {};
    const std::size_t end = output.find_first_of("\r\n", begin);
    std::string line = output.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
    if (line.size() > max_len) {
        line.resize(max_len);
        line += "...";
    }
    return line;
}

// One actionable sentence for the wizard's error and provision.log. `detail` is optional context
// (ssh's own first line, or which user owns the console) and is appended when non-empty.
inline std::string sign_in_blocker_message(SignInBlocker b, const std::string& detail = {}) {
    const char* text = "";
    switch (b) {
        case SignInBlocker::None:
            text = "macOS is ready, but WSM could not confirm the first sign-in.";
            break;
        case SignInBlocker::NoKey:
            text = "WSM's runtime SSH key is missing or has unsafe permissions, so the first "
                   "sign-in can never succeed. Save a diagnostic report, then retry setup.";
            break;
        case SignInBlocker::NoSshClient:
            text = "Windows' OpenSSH client could not be started, so WSM can't sign in to macOS. "
                   "Add 'OpenSSH Client' in Windows Settings > System > Optional features, then retry.";
            break;
        case SignInBlocker::Unreachable:
            text = "macOS is running, but nothing answers WSM's SSH connection, so the runtime's "
                   "network or sshd is not up yet.";
            break;
        case SignInBlocker::AuthFailed:
            text = "macOS answered but rejected WSM's SSH key, so the setup script did not install "
                   "it into the runtime's account.";
            break;
        case SignInBlocker::NoSudo:
            text = "WSM signed in to macOS, but the runtime's account has no passwordless sudo, so "
                   "WSM can't finish configuring it.";
            break;
        case SignInBlocker::NoDesktop:
            text = "WSM can sign in, but macOS never reached WSM's own desktop, so a first-run "
                   "screen is probably still waiting.";
            break;
    }
    std::string message = text;
    if (!detail.empty()) message += " (" + detail + ")";
    return message;
}

} // namespace wsm::runtime
