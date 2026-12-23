**Fixed:**

- **Tug o' War's sun shrinks without shaking**: as the intro's camera pulls back, at a high frame rate the sun's edge jumped past its place and slid back, over and over. It now stays where the game puts it.
- **Quitting an online match no longer crashes** (online play is still for testers, with `MPNET_ONLINE=1` set): leaving while the game waited for the other players could crash it.
