## 0.3.1 stabilization prerelease

- Save five-point eye calibration per camera and resolution. Smooth gaze
  recovery, preserve brief blinks and recenter before gaze filtering.
- Capture head neutral on startup, reject isolated pose jumps and reduce
  high-resolution detection work. Keep full-resolution eye samples.
- Include an experimental Windows x64 game client for direct output.
  It reports zero motion as an active frame. OpenTrack UDP remains optional.
- Move global hotkeys and six inversion controls into Settings.

**Manual install required for this prerelease.** Close the game, stop tracking
and install Setup or extract the complete ZIP. Calibrate eyes once.
For direct mode start tracking before launching ATS or ETS2. Approve a
temporary client switch if prompted. Stop tracking to restore the old path.

Live webcam performance, global hotkeys during gameplay, real registry
discovery and cockpit movement remain unverified. The installer is unsigned.
This build is excluded from stable updates.
