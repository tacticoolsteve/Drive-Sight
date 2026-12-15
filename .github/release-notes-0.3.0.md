# Drive-Sight v0.3.0

- Switch between Head, Eyes and Both or recenter from any page.
- Recenter clears the final motion output, including gaze, for 450 ms.
  Look straight ahead and use the Drive-Sight hotkey.
- Game Setup separates motion presets from connections. The ATS guide
  is under Show guide.
- Experimental Windows direct output writes shared memory without the
  OpenTrack app running. An installed compatible game client is still required.
  Close ATS and OpenTrack, select Direct shared memory, start tracking,
  recenter and then launch ATS.
- For UDP, create and select **Drive-Sight ATS 3.ini** to avoid a second
  centering offset. Older profiles stay intact.

Live ATS motion and global hotkey delivery remain unverified. Recenter
does not change the game's seat settings. Windows Setup is unsigned.
Use Check for updates from 0.2.2 or install manually from older versions.
