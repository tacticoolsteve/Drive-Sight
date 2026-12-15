# Drive-Sight 0.2.2

**[Windows x64 release](https://github.com/tacticoolsteve/Drive-Sight/releases/tag/v0.2.2). Live camera and game compatibility remain unverified.** Drive-Sight
uses a webcam to estimate six-axis head movement. Experimental eye controls
measure both eye regions and map five calibration targets to yaw and pitch.
Video stays on the PC. The app does not record camera frames.

## Install

Use Windows 10 or 11 x64 with Media Foundation, a webcam accessible to desktop
apps and a display with at least 1120 × 720 logical pixels. Start at 720p and
30 FPS. Processing runs on the CPU. A dedicated GPU, development tools, Qt SDK,
Python and a separate OpenCV installation are unnecessary.

1. Compare the SHA-256 of the downloaded file with its line in
   `SHA256SUMS.txt`. In PowerShell run
   `Get-FileHash .\Drive-Sight-0.2.2-*.exe, .\Drive-Sight-0.2.2-*.zip`
   for the files you have. Stop if a hash differs.
2. Run the unsigned per-user installer `Drive-Sight-0.2.2-Setup.exe`, or
   extract **all** of `Drive-Sight-0.2.2-Windows-x64.zip` into a new folder.
   Open `DriveSight.exe`. Keep its DLLs, plugins, QML and assets together.
3. Remove an installed copy through Windows Installed apps. For a portable
   copy, close the app and delete its extracted folder. Both editions share
   per-user settings. Neutral and eye calibration last only for the session.

## First session

1. On **Camera**, refresh and select the webcam by name before starting.
   A capture card may be listed first. If opening fails, check Windows camera
   privacy settings for desktop apps and close other camera clients.
2. Start tracking. Face the display in even light. On **Calibration**, recenter
   and wait for confirmation. Compare movement with the Dashboard axes.
3. **Game Setup** applies Racing, Trucking or Flight defaults for head
   shaping and resets previous head adjustments. **Head Tracking** lets you
   tune sensitivity, smoothing, deadzones and inversion. Edits mark the
   profile Custom. Camera or format changes restart tracking.
4. For experimental gaze, maximize the window. Under **Eye Tracking**, keep
   your head still and press Space while looking at the center, left, right,
   top and bottom targets in sequence. Hold for 12 accepted frames per point.
   Retry unclear samples. Select Eyes or Head + Eyes only after calibration.
   Reset returns to head output. Eyes-only stops sending on missing gaze.
   Combined mode uses head output when gaze is unavailable.
5. On **Settings**, enable OpenTrack UDP only when needed. Select UDP input in
   a compatible receiver, matching the port (default 4242 on 127.0.0.1).
   The included diagnostic receiver can check packets without a game.
   Close it before starting another listener on the same port.

## American Truck Simulator setup

1. Close ATS and OpenTrack. Select **Game Setup → Set up ATS**. This applies
   Trucking defaults, enables UDP 4242 and writes a new Drive-Sight ATS.ini
   under Documents/opentrack-2.3 without replacing existing profiles.
2. Reopen OpenTrack and select **Drive-Sight ATS.ini**. Confirm UDP over
   network input on 4242 and freetrack 2.0 Enhanced output with both interfaces
   enabled. If the profile is missing, configure these settings manually.
   Avoid a webcam tracker in OpenTrack. Drive-Sight needs the camera.
3. Start OpenTrack. In Drive-Sight select your webcam, start tracking and
   recenter. Start with Head mode. Confirm rising packet counts and motion
   in the OpenTrack preview before launching ATS. A locked mouse alone
   does not confirm that tracking data reaches the game.
4. Once head movement works, calibrate eyes and select **Use Head + Eyes**.
   Stop OpenTrack and restart ATS with head tracking disabled to restore
   mouse look if the view locks.

## Supported games and limitations

**No game has been verified.** The three manual presets adjust motion only.
The app has no native TrackIR, FreeTrack shared-memory or SimConnect output.
OpenTrack is separate. See [the compatibility matrix](COMPATIBILITY.md).

Eye estimates depend on lighting, contrast and a still head. Blinks, glasses
and large head movements may give false readings. There is no independent
blink classifier or calibrated screen cursor. Head pose uses generic face
geometry and an assumed 60° field of view. Preview stability, reconnect,
live tracking accuracy and long sessions need physical testing.

See [manual checks](VALIDATION.md), [status](DEVELOPMENT_STATUS.md),
[changes](CHANGELOG.md) and [dependency notices](THIRD_PARTY_NOTICES.md).
The source repository includes DEVELOPMENT.md for building with CMake,
C++20, Qt 6.8 and OpenCV 4.12.

## Updates and camera recovery

Use **Check for updates** at the bottom of the sidebar. This contacts GitHub
only on request. For a newer stable version select **Download update**, then
stop tracking and choose **Install and exit**. The app checks the installer
against the SHA-256 digest supplied by GitHub. Setup installs a per-user copy.
Portable folders are left unchanged.

If startup times out, close other camera apps and enable desktop camera access
under Windows camera privacy settings. Refresh, select the webcam by name,
and retry at 720p / 30 FPS. If a driver remains busy, reconnect the webcam.

## Hotkeys and direction

Open Hotkeys, select an unassigned action, press a key or combination,
or press Escape to cancel. Clear removes a shortcut. Windows may reserve
some combinations. Pause stops outgoing motion packets and keeps capture,
filters and calibration active. Switching off the last input pauses output.
Calibrate gaze before enabling it. Use the six inversion switches for head
motion. Check old yaw and pitch overrides after updating and avoid a second
inversion in OpenTrack. Preview mirroring affects the image only.

## Installing 0.2.2

Close older versions and run Setup manually once. Choose the same folder.
The updater in 0.2.1 can lock its own download. Later checks show release
notes and verify the named Setup executable before handing off to Windows.
Local update diagnostics are in the application's Updates/update.log under
Local AppData. Session-only calibration ends on stop or exit as before.
