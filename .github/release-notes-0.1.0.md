# Drive-Sight 0.1.0

The first Windows preview of Drive-Sight: a native webcam head-tracking
application for driving, racing, and flight simulators. This is an early
**0.1.0** build focused on real six-axis head tracking. Eye tracking, game
profiles, and direct game adapters are not included yet.

![Drive-Sight 0.1.0 dashboard](https://github.com/tacticoolsteve/Drive-Sight/releases/download/v0.1.0/DriveSight-0.1.0-screenshot.png)

## Downloads

- **DriveSight-0.1.0-Setup.exe** — Windows 10/11 x64 installer. Installs the
  app, Start Menu shortcut, optional desktop shortcut, and uninstaller.
- **DriveSight-0.1.0-win64.zip** — portable Windows x64 package. Extract it and
  run `DriveSight.exe` from the `DriveSight-0.1.0-win64` folder.
- **SHA256SUMS.txt** — SHA-256 hashes of the two packages.
- **DriveSight-0.1.0-screenshot.png** — actual Windows offscreen render from
  the release build.

The installer is not code-signed, so Windows SmartScreen may show a warning.
Choose **More info** → **Run anyway** if you trust the file and the published
SHA-256 hash.

## What is in this build

- Webcam discovery, selection, 720p/1080p and 30/60 FPS requests, negotiated
  format display, and reconnect attempts.
- YuNet 2023mar face landmarks and OpenCV solvePnP six-axis head pose
  (yaw, pitch, roll, X, Y, Z).
- Dark desktop interface: Dashboard with live preview, 3D orientation canvas,
  six-axis readouts and measured FPS/latency/confidence; Head Tracking controls
  for smoothing, sensitivity, deadzone, inversion, recenter and reset;
  Calibration; Camera; Settings; Diagnostics; About.
- Neutral head calibration, tracking-loss hold, and smooth reacquisition.
- OpenTrack-compatible UDP output (48-byte packet) and the
  `drive_sight_udp_receiver.exe` diagnostic tool.
- Local-only processing: no account, cloud inference, telemetry, or recording.

## Not included yet

- Eye/gaze tracking and combined eye/head mode.
- Graphical response-curve editor and game profiles.
- FreeTrack shared-memory writer, TrackIR NPClient compatibility, and global
  hotkeys.
- In-game compatibility validation. No game is verified in this release.
- Camera exposure, brightness, and contrast controls.

## Verification and limits

The release workflow builds and tests this version on a Windows runner:

- Core math/protocol tests and the vision test suite pass (2/2 CTest targets).
- The staged portable app passes an automated Qt interface startup check in
  offscreen software-rendering mode using the Windows system fonts, and produces
  the full-size screenshot above.
- The ZIP is extracted and smoke-tested; the installer is silently installed,
  the installed app is smoke-tested, and it is uninstalled cleanly.
- The attached `SHA256SUMS.txt` lists the SHA-256 hashes of the ZIP and Setup.exe.

**Not verified:** live webcam capture and tracking quality on a physical
camera. The release runner has no webcam, so real-time tracking, calibration
feel, and performance on your hardware still need manual testing. See
`DEVELOPMENT.md` in the repository for the validation checklist. The portable
package bundles its Qt, OpenCV, model, and MSVC runtime files.

## Requirements

- Windows 10 or 11, 64-bit.
- A standard webcam that supports 720p at 30 FPS (1080p at 30/60 FPS optional).
- For OpenTrack UDP output: a receiver on `127.0.0.1:4242` (configurable in
  Settings), or a compatible community mod.

## Development status

Phase 1 foundation with a working head-tracking pipeline; Phase 2 is partly
complete. Details, known limits, and next steps are in
[DEVELOPMENT_STATUS.md](https://github.com/tacticoolsteve/Drive-Sight/blob/main/DEVELOPMENT_STATUS.md)
and [COMPATIBILITY.md](https://github.com/tacticoolsteve/Drive-Sight/blob/main/COMPATIBILITY.md).
