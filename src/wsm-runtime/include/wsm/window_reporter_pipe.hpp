#pragma once
#include <windows.h>

namespace wsm::runtime {
enum class ReporterPipeState { Data, Idle, Closed, Error };

// wait_for_exit is called only after an empty peek. Keeping the wait separate
// lets the regression test place a real child write/exit exactly in that gap.
template<class WaitForExit>
ReporterPipeState poll_window_reporter_pipe(HANDLE output, DWORD& available, WaitForExit wait_for_exit) {
    available = 0;
    if (!PeekNamedPipe(output, nullptr, 0, nullptr, &available, nullptr))
        return GetLastError() == ERROR_BROKEN_PIPE ? ReporterPipeState::Closed : ReporterPipeState::Error;
    if (available) return ReporterPipeState::Data;

    const DWORD state = wait_for_exit();
    if (state == WAIT_TIMEOUT) return ReporterPipeState::Idle;
    if (state != WAIT_OBJECT_0) return ReporterPipeState::Error;

    // The reporter can write its final "R\n" and exit during the wait. A
    // signaled process does not mean its stdout pipe has already been drained.
    if (!PeekNamedPipe(output, nullptr, 0, nullptr, &available, nullptr))
        return GetLastError() == ERROR_BROKEN_PIPE ? ReporterPipeState::Closed : ReporterPipeState::Error;
    return available ? ReporterPipeState::Data : ReporterPipeState::Closed;
}
}
