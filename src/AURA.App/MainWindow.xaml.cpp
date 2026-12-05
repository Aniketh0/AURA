#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

namespace winrt::AURA::implementation {

MainWindow::MainWindow() {
    InitializeComponent();
}

} // namespace winrt::AURA::implementation
