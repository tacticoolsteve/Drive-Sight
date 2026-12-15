# Drive-Sight

Drive-Sight is a native desktop application for webcam-based head and eye
tracking in driving, racing, flight, and other compatible PC simulators. It
needs only a standard webcam. Video is processed locally and no special
cameras, markers, or head-mounted hardware are required.

This repository is developed for [tacticoolsteve/Drive-Sight](https://github.com/tacticoolsteve/Drive-Sight).

![Drive-Sight dashboard](docs/images/dashboard.png)

## Current status

Version **0.1.0** is a Phase 1 foundation with a working head-tracking pipeline
and a native Qt Quick interface. Windows downloads (portable ZIP and
`Setup.exe`) are published on the
[GitHub releases page](https://github.com/tacticoolsteve/Drive-Sight/releases).

> The 0.1.0 Windows packages are built and smoke-tested automatically on a
> Windows runner, but live webcam tracking has not been verified on physical
> hardware yet. Treat this as an early preview and check
> [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md) for the exact validation boundary.

Implemented in the code base:

- C++20 core library for rotation math, response curves, smoothing, neutral
  calibration, per-axis shaping, tracking-loss recovery, and output protocols.
- OpenCV webcam capture with device discovery, 720p/1080p and 30/60 FPS
  requests, negotiated-format reporting, and reconnect attempts.
- YuNet 2023mar facial landmark inference through OpenCV DNN on CPU.
- Six-DoF head pose estimation from five facial landmarks through OpenCV
  `solvePnP`, with a generic face model and adjustable horizontal field of view.
- A native Qt 6 Quick desktop application with Dashboard, Head Tracking, Eye
  Tracking, Calibration, Response Curves, Game Profiles, Camera, Settings,
  Diagnostics, and About sections.
- Live preview with optional landmarks, mirrored view, real-time 3D head
  orientation canvas, pose readouts, confidence, FPS, latency, and dropped-frame
  diagnostics.
- Neutral head calibration, smoothing, sensitivity, deadzone, and axis-inversion
  controls that update the live tracking engine.
- OpenTrack-compatible UDP output (`48` bytes: six little-endian float64 values)
  and a diagnostic UDP receiver tool.
- Automated tests for core tracking math and protocol serialization, plus
  vision tests for synthetic PnP and YuNet inference on a static test portrait.

Not implemented yet: eye/gaze tracking, combined eye/head tracking, graphical
response-curve editing, game profiles, TrackIR/FreeTrack client adapters,
global hotkeys, and camera exposure/brightness/contrast controls. The Eye
Tracking, Response Curves, and Game Profiles pages state this directly; they
contain no simulated tracking data or fake controls.

**Validation boundary:** automated tests and headless QML smoke tests pass in
the Linux development container, and the Windows x64 workflow builds, tests,
and smoke-tests the portable ZIP and installer on a GitHub-hosted Windows
runner. Neither environment has a physical webcam. Live webcam tracking, live
calibration, real-display/GPU rendering, and in-game behavior remain
unverified. See [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md) for details and
[COMPATIBILITY.md](COMPATIBILITY.md) for the game-support research.

## Technology

| Component | Choice | License |
|---|---|---|
| Language | C++20 | — |
| Desktop UI | Qt 6.8 Quick/QML with Controls Basic style | LGPLv3, dynamic linking |
| Vision and capture | OpenCV 4.12 (core, imgproc, imgcodecs, calib3d, objdetect, dnn, videoio) | Apache-2.0 |
| Face detector / five landmarks | YuNet 2023mar ONNX | MIT |
| Head pose | OpenCV `solvePnP` with a generic face model | Apache-2.0 |
| Inference backend | OpenCV DNN CPU (first backend) | — |
| Build system | CMake + Ninja | — |

Qt Quick 3D, Qt Graphs, and other GPL-only Qt modules are deliberately not
used. The 3D orientation display is drawn on a Qt Quick `Canvas`, so the
interface stays within LGPLv3 modules.

## Build

Prerequisites: CMake 3.24+, a C++20 compiler, OpenCV 4.x with `objdetect`,
`dnn`, `calib3d`, and `videoio`, and Qt 6.5+ with Quick, QuickControls2, Qml,
and Gui. The verified development versions are Qt 6.8.3 and OpenCV 4.12.0.

Windows (from an x64 MSVC developer prompt, with Qt and the official OpenCV
Windows package extracted, paths adjusted for your system):

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DOpenCV_DIR="C:/opencv/build/x64/vc16/lib"
cmake --build build
ctest --test-dir build --output-on-failure
.\build\DriveSight.exe
```

With a Visual Studio generator (multi-config), binaries are under
`build\Release\DriveSight.exe`. The release workflow
(`.github/workflows/windows-release.yml`) shows the full Windows packaging
steps: Qt deployment with `windeployqt`, OpenCV runtime, MSVC runtime, model,
ZIP, and Inno Setup installer.

Linux (with dependencies installed in standard paths):

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/DriveSight
```

The build copies `assets/models` next to the build outputs. The face model is
also committed at `assets/models/face_detection_yunet_2023mar.onnx`
(SHA-256 `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4`).
More detail, including the local dependency setup used in this workspace and
manual validation steps, is in [DEVELOPMENT.md](DEVELOPMENT.md).

## Tests and tools

```bash
ctest --test-dir build --output-on-failure
./build/drive_sight_udp_receiver --port 4242 --count 10 --timeout 5
./build/DriveSight --smoke-test
```

The receiver prints x/y/z in centimetres and yaw/pitch/roll in degrees from each
OpenTrack UDP packet. The smoke test loads the QML interface with the offscreen
platform and software renderer. It checks that the interface loads; it does not
claim that live camera tracking works.

## Privacy

- Camera frames stay on the local computer.
- No cloud inference, account, advertising, or telemetry is included.
- Stopping tracking releases the camera.
- No camera recordings are stored.
- Settings are stored locally through Qt `QSettings`.

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md) — components, data flow, coordinate conventions, and design decisions
- [ROADMAP.md](ROADMAP.md) — phased plan and current progress
- [DEVELOPMENT.md](DEVELOPMENT.md) — build, test, diagnostic, and manual validation instructions
- [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md) — verified/unverified features, test results, known gaps, next steps
- [COMPATIBILITY.md](COMPATIBILITY.md) — researched game-side protocols, configuration, limitations, and verification status
- [CHANGELOG.md](CHANGELOG.md) — release history
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — dependency licenses and redistribution notes
- [AGENTS.md](AGENTS.md) — continuity instructions for future coding assistants

No overall license has been selected for Drive-Sight's own source code yet.
Third-party components remain under their respective licenses.
