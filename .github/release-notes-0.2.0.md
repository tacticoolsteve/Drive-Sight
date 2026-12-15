# Drive-Sight v0.2.0

Windows x64 prerelease for testing. Download the ZIP or per-user installer below and verify it against SHA256SUMS.txt. Stable update checks skip this prerelease.

## Eye Tracking
Experimental binocular image measurements support five-point calibration,
eyes-only output and combined head and eye movement. Reset clears calibration.

## Head Tracking
Six-axis YuNet and solvePnP tracking retains neutral calibration, smoothing,
deadzone, sensitivity and inversion controls. Presets adjust head response.

## Camera Improvements
Windows uses Media Foundation. Reconnect looks up the selected device by
symbolic link when available. The preview retains the last image during
replacement and clears it on disconnect.

## Game Integration
Racing, Trucking and Flight presets are selectable manually. OpenTrack UDP
port and output changes take effect without reopening the camera.

## Interface and Usability
The sidebar offers manual update checks and verified installer downloads. Camera startup now has a timeout. The dashboard identifies the current mode and preset. Eye calibration shows
the target, capture progress and rejected samples.

## Performance and Stability
Camera startup, model loading for tracking and shutdown run outside the UI
thread. Rapid changes are serialized.

## Bug Fixes
The runtime resolves YuNet from the application folder. Startup smoke tests
load that copy. Unknown camera FPS no longer defaults to the requested rate.

## Known Limitations
Live preview flicker, startup with a working webcam, gaze accuracy, blink
handling, stability and in-game behavior remain unverified. No game support
is claimed. Windows packages are unsigned. The test environment denied camera access and normal installer registration. Registration-free installation, launch and uninstall passed. Future update installation remains untested.
