# Drive-Sight Architecture

## Goals

Drive-Sight separates tracking logic from vision code, camera capture, game
output, and the desktop interface. A headless core must be testable without Qt
or a camera, and future eye tracking, profiles, and output adapters must plug
into the same pipeline without rewriting tracking math.

## Repository layout

```text
CMakeLists.txt
src/
  core/
    include/drivesight/core/
      types.hpp              Shared pose, axis, mode, and settings types
      rotation.hpp           Camera-frame rotation helpers and Euler conversions
      response_curve.hpp     Monotone cubic curve over [-1, 1]
      one_euro_filter.hpp    Adaptive low-pass filter
      tracking_pipeline.hpp  Calibration, axis shaping, smoothing, loss recovery
      protocol.hpp           OpenTrack UDP and FreeTrack 2.0 byte layouts, UDP sender
    src/                     Implementations
  vision/
    include/drivesight/vision/
      camera.hpp             OpenCV capture wrapper and device enumeration
      face_detector.hpp      YuNet detector wrapper
      head_pose_solver.hpp   PnP head pose estimator
      tracking_engine.hpp    Capture/processing threads and EngineSnapshot
    src/
  app/
    main.cpp                 Qt entry point and smoke-test hook
    app_controller.hpp/.cpp  QML-facing controller, persisted settings, preview bridge
    frame_image_provider.*   image://frame/ preview provider
    qml/Main.qml             Native interface and 3D orientation canvas
    resources.qrc
  tools/
    udp_receiver.cpp         OpenTrack UDP diagnostic receiver
tests/
  core_tests.cpp             Core math, pipeline, and protocol checks
  vision_tests.cpp           Synthetic PnP and static-image YuNet checks
assets/
  models/                    YuNet ONNX model and MIT license
  testdata/                  CC BY 3.0 static test portrait and attribution
  licenses/                  OpenCV and LGPLv3 license texts
docs/images/                 Rendered interface captures
```

## Runtime data flow

```text
Camera device
   │ OpenCV VideoCapture (capture thread, MSMF on Windows, V4L2 on Linux)
   ▼
Single-slot pending frame (newest frame wins; old pending frame is counted as dropped)
   │ condition variable
   ▼
Processing thread
   ├─ FaceDetector (YuNet 2023mar, OpenCV DNN CPU) → 5 landmarks + score
   ├─ HeadPoseSolver (solvePnP + generic 5-point face model) → raw 6-DoF pose
   ├─ TrackingPipeline
   │    ├─ Neutral rotation and translation removal (SO(3) for rotation)
   │    ├─ Per-axis enable, deadzone, inversion, sensitivity, cubic curve, limit
   │    ├─ One Euro smoothing with speed-adaptive cutoff
   │    ├─ Confidence smoothing and loss hold
   │    └─ Reacquisition ramp from held pose to filtered pose
   ├─ UdpOutput (optional, 48-byte OpenTrack UDP packet)
   └─ Annotated preview + EngineSnapshot (mutex protected)
          │
          ▼
Qt GUI thread: 33 ms poll → AppController properties / signals → QML
```

The tracking engine has no Qt dependency. `AppController` polls
`EngineSnapshot`; QML never blocks on camera capture or inference. The preview
is passed through a `QQuickImageProvider` (`image://frame/<revision>`) and is
downscaled to at most 960 pixels wide before conversion for display.

## Threading model

- **GUI thread:** Qt event loop, QML, controller polling, QSettings, preview
  image conversion.
- **Capture thread:** owns the `Camera` and `cv::VideoCapture`. It reads frames,
  overwrites a single pending frame, and increments a dropped-frame counter when
  an unprocessed frame is replaced. On read failure it retries and attempts to
  reopen the device once per second.
- **Processing thread:** owns `FaceDetector`, `HeadPoseSolver`,
  `TrackingPipeline`, and `UdpOutput`. It waits for the newest frame, runs
  inference and pose estimation, updates the snapshot, and sends output. It
  never accumulates a queue of old frames.
- **Synchronization:** a pending-frame mutex/condition variable, a snapshot
  mutex, a settings mutex with a dirty flag, atomics for preview options and
  recenter requests, and a mutex around the QImage handoff to the provider.
- `TrackingEngine::stop()` clears the stop flag, wakes the condition variable,
  joins both threads, releases the camera, and clears pending data. Recenter is
  consumed only when a valid face pose is available; a completion counter lets
  the controller distinguish a new capture from an older calibration.

## Coordinate conventions

The vision solver works in the OpenCV camera frame: `+X` image right, `+Y` image
down, `+Z` away from the camera.

