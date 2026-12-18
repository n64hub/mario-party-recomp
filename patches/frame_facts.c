// The song's state as the game reads it through func_8000C144, and whether a sound effects' player plays through
// func_800115C8: one game frame's, every PC's joined online (src/game/frame_facts.cpp says why and how; us.toml's hooks
// give the song's other reads the same).

#include "patches.h"

// src/game/frame_facts.cpp's natives (syms.ld).
u32 mp1_song_state(void);
s32 mp1_player_state(s16 player);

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

// @recomp Whether sound effects' player `player` plays (0 once its sound ends), from the frame's facts as well as the
// word the sound thread clears.
RECOMP_PATCH s32 func_800115C8(s16 player) {
    return mp1_player_state(player);
}
