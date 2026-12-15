# Drive-Sight 0.2.1 development status

Windows x64 maintenance release. Stable distribution was approved with
outstanding physical validation so 0.2.0 users can exercise the updater.

## Local checks

- Release build and both CTest targets passed. Vision tests cover a static
  portrait, calibration progress, interruption, isolated outliers, center
  deadzone and rejection of indistinguishable points.
- An isolated controller test applied Trucking settings and UDP 4242, created
  a separate OpenTrack configuration and preserved the existing file on retry.
- The Windows test session restricted UDP table inspection. The app offers
  a manual preview check when listener ownership cannot be read. Successful
  sends are local socket results and do not establish delivery to a game.
- Game Setup and Eye Tracking rendered offscreen. Live gaze, camera flicker,
  reconnect, GPU rendering, ATS motion and normal installer registration
  remain unverified. The installer is unsigned. See VALIDATION.md.

All 1,300 extracted files matched staging by SHA-256. All nine pages passed
offscreen smoke tests. Registration-free Setup, installed startup and
uninstall passed. The receiver help command ran from the extracted folder.
