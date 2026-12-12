**Changed:**

- **The window opens at your screen's shape**: it opened at 1600x1200, a 4:3 window, so with Aspect Ratio on Expand (the default) the picture stayed 4:3 until the window was widened, and on a 1080p screen the window ran past the bottom. It now opens at the screen's shape (16:9 on a 16:9 screen) with Expand, at 4:3 with Aspect Ratio on Original, and fits on the screen either way. `--window <width>x<height>` still opens it at the size given.

**Fixed:**

- **Crazy Cutter in a wide window**: it was drawn at 4:3 with black at the sides. Each player's quarter of the ground now widens out to the window's side, never stretched, with the figure to cut out in its middle, and the line of barriers across the middle reaches the window's edges.
