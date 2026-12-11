#include "patches.h"

// The board ending (overlay 0x41), where the party's winner is shown on the board's stage. In the scenes before and
// after the flag (func_8010087C_YoshisTropicalIslandEndingScene, func_8010151C_YoshisTropicalIslandEndingScene) the
// game draws the stage as a group of five opaque sprites (files 0xA0154 to 0xA0158, made by
// func_800FFC08_YoshisTropicalIslandEndingScene at fixed places on the 320x240 screen) over the board's map, which
// background.c zooms to the window's sides. The sprites stayed at the console's size, so on Wario's Battle Canyon a
// wide window showed a stepped 4:3 box of the same sky and canyon over the larger map, with hard seams around it, until
// the iris closed. us.toml's hooks hand the group to background.c as the game shows it
// (func_800FFE6C_YoshisTropicalIslandEndingScene) and take it back before it frees it
// (func_800FFF08_YoshisTropicalIslandEndingScene): its sprites are zoomed as the map is (background_zoom_group).
//
// In the second scene a player is fired from Bowser's cannon across the stage, from (-500, 600, 1160) to
// (850, 250, 1160) in 41 frames, then held there for about a second until the game removes them. 850 is past 4:3's
// right edge, but inside a wider window's: the player stopped short of its right edge and hung there. us.toml's hook
// calls party_ending_flight with both points once the game has set them, and their x are moved as many times further
// from the camera's middle (x 175, halfway between them) as the window is wider than 4:3, so the player flies in and
// out past the window's sides as far as they did past 4:3's.

f32 mp_aspect_ratio(void);

#define FLIGHT_MIDDLE 175.0f

void party_ending_stage(s32* group) {
    background_zoom_group((s16) *group);
}

void party_ending_stage_freed(void) {
    background_zoom_group(-1);
}

void party_ending_flight(f32* from, f32* to) {
    f32 wider = mp_aspect_ratio() * 0.75f;

    if (wider <= 1.0f) {
        return;
    }
    from[0] = FLIGHT_MIDDLE + (from[0] - FLIGHT_MIDDLE) * wider;
    to[0] = FLIGHT_MIDDLE + (to[0] - FLIGHT_MIDDLE) * wider;
}
