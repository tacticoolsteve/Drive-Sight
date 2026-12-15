# Drive-Sight 0.2.2 validation

The previous temporary installer produced Windows sharing violation 32.
The new updater commits the download, closes the verification handle and
uses ShellExecuteExW. See README.md for the one-time manual upgrade.

Core and vision suites cover the nose direction, ear tilt, translations,
neutral pose, wire formats, static detection and calibration behavior.
Windows denied global shortcut registration in the restricted session
(error 5). Actual background delivery, conflicts in games, UAC, normal
uninstall registration, live camera and ATS tests remain outstanding.

The registration-free upgrade test installed 0.2.1, supplied the real 0.2.2
package and local release metadata to the new updater in a test harness,
then verified the installed version and relaunched process. Test parameters
selected a temporary folder with spaces and suppressed registration and UI.
The live GitHub path also downloaded and validated the prior release.
All ten pages loaded offscreen. The extracted ZIP matched all 1,300 staged
files. Both CTest targets and workflow lint passed. Three cycles of controller
actions exercised start/stop, pause, recenter requests and head toggling on
the camera-denied path. Translation inversion flags persisted in isolated
settings. No successful live capture or global key delivery is claimed.
