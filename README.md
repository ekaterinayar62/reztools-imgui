# RezTools UI

A standalone C++20 desktop interface showcase built with Dear ImGui, Win32 and Direct3D 11.

## Interface preview

Actual screenshots from the project's local UI showcase. Some captures are from earlier interface revisions.

<div align="center">
  <img src="docs/screenshots/home.png" width="100%" alt="Home dashboard" />
  <br />
  <sub>Home dashboard</sub>
</div>

<br />

<table>
  <tr>
    <td width="50%" align="center"><img src="docs/screenshots/hud.png" alt="HUD settings" width="100%" /><br /><b>HUD settings</b></td>
    <td width="50%" align="center"><img src="docs/screenshots/inspector.png" alt="Widget inspector" width="100%" /><br /><b>Widget inspector</b></td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/screenshots/configs.png" alt="Configuration presets" width="100%" /><br /><b>Configuration presets</b></td>
    <td width="50%" align="center"><img src="docs/screenshots/plugins.png" alt="Plugin catalog mockup" width="100%" /><br /><b>Plugin catalog mockup</b></td>
  </tr>
</table>

<div align="center">
  <img src="docs/screenshots/showcase.png" width="100%" alt="Local HUD widget showcase" />
  <br />
  <sub>Full desktop showcase with simulated HUD widgets</sub>
</div>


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
