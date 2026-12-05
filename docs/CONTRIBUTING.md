# Contributing to Project AURA

Thank you for helping build **AURA — A New Way to Experience Windows**!

## Engineering Tenets

1. **Non-Invasive by Law:** Pull requests that hook `explorer.exe`, inject DLLs into foreign processes, modify system files, require Administrator elevation for standard desktop usage, or hide the Windows taskbar will not be accepted.
2. **Core Must Stay Pure C++20:** `src/AURA.Core` and `src/AURA.Persistence` must compile cleanly on standard C++20 compilers (`MSVC /std:c++20 /W4 /WX` and `g++ -std=c++20 -Wall -Wextra -Werror -pedantic`) with zero `<windows.h>` or WinRT dependencies.
3. **Event-Driven Performance:** Never add polling timers where Windows provides callbacks (`IAudioEndpointVolumeCallback`, `GSMTC` session events, `UserNotificationListener::NotificationChanged`, `WM_DISPLAYCHANGE`).
4. **Privacy First:** Do not add telemetry SDKs, remote crash uploaders, network trackers, or AI dependencies.
5. **Honest Testing:** Every change to orchestration, configuration, timers, themes, or coordinate math must include unit tests in `tests/`. Clearly document which Windows builds (`Win10 22H2`, `Win11`) and DPI scales (`100%`, `125%`, `150%+`) you manually verified.

## Development Workflow

1. Fork the repository and create a topic branch from `main` (`feat/battery-indicator`, `fix/dpi-notch-clip`).
2. Run core & sanitizer tests (`make test && make sanitize` on Linux/WSL, or `.\scripts\build-windows.ps1 -RunTests` on Windows).
3. Build the full WinUI 3 solution (`msbuild AURA.sln /p:Configuration=Release /p:Platform=x64`).
4. Verify foreground focus preservation (`WS_EX_NOACTIVATE`) and exterior click-through (`HTTRANSPARENT`).
5. Submit a Pull Request referencing the relevant issue template.

## License

By contributing to AURA, you agree that your contributions will be licensed under the [MIT License](../LICENSE).
