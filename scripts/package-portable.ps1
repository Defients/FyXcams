# Packages the FyXcams portable distribution into a single folder.
# The folder is self-contained (static MSVC runtime, no dependencies).
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File scripts\package-portable.ps1 [-OutputDir <new folder>] [-Zip]
#
# After packaging, register the media source once per machine (elevated):
#   FyXcams.Install.exe --in-place
# See README.md "Portable mode" for the rules that apply.

param(
    [string]$OutputDir = (Join-Path $PSScriptRoot "..\dist\FyXcams-Portable"),
    [string]$BuildDir = (Join-Path $PSScriptRoot "..\build"),
    [switch]$Zip
)

$ErrorActionPreference = "Stop"
$buildDirectory = (Resolve-Path -LiteralPath $BuildDir).Path
$cache = Join-Path $buildDirectory 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cache -PathType Leaf) -or
    -not (Select-String -LiteralPath $cache -Pattern '^CMAKE_BUILD_TYPE:STRING=Release$' -Quiet)) {
    throw "Build the Release configuration before packaging: $buildDirectory"
}

$required = @(
    "FyXcams.Controller.exe",
    "FyXcams.Capture.exe",
    "FyXcams.Install.exe",
    "FyXcams.MFSource.dll"
)

foreach ($file in $required) {
    if (-not (Test-Path -LiteralPath (Join-Path $buildDirectory $file) -PathType Leaf)) {
        Write-Error "missing build artifact: $file - build first (scripts\build.ps1 -Configuration Release)"
        exit 1
    }
    $bytes = [IO.File]::ReadAllBytes((Join-Path $buildDirectory $file))
    foreach ($encoding in @([Text.Encoding]::UTF8, [Text.Encoding]::Unicode)) {
        $text = $encoding.GetString($bytes)
        if ($text -match '(?i)[A-Z]:[\\/](Users|Documents and Settings)[\\/]' -or
            $text.IndexOf($env:USERPROFILE,[StringComparison]::OrdinalIgnoreCase) -ge 0) {
            throw "Local profile path found in $file. Rebuild without source location metadata."
        }
    }
}

$OutputDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDir)
$zipPath = "$OutputDir.zip"
$hashPath = "$zipPath.sha256"
if ((Test-Path -LiteralPath $OutputDir) -or ($Zip -and ((Test-Path -LiteralPath $zipPath) -or (Test-Path -LiteralPath $hashPath)))) {
    throw "The destination exists. Choose a fresh -OutputDir to keep earlier packages intact: $OutputDir"
}
New-Item -ItemType Directory -Path $OutputDir | Out-Null

foreach ($file in $required) {
    Copy-Item -LiteralPath (Join-Path $buildDirectory $file) -Destination (Join-Path $OutputDir $file)
}

$shortcutCreator = @'
@echo off
setlocal
"%~dp0FyXcams.Controller.exe" --create-shortcut
if errorlevel 1 (
    echo Could not create the FyXcams shortcut.
    pause
    exit /b 1
)
'@
Set-Content -LiteralPath (Join-Path $OutputDir "Create desktop shortcut.cmd") -Value $shortcutCreator -Encoding ASCII

$quickstart = @"
FyXcams portable quickstart
============================
Version 1.2.1 | Windows x64
Windows 11 x64 (build 22000 or later).

ONE-TIME SETUP (per machine, requires administrator):

    1. Open an administrator terminal in this folder
    2. Run:  FyXcams.Install.exe --in-place

    This registers the virtual camera driver component WHERE IT SITS -
    nothing is copied anywhere else. Do not move or delete this folder
    afterwards without first running:  FyXcams.Install.exe --uninstall

    Keep this folder OUT of cloud-synced directories (OneDrive/Dropbox):
    files-on-demand can evict the DLL and break the camera.

DAILY USE:

    Optional desktop shortcut: after extracting the ZIP to its permanent
    folder, double-click "Create desktop shortcut.cmd". It creates
    "FyXcams.lnk" beside the controller. Drag or copy the shortcut to the
    desktop and leave the application files together in their folder.
    If you relocate the application, run the shortcut creator again.

    Open the FyXcams shortcut or run FyXcams.Controller.exe
      - "New cam" to create a camera
      - drag Camera Bank entries or use Actions to reorder
      - Browse for a display or choose a single window to follow.
        Changes of title, documents and tabs stay on camera. Choose again
        after closure or a controller restart. Typing creates a title rule.
      - Cancel Browse to return to a verified preview. For webcams,
        choose Start preview again to authorize reopening the device.
      - Click a webcam tile to activate it, then click again to choose it.
        Windows may request camera access. Preview is local.
      - Set width, height, 1-120 FPS and device name. A different output
        aspect ratio stretches the source. Adaptive runs once at startup.
      - Start preview to check framing. This does not start a camera.
      - Start camera validates and saves your settings
      - when the viewfinder reports LIVE, select your named camera in the
        consuming app (Windows adds the "Windows Virtual Camera" suffix)

    Output details shows the launched name and format. Copy the name or
    open Manage cameras and check moving content. Repeat in the app you
    intend to use. LIVE alone cannot verify that app. Hide feed only hides
    local viewing. Press F1 in the editor for discovery help.

    If a new camera is missing in Discord, press Ctrl+R in Discord to
    refresh it. If needed, quit and reopen the app using the camera.
    The info button beside Signal routing shows this tip in FyXcams.

    Closing the window keeps FyXcams running in the system tray.
    "Exit" in the tray menu or "Exit FyXcams" in the title-bar system
    menu stops everything.

COMMAND LINE (optional):

    FyXcams.Capture.exe --instance demo --camera --monitor 0
    FyXcams.Capture.exe --instance demo --camera --webcam "Logi"
    FyXcams.Capture.exe --help

UNINSTALL:

    FyXcams.Install.exe --uninstall   (administrator, removes registration)
    then delete this folder.

Per-user config and logs live under %LOCALAPPDATA%\FyxCam.
"@

Set-Content -LiteralPath (Join-Path $OutputDir "QUICKSTART.txt") -Value $quickstart -Encoding UTF8

if ($Zip) {
    $files = Get-ChildItem -LiteralPath $OutputDir -File
    Compress-Archive -LiteralPath $files.FullName -DestinationPath $zipPath
    $sha = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    Set-Content -LiteralPath $hashPath -Value "$sha  $(Split-Path -Leaf $zipPath)" -Encoding ASCII
    Write-Output "Archive: $zipPath"
    Write-Output "SHA-256: $sha"
}

Write-Output "portable package created: $OutputDir"
Get-ChildItem -LiteralPath $OutputDir | ForEach-Object { Write-Output ("  " + $_.Name + "  (" + [math]::Round($_.Length/1KB) + " KB)") }
