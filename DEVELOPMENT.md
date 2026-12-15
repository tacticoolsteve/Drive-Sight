# Drive-Sight Development Guide

## Verified toolchain and dependencies

The historical 0.1.0 build and tests were run on Ubuntu 24.04.5 (Linux x86_64) with:

| Tool / library | Version used | Source / license | Notes |
|---|---|---|---|
| GCC | 13.3.0 (Ubuntu) | GPLv3 with runtime exception | C++20 compiler |
| CMake | 4.5.1 (pip package) | BSD-3-Clause | Project requires >= 3.24 |
| Ninja | 1.13.2 (pip package) | Apache-2.0 | Build generator |
| Qt | 6.8.3 (`gcc_64`) | LGPLv3 (commercial alternative) | Installed with `aqtinstall`; Quick, QuickControls2, Qml, Gui |
| OpenCV | 4.12.0 source build | Apache-2.0 | Static libraries; modules core, imgproc, imgcodecs, calib3d, objdetect, dnn, videoio |
| YuNet model | `face_detection_yunet_2023mar.onnx` | MIT | Committed under `assets/models/`; SHA-256 `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4` |
| Test portrait | Wikimedia thumbnail, 960x1307 | CC BY 3.0, Pete Souza | `assets/testdata/portrait.jpg`; attribution in `assets/testdata/README.md` |

The Windows x64 release workflow was verified on a GitHub-hosted `windows-latest`
runner (`windows-2025-vs2026` image) with:

| Tool / library | Version used | Notes |
|---|---|---|
| Visual Studio | 2026 Enterprise | MSVC 19.52.37029, toolset 14.52.37025 |
| CMake / Ninja | Runner-provided | Ninja generator in x64 MSVC developer environment |
| Qt | 6.8.3 `win64_msvc2022_64` | Installed by `jurplel/install-qt-action@v4` |
| OpenCV | 4.12.0 official Windows package | `opencv-4.12.0-windows.exe`, `vc16` binaries |
| Packaging | 7-Zip, Inno Setup 6 | Installed through Chocolatey |

Planned but not integrated in 0.2.2: ONNX Runtime (research saw 1.32.0, MIT),
DirectML execution provider (Windows, separate Microsoft binary license), and
dense landmarks/eye models. Do not add them without checking license and
artifact terms. See `THIRD_PARTY_NOTICES.md`.

## Standard build

### Windows

Prerequisites: Visual Studio 2022 or newer (Desktop C++ workload), CMake 3.24+,
Ninja, Qt 6.8.x (MSVC 2022 64-bit) with Quick and QuickControls2, and the
official OpenCV 4.12.0 Windows package with `objdetect`, `dnn`, `videoio`,
`calib3d`, `imgproc`, and `imgcodecs`. The project does not hardcode machine
paths. Run these commands from an x64 MSVC developer prompt:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DOpenCV_DIR="C:/opencv/build/x64/vc16/lib"
cmake --build build
ctest --test-dir build --output-on-failure
.\build\DriveSight.exe
```

With Ninja, the app is `.\build\DriveSight.exe`. With a multi-config Visual
Studio generator it is `.\build\Release\DriveSight.exe`; pass `--config Release`
to `cmake --build` and `-C Release` to `ctest`.
The Windows build also compiles `src/app/windows_app.rc` (icon and version
information) and links Media Foundation (`mf`, `mfplat`, `mfreadwrite`,
`mfuuid`, `ole32`, `propsys`) plus WinSock (`ws2_32`).

If CMake cannot find a component, pass its directory explicitly, for example
`-DOpenCV_DIR=C:/opencv/build/x64/vc16/lib` or
`-DQt6_DIR=C:/Qt/6.8.3/msvc2022_64/lib/cmake/Qt6`. The Windows build compiles
and passes CTest on the CI runner, and the packaged app passes automated startup
checks. Media Foundation camera enumeration and MSMF capture still
need validation with a physical webcam; the runner has no camera.

### Linux

Prerequisites: CMake 3.24+, GCC 13+ or Clang with C++20, Qt 6.8+ development
packages with QML/QuickControls2 runtime modules, and OpenCV 4.x development
packages with the modules listed above. Ubuntu 24.04's distribution OpenCV is
older than the verified 4.12.0 build; use OpenCV 4.12+ if you need the exact
tested behavior.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/DriveSight
```

