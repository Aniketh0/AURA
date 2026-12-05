#include "Win32ProcessDiagnostics.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>

namespace aura::platform::windows {

namespace {
std::uint64_t FileTimeToUInt64(const FILETIME& ft) noexcept {
    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return uli.QuadPart;
}
} // namespace

aura::core::ProcessResourceSample Win32ProcessDiagnostics::SampleNow() noexcept {
    aura::core::ProcessResourceSample out{};

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (::GetProcessMemoryInfo(
            ::GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
            sizeof(pmc))) {
        constexpr double kBytesPerMb = 1024.0 * 1024.0;
        out.workingSetMegabytes = static_cast<double>(pmc.WorkingSetSize) / kBytesPerMb;
        out.privateBytesMegabytes = static_cast<double>(pmc.PrivateUsage) / kBytesPerMb;
    }

    FILETIME sysIdle{}, sysKernel{}, sysUser{};
    FILETIME procCreate{}, procExit{}, procKernel{}, procUser{};
    if (::GetSystemTimes(&sysIdle, &sysKernel, &sysUser) &&
        ::GetProcessTimes(::GetCurrentProcess(), &procCreate, &procExit, &procKernel, &procUser)) {
        const std::uint64_t sysTotal = FileTimeToUInt64(sysKernel) + FileTimeToUInt64(sysUser);
        const std::uint64_t procTotal = FileTimeToUInt64(procKernel) + FileTimeToUInt64(procUser);

        if (prevSystemTime100ns_ != 0 && sysTotal > prevSystemTime100ns_) {
            const double sysDelta = static_cast<double>(sysTotal - prevSystemTime100ns_);
            const double procDelta = static_cast<double>(procTotal - prevProcessTime100ns_);
            out.cpuUsagePercent = (procDelta / sysDelta) * 100.0;
            if (out.cpuUsagePercent < 0.0) out.cpuUsagePercent = 0.0;
        }
        prevSystemTime100ns_ = sysTotal;
        prevProcessTime100ns_ = procTotal;
    }

    return out;
}

} // namespace aura::platform::windows
#endif
