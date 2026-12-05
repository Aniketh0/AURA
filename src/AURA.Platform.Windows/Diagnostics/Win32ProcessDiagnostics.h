#pragma once

#include "../../AURA.Core/Diagnostics/DiagnosticsCollector.h"

#include <cstdint>

namespace aura::platform::windows {

class Win32ProcessDiagnostics {
public:
    Win32ProcessDiagnostics() noexcept = default;

    // Samples current process working set, private commit, and CPU % delta since previous sample.
    [[nodiscard]] aura::core::ProcessResourceSample SampleNow() noexcept;

private:
    std::uint64_t prevSystemTime100ns_{0};
    std::uint64_t prevProcessTime100ns_{0};
};

} // namespace aura::platform::windows