If Qt or OpenCV are in non-standard prefixes, add `-DCMAKE_PREFIX_PATH="<qt>;<opencv>"`
or the specific `Qt6_DIR` / `OpenCV_DIR` variables. On Linux, the app requests
V4L2 capture.

### This development container (not required for normal builds)

The sandbox had no Qt, OpenCV, or graphics development packages and no sudo.
All tools were placed in the ignored `.tools/` folder:

- `.tools/venv`: Python venv with `cmake`, `ninja`, `aqtinstall`.
- `.tools/Qt/6.8.3/gcc_64`: Qt installed by `aqtinstall`.
- `.tools/src/opencv-4.12.0`, `.tools/opencv-build`, `.tools/opencv`: static
  OpenCV build. `videoio` includes V4L2; FFmpeg/GStreamer/GUI were disabled.
- `.tools/sysroot`: runtime graphics/font libraries and dev headers extracted
  from Ubuntu `.deb` packages with `dpkg-deb -x`; `.tools/pkgconfig` holds an
  adjusted `xkbcommon.pc`.

The configure command used here (for reference only):

```bash
export PATH="$PWD/.tools/venv/bin:$PATH"
export PKG_CONFIG_PATH="$PWD/.tools/pkgconfig"
export LD_LIBRARY_PATH="$PWD/.tools/sysroot/usr/lib/x86_64-linux-gnu:$PWD/.tools/Qt/6.8.3/gcc_64/lib"
cmake -S . -B build-app -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DOpenCV_DIR="$PWD/.tools/opencv/lib/cmake/opencv4" \
  -DQt6_DIR="$PWD/.tools/Qt/6.8.3/gcc_64/lib/cmake/Qt6" \
  -DOPENGL_opengl_LIBRARY="$PWD/.tools/sysroot/usr/lib/x86_64-linux-gnu/libOpenGL.so" \
  -DOPENGL_glx_LIBRARY="$PWD/.tools/sysroot/usr/lib/x86_64-linux-gnu/libGLX.so" \
  -DOPENGL_INCLUDE_DIR="$PWD/.tools/sysroot/usr/include" \
  -DOPENGL_GLX_INCLUDE_DIR="$PWD/.tools/sysroot/usr/include" \
  -DDRIVESIGHT_BUILD_APPS=ON -DDRIVESIGHT_BUILD_TESTS=ON
cmake --build build-app --parallel 2
```

Runtime for QML smoke tests in this container also needs
`QT_PLUGIN_PATH="$PWD/.tools/Qt/6.8.3/gcc_64/plugins"`,
`QML_IMPORT_PATH` / `QML2_IMPORT_PATH` pointing to
`.tools/Qt/6.8.3/gcc_64/qml`, `QT_QPA_PLATFORM=offscreen`,
`QT_QUICK_BACKEND=software`, `FONTCONFIG_FILE="$PWD/.tools/fonts.conf"`, and
the `LD_LIBRARY_PATH` above. Normal Windows installations do not need these.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

- `drive_sight_core_tests`: rotation round-trip and canonical signs, response
  curve editing/limits/monotonicity, One Euro behavior, axis shaping,
  SO(3) neutral calibration, loss hold/reacquire ramp, OpenTrack UDP byte
  layout, and FreeTrack 2.0 byte layout/offsets.
- `drive_sight_vision_tests <model> <portrait>`: synthetic 5-point PnP pose
  recovery with known geometry; YuNet detection and PnP on the static CC BY
  portrait; camera enumeration does not throw; missing model path throws.

The vision test passing does **not** verify a webcam, live FPS, calibration UX,
or game compatibility. Keep that distinction in every status report.

### QML smoke test

`DriveSight --smoke-test` sets the offscreen platform and software renderer
when `QT_QPA_PLATFORM` is not set, loads `Main.qml`, waits, and exits. It fails
with a nonzero exit code if the QML root fails to load. On Windows CI the
staged-package check sets `QT_QPA_FONTDIR=%SystemRoot%\Fonts` while using the
offscreen platform so the screenshot renders with real Windows fonts and keeps
the full 1480x920 window size; the ZIP and installer checks use offscreen mode
without needing the font directory.

Optional developer-only screenshot hook:

