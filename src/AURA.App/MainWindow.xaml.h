#pragma once

#include "MainWindow.g.h"

namespace winrt::AURA::implementation {

struct MainWindow : MainWindowT<MainWindow> {
    MainWindow();
};

} // namespace winrt::AURA::implementation

namespace winrt::AURA::factory_implementation {

struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};

} // namespace winrt::AURA::factory_implementation
