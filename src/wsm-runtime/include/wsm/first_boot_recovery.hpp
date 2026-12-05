#pragma once
// Recovery policy for a first boot that never comes back.
//
// Measured on a real install (macOS 26.7.3, WHPX, reims-vgpu): after the installer finished and
// the offline account setup ran, the guest's first boot stopped writing to its disk 52 s in and
// sat on the Apple logo with the vCPUs spinning for the whole 19 remaining minutes. sshd never
// started, so ssh_ok() could not tell "still booting" from "wedged", and the setup waited out its
// twenty minutes and reported "macOS started, but WSM couldn't sign in to it".
//
// One cold restart of the runtime brought it up in 37 seconds. That restart is the recovery this
// header decides on: it is worth doing when the guest has not answered SSH for long enough that a
// healthy boot would have, and only once per runtime, so a genuinely broken boot cannot loop.
#include <cstdint>

namespace wsm::runtime {

// A healthy boot answers SSH about a minute after start; even a slow first boot does so well
// inside this window.
inline constexpr int kColdRestartUnreachableSeconds = 300;

// `unreachable_seconds` counts the time since the guest last answered SSH (not since setup
// started), so a guest that answered once and then stopped still qualifies.
inline bool cold_restart_due(bool ssh_reachable, int unreachable_seconds, bool already_attempted) {
    if (ssh_reachable || already_attempted) return false;
    return unreachable_seconds >= kColdRestartUnreachableSeconds;
}

// A disk this large holds an installed macOS: the post-copy baseline the installer is measured
// against. A runtime that has only just been created is far smaller.
inline constexpr uint64_t kInstalledDiskBytes = 20ull * 1024 * 1024 * 1024;

// The retry path used to open Recovery whenever the runtime was running but not answering, which
// re-runs the installer on a disk that may already hold a complete macOS. Restarting the runtime
// first is cheap and is what recovered a real installation, so it is worth trying when the install
// marker is gone (the installer is not supposed to answer SSH while it runs) and the disk is large
// enough to be an installed system.
inline bool retry_restart_worth_trying(bool runtime_running, bool install_marker_present,
                                       uint64_t disk_bytes) {
    return runtime_running && !install_marker_present && disk_bytes >= kInstalledDiskBytes;
}

} // namespace wsm::runtime
