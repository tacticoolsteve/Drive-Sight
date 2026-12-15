# Drive-Sight 0.4.1 • Eye tracking

Drive-Sight turns webcam eye movement into horizontal and vertical view
angles for [OpenTrack](https://github.com/opentrack/opentrack). Your video
stays on the computer. OpenTrack is required for game output.

## Install on Windows x64

Use Windows 10 or 11, a webcam with desktop app permission and even front
lighting. Start with 720p at 30 FPS. No compiler or separate Qt installation
is required. Close your game and stop tracking in older copies first.
If a previous direct session was interrupted, reopen 0.3.1 and stop it
normally to restore the earlier game client before upgrading.

Compare each file's Get-FileHash result with SHA256SUMS.txt. Run the
unsigned Drive-Sight-0.4.1-Setup.exe or extract the entire
Drive-Sight-0.4.1-Windows-x64.zip into a fresh directory and open
DriveSight.exe. Both copies use the same per-user settings. The updater
checks stable GitHub releases only.

## First drive

1. Keep your working OpenTrack profile. Set input to **UDP over network**
   on the port shown in Drive-Sight (default 4242). Start OpenTrack.
2. Under **Tracking**, choose your webcam and **Left eye only**, **Right eye only** or **Both eyes**. Left and right are anatomical, even when mirrored. Select **Start camera**.
   Keep your face visible. Single-eye mode samples only the selected eye. Keep your face still.
3. Choose **Calibrate eyes** or **Recalibrate**. Follow the five dots
   without moving your head. Collection is automatic. Press Space to
   retry an unclear point or Escape to cancel. Successful targets are
   saved locally for this camera, resolution and eye selection. Recalibrate once after
   upgrading because eye sampling has changed.
4. Look at the middle of the display and select **Recenter**. Confirm
   that OpenTrack responds to left, right, up and down before launching
   the game. The optional truck guide is on the OpenTrack tab.
5. If the view drifts at rest, increase the center dead zone a little.
   Reduce horizontal or vertical range if movement feels too large.
   Reduce smoothing if the response feels delayed, especially when using
   OpenTrack filtering too. Invert each direction in only one app.

**Settings** contains preview options, camera format, direction, optional
global shortcuts and updates. Pause sends neutral and keeps capture active.
Stop releases the camera. The current view angles and UDP send count do
not establish game compatibility.

## Limits

Eye position is estimated from dark features in both eye regions.
Glasses, shadows, eyelids and face movement can affect the estimate.
This is not a screen cursor. Games receive yaw and pitch only. There
is no head tracking, direct game client or shared memory output.
See [compatibility](COMPATIBILITY.md), [validation](VALIDATION.md) and
[development](DEVELOPMENT.md).
