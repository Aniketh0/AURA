#pragma once

#include "../../AURA.Core/Providers/ProviderContracts.h"

#include <string>

namespace aura::platform::windows {

class PackagedStartupService final : public aura::core::IStartupService {
public:
    explicit PackagedStartupService(std::wstring startupTaskId = L"AuraStartupTask");

    [[nodiscard]] aura::core::StartupRegistrationState QueryState() const override;
    aura::core::StartupRegistrationState SetEnabled(bool enabled) override;

private:
    std::wstring taskId_;
};

} // namespace aura::platform::windows
