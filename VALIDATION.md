# Windows x64 release validation

**Outstanding checks for 0.3.1.** Record the build hash, Windows version, camera model,
receiver version, game build, configuration and pass/fail evidence. Never
attach recordings, calibration files or unique device identifiers.

## 1. Verify both packages

- On a clean Windows 10 or 11 x64 account without Qt, OpenCV or development
  tools, compare both files with SHA256SUMS.txt using Get-FileHash.
- Extract the ZIP to a fresh folder. Start DriveSight.exe. Check the header says
  0.3.1, the icon renders, all eight pages open, text fits at 100% and 150%
  scaling, and no DLL or QML errors appear. Repeat with a normal Setup install
  and its Start menu shortcut. Confirm Installed apps lists the right version.
- Close the installed copy and remove it through Installed apps. Verify the
  executable and shortcut disappear and the portable copy still starts.
  Registration-free testing does not cover these steps.

## 2. Verify the physical camera and controls

1. Close other camera clients. Allow desktop camera access in Windows privacy
   settings. Select **Logi C615 HD WebCam by name** after Refresh. Leave the
   Elgato unselected. Choose 720p/30 and Start. During startup, change pages,
   move the window and press Stop. Repeat five times. Expect immediate UI
   feedback, no hang, and camera release after stopping.
2. Start again. Observe the preview continuously for five minutes under steady
   lighting. Toggle landmarks and mirror ten times. Change UDP output and port.
   Confirm no black flashes, blank replacements, repeated camera LED cycling,
   brightness oscillation or persistent freezes. Verify the image mirrors
   without reversing output. Record negotiated format, measured capture and
   processing FPS, drops and latency in Diagnostics.
3. Try 1080p/30 and each offered 60 FPS request. An unsupported mode must show
   the negotiated rate, unknown rate or a clear error. Return to 720p/30.
   Disconnect and reconnect the Logitech while tracking. Expect a disconnected
   state, no stale live image and recovery on the same device. Test a busy or
   denied camera, then retry after releasing it. Any incorrect device is a fail.
4. Recenter looking straight ahead. Verify near-zero readings and positive
   yaw right, pitch up, roll right shoulder down, X right, Y up and Z toward
   screen. Move one axis at a time. Check smoothing, sensitivity, inversion,
   deadzones, defaults, all presets and persistence after restart. Cover the
   face for three seconds. Check loss indication and smooth reacquisition.

## 3. Validate eyes independently

- With good front lighting, maximize the window, hold your head still and
  capture center, left, right, top and bottom using Space. Wait for each
  prompt. Repeat calibration three times. Try capturing the same point five
  times. Indistinguishable samples must be rejected.
- In Eyes mode, keep the head fixed and follow each target three times.
  Confirm horizontal and vertical signs, a repeatable center and no head
  translation or roll in the output. Blink, close both eyes, cover one eye
  and turn away. Record false readings, jumps or failure to suppress lost
  gaze. Repeat with glasses if used and at another lighting level.
- Hold gaze steady and move only the head to assess drift. In Head + Eyes
  check that both inputs affect output, and missing gaze leaves head motion.
  Restart must restore calibration. Reset must clear it. Block stable release on unreliable gaze,
  false motion during eye loss or unusable controls.

## 4. Validate the receiver, a real game and a long session

1. In the extracted folder run
   `.\drive_sight_udp_receiver.exe --port 4242 --count 30 --timeout 30`.
   Select OpenTrack UDP on 4242, start tracking and move each axis. Confirm
   48-byte packets, changing values, correct signs and units (cm and degrees).
   Change ports and verify delivery moves to the new listener. Stop output.
2. Close the receiver. In OpenTrack select UDP input on the matching port and
   the output supported by the intended game. Verify the preview axes first.
   Launch the game, enable its supported tracking option and enter cockpit
   view. Verify direction, neutral, limits, pause/resume, loss and recovery
   in each mode. Record game, build, bridge version, output, settings and
   supported axes. Only promote verified rows in COMPATIBILITY.md.
3. Run a 30-minute session. Monitor memory, CPU, preview, UI interaction,
   tracking latency and drops at start, midpoint and end. Stop and close.
   Confirm the camera is available to another app. Any critical instability,
   unresolved flicker or untested essential path must be recorded.

## Release handoff

Record results in DEVELOPMENT_STATUS.md. Rebuild and repeat relevant checks
after fixes. Compare final hashes, review the diff and confirm the remote tag
and release are absent. Push the validated source and annotated v0.3.1 tag
without force. Publish the Drive-Sight v0.3.1 prerelease using the reviewed notes and only
the tested ZIP, Setup and SHA256SUMS.txt. Download both assets anonymously,
check hashes and confirm the release page and download links work.

## Updates and window checks

Verify dragging, snapping, resizing, minimizing, restoring and closing on
Windows 10 and 11. Test a stalled driver and a missing first frame. Expect a
timeout within about 15 seconds and a responsive retry. Check offline update
failure and retry. With a newer stable build verify the offered version,
download, digest mismatch rejection, explicit install and resulting version.

## 0.3.1 cockpit centering

Test each header mode. With ATS and OpenTrack closed, select direct output,
start capture and recenter before opening ATS. In cab, look forward and
press the assigned shortcut. Verify the Centered indicator, zero axes, and
return to default view. Repeat after pausing and with gaze calibrated.
Repeat in ETS2. Check detection on a clean account without OpenTrack.
Test cancellation and acceptance when another client is registered.
Check restoration on stop, after an interrupted session, and when another
application has changed the client path. Confirm the game has closed before
updating. Under Settings test each shortcut with and without modifiers,
conflicts, holding, clearing, restoration and delivery while driving.
Check the fallback separately using Drive-Sight ATS 3.ini. Confirm the
OpenTrack preview centers without a second shortcut. Do not run both senders.
