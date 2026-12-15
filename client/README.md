# Drive-Sight game client (GPL-3.0)

Derived from bohbotoly/ETS-HeadTracker, commit 20a5f42ff06c29b4a2895a42bb78c2bc2840fd32, npclient/NPClient.c, based on opentrack and linuxtrack (uglyDwarf). See LICENSE. Modified 2026-12-15 for synchronized reads, neutral frames, producer frame numbers, session lifecycle and unencrypted profiles only. This is a separate x64 game library. Build from this directory in an x64 MSVC prompt with
    cl /std:c11 /MT /O2 /LD NPClient.c /link /OUT:NPClient64.dll
