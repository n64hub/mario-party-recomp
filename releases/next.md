**Fixed:**

- **A black sliver at the left edge in Piranha's Pursuit** ([#377](https://github.com/n64hub/mario-party-recomp/issues/377)): after v0.2.81, a black sliver 1 to 3 pixels wide could still show for a few frames at the screen's left edge as the jungle backdrop wrapped round, at a frame rate above 60 (seen on Windows with Direct3D 12 at 120 Hz). The backdrop now covers the left edge in every frame as it wraps.
