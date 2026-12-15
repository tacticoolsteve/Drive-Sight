# Eye tracking validation

1. Verify Setup and ZIP digests. Install over 0.3.1 in an isolated account
   with tracking stopped. Confirm previous camera, calibration, OpenTrack
   port and the first three shortcuts are retained. Confirm no Drive-Sight
   game client is registered. Launch both distributions separately.
2. Use the Logitech webcam only. Start and stop five times. On camera loss
   check for neutral output, correct status and recovery without a second
   capture session. Check FPS and latency for ten minutes.
3. Run the full-screen guide. Blink, retry and cancel. Cancel should retain
   the previous calibration. Complete all five points, restart and confirm
   the same camera and resolution load the targets.
4. Center for thirty seconds, then look left, right, up and down three
   times without moving your face. Compare angle readouts against the
   OpenTrack preview. Check stability during blinks, occlusion and recovery.
   Test range, inversion, dead zone, smoothing and reset.
5. Check global shortcuts, conflicts, held keys and clearing in Settings.
   Pause, resume and recenter in the game. Only horizontal and vertical
   movement should come from Drive-Sight. Compare ATS and ETS2 separately.
6. Check normal Windows installation and update handoff, app exit,
   manual download and preserved settings. Record failures and actual
   hardware results. Repeat with each eye source and confirm that each restores its own calibration after switching.
