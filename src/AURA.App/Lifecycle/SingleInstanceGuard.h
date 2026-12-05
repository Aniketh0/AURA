#pragma once

#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace aura::app {

// Enforces single-instance execution across both MSIX packaged and unpackaged launches.
class SingleInstanceGuard {
public:
    explicit SingleInstanceGuard(const wchar_t* mutexName = L"Local\\AuraDesktopInteractionLayer_SingleInstance_v1") noexcept;
    ~SingleInstanceGuard() noexcept;

    SingleInstanceGuard(const SingleInstanceGuard&) = delete;
    SingleInstanceGuard& operator=(const SingleInstanceGuard&) = delete;

    [[nodiscard]] bool IsPrimaryInstance() const noexcept { return isPrimary_; }

private:
#ifdef _WIN32
    HANDLE mutexHandle_{nullptr};
#endif
    bool isPrimary_{true};
};

} // namespace aura::app
