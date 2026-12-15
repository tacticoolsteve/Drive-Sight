# Compatibility

The Windows x64 release sends OpenTrack UDP to 127.0.0.1.
The 48-byte little-endian packet contains six doubles in OpenTrack order.
X, Y, Z and roll are always zero. Yaw is positive right, pitch positive up
before optional inversion. Drive-Sight neither registers a game client
nor starts OpenTrack.

For American Truck Simulator or Euro Truck Simulator 2, keep your working
OpenTrack profile. Alternatively select UDP over network as input and
freetrack 2.0 Enhanced as output in OpenTrack. Match the port and press
Start before launching the game. Enable tracking in the game if needed.
The optional profile creator writes Drive-Sight Eyes.ini under
Documents/opentrack-2.3 only when that file does not already exist.

No game has been validated with this release. Check the receiver first.
For a stationary preview check the port, calibration, pause state and
any firewall restrictions. For a stationary cockpit despite a moving
preview check the OpenTrack output and game settings.
