// What the game's logic asks of real time, asked of the game's frames instead, so that the same inputs make the same
// game on any computer at any speed (what online play's lockstep needs, and a replay). Each place is one where the
// console's answer depended on how the frame lined up with real time, which no two computers share:
//
// - The VI count (D_800F383C), which the VI handler adds one to at each retrace (func_80063B34). Besides the main loop
//   and the swap chain, which pace the game by it and keep it, the logic reads it in five places, each through
//   us.toml's hooks here (game_vi_count): two copies of a sound's limiter (func_80042B60, func_80048540), which skip
//   sound 0x3D if it played less than 4 VIs ago and keep the count when it plays; a message's banner
//   (func_80047348), which keeps the count in D_800D64FC as it slides into place; the Mini-Game House's sprites
//   (func_800F6A10_MinigameHouse), which step by it; and the title's press Start (func_800F7BFC_PressStartScreen),
//   which blinks by it. Here they read two a frame, as at the game's 30 frames a second a frame spans two of the 60
//   VIs: a sound or a blink falls on the frame it did when the game kept time.
// - The CPU's count register, which five copies of Mario Party 4's frandom seed themselves from when given 0 (Box
//   Mountain Mayhem, Ground Pound, Mario Bandstand, an unused minigame and the staff roll; the decomp's
//   ovl_17_BoxMountainMayhem/168CA0.c), with the game's own rand8 and a constant: here a count from the game's frames,
//   as many as a console's would have run (game_cpu_count). The seed still takes rand8, which the players' inputs
//   move, so the stages and patterns still vary from play to play.
// - A board's picture, whose tiles two threads read and decompress (src/48D90.c) while the board goes on, and which it
//   frees as it finds them done: how many were done by then depended on the computer's speed (background.c,
//   tile_sent says how it is kept to the frame).
//
// And what the window's shape changes in the game's memory: play_aspect_ratio below.
//
// HuPrcCall, the process scheduler, needs nothing: the main loop calls it with a tick of 1 (at 0x8003B544), so a slow
// frame never ticks a process's sleep twice, and the frames drawn (D_800F3758) are read only by the main loop and an
// unused minigame (func_80102634_UnusedMinigame0).
//
// emmabyte's online-play port of this game (#260) found these places first; here they are without online play, so
// the game plays the same with it and without.

#include "patches.h"

f32 mp_aspect_ratio(void);

// The CPU's count register runs at 46.875 MHz: 781250 counts a VI at 60 VIs a second.
#define COUNTS_PER_VI 781250u

// The VIs the game's frames have spanned since boot, two a frame: the game's clock, so online play's state.
NETPLAY_STATE static u32 game_vis;

// From us.toml's hook in the main loop (func_8003B330), as each of the game's frames starts, before the pads are read
// and the processes run.
void game_frame_started(void) {
    game_vis += 2;
}

// The VI count the logic reads, from us.toml's hooks as each of the five loads D_800F383C.
u32 game_vi_count(void) {
    return game_vis;
}

// The count register frandom seeds itself from, from us.toml's hooks after each of the five copies' osGetCount.
u32 game_cpu_count(void) {
    return game_vis * COUNTS_PER_VI;
}

// The picture's shape the game plays by: what the patches that change the game's memory by the window's shape read
// (a board's camera and the characters it hides, a minigame's widened stage, where its items come and go, where a
// player runs in from, a HUD's or a credit's place), where those that only draw read the window's own
// (mp_aspect_ratio). The window's, but in an online match the one shape every player in it agreed (the engine's play
// aspect, src/game/netplay.cpp), so that players with windows of different shapes keep the same game, each window still
// drawn to its own shape.
f32 mp_play_aspect_ratio(void);

f32 play_aspect_ratio(void) {
    return mp_play_aspect_ratio();
}
