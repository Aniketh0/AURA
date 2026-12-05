#include "pch.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"

namespace winrt::AURA::implementation {

App::App() {
    InitializeComponent();

    UnhandledException([this](IInspectable const&, Microsoft::UI::Xaml::UnhandledExceptionEventArgs const& e) {
        if (coordinator_) {
            coordinator_->Shutdown();
        }
        e.Handled(false);
    });
}

App::~App() {
    if (coordinator_) {
        coordinator_->Shutdown();
    }
}

void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&) {
    singleInstance_ = std::make_unique<aura::app::SingleInstanceGuard>();
    if (!singleInstance_->IsPrimaryInstance()) {
        // Another AURA instance is already running — exit cleanly without disturbing desktop
        Exit();
        return;
    }

    overlayWindow_ = make<MainWindow>();
    overlayWindow_.Closed([this](IInspectable const&, Microsoft::UI::Xaml::WindowEventArgs const&) {
        if (coordinator_) {
            coordinator_->Shutdown();
        }
    });

    coordinator_ = std::make_unique<aura::app::AuraApplicationCoordinator>();
    if (!coordinator_->InitializeAndShowOverlay(overlayWindow_)) {
        coordinator_->Shutdown();
        Exit();
    }
}

} // namespace winrt::AURA::implementation
