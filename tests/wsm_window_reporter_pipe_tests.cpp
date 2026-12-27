#include "wsm/window_reporter_pipe.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using wsm::runtime::ReporterPipeState;
using wsm::runtime::poll_window_reporter_pipe;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
struct Handle {
    HANDLE value = nullptr;
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
struct Child {
    Handle output, writer, release, process, thread;
    explicit Child(const wchar_t* mode) {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        require(CreatePipe(&output.value, &writer.value, &sa, 0) != FALSE, "CreatePipe");
        require(SetHandleInformation(output.value, HANDLE_FLAG_INHERIT, 0) != FALSE, "non-inherited reader");
        release.value = CreateEventW(&sa, TRUE, FALSE, nullptr);
        require(release.value != nullptr, "CreateEvent");
        wchar_t path[32768]{};
        require(GetModuleFileNameW(nullptr, path, 32768) != 0, "executable path");
        std::wstring command = L"\"" + std::wstring(path) + L"\" --child " +
            std::to_wstring(reinterpret_cast<uintptr_t>(release.value)) + L" " + mode;
        STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = writer.value; si.hStdError = writer.value;
        PROCESS_INFORMATION pi{};
        require(CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
            nullptr, nullptr, &si, &pi) != FALSE, "CreateProcess");
        process.value = pi.hProcess; thread.value = pi.hThread;
        CloseHandle(writer.value); writer.value = nullptr;
    }
    ~Child() {
        if (process.value && WaitForSingleObject(process.value, 0) == WAIT_TIMEOUT) {
            // Only this test's own child is ever terminated, including failed assertions.
            TerminateProcess(process.value, 99); WaitForSingleObject(process.value, 3000);
        }
    }
    DWORD finish() {
        require(SetEvent(release.value) != FALSE, "release child");
        const DWORD result = WaitForSingleObject(process.value, 5000);
        require(result == WAIT_OBJECT_0, "child exit timeout");
        DWORD code = 99;
        require(GetExitCodeProcess(process.value, &code) != FALSE && code == 0, "child exit code");
        return result;
    }
};
std::string read_tail(Child& c, DWORD available) {
    std::string text;
    for (;;) {
        char buffer[2]; DWORD read = 0;
        require(ReadFile(c.output.value, buffer, (available < sizeof(buffer) ? available : sizeof(buffer)), &read, nullptr) != FALSE && read != 0, "tail read");
        text.append(buffer, read);
        const auto state = poll_window_reporter_pipe(c.output.value, available, [&] { return WaitForSingleObject(c.process.value, 10); });
        if (state == ReporterPipeState::Closed) break;
        require(state == ReporterPipeState::Data, "remaining tail must be readable after exit");
    }
    return text;
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 4 && std::wstring(argv[1]) == L"--child") {
        HANDLE release = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(std::stoull(argv[2])));
        if (WaitForSingleObject(release, 5000) != WAIT_OBJECT_0) return 11;
        if (std::wstring(argv[3]) == L"tail") {
            const char data[] = "K\nR\n"; DWORD written = 0;
            if (!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), data, sizeof(data) - 1, &written, nullptr) || written != sizeof(data) - 1) return 12;
        }
        return 0;
    }
    try {
        // Deterministic race: pipe is empty on the first peek. Only the wait
        // callback releases the child, which writes R and exits before it returns.
        for (int i = 0; i < 30; ++i) {
            Child child(L"tail"); DWORD available = 0; bool waited = false;
            const auto state = poll_window_reporter_pipe(child.output.value, available, [&] {
                waited = true; return child.finish();
            });
            require(waited && state == ReporterPipeState::Data, "lost final R written during wait");
            require(read_tail(child, available) == "K\nR\n", "final handover record must survive partial reads");
        }
        std::cout << "PASS: 30 final-write-during-exit handovers, including partial reads\n";
        {
            Child child(L"tail"); child.finish(); DWORD available = 0;
            const auto state = poll_window_reporter_pipe(child.output.value, available, []() -> DWORD {
                throw std::runtime_error("must consume buffered output before waiting");
            });
            require(state == ReporterPipeState::Data && read_tail(child, available) == "K\nR\n", "buffered output from exited child");
        }
        std::cout << "PASS: already-exited child retains buffered output\n";
        {
            Child child(L"empty"); DWORD available = 0;
            require(poll_window_reporter_pipe(child.output.value, available, [&] { return child.finish(); }) == ReporterPipeState::Closed, "empty exit must close without spinning");
        }
        std::cout << "PASS: empty child exit closes\n";
        {
            Child child(L"tail"); DWORD available = 0;
            require(poll_window_reporter_pipe(child.output.value, available, [&] { return WaitForSingleObject(child.process.value, 10); }) == ReporterPipeState::Idle, "live empty pipe must stay idle");
            child.finish();
            require(poll_window_reporter_pipe(child.output.value, available, [&] { return WaitForSingleObject(child.process.value, 10); }) == ReporterPipeState::Data, "idle reporter must resume output");
            require(read_tail(child, available) == "K\nR\n", "resumed output");
        }
        std::cout << "PASS: idle live child resumes\n";
        {
            DWORD available = 0;
            require(poll_window_reporter_pipe(INVALID_HANDLE_VALUE, available, [] { return WAIT_TIMEOUT; }) == ReporterPipeState::Error, "invalid pipe must fail");
            Child child(L"empty");
            require(poll_window_reporter_pipe(child.output.value, available, [] { return WAIT_FAILED; }) == ReporterPipeState::Error, "failed process wait must fail");
            child.finish();
        }
        std::cout << "PASS: pipe and process-wait errors terminate polling\n";
        std::cout << "All 5 reporter pipe cases passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n'; return 1;
    }
}
