# BlueBat

BlueBat is a Windows desktop utility written in C++ (Qt6) that displays battery levels for your Bluetooth devices — including BLE devices and custom PC entries — in a compact taskbar overlay and system tray.

## Features
- Taskbar overlay (up to 3 visible items) with drag-and-drop reordering and hover labels
- Classic Bluetooth + Bluetooth LE (BLE) battery detection via Win32 / PnP / HID with diagnostic logging
- Custom PC devices for peripherals that don't expose standard Bluetooth battery telemetry
- Settings window with device visibility checkboxes, blocklist, refresh interval, autostart, and English (default) / Polish UI
- Customizable SVG icon colors, font size/color, and battery display modes (percentage, colored SVG icons, or single-color SVG icons)

## Build (MSYS2 UCRT64 + CMake)
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-svg
cmake -B build -G "MinGW Makefiles"
cmake --build build```
