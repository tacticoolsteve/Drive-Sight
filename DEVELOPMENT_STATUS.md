# Drive-Sight Development Status

Last updated: 2026-12-15
Version: 0.1.0
Release: [GitHub release v0.1.0](https://github.com/tacticoolsteve/Drive-Sight/releases/tag/v0.1.0)
Current phase: Phase 1 foundation largely complete; Phase 2 head-tracking
pipeline partially delivered. The Linux headless build/tests pass, and the
Windows x64 workflow builds, tests, and packages the app on a GitHub-hosted
runner. Physical webcam, real-display/GPU, and in-game validation are still
outstanding.

## Implemented features

- C++20 core (`drivesight_core`, no Qt/OpenCV): canonical pose types, rotation
  conversion, SO(3) neutral calibration, monotone cubic response curves, One
  Euro smoothing, per-axis shaping (enable, deadzone, invert, sensitivity,
  limit, curve), confidence decay, loss hold, smooth reacquisition, OpenTrack
  UDP serialization, FreeTrack 2.0 serialization.
- Vision library (`drivesight_vision`): camera capture (V4L2 on Linux,
  MSMF/DirectShow on Windows, AVFoundation on macOS), device enumeration
  (Linux sysfs, Windows Media Foundation, index fallback), resolution/FPS
  requests, negotiated format reporting, reconnect loop; YuNet 2023mar face
  detection; six-DoF solvePnP head pose solver; asynchronous tracking engine
  with newest-frame-wins processing, preview overlay, recenter, live metrics,
  optional OpenTrack UDP output.
- Qt Quick app (`DriveSight.exe`): ten navigation sections; working controls for
  start/stop, camera refresh/selection, resolution/FPS, neutral calibration,
  head smoothing/sensitivity/deadzone/inversion, recenter, preview
  landmarks/mirror, output protocol/port, persisted QSettings; live 3D
  orientation canvas; six-axis readouts; diagnostics; explicit unavailable
  notices for Eye Tracking, Response Curves, and Game Profiles.
- Windows desktop packaging: application icon and version resource, GUI entry
  point, portable ZIP, Inno Setup installer, and a GitHub Actions Windows
  release workflow.
- Diagnostic tool `drive_sight_udp_receiver`.
- Tests: `drive_sight_core_tests` (8 checks) and `drive_sight_vision_tests`
  (synthetic PnP and static-image YuNet/PnP).
- Model assets, licenses, test portrait attribution, interface screenshots,
  and all required project documentation plus `THIRD_PARTY_NOTICES.md`.

## Verified working

| Item | Evidence |
|---|---|
| Linux release build of core, vision, app, tools, tests | `cmake --build build-app --parallel 2` exited 0; no compiler warnings/errors in build log |
| Linux core tests | 2/2 ctest targets pass; core checks: rotation round-trip, response curve, One Euro filter, axis shaping, neutral calibration, tracking loss recovery, OpenTrack serialization, FreeTrack serialization |
| Linux vision tests | Synthetic PnP recovers known pose; YuNet detects the static test portrait and solvePnP returns a valid pose |
| OpenTrack UDP byte serialization | Covered by core test; diagnostic receiver decoded an independently sent 48-byte packet and printed `x=12.500 y=-3.250 z=4.750 yaw=15.000 pitch=-5.000 roll=2.500` |
| Linux QML interface loading | `DriveSight --smoke-test` exited 0 for every page index 0–9 in offscreen/software mode |
| Linux layout rendering | Offscreen screenshots inspected for all ten pages; main panels, controls, canvas, and unavailable-state messages render |
| Windows x64 build | `.github/workflows/windows-release.yml` on a GitHub-hosted `windows-latest` runner (`windows-2025-vs2026` image): CMake configure with Ninja + MSVC 19.52 (VS 18 Enterprise), Qt 6.8.3 `msvc2022_64`, official OpenCV 4.12.0 `vc16` package; `DriveSight.exe`, receiver, app and tests built |
| Windows automated tests | `ctest` 2/2 targets passed: `drive_sight_core_tests` 0.02 s, `drive_sight_vision_tests` 0.27 s |
| Windows packaging checks | Staged portable startup + full-size screenshot (offscreen platform, Windows system fonts via `QT_QPA_FONTDIR`), UDP receiver `--help`, ZIP creation/extraction/startup, Inno Setup compile, silent install, installed-app startup, silent uninstall, and checksum generation all passed |
| Release artifact integrity | Downloaded workflow artifacts checked: ZIP and Setup.exe match `SHA256SUMS.txt`, and the ZIP has the expected top-level `DriveSight-0.1.0-win64` folder, exes, Qt/OpenCV DLLs, model, licenses, and docs. The Windows screenshot was inspected and shows the full 1480x920 layout with real text. The published release is rebuilt by the publishing run, so use its attached `SHA256SUMS.txt` for final hashes. |

### Static-image vision result

`drive_sight_vision_tests` on `assets/testdata/portrait.jpg` (960x1307):

```text
Face score=0.900739 box=(387.099,273.151 373.408x513.295)
Solved raw pose: yaw=-6.55485 pitch=-2.65205 roll=1.44103
confidence=0.543802 reprojection=7.92544 px
Enumerated cameras: 0
All vision checks passed
```

This is a single static photograph, not a live webcam measurement. It verifies
the inference and pose-solving pipeline executes, not accuracy across people,
lighting, glasses, or motion.

## Unverified features and environment limits

- **Live webcam capture and tracking:** no `/dev/video*` or physical camera in
  the Linux container or on the Windows runner. Capture, reconnect, live
  metrics, live preview, and live calibration have not been exercised with
  hardware.
- **Windows camera path:** Media Foundation enumeration, MSMF/DirectShow capture,
  and WinSock UDP now compile and link on Windows, but they have not been run
  against a physical webcam or live OpenTrack receiver.
- **Real-world pose accuracy/stability:** untested with a driver, seating
  distance, glasses, or varying lighting. The generic 5-point face model and
  fixed 60° FOV camera assumption are approximations.
- **OpenTrack UDP end-to-end from the app:** receiver works against a synthetic
  packet; live samples from the engine and OpenTrack ingestion are untested.
- **Real display/GPU rendering:** Linux and Windows checks used Qt offscreen
  software rendering (the Windows staged check sets `QT_QPA_FONTDIR` to the
  system Fonts folder so the screenshot has real text). The installer was also
  silently installed and uninstalled on the Windows runner. No physical
  interactive desktop session, real GPU acceleration, or multi-monitor/high-DPI
  check was done.
- **In-game compatibility:** none tested. See `COMPATIBILITY.md`; all rows are
  unverified and no game-side adapter beyond generic OpenTrack UDP exists.
- **Not implemented:** eye/gaze tracking, combined mode, curve editor UI, game
  profiles, FreeTrack shared-memory writer, TrackIR NPClient, global hotkeys,
  controller support, camera exposure/brightness/contrast controls.
- **Project license:** no overall license for Drive-Sight's own source code has
  been selected. Third-party notices and license texts are bundled.

## Known bugs and limitations

- No known crash or failing automated test in the verified paths above.
- The Windows installer is not code-signed, so Windows SmartScreen may warn on
  first launch. Verify the attached `SHA256SUMS.txt` hash.
- The portable ZIP and installer bundle the MSVC runtime used by the build
  (MSVC 14.52 / `Microsoft.VC145.CRT` in the 0.1.0 CI run). The installer
  requires Windows 10 or 11 x64.
- Camera reconnect state logic was tightened so the capture thread clears
  `cameraConnected` on every failed read and the processor reads an atomic
  capture-health flag; it still has not been tested by unplugging hardware.
- Pose output uses a generic face geometry and fixed FOV; expected accuracy and
  axis sign behavior beyond the static portrait are not validated.
- UI pages for future features are informational only by design. Do not add
  fake controls there.

## Technical decisions

- YuNet 2023mar (MIT) + OpenCV `solvePnP` with five landmarks for the first
  genuine 6-DoF solver. Chosen for clean licensing and direct OpenCV support;
  accuracy is lower than dense-landmark models and iris data is unavailable.
- OpenCV DNN CPU backend first; no mandatory NVIDIA dependency. ONNX Runtime /
  DirectML are future options, not integrated.
- Qt 6 Quick with Controls Basic style and QML `Canvas` for the head wireframe;
  avoids GPL-only Qt modules and keeps Qt under LGPLv3 dynamic linking.
- Capture and processing threads communicate through one pending-frame slot;
  newest frame wins and overwritten frames are reported as dropped.
- OpenTrack UDP uses the documented 48-byte layout; FreeTrack 2.0 uses the
  108-byte `FT_SharedMem` layout with yaw/roll sign changes. No DLL injection,
  game memory access, or anti-cheat bypass.
- All settings stored locally via QSettings. No telemetry, accounts, cloud
  processing, or recording.
- Windows packages are built with CMake + Ninja in the MSVC developer
  environment, Qt deployment via `windeployqt`, and Inno Setup for the
  installer.

## Dependency versions

- Linux verified build: GCC 13.3.0, CMake 4.5.1 (pip), Ninja 1.13.2, Qt 6.8.3,
  OpenCV 4.12.0 (static build of core/imgproc/imgcodecs/calib3d/objdetect/dnn/videoio),
  Ubuntu 24.04.5 x86_64.
- Windows CI verified build (GitHub-hosted `windows-latest`, image
  `windows-2025-vs2026`): Visual Studio 2026 Enterprise, MSVC 19.52.37029
  (toolset 14.52.37025), runner CMake + Ninja, Qt 6.8.3 `win64_msvc2022_64`
  via `jurplel/install-qt-action@v4`, official OpenCV 4.12.0 Windows package
  (`vc16` binaries at `opencv/build/x64/vc16/lib`), 7-Zip and Inno Setup 6 via
  Chocolatey. Hosted runner images change over time; the exact 0.1.0 versions
  are in the Actions run log.
- YuNet model `face_detection_yunet_2023mar.onnx`, SHA-256
  `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4`.
- Planned/not installed: ONNX Runtime, DirectML, SimConnect SDK. See
  `THIRD_PARTY_NOTICES.md` for licenses.

## Build instructions

Full instructions, container-specific paths, environment variables, smoke-test
and `DRIVESIGHT_SMOKE_*` hooks, troubleshooting, and the manual validation
procedure are in `DEVELOPMENT.md`. In short:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/DriveSight
```

In this container the working tree is `build-app`, configured with local
`.tools/Qt/6.8.3/gcc_64` and `.tools/opencv`; `.tools` and `build*` are ignored.
On Windows, run from an x64 MSVC developer prompt and pass
`-DOpenCV_DIR=C:/opencv/build/x64/vc16/lib` plus your Qt prefix.

## Test results (2026-12-15)

- Linux build: exit 0; no warnings/errors in `build-app` log.
- `ctest --test-dir build-app --output-on-failure`: 2/2 passed, 0.13 s.
- Linux core checks: 8/8 passed (listed above).
- Linux vision checks: all passed; static result above; camera enumeration
  returned 0 devices.
- UDP receiver: independent 48-byte packet decoded correctly and reported
  `Received 1 packet(s), 48 byte(s)`.
- Linux QML smoke test: exit 0 on pages 0, 1, 2, 3, 4, 5, 6, 7, 8, 9.
- Windows Release workflow (manual dispatch): build, `ctest` 2/2, staged
  portable smoke test + screenshot, ZIP extraction + smoke test, Inno Setup
  build, silent install, installed smoke test, uninstall, and checksums passed.
  Artifacts downloaded and checked locally for expected files and matching
  SHA-256 hashes.
- Not run: physical webcam session, Windows Media Foundation webcam test, live
  OpenTrack session, real GPU/display session, in-game tests, long-duration
  soak.

## Outstanding tasks and exact next steps

1. **Windows hardware validation.** The Windows build and packaging are
   verified; hardware capture is not. Connect a webcam on a physical Windows
   machine and follow `DEVELOPMENT.md` "Live webcam validation": confirm Media
   Foundation enumeration, MSMF/DirectShow capture, 720p/1080p and 30/60 FPS
   negotiation, reconnect after unplug, live preview/landmarks, calibration, and
   OpenTrack UDP output. Record real FPS, latency, dropped frames, and
   reconnect results here.
2. **Live pose verification.** With the webcam, confirm canonical axis signs
   and calibration behavior, then improve the face model or move to dense
   landmarks with a verified license. Add per-camera intrinsic calibration and
   a FOV/intrinsics settings path. Keep PnP unit tests updated.
3. **Output and profile foundation.** Implement the Windows FreeTrack shared
   memory writer plus receiver/diagnostic checks; add persistent game profile
   schema with import/export and tests; connect the existing `ResponseCurve`
   core to a graphical editor. Decide NPClient compatibility only after legal
   review; do not ship proprietary binaries.
4. **Complete Phase 1/2 UX gaps.** Add camera driver controls where OpenCV
   exposes them; test edge cases (device busy, 1080p60 failure, permission
   denial); add calibration validation states for quality; run a real-display
   GPU smoke check.
5. **Phase 4 eye tracking.** Select a clean-licensed iris/gaze approach, add
   eye landmark extraction and confidence/blink states, build guided multi-point
   calibration and head compensation, then implement eye-only and combined
   modes with independent shaping/blending and dedicated tests. Do not reuse
   head pose as gaze.
6. **Phase 3 in-game verification.** Validate one target title at a time through
   its actual supported protocol; update `COMPATIBILITY.md` with game version,
   settings, axes, and limitations only after testing.
7. **Licensing and release hardening.** Choose the project source license;
   consider code-signing the installer and adding reproducible-build checks for
   future releases.
