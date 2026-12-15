# Changelog

All notable changes to Drive-Sight are recorded here. Dates are ISO-8601.

## 0.3.1 stabilization prerelease

- Save five-point eye calibration per camera and resolution. Smooth gaze
  recovery, preserve brief blinks and recenter before gaze filtering.
- Capture head neutral on startup, reject isolated pose jumps and reduce
  high-resolution detection work. Keep full-resolution eye samples.
- Include an experimental Windows x64 game client for direct output.
  It reports zero motion as an active frame. OpenTrack UDP remains optional.
- Move global hotkeys and six inversion controls into Settings.

## [0.3.0]

- Center head and eye output together and hold neutral briefly.
- Add experimental Windows shared-memory output and a new UDP profile
  with receiver-side centering disabled.
- Move mode switching and recenter to the header. Separate tuning presets
  from output setup and the optional ATS guide.

## [0.2.2] — Maintenance

- Fixed Windows Setup file locking, handoff and update diagnostics.
- Added optional global shortcuts and pause with session calibration retained.
- Corrected yaw and pitch geometry and added X/Y/Z inversion preferences.
- Install manually once from earlier versions.

## [0.2.1] — 2026-12-15

- Added Game Setup with a separate OpenTrack UDP profile for ATS, recenter
  controls, listener diagnostics and a count of successfully sent packets.
- Added capture progress, calibration completion and combined mode handoff.
  Trim extreme calibration samples, filter center jitter and reject stalled captures.
- Clear UDP errors on the next successful send.

## [0.2.0] — Windows prerelease

- Added manual GitHub update checks and SHA-256 verified installer downloads.
- Added startup timeouts, reduced camera stream changes, simplified navigation
  and matched the native title bar to the dark app theme where supported.

- Added experimental eye-region measurements, five-point session calibration,
  eyes-only and combined output, and manual Racing, Trucking and Flight presets.
- Moved startup and shutdown to a worker, retained preview images during reload,
  and decoupled UDP configuration from camera restarts.
- Kept Windows capture on Media Foundation to preserve camera selection.
  Reconnect checks device identity when the OS provides it.
- Added packaged-model loading to smoke tests, portable x64 naming, a per-user
  installer and candidate-only manual CI. See VALIDATION.md for open gates.

## [0.1.0] — 2026-12-15

First development checkpoint and Windows preview release: Phase 1 foundation
with a functional head-tracking pipeline and native Qt Quick application.
Published as a GitHub release with a Windows x64 portable ZIP and installer.

### Added

- C++20 `drivesight_core` library:
  - canonical pose types, camera/canonical rotation conversions, SO(3) neutral
    calibration
  - monotone cubic (PCHIP) response curves with point editing
  - One Euro filter
  - tracking pipeline with per-axis deadzone, inversion, sensitivity, limits,
    curves, smoothing, confidence decay, loss hold, and smooth reacquisition
  - OpenTrack UDP 48-byte serialization and FreeTrack 2.0 108-byte
    shared-memory serialization
- `drivesight_vision` library:
  - OpenCV camera capture with Linux sysfs/Windows Media Foundation enumeration,
    MSMF/DirectShow/V4L2 backends, MJPEG request, negotiated format reporting,
    and reconnection attempts
  - YuNet 2023mar five-landmark detector through OpenCV DNN (CPU)
  - six-DoF solvePnP head pose solver with generic face model and reprojection
    rejection
  - threaded tracking engine with capture/processing separation, single-slot
    newest-frame processing, annotated preview, live diagnostics, optional UDP
    output, and recenter support
- Qt 6/QML desktop app (`DriveSight.exe`):
  - native Windows desktop packaging: application icon and version resource,
    GUI entry point, portable ZIP build, Inno Setup installer, GitHub Actions
    Windows release workflow with automated staged/ZIP/installer smoke checks
    (verified end to end on a Windows runner for 0.1.0)
  - Dashboard with preview, start/stop, camera selector, confidence, FPS,
    latency, dropped frames, 3D orientation canvas, six-axis readouts, output
    status
  - Head Tracking controls for smoothing, sensitivity, deadzone, inversion,
    recenter, and reset; live raw-vs-output pose readout
  - Camera page with device/resolution/FPS selection and format reporting
  - Settings page with landmarks/mirror toggles, OpenTrack UDP output settings,
    and local privacy summary
  - Calibration page with neutral capture and live checks
  - Diagnostics page with measured engine metrics and receiver usage
  - explicit unavailable-state pages for Eye Tracking, Response Curves, and
    Game Profiles (no inert controls)
  - QSettings persistence for settings
- Diagnostic CLI `drive_sight_udp_receiver` for OpenTrack UDP packets.
- Automated tests: `drive_sight_core_tests`, `drive_sight_vision_tests`.
- Headless QML `--smoke-test` mode and optional screenshot hook for UI checks.
- YuNet model asset (MIT) with checksum and license, CC BY 3.0 static test
  portrait with attribution, OpenCV/LGPLv3 license texts.
- Project documentation: README, ARCHITECTURE, ROADMAP, DEVELOPMENT, CHANGELOG,
  COMPATIBILITY, AGENTS continuity instructions, THIRD_PARTY_NOTICES,
  DEVELOPMENT_STATUS.

### Known limitations

- No physical webcam or display in the development container: live capture,
  live tracking quality, live calibration, and measured runtime performance are
  unverified. Static-image detection and synthetic PnP pass.
- Windows builds, CTest, and automated packaged-app checks pass on a GitHub
  Actions Windows runner, but Media Foundation webcam capture and live
  tracking/reconnect have not been tested with physical hardware.
- Real desktop/GPU rendering was not tested; automated checks use Qt software
  rendering (offscreen, and the native Windows platform for the screenshot).
- The Windows installer is unsigned, so SmartScreen may warn on first launch.
- FreeTrack serialization exists, but the Windows shared-memory writer and
  client compatibility are not implemented. TrackIR NPClient is not implemented.
- Eye/gaze tracking, combined mode, response curve editor, game profiles,
  global hotkeys, and camera driver controls are not implemented.
- In-game compatibility has not been verified for any game.
- No overall license for Drive-Sight's own source code has been chosen.
