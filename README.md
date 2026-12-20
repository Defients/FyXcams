<div align="center">

<img src="docs/screenshots/fyx-logo.png" width="112" alt="FyXcams interlocking FYX lens emblem">

<img src="website/assets/fyxcams-wordmark-metallic.png" width="310" alt="FyXcams">

# FyXcams

**One system. Multiple perspectives.**

Version 1.2.1 refreshes the INTEN II wordmark with ruby red and metallic gold; capture and configuration behavior are unchanged.

A native Windows virtual camera studio with independent monitor, window and webcam feeds.

[![Download v1.2.1](https://img.shields.io/badge/Download-v1.2.1%20%7C%20Windows%20x64-C31D38?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/Defients/FyxCams/releases/download/v1.2.1/FyXcams-v1.2.1-Portable-win-x64.zip)

[![Windows 11](https://img.shields.io/badge/Windows-11%20x64-430C19?style=flat-square)](#requirements) [![C++20](https://img.shields.io/badge/C%2B%2B-20-BFA06A?style=flat-square)](#build-from-source) [![INTEN II](https://img.shields.io/badge/Theme-INTEN%20II-80152B?style=flat-square)](docs/inten.md)

[Website](https://fyxcams.app) · [Release notes](https://github.com/Defients/FyxCams/releases/tag/v1.2.1) · [SHA-256](https://github.com/Defients/FyxCams/releases/download/v1.2.1/FyXcams-v1.2.1-Portable-win-x64.zip.sha256)

[Features](#features) · [Quick start](#quick-start) · [Setup & updates](#setup--updates) · [Compatibility](#compatibility) · [Build](#build-from-source)

<img src="docs/screenshots/v1.2.0-website-demo/fyxcams-v1.2.0-studio-demo.png" width="1100" alt="FyXcams v1.2.0 INTEN II studio with Camera Bank, local preview and independent output settings">

<sub>FyXcams v1.2.0 · INTEN II · Illustrative local preview using synthetic source content.</sub>

</div>

## Features

Turn individual sources into named Windows virtual cameras. Configure, preview, start and stop each feed independently, without building a broadcast scene.

| | |
|---|---|
| **Multiple virtual cameras** | Create separate outputs with independent names, sources, resolutions and frame rates. |
| **Monitor, window & webcam capture** | Select a display, follow a specific application window or use a webcam as an input. |
| **Visual source browser** | Identify displays by name, resolution and primary status. Browse window thumbnails and explicitly activate webcam previews. |
| **Window Follow** | Keep a selected window through title changes and document or tab switches. Re-select it after closure or controller restart. |
| **Local preview & output visibility** | Check a draft source locally before sharing. Hide the viewfinder feed while the virtual camera remains running. |
| **Adaptive quality** | Probe output cost at startup or disable adaptation to request a fixed mode. |
| **Camera Bank** | Drag to reorder, manage independent camera states, view logs and reload settings through Actions. |
| **Native Windows architecture** | C++20, Media Foundation, portable distribution, tray operation and no managed runtime requirement. |

## Explore the studio

### Choose a source

<div align="center">
<img src="docs/screenshots/v1.2.0-website-demo/fyxcams-v1.2.0-browse-demo.png" width="610" alt="Source browser with named display tiles, a portrait display, illustrative window thumbnails and collapsed webcam sources">
</div>

Monitor tiles identify the display and its resolution. Hover over window cards for a larger preview. Webcam devices stay unopened until you explicitly activate a tile; click again to select it.

### Follow a window or match its title

<img src="docs/screenshots/v1.2.0-website-demo/fyxcams-v1.2.0-window-demo.png" width="1100" alt="Studio configured for a window title rule and a separate 1280 by 720, 30 FPS output">

- **Browse** follows a particular window through renames. The whole window can be shared, including newly opened tabs and documents.
- **Typing a window title** creates a case-insensitive rule. One exact match wins; otherwise a single partial match is required. The rule must remain valid while sharing.
- If a followed window closes or the controller restarts, select it again in Browse. FyXcams does not silently bind to another window.

### Check the output

<div align="center">
<img src="docs/screenshots/v1.2.0-website-demo/fyxcams-v1.2.0-window-output-details.png" width="526" alt="Output details dialog with configured camera name, window title rule explanation and Manage cameras shortcut">
</div>

**Output details** provides the configured device name and receiver-check guidance. When live, it also shows the requested and active formats and the startup quality decision. Copy the name or open **Manage cameras** to check moving content, then repeat in your intended receiving app.

> [!NOTE]
> LIVE indicates local camera production. It does not guarantee that a particular receiving app can open the camera, negotiate your requested format or sustain its frame rate.

## Quick start

### Requirements

- Windows 11 x64 (build 22000 or newer).
- Administrator access for one-time Media Foundation camera registration.
- Windows capture and camera permissions for the selected source.

1. [Download the v1.2.1 portable ZIP](https://github.com/Defients/FyxCams/releases/download/v1.2.1/FyXcams-v1.2.1-Portable-win-x64.zip) and extract it into a permanent local folder outside cloud-sync services.
2. Open `FyXcams.Controller.exe`. Choose **Camera setup** from the title-bar menu when registration is needed (see below).
3. Select **New cam** → **Browse**, then choose your source.
4. Name the virtual camera, configure its width, height and FPS, and select **Start preview**.
5. Select **Start camera** when ready to share. Wait for **LIVE**.
6. Open **Output details**, copy the name and select that device in your receiving app. Check that the feed updates.

Windows appends **(Windows Virtual Camera)** to the registered device name. Closing the main window keeps FyXcams running in the tray. Select **Exit** to stop its cameras. Press **F1** for discovery help.

## Setup & updates

Choose Standard or Portable registration through **Camera setup**. Alternatively, open an administrator terminal in the extracted folder and run the corresponding command:

| Setup | Command | Behavior |
|---|---|---|
| **Standard** | `FyXcams.Install.exe --install` | Copies the Media Foundation source DLL into Program Files and registers it machine-wide. |
| **Portable** | `FyXcams.Install.exe --in-place` | Registers the DLL in its current folder without copying it to Program Files. |

Daily use does not require elevation. With portable mode, keep the binaries together and do not move or delete the registered folder before unregistering it.

Create an optional desktop shortcut by running **Create desktop shortcut.cmd**. Drag or copy the resulting **FyXcams.lnk** to your desktop. Regenerate the shortcut after relocating the app.

### Updating from an older version

1. Stop all FyXcams cameras and exit the controller and any receiving apps using the cameras.
2. Keep a backup of the previous binaries and your configuration folder.
3. Extract the new ZIP into a separate local folder. Re-run Camera setup using the new release's installer and your preferred registration mode.
4. Re-select old saved window targets in Browse, then verify output in your receiving app.

Configurations and logs live under `%LOCALAPPDATA%\FyxCam` and are separate from the portable binaries. The legacy internal folder spelling is retained for compatibility.

### Unregistering

Run as administrator from the registered release:

```powershell
.\FyXcams.Install.exe --uninstall
```

Then remove the portable folder if desired. Unregister before moving it to avoid leaving Windows pointing to a missing DLL.

## Compatibility

FyXcams targets Windows 11 Media Foundation virtual cameras. Compatibility varies by consumer. Windows 10 DirectShow fallback is not implemented.

| Situation | What to expect |
|---|---|
| Camera missing in a receiver | Confirm Camera setup, camera permissions and LIVE status. Refresh Discord with Ctrl+R or reopen the receiving app. |
| Different source and output aspect ratios | Output stretches to the configured dimensions. Select **Use source size** to avoid distortion. |
| Minimized, protected or exclusive-fullscreen content | Windows may block capture or return stale or blank frames. |
| Source loss or restart | A followed window requires explicit re-selection; a title rule must remain valid. |
| Adaptive quality | Runs at startup only. Restart to probe again. |
| Static content | Windows Graphics Capture can deliver frames only when pixels change. Displayed output FPS is not a measured receiver frame rate. |

> [!IMPORTANT]
> Capturing a window shares its visible contents. Other software with access to the virtual camera can consume its feed, and a receiver may retain a final frame. Hide feed only hides the local viewfinder; use Stop camera to end sharing.

The v1.2.0 release passed automated Debug and Release tests and the 50-handoff window-identity stress test. The qualification runner returned a Windows Graphics Capture access error and had an older registered media-source DLL. Full receiver compatibility, adaptive output delivery and a 30-minute dual-camera soak remain unverified for this build. See [qualification and rollback](docs/fidelitrix.md) and [known limitations](docs/limitations.md).

## Build from source

Install Visual Studio Build Tools with an x64 MSVC C++ toolchain, Windows SDK 10.0.22000 or newer, CMake 3.24+ and Ninja. The project is Windows-only C++20; the build script locates bundled tooling when necessary.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Configuration Release
```

The script configures the Ninja build, compiles the application and runs CTest. The default output is `build\`.

Package the Release build into a portable directory, ZIP and checksum:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\package-portable.ps1 -Zip
```

The default destination is `dist\FyXcams-Portable\`. Use `-OutputDir` to select a fresh directory; the script preserves existing packages.

<details>
<summary>Manual build, smoke tests and command-line capture</summary>

From an x64 Native Tools Command Prompt:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Validate a fixture without creating a camera in your own Camera Bank:

```powershell
.\build\FyXcams.Controller.exe --instance demo --validate-config --config-file .\tests\fid-demo.json
.\build\FyXcams.Capture.exe --instance demo --smoke-test --config-file .\tests\fid-demo.json
.\build\FyXcams.Install.exe --help
```

Optional command-line camera operation after registration:

```powershell
.\FyXcams.Capture.exe --instance demo --camera --monitor 0
.\FyXcams.Capture.exe --instance demo --camera --window "Zoom"
.\FyXcams.Capture.exe --instance demo --camera --webcam "Logi"
```

Use `--help` for supported flags, including output dimensions, FPS, adaptation and run duration.

</details>

## Architecture

Independent capture processes publish frames through a versioned, file-backed memory-mapped transport. A registered Media Foundation source serves the frames to Windows camera consumers through Frame Server.

| Component | Responsibility |
|---|---|
| `FyXcams.Controller.exe` | Camera Bank, source browser, preview, settings and process management |
| `FyXcams.Capture.exe` | Capture producer, virtual camera registration and frame publication |
| `FyXcams.MFSource.dll` | Media Foundation source loaded by Windows Frame Server |
| `FyXcams.Install.exe` | Elevated machine-wide registration and removal |

Instance configuration and logs reside under `%LOCALAPPDATA%\FyxCam\instances\<id>\`, with frame transport under `%PROGRAMDATA%\FyxCam\transport`. Other processes with sufficient local access may be able to read the transport.

### Documentation

[Architecture](docs/architecture.md) · [Configuration schema](docs/config-schema.md) · [Known limitations](docs/limitations.md) · [INTEN](docs/inten.md) · [Qualification & rollback](docs/fidelitrix.md) · [Signal Integrity patch notes](docs/FYX-SIGNAL-INTEGRITY-PATCH-NOTES.md)

---

<div align="center">

**FYX // INTEN II**

Defiance by design. Nothing without intent.

*Built by Ðeffy Pyah Urz.*

</div>

