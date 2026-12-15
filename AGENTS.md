# Instructions for Coding Assistants

Read this file, `DEVELOPMENT_STATUS.md`, `ARCHITECTURE.md`, and
`COMPATIBILITY.md` before changing Drive-Sight. Update `DEVELOPMENT_STATUS.md`
and `CHANGELOG.md` after every significant session so another developer can
continue without the chat history.

## Hard rules

- Do not implement fake tracking, simulated camera feeds, fabricated metrics,
  placeholder integrations, or controls that do nothing. If a feature is not
  implemented, mark it unavailable in the UI and docs.
- Never claim a feature works unless it was implemented and actually checked.
  Separate automated checks, static-image tests, headless UI loading, physical
  webcam testing, and in-game testing. Say what could not be run.
- Do not push, open pull requests, publish releases, or deploy without explicit
  authorization from the user.
- Keep the tracking engine (`src/core`, `src/vision`) independent of Qt and QML.
  `src/core` must remain free of both Qt and OpenCV.
- Do not add hardcoded machine paths, committed secrets, cloud inference,
  telemetry, accounts, or camera recording.
- Do not add game memory editing, unauthorized DLL injection, or anti-cheat
  bypasses. Review licenses before adding models, SDKs, or binaries.
- No NVIDIA-only requirement. CPU fallback must always remain functional.
- Prefer editing existing files over creating new ones. Follow the existing
  C++20/Qt 6/CMake style; avoid excessive abstractions and boilerplate comments.

## Environment facts

- Primary target is Windows x64 with a standard webcam; Linux is the local
  development environment and GitHub Actions supplies the Windows x64 build
  runner. Neither environment has a physical webcam, so live capture/tracking
  remains unverified. The Linux sandbox has no display server, Windows compiler,
  or game installs; offscreen Qt software rendering works.
- Dependency setup in this sandbox lives under ignored `.tools/` (Qt 6.8.3,
  static OpenCV 4.12.0, Python venv with CMake/Ninja/aqtinstall, sysroot libs).
  `.tools/` is local tooling and must not be committed.
- Verified build/test commands and environment variables are in
  `DEVELOPMENT.md`. The `build-app` directory was configured for apps + tests;
  `build-vision` was an earlier vision-only build. Reconfigure if removed.
- Machine has limited command time (5 min). Build with `--parallel 2` and keep
  output logs under `.tools/logs/`.

## Architecture cheat sheet

- `src/core`: `types.hpp`, `rotation`, `response_curve`, `one_euro_filter`,
  `tracking_pipeline`, `protocol`. Core owns canonical coordinates, neutral
  calibration in SO(3), per-axis shaping, smoothing, and loss/reacquire.
- `src/vision`: `camera` (OpenCV VideoCapture + OS enumeration), `face_detector`
  (YuNet via `FaceDetectorYN`), `head_pose_solver` (solvePnP + generic 5-point
  model), `tracking_engine` (capture and processing threads, single pending
  frame slot, preview overlay, UDP output, `EngineSnapshot`).
- `src/app`: `AppController` bridges QML to the engine, persists settings via
  QSettings (`DriveSight` / `Drive-Sight`), polls snapshots every 33 ms.
  `Main.qml` has ten pages; use the inline components in that file.
- Canonical pose: yaw right positive, pitch up positive, roll toward right
  shoulder positive, X right, Y up, Z forward (mm), all relative to neutral.
  See `ARCHITECTURE.md` for camera conversions.
- OpenTrack UDP: 48 bytes, six little-endian float64 (`x,y,z` cm; `yaw,pitch,roll`
  degrees). FreeTrack 2.0: 108-byte serialization exists; Windows shared-memory
  writer does not.

## Checks to run after changes

Use the smallest relevant check:

```bash
export PATH="$PWD/.tools/venv/bin:$PATH"
export PKG_CONFIG_PATH="$PWD/.tools/pkgconfig"
export LD_LIBRARY_PATH="$PWD/.tools/sysroot/usr/lib/x86_64-linux-gnu:$PWD/.tools/Qt/6.8.3/gcc_64/lib"
cmake --build build-app --parallel 2
ctest --test-dir build-app --output-on-failure
```

For QML changes also run `./build-app/DriveSight --smoke-test` with the runtime
environment in `DEVELOPMENT.md`, and inspect offscreen screenshots with
`DRIVESIGHT_SMOKE_PAGE` / `DRIVESIGHT_SMOKE_SCREENSHOT` when useful. Keep the
smoke test honest: it verifies QML loading, not live tracking.

## Windows packaging and release

- `.github/workflows/windows-release.yml` builds and tests the Windows x64
  package on GitHub Actions: Qt 6.8.3 (MSVC 2022), OpenCV 4.12.0 official
  binaries, MSVC runtime, windeployqt, ZIP, and Inno Setup installer
  (`packaging/windows/Drive-Sight.iss`). It smoke-tests the staged folder (native
  Windows platform + software renderer for the screenshot), the extracted ZIP,
  and the silently installed app (offscreen platform).
- The workflow is manual `workflow_dispatch` only (no push trigger). Use
  `publish_release=false` to build/check; `publish_release=true` creates the
  `v0.1.0` GitHub release after all build and package checks pass.
- The app executable is named `DriveSight` (`DriveSight.exe` on Windows). The
  diagnostic receiver stays `drive_sight_udp_receiver`.
- GitHub API commits and build runs are the release route from this environment;
  local git has no push credentials. Never print or commit credentials.

## Next work priorities

1. First Windows hardware validation: test webcam enumeration/capture/reconnect
   on a physical machine, record real FPS/latency/pose behavior, and update
   `DEVELOPMENT_STATUS.md` with the results.
2. Refine live pose accuracy and axis conventions from real head movement;
   add per-camera intrinsics and better landmarks when a clean model is chosen.
3. Build FreeTrack shared-memory writer and profile persistence/import-export;
   complete graphical response curves; legal review of NPClient compatibility.
4. Only after a real game test, change a row in `COMPATIBILITY.md` from
   unverified to verified and record game version, protocol, and settings.
