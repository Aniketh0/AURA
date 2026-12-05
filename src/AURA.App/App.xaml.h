#pragma once

#include "App.xaml.g.h"
#include "Lifecycle/AuraApplicationCoordinator.h"
#include "Lifecycle/SingleInstanceGuard.h"

#include <memory>

namespace winrt::AURA::implementation {

struct App : AppT<App> {
    App();
    ~App();

    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const& args);

private:
    std::unique_ptr<aura::app::SingleInstanceGuard> singleInstance_;
    std::unique_ptr<aura::app::AuraApplicationCoordinator> coordinator_;
    Microsoft::UI::Xaml::Window overlayWindow_{nullptr};
};

} // namespace winrt::AURA::implementation
