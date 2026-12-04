#include "wsm/child_processes.hpp"
#include "wsm/runtime_password.hpp"
#include "wsm/guest_app_path.hpp"
#include "wsm/ssh_private_key.hpp"
#include "wsm/ssh_tools.hpp"
#include "wsm/protected_secret.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace wsm::runtime {
namespace {
std::string path_for(const std::string& root, const char* name) {
    return root + "\\runtime\\config\\guest\\" + name;
}

// macOS auto-login expects this obfuscated, padded representation in /etc/kcpassword.
std::string kc_password(const std::string& password) {
    static const unsigned char key[] = {0x7D,0x89,0x52,0x23,0xD2,0xBC,0xDD,0xEA,0xA3,0xB9,0x1F};
    std::string bytes = password; bytes.push_back('\0');
    while (bytes.size() % 12) bytes.push_back('\0');
    for (size_t i = 0; i < bytes.size(); ++i) bytes[i] ^= key[i % sizeof(key)];
    return bytes;
}

// The script and secret are delivered on stdin, not in a command line or the local HTTP API.
int run_guest_script(const std::string& root, const std::string& script) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE read_pipe = nullptr, write_pipe = nullptr;
    if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) return -1;
    SetHandleInformation(write_pipe, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, nullptr);
    if (nul == INVALID_HANDLE_VALUE) { CloseHandle(read_pipe); CloseHandle(write_pipe); return -1; }
    std::string key = ssh_private_key_path(root);
    if (key.empty()) { CloseHandle(read_pipe); CloseHandle(write_pipe); CloseHandle(nul); return -1; }
    const std::string host_keys = ssh_host_key_options(root);
    if (host_keys.empty()) { CloseHandle(read_pipe); CloseHandle(write_pipe); CloseHandle(nul); return -1; }
    std::string cmd = ssh_tool_command("ssh") + " -T -i \"" + key +
        "\" -p 2222 -o IdentitiesOnly=yes -o BatchMode=yes" + host_keys +
        " -o LogLevel=ERROR -o ConnectTimeout=8 wsm@127.0.0.1 /bin/sh -s";
    STARTUPINFOA si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE; si.hStdInput = read_pipe; si.hStdOutput = nul; si.hStdError = nul;
    PROCESS_INFORMATION pi{};
    std::vector<char> line(cmd.begin(), cmd.end()); line.push_back(0);
    BOOL started = wsm::runtime::create_owned_process_a(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                  nullptr, nullptr, &si, &pi);
    CloseHandle(read_pipe); CloseHandle(nul);
    if (!started) { CloseHandle(write_pipe); return -1; }
    DWORD written = 0;
    const bool sent = WriteFile(write_pipe, script.data(), static_cast<DWORD>(script.size()), &written, nullptr)
                      && written == script.size();
    CloseHandle(write_pipe);
    DWORD wait = WaitForSingleObject(pi.hProcess, 30000), code = 255;
    if (wait == WAIT_TIMEOUT) { TerminateProcess(pi.hProcess, 255); WaitForSingleObject(pi.hProcess, 2000); }
    else GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return sent ? static_cast<int>(code) : -1;
}
} // namespace

bool read_runtime_password(const std::string& root, std::string& password, std::string& error) {
    std::error_code ec;
    if (std::filesystem::exists(path_for(root, "password.pending"), ec)) {
        error = "An earlier password change needs recovery. Keep both password files and contact support."; return false;
    }
    std::ifstream in(path_for(root, "password"), std::ios::binary);
    if (!in) { error = "The runtime password is not available on this PC."; return false; }
    const std::string stored(std::istreambuf_iterator<char>(in), {});
    bool legacy = false;
    if (!unprotect_secret(stored, password, legacy)) {
        error = "The saved runtime password could not be decrypted for this Windows account."; return false;
    }
    while (!password.empty() && (password.back() == '\r' || password.back() == '\n')) password.pop_back();
    if (password.empty() || password.size() > 128) { error = "The saved runtime password is invalid."; return false; }
    if (legacy) {
        std::string encrypted;
        if (protect_secret(password, encrypted)) {
            std::ofstream migrated(path_for(root, "password"), std::ios::binary | std::ios::trunc);
            migrated.write(encrypted.data(), static_cast<std::streamsize>(encrypted.size()));
            migrated.close();
            restrict_to_current_account(path_for(root, "password"));
        }
    }
    return true;
}

