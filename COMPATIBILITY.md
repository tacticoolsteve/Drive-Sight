# Game Compatibility Matrix

## Verification status definitions

- **Verified** — tested by Drive-Sight in the named game version, with the
  protocol and configuration recorded. **No game is verified yet.**
- **Researched** — external documentation, source code, or community reports
  indicate the game-side interface and configuration. Drive-Sight has not
  tested it.
- **Planned / theoretical** — plausible based on the game's engine or
  community mods, but not verified.

Drive-Sight 0.1.0 implements an **OpenTrack-compatible UDP output** and the
**byte serialization** for FreeTrack 2.0 shared memory. It does **not** yet
implement a FreeTrack shared-memory writer, a TrackIR NPClient-compatible DLL,
or SimConnect output. OpenTrack UDP is normally consumed by OpenTrack or a
community mod, not directly by the target games listed below. Therefore the
Drive-Sight integration status for every game is **not verified / no in-game
compatibility claimed**.

The matrix records what each game accepts, based on the research below. Treat
secondary sources as leads to verify in the actual game build; do not turn
"researched" into "verified" without a real game test.

## Matrix

| Game | Game-side protocol(s) researched | Axes accepted | Required game configuration | Integration limitations / uncertainty | Drive-Sight status |
|---|---|---|---|---|---|
| Assetto Corsa | TrackIR/FreeTrack-style NPClient interface (researched; not verified by Drive-Sight) | Typically 6-DoF head pose (yaw, pitch, roll, X/Y/Z) | Start tracker before game; head-tracking module/settings in Content Manager | Community/vendor reports; no first-party protocol document located. Needs NPClient-compatible client layer. | Not implemented, unverified |
| Assetto Corsa Competizione | TrackIR/FreeTrack-style interface; Real Head Motion supports an `enableTrackIR` flag | 6-DoF head pose (game-camera limitations apply) | `Documents/Assetto Corsa Competizione/Config/cameraSettings.json` → `"enableTrackIR": 1`; camera view settings | `enableTrackIR` evidence comes from a third-party Real Head Motion author post; TrackIR support arrived post-launch. | Not implemented, unverified |
| Assetto Corsa EVO | Native TrackIR support added in v0.9.1 (Sep 2026, per Kunos news); community UDP mod existed earlier | TrackIR head pose; community mod reads 48-byte OpenTrack UDP on port 4242 | TrackIR tab/settings in game for native support; community mod requires its own installation | Reports conflict on whether third-party NPClient emulators work with v0.9.1 and whether FreeTrack-only vs NPClient-only is needed. Native game is not an OpenTrack UDP receiver. | OpenTrack UDP sender exists; no in-game test; native TrackIR adapter not built |
| American Truck Simulator | TrackIR/FreeTrack (NPClient) | 6-DoF head pose | `config.cfg` in Documents → `uset g_trackir "1"`; bind a key to "Activate Head Tracking" | Game rewrites `config.cfg` on exit; users report marking it read-only. Requires NPClient compatibility layer, which is not built. | Not implemented, unverified |
| Euro Truck Simulator 2 | TrackIR/FreeTrack (NPClient) | 6-DoF head pose | `config.cfg` in Documents → `uset g_trackir "1"`; bind activation key | Same config rewrite caveat; Tobii entry is unrelated hardware eye tracking. Requires NPClient compatibility layer. | Not implemented, unverified |
| BeamNG.drive | TrackIR (proprietary client points) | TrackIR 6-DoF; game applies positional offsets in supported cameras | Launch tracker before game | Community/staff reports: works in interior and orbit cameras; positional TrackIR offsets ignored while native VR is used (v0.30.3 note). Needs NPClient-compatible layer. | Not implemented, unverified |
| iRacing | TrackIR (NPClient) | 6-DoF head pose | Enable head tracking in sim options; start tracker first | Exact current settings label not verified from an iRacing-owned doc. Needs NPClient-compatible layer; anti-cheat considerations for any DLL. | Not implemented, unverified |
| Automobilista 2 | TrackIR (NPClient) | 6-DoF; camera restrictions vary by build | Start tracker before game; TrackIR software historically needed a game-list update | Early builds only allowed tracking in helmet cam; later changelog added TrackIR camera options. Current restrictions not verified first-hand. | Not implemented, unverified |
| Le Mans Ultimate | Native TrackIR support added in v1.1 (Sep 2025, per official changelog) | TrackIR head pose | Enable/start TrackIR tracking in game and run tracker before game | Official changelog confirms support, but third-party NPClient emulation is not tested by Drive-Sight. | Not implemented by Drive-Sight, unverified |
| RaceRoom Racing Experience | TrackIR (NPClient) | TrackIR head pose | Tracker before game; historically update TrackIR game list for a RaceRoom profile | Evidence mostly from 2013 changelog and third-party tracking guides; no current first-party doc verified. | Not implemented, unverified |
| Microsoft Flight Simulator 2020 | Native TrackIR; additionally a separate SimConnect camera/data API | TrackIR head pose; SimConnect Camera API supports relative camera poses | Enable head tracking in cockpit camera settings; for opentrack output, use TrackIR-only interface mode | SimConnect output is separate and requires the SimConnect SDK; compatibility of opentrack's SimConnect output with MSFS 2024 is uncertain. Needs NPClient layer or SimConnect adapter. | Not implemented, unverified |
| Microsoft Flight Simulator 2024 | Native TrackIR (confirmed by developers at launch); SimConnect Camera API in SDK | TrackIR head pose | Enable head tracking; update TrackIR game list/profile per community reports; opentrack users report needing TrackIR-only mode | Third-party client emulation details not verified by Drive-Sight. SimConnect head-tracking path uncertain. | Not implemented, unverified |
| DCS World | TrackIR/FreeTrack (NPClient); historical encrypted TrackIR interface | TrackIR axes (configured in game controls) | Start tracker with both NPClient interfaces available as needed; map head axes in Options → Controls | Some titles need Axis inversion; DCS has historically used NaturalPoint's encrypted interface, so a minimal FreeTrack-only implementation may not work. | Not implemented, unverified |
| Elite Dangerous | TrackIR (NPClient); FreeTrack-only interface often not detected | TrackIR head pose | Use TrackIR-compatible interface mode; tracker before game | opentrack wiki cites Elite Dangerous as a case needing TrackIR interface, not FreeTrack-only. Requires NPClient-compatible layer. | Not implemented, unverified |
| Farming Simulator (FS19/FS22/FS25) | Built-in TrackIR/FreeTrack-style interface; FS25 also supports Tobii | Head tracking 6-DoF subject to game camera limits | FS25: enable head tracking in settings or `game.xml` `<headTracking active="true" trackir="true" tobiieyex="true"/>`; cab view only | Config examples are community guides; exact version differences need live testing. Requires an interface the game loads. | Not implemented, unverified |

