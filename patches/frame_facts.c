// The song's state as the game reads it through func_8000C144, and whether a sound effect plays through func_800115C8:
// one game frame's, every PC's joined online; and the sound effects' players as the stand-ins the game is given in
// their place (src/game/frame_facts.cpp says why and how; us.toml's hooks give the song's other reads the same, and
// translate the stand-ins).

#include "patches.h"

// src/game/frame_facts.cpp's natives (syms.ld).
u32 mp1_song_state(void);
s32 mp1_player_state(s16 player);
s16 mp1_stand_in_of(s16 sound);
void mp1_library_call(void);
void mp1_sound_done(void);

// The sound library's (B980.c): the player sound `sound` plays on (-1 none), and the stop.
extern s16 func_80011530(s16 sound);
extern void func_800117AC(s16 player);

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

// @recomp Whether the stand-in `player`'s sound plays (0 once it ends), from the frame's facts in place of the word the
// sound thread clears.
RECOMP_PATCH s32 func_800115C8(s16 player) {
    return mp1_player_state(player);
}

// @recomp objmain's: stops sound `sound` wherever it plays, as the game's, on the real player func_80011530 finds
// (which the sound thread may have ended already on one PC and not on another); then gives the sound's stand-in in use,
// the same on every PC, in place of that player.
RECOMP_PATCH s16 func_80060758(s16 sound) {
    s16 real = func_80011530(sound);
    if (real != -1) {
        mp1_library_call();
        func_800117AC(real);
    }
    mp1_sound_done(); // the real player is not left on the stack, whether this PC had one to stop or not
    return mp1_stand_in_of(sound);
}
