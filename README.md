# RezTools UI

A standalone C++20 desktop interface showcase built with Dear ImGui, Win32 and Direct3D 11.

## Features

- Custom light-themed interface with sidebar navigation, cards and settings panels.
- Interactive HUD showcase, draggable widgets and live visual previews.
- Local configuration presets and responsive menu layout.
- Embedded typography, icons and sprite atlas.
- Direct3D 11 rendering with a native Win32 application window.

This is a visual UI demonstration. Settings and modules are local demo state; it does not connect to a game or manipulate another process.

## Build

Requirements: Windows, Visual Studio with the Desktop development with C++ workload, and CMake 3.24 or later.

Open a Visual Studio Developer PowerShell in the repository root:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\RezTools.exe
```

CMake fetches Dear ImGui v1.91.9b automatically.

## Controls

| Key | Action |
| --- | --- |
| Insert | Toggle menu |
| F11 | Toggle fullscreen |
| Esc | Close inspector |

Drag the empty header area to move the menu. Use the gear on a card to open its options. The Showcase view lets you move local HUD widgets when unlocked.

## Project layout

```text
src/       Application, renderer and UI implementation
assets/    Embedded visual resources and font notices
CMakeLists.txt
```

Third-party resource information is available in [assets/THIRD_PARTY_NOTICES.md](assets/THIRD_PARTY_NOTICES.md).