## Protocol findings

### OpenTrack UDP (implemented in Drive-Sight)

- Packet: 48 bytes, six little-endian IEEE-754 doubles in this order:
  `x, y, z` in **centimetres**, then `yaw, pitch, roll` in **degrees**.
- No header or checksum.
- Source: [opentrack wiki — UDP Protocol](https://github.com/opentrack/opentrack/wiki/UDP-Protocol)
  and the receiver in [opentrack `tracker-udp`](https://github.com/opentrack/opentrack/blob/master/tracker-udp/ftnoir_tracker_udp.cpp).
- Drive-Sight validates serialization and the diagnostic receiver. Axis sign
  conventions in OpenTrack may differ from Drive-Sight's canonical signs; use
  per-axis inversion in OpenTrack or Drive-Sight if needed. This has not been
  tested with OpenTrack itself.
- None of the target games natively consume OpenTrack UDP, except community
  mods such as [assetto-corsa-evo-headtracking](https://github.com/itsloopyo/assetto-corsa-evo-headtracking).

### FreeTrack 2.0 shared memory (byte layout in Drive-Sight; writer not wired)

- Mapping name: `FT_SharedMem`; mutex: `FT_Mutext` (misspelling is part of the
  protocol); total size 108 bytes.
- `FTData` is 92 bytes: `uint32 DataID`, `int32 CamWidth`, `int32 CamHeight`,
  then float32 yaw/pitch/roll (radians), X/Y/Z (millimetres), raw pose fields,
  and eight marker coordinates. A trailer adds `int32 GameID`, `uint8 table[8]`,
  and `int32 GameID2`.
- Signs per header comments: yaw positive to the left, pitch positive up, roll
  positive to the left. Drive-Sight negates canonical yaw/roll when serializing.
- Reference: [opentrack `freetrackclient/fttypes.h`](https://github.com/opentrack/opentrack/blob/master/freetrackclient/fttypes.h)
  and [proto-ft writer](https://github.com/opentrack/opentrack/blob/master/proto-ft/ftnoir_protocol_ft.cpp).
- Games typically expect `freetrackclient.dll`/`freetrackclient64.dll` and/or a
  registry path (`HKCU\Software\Freetrack\FreetrackClient\Path`). Drive-Sight
  0.1.0 only builds and tests the byte array; it does not create the mapping,
  write the registry, or ship client DLLs.

### TrackIR NPClient (not implemented)

- Games load `NPClient.dll`/`NPClient64.dll` from the path in
  `HKCU\Software\NaturalPoint\NATURALPOINT\NPClient Location`.
- opentrack's clean-room `NPClient` reimplementation exports `NP_*` functions
  and reads `FT_SharedMem`; the exact API includes checksum/XOR paths for titles
  using application keys.
- References: [opentrack `contrib/trackir-client/client.c`](https://github.com/opentrack/opentrack/blob/master/contrib/trackir-client/client.c),
  [opentrack `contrib/npclient/npclient.c`](https://github.com/opentrack/opentrack/blob/master/contrib/npclient/npclient.c),
  [FreePIE NPClient implementation](https://github.com/AndersMalmgren/FreePIE/blob/master/Lib/TrackIR/NPClient/NPClient.cpp).
- These details come from third-party reverse engineering, not an official
  public NaturalPoint API document. Drive-Sight does not include any
  NaturalPoint binary or SDK.

### NaturalPoint / TrackIR legal notes

- The [TrackIR SDK EULA](https://www.trackir.com/sdkeula) (as published) prohibits
  reverse engineering and using the SDK to create or enable competitive
  products.
- The [TrackIR software EULA](https://www.trackir.com/eula) restricts use of
  NaturalPoint software with non-NaturalPoint hardware or emulators. This
  restricts NaturalPoint software, not automatically an independent
  clean-room implementation, but the area is legally contested.
- FreeTrack's history: FreeTrack supported only the early unencrypted interface;
  NaturalPoint later supplied an encrypted interface, breaking FreeTrack.
- opentrack's `NPClient.dll` reimplementation is ISC-licensed, and the maintainer
  notes it is whitelisted by several anti-cheat systems, while rebuilding it may
  change that. A new Drive-Sight DLL would need separate anti-cheat and legal
  review.
- Drive-Sight policy: no game memory manipulation, no unauthorized DLL
  injection, no anti-cheat bypasses, no distribution of proprietary SDK
  binaries.

### SimConnect (not implemented)

- Microsoft Flight Simulator 2020/2024 has an official Software Development Kit
  with a Camera API (relative 6-DOF camera control). List: [MSFS 2024 SimConnect SDK](https://docs.flightsimulator.com/msfs2024/flighting/programming-apis/simconnect/simconnect-sdk)
  and [Camera API](https://docs.flightsimulator.com/msfs2024/html/6_Programming_APIs/SimConnect/API_Reference/Camera/Camera_API.htm).
- This is separate from native TrackIR head tracking. SimConnect redistributable
  and SDK licensing need review before bundling. No Drive-Sight SimConnect
  adapter is built.

## Research sources

- OpenCV Zoo YuNet: https://github.com/opencv/opencv_zoo/tree/main/models/face_detection_yunet
- opentrack project and protocol source: https://github.com/opentrack/opentrack
- opentrack common issues (TrackIR-only cases, privileges): https://github.com/opentrack/opentrack/wiki/common-issues
- Beam Eye Tracker game guides (third-party tracker vendor): https://beam.eyeware.tech/games/
- DelanClip head tracking game guides: https://delanclip.com/games/
- PCGamingWiki TrackIR controller list: https://www.pcgamingwiki.com/wiki/Controller:TrackIR
- Assetto Corsa Competizione `enableTrackIR` Real Head Motion forum post:
  https://www.assettocorsa.net/forum/index.php?threads/real-head-motion-for-acc-is-here.63606/
- Assetto Corsa EVO v0.9.1 TrackIR news:
  https://store.steampowered.com/news/app/3058630/view/703277854914249749
- ETS2/ATS TrackIR config issues:
  https://github.com/opentrack/opentrack/issues/1222 and
  https://github.com/opentrack/opentrack/issues/2114
- BeamNG TrackIR camera notes:
  https://www.beamng.com/threads/track-ir-with-no-position-limits.68761
- Le Mans Ultimate v1.1 changelog:
  https://guide.lemansultimate.com/hc/en-gb/articles/13848723925263-V1-1-0-0-Change-notes
- MSFS TrackIR/SimConnect community threads:
  https://forums.flightsimulator.com/t/has-anyone-been-able-to-get-trackir-to-be-recognized-and-work-msfs-2024/666820
- Farming Simulator 25 head tracking guide (community):
  https://steamcommunity.com/sharedfiles/filedetails/?id=3365168173

Unverified by Drive-Sight: current in-game option names, behavior of third-party
NPClient emulators in recent patches, and whether any title requires additional
signature checks. Verify in the actual game before changing a status to
"verified".
