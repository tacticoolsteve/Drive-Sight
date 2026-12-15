# Drive-Sight Roadmap

Status values: `[done]` implemented and covered by automated checks in this
environment; `[partial]` implemented but missing controls, integration, or
hardware validation; `[planned]` designed in the architecture but not built.

Phase ordering follows the product requirements. A checked item does not mean
live webcam or in-game validation has occurred; see `DEVELOPMENT_STATUS.md`.

## Phase 1 — Foundation

- [done] Research dependencies, models, licenses, and tracking protocols
- [done] Establish modular C++20 architecture and CMake build
- [done] Native Qt 6 Quick desktop shell with all ten navigation sections
- [done] Camera discovery and capture layer (Linux sysfs/V4L2, Windows Media
  Foundation enumeration, OpenCV capture)
- [done] Windows x64 release build, portable ZIP, Inno Setup installer, and
  GitHub Actions build/smoke-test workflow
- [partial] Windows Media Foundation camera capture validation on hardware
- [done] Live camera capture path with format requests, reconnect attempts, and
  newest-frame-wins worker design
- [done] YuNet facial landmark detector wrapper (CPU OpenCV DNN)
- [done] Diagnostics: capture/process FPS, inference and processing time,
  end-to-end latency, dropped frames, confidence, backend labels, logging via
  status/error fields
- [done] Core and vision automated tests, diagnostic UDP receiver
- [partial] Live webcam validation (no webcam in the development container)
- [partial] Camera exposure/brightness/contrast controls

## Phase 2 — Functional Head Tracking

- [done] Six-DoF pose estimation from facial landmarks through solvePnP
- [done] Canonical coordinate conventions and rotation round-trip tests
- [done] Neutral head calibration in SO(3)
- [done] One Euro smoothing and confidence-aware loss handling
- [done] Per-axis deadzone, inversion, sensitivity, limits, and monotone cubic
  response curves in the core
- [partial] Live head tracking UI: dashboard overlay, 6-axis readouts, 3D
  orientation canvas, smoothing/sensitivity/deadzone/inversion controls
- [partial] First functional output adapter: OpenTrack-compatible UDP sender
  and diagnostic receiver are implemented; live app-to-receiver output requires
  a physical camera
- [planned] Graphical response-curve editor and curve persistence
- [planned] Per-camera intrinsic calibration instead of a fixed 60 degree FOV
- [planned] Dense facial landmarks and improved pose accuracy
- [planned] Live webcam accuracy and stability measurements on target hardware

## Phase 3 — Game Integration

- [planned] FreeTrack 2.0 shared-memory writer and registry setup on Windows
  (byte layout and serialization exist; OS mapping is not wired)
- [planned] Legal review and clean-room TrackIR NPClient research, only if
  permitted and appropriate; no proprietary SDK binaries
- [planned] Persistent game profiles with import/export and documented schema
- [planned] Executable detection and automatic profile switching
- [planned] Default starting profiles for Assetto Corsa, American Truck
  Simulator, Euro Truck Simulator 2, and BeamNG.drive, marked unverified until
  tested in-game
- [planned] Global hotkeys for recenter, pause/resume, tracking toggles, and mode
  switching
- [planned] Controller/steering-wheel button support research
- [planned] In-game validation for Assetto Corsa and American Truck Simulator
  using the protocol each game actually accepts

## Phase 4 — Eye Tracking

- [planned] Clean-licensed eye/iris landmark or gaze model integration
- [planned] Horizontal/vertical gaze, left/right eye, iris position, blink state,
  and eye confidence
- [planned] Guided multi-point screen calibration with validation
- [planned] Head movement compensation and individual eye geometry handling
- [planned] Blink suppression, partial occlusion handling, lighting robustness
- [planned] Eye-only mode
- [planned] Combined eye/head mode with separate sensitivities, weighting,
  deadzones, maximum eye-driven rotation, dwell thresholds, and smooth return
- [planned] Combined rotation logic that avoids double-counting head movement
- [planned] Honest accuracy documentation based on measurements

## Phase 5 — Application Polish

- [partial] Professional dark motorsport-inspired interface, responsive layout,
  high-DPI Qt support
- [planned] Complete interactive calibration wizard stages and quality feedback
- [planned] Response curve presets, copy between axes, per-axis reset UI
- [planned] Persistent calibration profiles and recalibration UX
- [planned] Profile import/export UI
- [planned] Tracking stability improvements from real webcam recordings
- [planned] Performance optimization and backend selection (ONNX Runtime /
  DirectML candidate on Windows, CPU fallback)
- [planned] Expanded compatibility verification matrix
- [planned] Camera driver controls and improved device naming

## Phase 6 — Distribution

- [done] Windows release build and portable package
- [done] Installer and dependency bundling
- [done] Deployment of Qt plugins, QML modules, OpenCV/model assets, and
  license texts
- [done] User documentation and quick-start guide
- [done] GitHub release workflow
- [planned] Final license selection for Drive-Sight's own source code
- [planned] Code signing for the Windows installer
