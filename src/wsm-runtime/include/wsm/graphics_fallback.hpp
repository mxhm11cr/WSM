#pragma once
// Graphics fallback: what the runtime's QEMU log says about the host GPU, and what to do.
//
// reims-vgpu draws macOS on the host GPU through Vulkan. Two failures leave macOS without a
// picture, and neither fixes itself:
//   - device lost (rt-device-lost): the GPU driver reset the Vulkan device, mostly AMD
//     integrated GPUs with 512 MB of dedicated memory and some Radeon cards (#147 #169 #184 #172).
//     Every app window stays black until QEMU restarts, and nothing makes the device again.
//   - below the floor (rt-refused-no-device): the GPU lacks Vulkan features the runtime needs
//     (Intel Iris Xe: shaderInt64, #193). QEMU exits at start, so setup stops at 42 %.
// VMware SVGA draws without the GPU: slower, but every app shows. WSM switches to it by itself
// after a refusal at start or a second device loss, and Settings > Graphics switches back.
// A macOS 27 runtime is never switched: it only draws with the GPU (its OpenCore image is
// WSM's own, and reims-ctl would make a new one for the other graphics).
#include <algorithm>
#include <cstdint>
#include <string>

namespace wsm::runtime {

enum class GpuFault { None, DeviceLost, BelowFloor, NoVulkan };

inline const char* gpu_fault_name(GpuFault f) {
    switch (f) {
        case GpuFault::DeviceLost: return "device-lost";
        case GpuFault::BelowFloor: return "below-floor";
        case GpuFault::NoVulkan: return "no-vulkan";
        default: return "none";
    }
}

// The newest fault in a QEMU log (reims-ctl starts a new log at every start).
inline GpuFault gpu_fault_in_log(const std::string& log) {
    auto last = [&](const char* s) {
        const auto p = log.rfind(s);
        return p == std::string::npos ? -1 : static_cast<long long>(p);
    };
    const long long lost = std::max(last("(rt-device-lost)"), last("rt's device is lost"));
    const long long floor = std::max(last("rt-refused-no-device"), last("below the runtime's floor"));
    const long long novk = std::max(last("Unable to find a Vulkan driver"), last("vkCreateInstance failed"));
    const long long best = std::max(lost, std::max(floor, novk));
    if (best < 0) return GpuFault::None;
    if (best == lost) return GpuFault::DeviceLost;
    if (best == floor) return GpuFault::BelowFloor;
    return GpuFault::NoVulkan;
}

// vm.toml's top-level `graphics = "..."` (before the first [table]); reims-vgpu when absent.
inline std::string toml_graphics(const std::string& toml) {
    size_t pos = 0;
    while (pos < toml.size()) {
        size_t end = toml.find('\n', pos);
        if (end == std::string::npos) end = toml.size();
        std::string line = toml.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        if (line[first] == '[') break;
        if (line.compare(first, 8, "graphics") != 0) continue;
        const auto eq = line.find('=', first + 8);
        if (eq == std::string::npos || line.find_first_not_of(" \t", first + 8) != eq) continue;
        const auto a = line.find('"', eq), b = line.rfind('"');
        if (a != std::string::npos && b > a) return line.substr(a + 1, b - a - 1);
    }
    return "reims-vgpu";
}

// `[logs] enabled = true` in vm.toml: without the log WSM can't see a lost GPU.
inline bool toml_logs_enabled(const std::string& toml) {
    bool in_logs = false;
    size_t pos = 0;
    while (pos < toml.size()) {
        size_t end = toml.find('\n', pos);
        if (end == std::string::npos) end = toml.size();
        std::string line = toml.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        if (line[first] == '[') { in_logs = line.compare(first, 6, "[logs]") == 0; continue; }
        if (!in_logs || line.compare(first, 7, "enabled") != 0) continue;
        return line.find("true", first + 7) != std::string::npos;
    }
    return false;
}

// What to do after a fault. `losses` counts device losses since GPU graphics were last chosen.
enum class GpuAction { Nothing, RestartOnGpu, UseCompatible, TellUser };
inline GpuAction gpu_action(GpuFault f, int losses, bool macos27) {
    if (f == GpuFault::None) return GpuAction::Nothing;
    if (macos27) return f == GpuFault::DeviceLost && losses <= 1 ? GpuAction::RestartOnGpu : GpuAction::TellUser;
    if (f == GpuFault::DeviceLost) return losses <= 1 ? GpuAction::RestartOnGpu : GpuAction::UseCompatible;
    if (f == GpuFault::BelowFloor) return GpuAction::UseCompatible;
    return GpuAction::TellUser;   // no Vulkan at all: a driver to install, which the start error says
}

// A hint for the GPU that lost its device: AMD and Intel integrated GPUs with little memory of
// their own lose it under macOS's compositor; more of it, set in the BIOS, stops that (#147).
inline std::string gpu_memory_hint(uint32_t vendor_id, uint64_t dedicated_vram_bytes) {
    const uint64_t mb = dedicated_vram_bytes >> 20;
    if (mb == 0 || mb >= 2048) return {};
    if (vendor_id == 0x1002)
        return "This AMD graphics has " + std::to_string(mb) + " MB of memory of its own. In the BIOS, set \"UMA Frame Buffer Size\" "
               "(AMD CBS > NBIO Common Options > GFX Configuration, or Advanced > Graphics) to 2G or 4G, then turn GPU "
               "acceleration back on.";
    if (vendor_id == 0x8086)
        return "This Intel graphics has " + std::to_string(mb) + " MB of memory of its own. If the BIOS offers \"DVMT Pre-Allocated\" "
               "or \"iGPU Memory\", raise it, then turn GPU acceleration back on.";
    return {};
}

} // namespace wsm::runtime
