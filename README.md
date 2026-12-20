<div align="center">

<img src="docs/screenshots/fyx-logo.png" width="112" alt="FyXcams interlocking FYX lens emblem">

# FyXcams

**One system. Multiple perspectives.**

A lightweight, native virtual camera studio for Windows.<br>
Turn monitors, windows and webcams into independently configured virtual cameras.

![Windows 11](https://img.shields.io/badge/Windows-11%20x64-430C19?style=flat-square&logo=windows&logoColor=FFF3E9)
![C++20](https://img.shields.io/badge/C%2B%2B-20-BFA06A?style=flat-square&logo=cplusplus&logoColor=100D0F)
![Version](https://img.shields.io/badge/version-1.2.0-C31D38?style=flat-square)

[Features](#features) · [Quick start](#quick-start) · [Portable mode](#portable-mode) · [Build](#build) · [Technical details](#technical-details)

<img src="docs/screenshots/fyxcams-main.jpg" width="1062" alt="FyXcams main application with Camera Bank, viewfinder and source controls">


</div>

## Why FyXcams?

Sometimes you need a camera feed, not an entire broadcast production suite. FyXcams turns individual sources into standard Windows virtual camera devices, each with its own name, resolution and frame rate. Create multiple cameras, organize them in the Camera Bank, and start or stop them independently.

## Features

| | |
|---|---|
| **Multi-camera workflow** | Create separate virtual cameras for different sources and applications. |
| **Flexible capture** | Capture a monitor, application window, or physical webcam. |
| **Visual source browser** | Find sources with live thumbnails instead of guessing from device names. |
| **Camera Bank** | Drag to reorder or use **Actions** to move a camera, open its logs, reload settings or delete a stopped camera. |
| **Live viewfinder** | Preview a source before starting, then monitor the live feed and actual output format. **Hide feed** keeps the camera running. |
| **Independent output settings** | Set camera names, resolutions and frame rates per instance. |
| **Adaptive quality** | Probe performance at startup and select a nearby sustainable mode when necessary; disable for a fixed mode. |
| **Camera status** | Follow startup and shutdown in the Viewfinder. Live cameras display their active output dimensions and FPS. |
| **Native and portable** | Windows C++20 application, no managed or web runtime; supports in-place registration. |
| **Tray operation** | Keep cameras running while the main window is closed. |

### Find your source

<div align="center">
<img src="docs/screenshots/fyxcams-browse.jpg" width="600" alt="FyXcams Browse dialog showing live monitor and application window thumbnails and collapsed webcam section">

*Browse monitors, windows and webcams from one visual picker.*
</div>

Monitors get prominent tiles, windows have their own grid, and hovering over a window reveals a larger preview. Expand the webcam section and click a tile to activate its preview. Click again to select it. Collapsing the section releases the previews.

## Quick start

[Download FyXcams v1.2.0 for Windows x64](https://raw.githubusercontent.com/Defients/FyxCams/main/downloads/FyXcams-v1.2.0-Portable-win-x64.zip) · [SHA-256](https://raw.githubusercontent.com/Defients/FyxCams/main/downloads/FyXcams-v1.2.0-Portable-win-x64.zip.sha256)

**Requirements:** Windows 11 x64 (build 22000 or later); administrator access for one-time virtual camera registration.

1. Obtain the Windows Release binaries or build them from source.
2. Launch `FyXcams.Controller.exe`.
3. Choose **Camera setup** from the title-bar system menu for Standard or Portable registration. Local preview is available before setup.
4. Select **New cam**, then choose Monitor, Window or Webcam, or use **Browse** to find a source.
5. Configure the output resolution, frame rate and camera name. Preview if desired.
6. Select **Start camera** to validate and save the camera settings, then launch the capture.
7. When the Viewfinder shows **LIVE**, select the named device in your conferencing, streaming or browser application.

Windows automatically appends **(Windows Virtual Camera)** to its device name. Closing the FyXcams window keeps the cameras running in the tray; use **Exit** to stop everything.

### Standard installation

Open an administrator terminal in the folder containing the binaries:

```powershell
.\FyXcams.Install.exe --install
```

This installs and registers the Media Foundation source DLL machine-wide. The controller offers setup when you start a camera with missing or stale registration.

## Portable mode

After extracting the archive, run **Create desktop shortcut.cmd** to create
**FyXcams.lnk** beside the controller. Drag or copy that shortcut to the
desktop. Run the creator again if the application folder moves.

Keep the application binaries together in one folder, outside cloud-synced directories. Open an administrator terminal there:

```powershell
.\FyXcams.Install.exe --in-place
```

The DLL is registered where it sits; no copy to Program Files is required. Windows Frame Server loads the source as a system service, so portable mode still requires one-time elevated registration.

> [!IMPORTANT]
> Do not move or delete the registered folder before unregistering it. OneDrive and other file-on-demand services can also evict the DLL and break activation.

To unregister either installation mode, run as administrator:

```powershell
.\FyXcams.Install.exe --uninstall
```

Daily use does not require elevation. Configurations and logs remain local to the machine under `%LOCALAPPDATA%\FyxCam`; they do not travel with the portable folder.

## Build

Install Visual Studio Build Tools with MSVC, Windows SDK 10.0.22000 or newer, CMake 3.24+ and Ninja. The repository script locates bundled tools where necessary.

From the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Configuration Release
```

The script configures, compiles and runs CTest. Outputs are in `build\`.

To package a portable distribution:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\package-portable.ps1
```

The package is generated in `dist\FyXcams-Portable\`. Use `-OutputDir` to choose a fresh destination and `-Zip` to create an archive and SHA-256 checksum alongside the folder.

<details>
<summary>Manual build and smoke tests</summary>

From an x64 Native Tools Command Prompt:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

From PowerShell:

```powershell
.\build\FyXcams.Controller.exe --help
.\build\FyXcams.Controller.exe --instance demo --validate-config
.\build\FyXcams.Capture.exe --instance demo --smoke-test
.\build\FyXcams.Install.exe --help
```

</details>

## Technical details

FyXcams uses native Windows capture and a Media Foundation virtual camera backend. Independent capture processes publish frames through a versioned, file-backed memory-mapped transport using a latest-frame seqlock. The registered source serves those frames to Windows camera consumers.

| Component | Responsibility |
|---|---|
| `FyXcams.Controller.exe` | Camera Bank, source browser, preview, per-camera configuration and process management |
| `FyXcams.Capture.exe` | Capture producer, camera registration and frame publication |
| `FyXcams.MFSource.dll` | Media Foundation source loaded by Windows Frame Server |
| `FyXcams.Install.exe` | Elevated machine-wide COM registration and removal |

Instance configuration and logs reside in `%LOCALAPPDATA%\FyxCam\instances\<id>\`; transport files reside in `%PROGRAMDATA%\FyxCam\transport`. These existing internal paths retain their original spelling for compatibility.

### Command-line capture

```powershell
.\FyXcams.Capture.exe --instance demo --camera
.\FyXcams.Capture.exe --instance demo --camera --monitor 0
.\FyXcams.Capture.exe --instance demo --camera --window "Zoom"
.\FyXcams.Capture.exe --instance demo --camera --webcam "Logi"
```

Additional flags include `--width`, `--height`, `--fps`, `--no-adaptive`, `--run-seconds`, `--dump-frames`, `--smoke-test` and `--help`.

## Compatibility and limitations

- Windows 11 is required for virtual camera output. Windows 10 DirectShow support is not implemented.
- RGB32 and NV12 output formats; no MJPG.
- Mismatched source and output aspect ratios are stretched.
- Minimized windows, protected content and true exclusive fullscreen may be unavailable for capture.
- Adaptive quality operates at startup, not continuously.
- Virtual cameras exist while their capture processes are running.
- The controller does not reattach to capture processes started externally.
- Windows camera privacy settings apply; local transport files may be readable by other processes with sufficient access.

If a camera does not appear, confirm registration, Windows camera permissions and that its capture is running. Compatibility varies by consuming application.

See the [full limitations](docs/limitations.md) for more details.

## Project documentation

- [Architecture](docs/architecture.md)
- [Configuration schema](docs/config-schema.md)
- [Known limitations](docs/limitations.md)
- [INTEN design language](docs/inten.md)
- [Signal Integrity patch notes](docs/FYX-SIGNAL-INTEGRITY-PATCH-NOTES.md)

## Development status

The Windows 11 capture pipeline, Media Foundation camera backend and multi-instance controller are implemented. Clean-machine installation and receiver compatibility must be qualified for each new build. Windows 10 fallback support is a future possibility, not a current feature.

---

<div align="center">

**FYX // INTEN II**

*Built by Deffy Pyah Urz.*

</div>

## FyXcams 1.2.0

Choose **New cam > Browse > Start preview > Start camera**. Preview uses the draft. A started camera uses the saved launch settings until you restart it. The title-bar menu hides or restores guidance. F1 opens discovery help.

- Browse follows a specific window through renames. Every tab and document visible in that window can appear on camera. Re-select it after closure, a settings reload or an app restart. A fresh selection is also required for old saved window handles.
- Typing a title creates a case-insensitive rule. One exact match wins, otherwise a single partial match is required. The rule must remain true while sharing. Use Browse for documents that change their names.
- Webcam tiles wait for selection. Click to activate, then again to choose. Windows may request camera permission. Preview stays local. Other apps can use and transmit a started feed.
- The output stretches to the configured aspect ratio. Use source size to avoid distortion. Adaptive quality probes once at startup. Save an edit while live to use it on the next start.
- **Output details** shows the configured or matching listed name and startup decision. Copy the name or open Manage cameras. Check motion first in Windows, then in the intended app. Hide feed leaves output running. LIVE alone cannot prove external reception.

Check your intended receiver before relying on live output. See [qualification and rollback](docs/fidelitrix.md).
