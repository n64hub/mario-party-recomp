// The song's state as the game reads it through func_8000C144: one game frame's, every PC's joined online
// (src/game/frame_facts.cpp says why and how; us.toml's hooks give the other reads of it the same).

#include "patches.h"

// src/game/frame_facts.cpp's native (syms.ld).
u32 mp1_song_state(void);

// The song's flags (the sound library's, B980.c).
extern s32 D_800CDAF0;

// @recomp The song's flags 2 and 1 as 0x100 and 0x200, as the game's; else the song's state (0 stopped, 1 playing,
// 2 stopping) from the frame's facts in place of the sound thread's word.
RECOMP_PATCH s32 func_8000C144(void) {
    if (D_800CDAF0 & 2) {
        return 0x100;
    }
    if (D_800CDAF0 & 1) {
        return 0x200;
    }
    return (s32)mp1_song_state();
}
