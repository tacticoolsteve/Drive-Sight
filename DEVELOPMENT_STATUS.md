# Drive-Sight 0.2.0 development status

Updated 2026-12-15. **Unreleased Windows x64 candidate. Stable release blocked.**
The starting point was v0.1.0 at c2b00d9. Prior-release results do not validate
this candidate. See VALIDATION.md for repeatable acceptance tests.

## Implemented

- C++20 core and OpenCV CPU inference with YuNet, six-axis solvePnP, neutral
  calibration, response shaping, One Euro smoothing and loss recovery.
- Experimental bilateral eye-region analysis, five-point in-memory calibration,
  rejection of weak or unstable samples, gaze-only and additive combined modes.
  No separate iris model, validated blink classifier or full head compensation.
- Serialized asynchronous engine startup and stop, preview retention on reload,
  same-device lookup on Media Foundation reconnect when an ID is available,
  and runtime OpenTrack UDP changes. Windows uses MSMF only.
- Manual Racing, Trucking and Flight head presets. No automatic game detection,
  native game adapter, FreeTrack writer or interactive curve editor.
- Versioned x64 ZIP and unsigned per-user Setup configuration. Manual GitHub
  workflow builds candidates with read-only repository permissions.

## Local evidence

- Release configuration built with MSVC 19.44 x64, CMake 3.31.8, Ninja 1.12.1,
  Qt 6.8.3 and OpenCV 4.12.0. Both CTest targets passed. Tests include core
  math and wire formats, synthetic pose, YuNet and eye measurements on one
  static portrait, blank-image rejection, calibration mapping and rejection.
  Static tests cannot establish gaze accuracy.
- Staged QML screens 0–8 loaded offscreen with software rendering. Packaged
  smoke mode loads the adjacent YuNet file and checks QML startup. The model
  SHA-256 matches THIRD_PARTY_NOTICES.md. File and product version are 0.2.0.
- Windows enumerated cameras. The requested webcam returned 0x80070005
  (access denied) on Media Foundation activation. An instrumented controller
  run returned from Start in under 1 ms, with a maximum 17 ms timer interval
  on this error path. Zero frames arrived. No live tracking results.
- Standard installer validation in the restricted test session failed when
  writing the per-user uninstall registry key (code 5). Setup rolled back.
  Verify normal installation, shortcut, launch and uninstall outside that session.

## Outstanding gates

Do not tag or publish until successful interactive camera startup, preview
flicker, release and reconnect, head axes, calibration, independent gaze,
blink and tracking loss, all controls, live UDP, a real game, GPU rendering,
clean-machine installation and a stability soak have been checked. Any
defects require fixes and repeat tests with the exact candidate. No game
has been verified. Review redistribution notices and Qt source availability
before publication. A project-wide source license has not been selected.

## Final local package checks

The extracted ZIP matched all 1,300 staged files by SHA-256. All nine pages
loaded with offscreen software rendering and the Windows platform startup
check passed with a system-only PATH. The bundled diagnostic receiver decoded
one known 48-byte loopback datagram. This did not involve a camera or game.

Inno Setup 7.1.1 x64 generated Setup. With registration and shortcuts skipped,
the temporary installation, installed dashboard smoke test and uninstall
passed. The executable was absent after uninstall. Normal registration still
requires validation. Neither GitHub workflow has run for this candidate.

## Camera and interface revision

Camera open and first-frame waits now time out. Media Foundation hardware
transforms are disabled and unnecessary stream changes are skipped. The
Logitech open attempt still failed in this environment. Successful capture,
timeouts on a stalled physical device and flicker remain unverified.
The native title bar requests dark system styling, with caption and border
color where supported. Navigation uses nine pages without numbering.
A live GitHub stable-version check returned no newer version. Download and
installation of a future update remain unverified.

A test-only delayed startup (14 seconds before driver entry) triggered the
timeout with an 18 ms maximum gap on the 16 ms event timer. No camera frames
were used for this test. The delay is absent from the packaged executable.
