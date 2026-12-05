#include "SingleInstanceGuard.h"

namespace aura::app {

SingleInstanceGuard::SingleInstanceGuard(const wchar_t* mutexName) noexcept {
#ifdef _WIN32
    mutexHandle_ = ::CreateMutexW(nullptr, TRUE, mutexName);
    if (mutexHandle_ == nullptr || ::GetLastError() == ERROR_ALREADY_EXISTS) {
        isPrimary_ = false;
    } else {
        isPrimary_ = true;
    }
#else
    (void)mutexName;
    isPrimary_ = true;
#endif
}

SingleInstanceGuard::~SingleInstanceGuard() noexcept {
#ifdef _WIN32
    if (mutexHandle_ != nullptr) {
        if (isPrimary_) {
            ::ReleaseMutex(mutexHandle_);
        }
        ::CloseHandle(mutexHandle_);
        mutexHandle_ = nullptr;
    }
#endif
}

} // namespace aura::app