bool change_runtime_password_with_runner(const std::string& root, const std::string& password, std::string& error,
                                         int (*runner)(const std::string&, const std::string&)) {
    if (password.size() < 8 || password.size() > 128) { error = "Use 8 to 128 characters."; return false; }
    for (unsigned char c : password) if (c < 32 || c > 126) {
        error = "Use standard printable characters without line breaks."; return false;
    }
    std::string old;
    if (!read_runtime_password(root, old, error)) return false;
    // Most failures happen because the runtime is asleep. Do not create a pending transaction
    // until an SSH session is actually reachable.
    if (runner(root, "exit 0\n") != 0) { error = "The macOS runtime is not responding. Start it, then try again."; return false; }
    const std::string pending = path_for(root, "password.pending");
    // Exclusive creation prevents two manager windows from changing the account concurrently.
    HANDLE file = CreateFileA(pending.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = "Could not create the pending password file. Check for an unfinished change."; return false; }
    std::string encrypted;
    const bool protected_ok = protect_secret(password, encrypted);
    DWORD written = 0;
    const bool saved = protected_ok &&
                       WriteFile(file, encrypted.data(), static_cast<DWORD>(encrypted.size()), &written, nullptr) &&
                       written == encrypted.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (saved && !restrict_to_current_account(pending)) { DeleteFileA(pending.c_str()); error = "Could not protect the pending password file."; return false; }
    if (!saved) { DeleteFileA(pending.c_str()); error = "Could not save the pending password."; return false; }
    const std::string script =
        "set -u\nold=$(printf %s '" + guest_command_base64(old) + "' | /usr/bin/base64 -D)\n"
        "new=$(printf %s '" + guest_command_base64(password) + "' | /usr/bin/base64 -D)\n"
        "/usr/bin/dscl . -authonly wsm \"$old\" >/dev/null 2>&1 || exit 11\n"
        "sudo -n /usr/bin/true >/dev/null 2>&1 || exit 12\n"
        "tmp=$(/usr/bin/mktemp /tmp/wsm-password.XXXXXX) || exit 13\n"
        "dest=/private/etc/.wsm-kcpassword-$$\n"
        "trap 'rm -f \"$tmp\"; sudo -n rm -f \"$dest\"' EXIT\n"
        "printf %s '" + guest_command_base64(kc_password(password)) + "' | /usr/bin/base64 -D > \"$tmp\" || exit 13\n"
        "sudo -n /bin/cp \"$tmp\" \"$dest\" && sudo -n /bin/chmod 600 \"$dest\" && "
        "sudo -n /usr/sbin/chown root:wheel \"$dest\" || exit 13\n"
        "sudo -n /usr/bin/dscl . -passwd /Users/wsm \"$new\" || exit 15\n"
        "if ! sudo -n /bin/mv -f \"$dest\" /private/etc/kcpassword; then\n"
        "  sudo -n /usr/bin/dscl . -passwd /Users/wsm \"$old\" && exit 14\n"
        "  exit 15\nfi\nexit 0\n";
    const int rc = runner(root, script);
    if (rc != 0) {
        if (rc >= 11 && rc <= 14) {
            std::error_code ec; std::filesystem::remove(pending, ec);
            error = rc == 11 ? "The saved password does not match the macOS account. Password was not changed."
                             : "The password could not be changed. Start the runtime and try again.";
        } else {
            error = "Connection interrupted during the password change. Both password files were kept; check the runtime before retrying.";
        }
        return false;
    }
    if (!MoveFileExA(pending.c_str(), path_for(root, "password").c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "macOS accepted the new password, but WSM could not save it. The pending password file was kept.";
        return false;
    }
    return true;
}

bool change_runtime_password(const std::string& root, const std::string& password, std::string& error) {
    return change_runtime_password_with_runner(root, password, error, run_guest_script);
}
} // namespace wsm::runtime