```bash
DRIVESIGHT_SMOKE_SCREENSHOT=/tmp/drive-sight.png \
DRIVESIGHT_SMOKE_PAGE=0 \
./build/DriveSight --smoke-test
```

`DRIVESIGHT_SMOKE_PAGE` selects the page index (0 Dashboard, 1 Head Tracking,
2 Eye Tracking, 3 Calibration, 4 Response Curves, 5 Game Profiles, 6 Camera,
7 Settings, 8 Diagnostics, 9 Hotkeys). It works in offscreen mode with
`QQuickWindow::grabWindow()`.

## Diagnostic UDP receiver

```bash
./build/drive_sight_udp_receiver --bind 127.0.0.1 --port 4242 --count 10 --timeout 5
```

Options: `--count 0` runs until interrupted; `--timeout` is the idle timeout in
seconds after the last packet. Each 48-byte packet is decoded as little-endian
float64 values: `x, y, z` in centimetres, then `yaw, pitch, roll` in degrees.
Packets of other sizes are ignored and reported. Exit status is nonzero if the
requested count was not received.

The receiver was validated independently with a Python UDP sender: it printed
`x=12.500 y=-3.250 z=4.750 yaw=15.000 pitch=-5.000 roll=2.500` for the exact
48-byte packet. End-to-end app-to-receiver output still requires a live camera.

## Windows release packaging

`.github/workflows/windows-release.yml` builds the Windows x64 release on a
GitHub-hosted `windows-latest` runner. It is started manually with
`workflow_dispatch` (it does not run on push):

1. Installs Qt 6.8.3 (`win64_msvc2022_64`) and downloads the official OpenCV
   4.12.0 Windows package.
2. Loads the MSVC developer environment through `vswhere` / `VsDevCmd.bat`
   (Visual Studio 2022 if installed, otherwise the newest Visual Studio C++
   toolchain such as 2026), configures with Ninja, builds, and runs `ctest`
   (core and vision tests).
3. Stages `DriveSight.exe`, `drive_sight_udp_receiver.exe`, OpenCV DLLs, Qt
   runtime/QML modules via `windeployqt` (including `qwindows`), MSVC runtime
   DLLs, model assets, licenses, and docs. Copies the offscreen
   `qoffscreen` plugin for the later startup checks.
4. Runs a startup check of the staged app in offscreen mode with
   `QT_QPA_FONTDIR=%SystemRoot%\Fonts` and the Qt software renderer
   (`DRIVESIGHT_SMOKE_SCREENSHOT` captures the release screenshot), creates
   `Drive-Sight-0.2.2-Windows-x64.zip`, extracts it, and smoke-tests the extracted app
   in offscreen mode.
5. Builds `Drive-Sight-0.2.2-Setup.exe` with Inno Setup
   (`packaging/windows/Drive-Sight.iss`), silently installs it to a temporary
   folder, smoke-tests the installed app, and verifies uninstall.
6. Writes `SHA256SUMS.txt` and uploads the release files as workflow artifacts.

Dispatch manually for validation only. After the checks in VALIDATION.md pass,
publish the exact tested files from that run against the approved tag. The
installer is unsigned and may trigger a Windows warning.

Manual Windows build and packaging is done by the same script (from an x64
MSVC developer prompt with `QT_ROOT` pointing at Qt 6.8.3 msvc2022_64 and
`OPENCV_DIR` at the OpenCV `build/x64/vc16/lib` folder):

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="$env:QT_ROOT" `
  -DOpenCV_DIR="$env:OPENCV_DIR"
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
.\build\DriveSight.exe
```

## Manual validation procedure (webcam and in-game)

These steps require hardware unavailable in the development container. Record
the result and environment in `DEVELOPMENT_STATUS.md`.

### Live webcam validation

1. Connect a 720p/30 webcam, build the app, and launch it on Windows or Linux.
2. Open **Camera**. Confirm the device appears with its OS name. Select
   1280x720 at 30 FPS. Press **Start tracking**.
3. Verify the preview appears, the camera LED/activity indicator turns on, and
   **LIVE CAMERA ACTIVE** is visible. Check that `NEGOTIATED FORMAT` matches the
   driver's reported format.
