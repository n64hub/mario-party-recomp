**Fixed:**

- **The Bowser Event's bar steps from row to row** (found with [#218](https://github.com/n64hub/mario-party-trinity-recomp/issues/218)): as Bowser's list spun after a Bowser space, the bar and the hand were drawn between two rows in the frames between the game's own, at 60 Hz and above. They now stand only on the rows.
- **Wario's Battle Canyon's cannon target hops from space to space** (found with [#218](https://github.com/n64hub/mario-party-trinity-recomp/issues/218)): while a cannon picked where to land you, the target was drawn over no space at all in the frames between two hops. It now stands only on spaces.
- **Tug o' War's sun shrinks without shaking**: as the intro's camera pulls back, at a high frame rate the sun's edge jumped past its place and slid back, over and over. It now stays where the game puts it.
- **Quitting an online match no longer crashes** (online play is still for testers, with `MPNET_ONLINE=1` set): leaving while the game waited for the other players could crash it.