Drive-Sight's canonical pose, exposed to the UI and protocols, is:

- Yaw: positive when looking toward the driver's right.
- Pitch: positive when looking up.
- Roll: positive when the head tilts toward the driver's right shoulder.
- `+X`: right translation in millimetres.
- `+Y`: up translation in millimetres.
- `+Z`: forward toward the screen in millimetres.

`cameraRotationFromCanonical()` builds a camera-frame rotation using
`Rz(-roll) * Ry(yaw) * Rx(-pitch)`. `canonicalFromCameraRotation()` extracts the
angles back. Camera-to-canonical translation negates all three components
because the camera faces the driver: the driver's right is camera `-X`, up is
camera `-Y`, and forward toward the screen is camera `-Z`.

Neutral calibration stores the neutral camera rotation matrix and translation.
A later raw pose becomes `R_neutral^T * R_raw` for rotation and
`R_neutral^T * (t_raw - t_neutral)` for translation. This removes the neutral
orientation in SO(3) rather than only subtracting Euler angles.

### Per-axis shaping

For each axis:

1. Disabled axis → zero.
2. Apply deadzone: values inside the threshold become zero; outside, subtract
   the threshold magnitude.
3. Apply inversion, then sensitivity.
4. Normalize by the axis limit, clamp to `[-1, 1]`.
5. Evaluate the axis cubic response curve over `[-1, 1]`.
6. Multiply by the limit and clamp.

The default curves are linear. `ResponseCurve` is a monotone cubic Hermite
(PCHIP) interpolation with protected endpoints at `x = -1` and `x = +1`.

### Filtering and loss handling

`OneEuroFilter` applies a low-pass filter with cutoff
`minCutoff + beta * |filteredDerivative|`. Smoothing in the UI maps
quadratically from a calm minimum cutoff (0.55 Hz) to responsive cutoffs
(16 Hz rotation, 12 Hz translation). Rotation uses `beta = 0.015`; translation
uses `beta = 0.005`.

- First valid sample snaps to the shaped pose so startup has no filter lag.
- Invalid samples hold the last valid pose, set `valid = false`, and decay
  confidence with a 0.20 s time constant. No sudden jump is injected.
- Reacquisition resets filters to the new shaped pose and blends from the held
  pose with a smoothstep ramp. A gap within `lossTimeoutMs` uses 40% of
  `reacquireRampMs`; a longer gap uses the full ramp. The default gain is 280 ms.
- Capturing a new neutral clears filter and loss history; the next frame snaps
  to zero relative to the new neutral.

## Vision components

### Face detection

`FaceDetector` wraps OpenCV `FaceDetectorYN` with a YuNet 2023mar ONNX model
(MIT, from OpenCV Zoo). The detector is configured with a score threshold of
0.6, NMS threshold of 0.3, and top-K of 5000. If several faces are present, the
highest-scoring face is selected. Output is a bounding box, score, and five
landmarks in YuNet order: right eye, left eye, nose tip, right mouth corner,
left mouth corner.

### Head pose

`HeadPoseSolver` uses `cv::solvePnP` with `SOLVEPNP_SQPNP` and a generic adult
face model in millimetres: eyes `(±32, 0, 0)`, nose tip `(0, 48, -25)`, and
mouth corners `(±29, 82, -5)` in a face frame with `+X` image right, `+Y` down,
and `+Z` into the head. The camera matrix assumes a pinhole camera with
principal point at image center and focal length derived from a 60 degree
horizontal field of view. Reprojection RMSE is computed and used in confidence
(`score * clamp(1 - rmse / 20, 0, 1)`). A solve is rejected when reprojection
RMSE exceeds 15 px, confidence is at most 0.1, face scale is too small, landmarks
leave the frame, or the estimated distance is outside 50–5000 mm.

This is a practical first solver, not a calibrated identity-specific face
model. Per-camera intrinsics and robust dense landmarks are future work.

### Camera management

`Camera::open()` tries MSMF on Windows, V4L2 on Linux, and
AVFoundation on macOS. It requests MJPEG, the selected resolution and FPS, and a
buffer size of one, then performs a probe read to reject devices that open but
deliver no frames. The actual negotiated format is reported separately from the
request.

Device enumeration reads `/sys/class/video4linux` names on Linux, Media
Foundation friendly names on Windows, and falls back to probing indices 0–4.
Windows Media Foundation enumeration and the MSMF capture path
compile and link on the Windows CI runner, but have not been exercised with a
physical camera.

## Game output

### OpenTrack UDP (implemented)