4. Confirm the face box, five landmarks, and `FACE LOCKED` appear. Check the
   **Diagnostics** page for real capture/process FPS, inference time, processing
   time, latency, and dropped frames. Write down the actual numbers; do not
   reuse targets as results.
5. Open **Calibration**. With a neutral seated posture looking at screen center,
   press **Set neutral position**. Confirm the calibration message and that
   yaw/pitch/roll and X/Y/Z read near zero.
6. Test each movement: look left/right, look up/down, tilt head, move right/left,
   move up/down, and lean toward/away from the screen. Confirm the six-axis
   readouts and 3D wireframe follow the real movement and that canonical signs
   match `ARCHITECTURE.md`. Try toggling invert controls and deadzones.
7. Cover the camera or leave the frame. Confirm the pose holds (no sudden jump)
   and the status reports tracking lost. Re-enter the frame and confirm the
   reacquisition ramp is smooth.
8. Test 1920x1080 at 30 and 60 FPS if the camera supports them. Note the actual
   negotiated format and whether the app stays usable.
9. Unplug the camera while tracking. Confirm the UI reports camera unavailable
   and does not crash. Reconnect and confirm recovery or restart tracking.
10. Stop tracking. Confirm the camera is released (LED off) and preview clears.
11. For output: in **Settings**, select `OpenTrack UDP`, keep port 4242, start
    tracking, and run `drive_sight_udp_receiver --port 4242`. Confirm samples
    change with real head motion.
12. Record accuracy/stability observations qualitatively unless measured. Do not
    claim hardware-grade eye tracking accuracy.

### In-game validation (after Phase 3 adapters exist)

1. Read the game's actual settings for the supported protocol. Do not assume
   every target game accepts the same interface.
2. Start tracking **before** the game. If the game runs elevated, run the
   tracker at the same privilege level.
3. Enable the game's head-tracking option or edit the documented config file.
4. Map/verify each axis, check inversion, and test recenter behavior. Confirm
   that TrackIR/FreeTrack/SimConnect/UDP compatibility is real in the actual
   game version, not just from documentation.
5. Update `COMPATIBILITY.md` only after an actual in-game test. Keep
   unverified rows marked unverified.

## Updating the model

The YuNet model is fetched from OpenCV Zoo:

`https://github.com/opencv/opencv_zoo/raw/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx`

Keep the model and its `LICENSE` file together under `assets/models/`. Update
the SHA-256 in this file, `README.md`, `DEVELOPMENT_STATUS.md`, and
`THIRD_PARTY_NOTICES.md` if the artifact changes. Do not add models with
unclear, non-commercial, or no-redistribution weights without resolving that
first.

## Troubleshooting

- **Qt 6 not found:** set `Qt6_DIR` or add the Qt prefix to
  `CMAKE_PREFIX_PATH`. On headless Linux CI, OpenGL headers/libraries are
  needed only so Qt's CMake package can resolve `WrapOpenGL`.
- **OpenCV not found or missing `FaceDetectorYN`:** use OpenCV 4.12+ with
  `objdetect` and `dnn`; pass `OpenCV_DIR`.
- **`Face model file was not found`:** run from the build directory containing
  `assets/models/`, or copy `assets/models` beside the executable. The runtime resolves the model relative to the executable only.
- **No camera detected:** check OS permissions, close other applications using
  the camera, press **Refresh**, or try another USB port. On Linux enumerate
  uses `/sys/class/video4linux` and can fall back to probing indices.
- **Qt QML module missing:** install the Qt Quick Controls 2 Basic style and
  QtQuick Layouts QML modules alongside Qt.
- **Headless screenshot:** use `--smoke-test` with the screenshot environment
  variables above; real display sessions should not force the offscreen
  platform.

For isolated installer checks, pass `/NOREGISTRATION=1 /NOICONS` with a fresh
`/DIR`. This skips shortcuts and Installed apps registration while retaining
the local uninstaller. Always test normal installation separately.

## Candidate promotion

The separate Publish verified Windows candidate workflow accepts the tested
Windows Release run ID and the SHA-256 of its checksum file. Use it only on
the v0.2.2 tag after physical validation of that exact successful run and an
update to the notes. It compares the tagged commit and hashes, creates a
new draft with the verified files, publishes it and re-downloads each asset.
The workflow has not been run. Local builds are separate candidates and
cannot be substituted for a tested Actions run.
