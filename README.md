# Drive-Sight 0.3.1

**[Windows x64 prerelease](https://github.com/tacticoolsteve/Drive-Sight/releases/tag/v0.3.1). Live camera and game compatibility remain unverified.** Drive-Sight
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
   `Get-FileHash .\Drive-Sight-0.3.1-*.exe, .\Drive-Sight-0.3.1-*.zip`
   for the files you have. Stop if a hash differs.
2. Run the unsigned per-user installer `Drive-Sight-0.3.1-Setup.exe`, or
   extract **all** of `Drive-Sight-0.3.1-Windows-x64.zip` into a new folder.
   Open `DriveSight.exe`. Keep its DLLs, plugins, QML and assets together.
3. Remove an installed copy through Windows Installed apps. For a portable
   copy, close the app and delete its extracted folder. Both editions share
   per-user settings. Eye calibration is local to the selected camera and resolution. Head neutral is captured each session.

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
   Reset returns to head output. Gaze holds briefly through blinks and fades on sustained loss.
5. On **Settings**, enable OpenTrack UDP only when needed. Select UDP input in
   a compatible receiver, matching the port (default 4242 on 127.0.0.1).
   The included diagnostic receiver can check packets without a game.
   Close it before starting another listener on the same port.

## Motion and connection

Use **Head**, **Eyes** or **Both** at the top of any page. If needed,
Eyes and Both open calibration first. Look forward and press Recenter or
your global binding. The app waits for a valid sample and sends neutral
motion for 120 ms, even during pause. This resets tracking offsets only.
Seat position and any game-side camera overrides stay unchanged.

Racing, Trucking and Flight are tuning presets. Select the game connection
separately. The ATS guide is under Game Setup → Show guide.

## American Truck Simulator and Euro Truck Simulator 2

**Direct shared memory (experimental, Windows x64).** Close the game and
OpenTrack. Choose Direct shared memory under Game Setup and start tracking.
If a different client is registered, choose **Switch for this session** to
use the included client temporarily. Recenter and launch the game with
head tracking enabled. Check movement in cab. A profile number only means
a client identified itself. Stop tracking to restore the previous path.
After an interrupted session, reopen Drive-Sight before moving its folder.
The included client handles unencrypted profiles only. Both games still
need physical validation.

**OpenTrack fallback.** Close ATS and OpenTrack. In Game Setup open Show
guide and create the new UDP profile. Reopen OpenTrack and select
Drive-Sight ATS 3.ini. This keeps old profiles and disables second-stage
centering. Use UDP input on 4242 and freetrack 2.0 Enhanced output.
Start OpenTrack and Drive-Sight, then recenter in Drive-Sight only.
Confirm the OpenTrack preview returns to neutral before launching ATS.
Check the game head tracking toggle if the view is locked.

## Supported games and limitations

No game has been verified end to end. See [compatibility](COMPATIBILITY.md).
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

Open Settings → Global hotkeys, select an unassigned action, press a key or combination,
or press Escape to cancel. Clear removes a shortcut. Windows may reserve
some combinations. Pause stops outgoing motion packets and keeps capture,
filters and calibration active. Switching off the last input pauses output.
Calibrate gaze before enabling it. Use the six inversion switches for head
motion. Check old yaw and pitch overrides after updating and avoid a second
inversion in OpenTrack. Preview mirroring affects the image only.

## Installing 0.3.1

Download this prerelease manually. The stable updater skips prereleases.
Close the game and stop tracking before installing. Setup keeps settings
in place. Recalibrate eyes once because older versions did not save targets.
