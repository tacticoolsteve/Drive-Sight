# Eye-only data path

- The Qt controller serializes asynchronous camera transitions. Frames
  pass through a single pending slot, so a slow inference step drops old
  frames instead of increasing the queue. Stop and disconnect clear output.
- YuNet finds the two eye regions at a maximum inference width of 960.
  Each eye is sampled from the original frame in an 81 × 41 patch aligned
  to the line between the eyes. A contrast-weighted dark centroid is
  normalized by the distance between eyes. Both-eye mode requires two usable measurements that agree. Single-eye mode samples only the chosen patch. Face landmarks still define the eye line and scale. Preview overlays and mirroring happen last.
- A calibration draft uses twelve accepted samples per point. Trimmed
  averages reject outliers. The two measured sweeps estimate cross-axis
  slopes. An unusable point can be retried. Cancel restores the previous
  targets. Only successful targets are persisted per camera hash and format.
- A median of three measurements rejects single-frame spikes. Dead zone,
  nonlinear response, stationary hold, time-based smoothing and slew limits
  stabilize the normalized gaze. Recenter uses a seven-sample median.
  Brief losses hold the last gaze for 125 ms before decay.
- Gaze range and inversion convert the normalized signal to two angles.
  The only game endpoint is local OpenTrack UDP. The serializer initializes
  the packet to zero and writes yaw and pitch at offsets 24 and 32.
  No pose solver or game client is needed in Drive-Sight.
- The UI polls snapshots every 33 ms. On Windows, receiver detection
  inspects the UDP table. A bound port does not prove in-game motion.
  Camera, calibration, gaze controls and three shortcuts use QSettings.
