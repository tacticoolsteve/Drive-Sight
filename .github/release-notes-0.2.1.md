# Drive-Sight v0.2.1

Windows x64 maintenance update. In 0.2.0 select **Check for updates**.

## Eye Tracking
Five-point calibration now shows capture progress and a clear completion
message. Select **Use Head + Eyes** to continue. Extreme readings are trimmed
and a center deadzone reduces small movements.

## Head Tracking
Start, stop and recenter directly from Game Setup. Test Head mode first.

## Camera Improvements
Setup guides you to use the webcam in Drive-Sight and UDP input in OpenTrack
to avoid two trackers competing for the same device.

## Game Integration
Close ATS and OpenTrack. Select **Game Setup → Set up ATS** to apply Trucking
defaults and UDP 4242. Reopen OpenTrack, select **Drive-Sight ATS.ini**, verify
UDP input and freetrack 2.0 Enhanced output, then press Start. Confirm movement
in its preview before launching the game. Existing profiles are preserved.

## Interface and Usability
Game Setup shows camera state, output mode, centering, UDP listener status
where available and the number of packets sent.

## Performance and Stability
Interrupted eye captures return to retry after 90 processed frames.

## Bug Fixes
Successful UDP sends clear earlier send errors. Live percentages no longer
obscure calibration completion.

## Known Limitations
ATS and live camera behavior, including flicker and gaze accuracy, remain
unverified. Sent packets do not guarantee game input. Windows may restrict
listener detection. Setup is unsigned and normal registration still needs
verification. Portable users who run Setup get a separate installed copy.
