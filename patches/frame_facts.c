// The song's state as the game reads it through func_8000C144: one game frame's, every PC's joined online
// (src/game/frame_facts.cpp says why and how; us.toml's hooks give the other reads of it the same).

#include "patches.h"

// src/game/frame_facts.cpp's native (syms.ld).
u32 mp1_song_state(void);

// The song's flags (the sound library's, B980.c).
extern s32 D_800CDAF0;

// @recomp The song's flag 2 (paused: only the game's thread sets and clears it) as 0x100, as the game's; else 0x200
// while the song loads and the song's state (0 stopped, 1 playing, 2 stopping), from the frame's facts in place of the
// flag 1 and the word the sound thread changes.
RECOMP_PATCH s32 func_8000C144(void) {
    if (D_800CDAF0 & 2) {
        return 0x100;
    }
    return (s32)mp1_song_state();
}
