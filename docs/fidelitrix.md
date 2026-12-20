# FyXcams v1.2.0 qualification

**FyXcams 1.2.0 for Windows 11 x64.** The camera-bank scrollbar passed an interactive retest on rc.7. Version metadata and packaging changed for the final build. Receiver qualification remains incomplete.

- Portable ZIP SHA-256 is 473b511d30267f73c7441022550e33adf58dc811c4708dffd2c03a2427676d0d.
- Clean Debug and Release passed 6/6 tests each. All four extracted binaries matched the Release build and passed version checks. Controller validation and capture configuration smoke checks passed with the demo fixture. The release window stress test passed 50 handoffs.
- Synthetic Windows Graphics Capture failed with 0x80070005 on this runner. The registered DLL hash differs from the packaged DLL. No registration change was made. The matching loaded module, receiver applications, adaptive delivery, 30-minute dual-camera soak and lifecycle rollback still need isolated Windows testing.

## Reproduce

Use the checked-out working tree with untracked product sources intact. Build with scripts/build.ps1 in separate Debug and Release directories. Run both builds twice. On the qualification host, MSVC C1902 prevented normal PDB generation. Process-local _CL_=/Z7 and _LINK_=/DEBUG:NONE /INCREMENTAL:NO allowed the normal Ninja script to complete without a debug database. Do not change global tool settings. Normal build defaults are unchanged.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1 -Configuration Debug -BuildDir build\fid-debug
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1 -Configuration Release -BuildDir build\fid-release
.\build\fid-release\FyXcams.WindowTests.exe --stress 50
.\build\fid-release\FyXcams.ReceiverProbe.exe
```

Both executable smoke checks take an existing JSON fixture using --config-file with --validate-config or --smoke-test. The tests never create a demo in the user's bank. The studio test compiles the editor with its path resolver replaced by a private temporary root. It does not start a live camera. The shortcut test runs a copy of Controller in a Unicode directory. The window fixture uses a separate process and creates temporary test windows. Stress exercises suspended children and lifetime checks without opening any camera.

### Real frames and private receiver lab

In an authorized, interactive test desktop run the following separately from CTest. Grant only the permissions required for the controlled lab. Never run the interactive suite on personal content. Stop on any wrong marker.

1. Run `FyXcams.WindowTests.exe --wgc 3`. This requires WGC on a synthetic top-level window and checks the center color and two changing phases at the left edge after handoff. Repeat with 30 after a successful run. Compare to an unmodified build under identical policy. Run a disposable Notepad trial, then close and replace the target between preview and Start. Test loss, static content and maximum age separately.
2. Register only on an authorized disposable test machine. Check which DLL is loaded. Try standard and portable setups separately. Use the final extracted folder and a fresh profile. Start `FyXcams.WindowTests.exe --host` to create A (red) and B (blue). Select each explicitly in Browse. Name the virtual outputs FID-A and FID-B. Avoid real screen sources. Close a fixture window to end the host.
3. Run `FyXcams.ReceiverProbe.exe A 1280 720 30` or the B equivalent in separate terminals. Use an external timeout of 45 seconds since a driver may block a sample read. The probe accepts only exact fixture names plus the Windows virtual camera suffix. It uses an independent MF source reader, checks the requested native type and reads tightly packed NV12 for 30 seconds. No input device opens in enumeration-only mode. Reject ambiguous names or unsupported layouts. A rejected mode or no matching fixture is not a content pass.
4. Repeat at 1920 × 1080 / 60 and 1280 × 1440 / 60, adaptive on/off, recording requested and actual modes. Require 55 or more changes, no gap above 2 seconds, first correct sample within 5 seconds and zero wrong markers. Measure confirmed loss to neutral/end within 1 second and closure to neutral/end within 3 seconds. Document client-held samples independently.
5. Check both Manage cameras pages, OBS in a disposable profile and Discord desktop or Chrome local WebRTC. Run three open/update/close cycles per client with five observer challenges each. Include hidden local feed, receiver first, cold start, two independent clients with A/B, one camera stopped, same device in two clients and device switching. Investigate Windows Camera by correlated identity. Check Teams/Zoom separately if available. Do not join a call or modify an existing profile.
6. Compare moving and static workloads with matched modes, three paired 120-second trials and a 30-minute dual-camera soak. Record real startup, sample intervals, memory, CPU/GPU and handle trends after warmup. Measure preview geometry using corner marks and a circle. Walk through keyboard, large text, high contrast, Narrator, six display states and mixed-DPI transitions with a first-time operator.

## Rollback

Stop the test producers and clients. Retain the previous registered DLL and folder until registration is restored. Use the installer for authorized machine-wide changes only. Restore the previous complete matching set in its original setup mode and verify device delivery. Never downgrade against a running producer. Restore the backed-up camera bank, order and guide preference with all apps stopped. A sibling config.json.before-follow.* is only a migration backup for a legacy handle. Review and explicitly reselect window sources before starting any older build. Do not rely on an old reader to honor new exact-webcam constraints.

For a source rollback, compare the pre-task snapshot with current edits and reverse only FIDELITRIX changes. Do not reset the dirty checkout or touch parallel website work. Keep the rejected shortcut build out of distribution.
