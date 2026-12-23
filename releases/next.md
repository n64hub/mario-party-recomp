**Fixed:**

- **The Bowser Event's bar steps from row to row** (found with [#218](https://github.com/n64hub/mario-party-trinity-recomp/issues/218)): as Bowser's list spun after a Bowser space, the bar and the hand were drawn between two rows in the frames between the game's own, at 60 Hz and above. They now stand only on the rows.
- **Wario's Battle Canyon's cannon target hops from space to space** (found with [#218](https://github.com/n64hub/mario-party-trinity-recomp/issues/218)): while a cannon picked where to land you, the target was drawn over no space at all in the frames between two hops. It now stands only on spaces.
- **Treasure Divers' splashes stay where they are**: with two splashes up, one was drawn halfway to the other for a frame each time its picture changed, at 60 Hz and above.
- **The results' coins stay in their rows**: as the players' rows slid in after a minigame, a coin was drawn apart from its count for a frame or two, at 60 Hz and above.
