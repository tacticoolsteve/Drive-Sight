# Drive-Sight 0.3.1 prerelease

The Windows Release build, core, vision and DLL tests passed. Tests include
static-image YuNet and eye-region detection, five-target normalization,
neutral offsets, mode composition, six-axis protocol conversion and three
open / read / recenter / close cycles through NPClient64.dll. The client
uses the game's standard discovery path during direct tracking. See
client/README.md and VALIDATION.md.

The Logitech C615 was enumerated, but Media Foundation could not open it
in the test environment. No live frames were processed. Windows denied
global hotkey registration (error 5). Settings and controller tests cannot
verify key delivery in a game. Real registry switching, camera stability,
live gaze calibration, latency, game discovery and ATS/ETS2 cockpit motion
still require validation. Keep this build off the stable update channel.
