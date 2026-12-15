# Third-Party Notices

Drive-Sight 0.3.1 uses the following third-party components. No overall license
has yet been selected for Drive-Sight's own source code. This file records
dependency licenses and obligations found during development; review it again
before any binary distribution or release.

## OpenCV 4.12.0 — Apache License 2.0

- Used modules: core, imgproc, imgcodecs, calib3d, objdetect, dnn, videoio.
- License: Apache License, Version 2.0.
- Copyright: OpenCV contributors (see upstream `LICENSE` and `NOTICE` files).
- Full license text: [assets/licenses/OpenCV-LICENSE.txt](assets/licenses/OpenCV-LICENSE.txt).
- Source: https://github.com/opencv/opencv/tree/4.12.0
- The development build statically linked OpenCV libraries. Distributing a
  binary that includes OpenCV requires including the Apache-2.0 license, any
  upstream NOTICE content, and attribution for modified files if OpenCV was
  modified. No OpenCV binaries are committed to this repository.

## Qt 6.8.3 — GNU LGPL v3

- Used modules: Qt Core, Qt Gui, Qt Qml, Qt Quick, Qt Quick Controls 2,
  Qt Quick Layouts. Only LGPLv3-compatible modules are used. Qt Quick 3D,
  Qt Graphs, and other GPL-only or commercial-only modules are not used.
- License: GNU Lesser General Public License v3.0 (or commercial terms from
  The Qt Company).
- Full LGPLv3 text: [assets/licenses/LGPL-3.0.txt](assets/licenses/LGPL-3.0.txt).
- Qt is dynamically linked. Under LGPLv3, binary distributions must allow the
  user to replace the Qt libraries, include the LGPL text and notices, and
  provide corresponding source or a valid written offer for the exact Qt
  version used. The deployment packaging phase must satisfy these obligations.
  No Qt binaries are committed to this repository.

## YuNet 2023mar face detection model — MIT

- File: `assets/models/face_detection_yunet_2023mar.onnx`
- SHA-256: `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4`
- License: MIT. Full text: [assets/models/LICENSE.yunet](assets/models/LICENSE.yunet).
- Upstream: OpenCV Zoo, `models/face_detection_yunet` (by Shiqi Yu / OpenCV
  contributors). https://github.com/opencv/opencv_zoo
- The ONNX model is redistributed unmodified with its license file. It is
  executed by OpenCV DNN on the CPU; no ONNX Runtime binary is bundled.

## Static test portrait — CC BY 3.0

- File: `assets/testdata/portrait.jpg` (960x1307), official portrait of Barack
  Obama by Pete Souza, White House.
- Source: https://commons.wikimedia.org/wiki/File:Official_portrait_of_Barack_Obama.jpg
  (via Wikimedia thumbnail URL).
- License: Creative Commons Attribution 3.0 Unported. https://creativecommons.org/licenses/by/3.0/
- Attribution and modification note: [assets/testdata/README.md](assets/testdata/README.md).
- Used only by `drive_sight_vision_tests` as a static input image. It is not
  loaded by the application at runtime.

## Protocol references (no third-party code bundled)

- OpenTrack UDP packet layout: opentrack wiki and `tracker-udp` source
  (https://github.com/opentrack/opentrack). Drive-Sight implements the small
  documented wire format independently.
- FreeTrack 2.0 shared-memory layout: researched from opentrack's
  `freetrackclient/fttypes.h` / `proto-ft` protocol documentation. Drive-Sight
  implements the byte layout independently; no FreeTrack or opentrack binaries
  are included. The Windows writer uses the documented layout independently.
- NPClient64.dll is a standalone modified GPL-3.0 game client derived from
  https://github.com/bohbotoly/ETS-HeadTracker and opentrack/linuxtrack.
  Both distributions include corresponding source, build instructions,
  modification details and the license in client/. No NaturalPoint SDK
  or proprietary binary is included.

## Planned or optional components (not included in 0.3.1)

- **ONNX Runtime** — MIT; candidate for non-OpenCV inference backends. Would
  require including its MIT license and binary notices.
- **DirectML** — Microsoft proprietary redistributable with separate license
  terms; candidate for AMD/Intel/NVIDIA GPU acceleration on Windows. Must be
  reviewed before bundling.
- **SimConnect** — Microsoft Flight Simulator SDK; separate redistribution
  terms. Not bundled.

## Build tools in the development container (not distributed)

The sandbox used Python packages `cmake` (BSD-3-Clause), `ninja` (Apache-2.0),
and `aqtinstall` (LGPL-3.0) only as local build tooling under ignored `.tools/`.
They are not part of Drive-Sight or any release artifact.

## Windows runtime distribution

The candidate uses dynamic Qt 6.8.3 DLLs and QML plugins. Users may replace
them with compatible builds and debug modifications. See the bundled LGPL
and [GPL terms](assets/licenses/GPL-3.0.txt). Qt source archives for this
version are at https://download.qt.io/archive/qt/6.8/6.8.3/submodules/
(qtbase, qtdeclarative and qtsvg). Review corresponding source availability
and third-party component notices before public distribution.

OpenCV is supplied as opencv_world4120.dll. No FFmpeg video plugin, debug
OpenCV runtime or additional eye weights are shipped. Eye localization uses
the MIT-licensed YuNet model followed by local image processing.

The x64 Visual C++ 14.44 runtime, Microsoft D3D compiler, DXIL and DXCompiler
are Microsoft components distributed under their applicable redistributable
terms. Inno Setup builds the unsigned installer. No development toolchain
is included in the installed application.