`serializeOpenTrackUdp()` writes 48 bytes: six little-endian IEEE-754 doubles
(`x, y, z` in centimetres, then `yaw, pitch, roll` in degrees). NaN and infinity
are written as zero. `UdpOutput` uses a connected UDP socket to
`127.0.0.1:<port>` (default 4242) and is cross-platform (WinSock/POSIX). The
output format follows the OpenTrack wiki's documented UDP packet. It is a
tracker-to-OpenTrack (or compatible receiver) protocol; it is not natively
consumed by most target games.

### FreeTrack 2.0 shared memory (experimental Windows writer)

`serializeFreeTrackSharedMemory()` produces the 108-byte `FT_SharedMem` layout:
DataID, camera dimensions, yaw/pitch/roll in radians, X/Y/Z in millimetres, raw
pose fields, marker points, and the legacy trailer. FreeTrack defines positive
yaw and roll to the left, so the serializer negates canonical yaw and roll.
Tests verify byte offsets and values. The Windows writer publishes the final six axes using the OpenTrack bridge sign convention. Bundled
client DLLs are excluded.

### TrackIR NPClient (not implemented)

The TrackIR NPClient API is proprietary and historically reverse engineered by
third-party projects. NaturalPoint's SDK EULA restricts competitive use and
reverse engineering, and the TrackIR software EULA restricts use with
emulators. Drive-Sight does not ship or call NaturalPoint binaries, does not
inject DLLs, and does not manipulate game memory. Any future clean-room NPClient
compatibility layer needs a legal review and a deliberate distribution
decision. See [COMPATIBILITY.md](COMPATIBILITY.md).

## Interface architecture

`src/app/qml/Main.qml` is a single QML document using inline components for
reusable controls (panel, button, combo box, slider, checkbox, metric block,
data row, axis readout, pose comparison row). It avoids Qt Quick Controls
styles beyond Basic and avoids Qt Quick 3D. The dashboard uses a QML `Canvas`
that projects a head ellipsoid wireframe and facial markers from the live yaw,
pitch, and roll values.

The app controller exposes typed Q_PROPERTY readings and settings plus
Q_INVOKABLE actions (`startTracking`, `stopTracking`, `refreshCameras`,
`recenter`, `resetHeadSettings`). Preview options update atomics live; camera,
resolution and frame rate changes restart an active engine. UDP changes apply on the processing thread; head-shaping controls
forward settings to the running pipeline without a restart. Settings persist
through `QSettings` under organization `DriveSight`, application `Drive-Sight`.

## Non-goals and constraints

- No Electron, browser engine, web server, cloud inference, or account.
- No game memory editing, unauthorized DLL injection, or anti-cheat bypass.
- No synthetic tracking data or placeholder values shown as real.
- No NVIDIA-only requirement. The current backend is CPU only; DirectML and
  ONNX Runtime are candidates for later acceleration where supported.
- No hardcoded development-machine paths in project files. The development
  container's toolchains live under ignored `.tools/` and are supplied through
  CMake/env options.

## Key technical decisions

1. **YuNet + 5-point PnP first.** MIT-licensed ONNX model, small (228 KB),
   direct OpenCV support, no BFM/InsightFace non-commercial weights. Gives a
   genuine 6-DoF pipeline now while leaving a clean interface for dense
   landmarks or ONNX Runtime later. Tradeoff: five points give limited pose
   accuracy and no eyelid/iris data.
2. **Qt Quick Canvas instead of Qt Quick 3D.** Keeps the UI in LGPLv3 Qt
   modules and avoids adding a 3D runtime dependency for a simple orientation
   display.
3. **Newest-frame-wins concurrency.** A bounded single slot prevents latency
   growth when inference is slower than capture; dropped frames are exposed as
   a measured diagnostic.
4. **Core independent of UI and vision.** Math, curves, smoothing, calibration,
   and protocol serialization are tested without camera hardware.
5. **Genuine controls only.** Pages for not-yet-built features are explicitly
   marked unavailable instead of presenting inert controls.

## Eye measurements and output

On the processing thread, YuNet locates two eye regions. A contrast-weighted
dark-pixel centroid is projected onto the eye-line axes and divided by eye
separation. A five-point calibration uses twelve samples per target, rejects
unstable or indistinguishable samples and maps the result to normalized axes.
A low-pass filter smooths the result. Head motion and blinks can contaminate
the measurement. No dedicated iris network or blink classifier is present.

Eyes-only maps horizontal and vertical movement to ±25° and ±15° and skips
UDP on missing measurements. Combined mode adds up to ±10° and ±6° to head
output. The controller serializes engine transitions with a future polled by
the GUI timer. Windows device identifiers remain in memory for reconnect.
