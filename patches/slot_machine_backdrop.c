#include "patches.h"

// Slot Machine's backdrop: the stage's back wall, a picture of the screen the game takes as the minigame starts. Its
// setup (func_800F99E0_SlotMachine, overlay 0x02) shows the wall's model alone for 12 frames, stops drawing, copies the
// 320x240 frame at 0x80360000 with the CPU into a heap block (D_800FFA10) and draws the block as a sprite behind the
// stage from then on. Without render to RAM no frame is in RDRAM, so what it copied was whatever that memory held last:
// in Mario Party Trinity a minigame played earlier.
//
// Here the RDP takes the picture, into a static buffer, as the game takes its other screen captures (fade_capture.c
// says why a static one): from the setup's start (us.toml's hook where it has allocated the block) every frame drawn is
// captured after everything in it, so the last, the wall alone and faded in, is what is left when the game stops
// drawing. Where the game gives its sprite the block, us.toml's hook gives it this buffer. The block is still
// allocated, filled and freed as the game does, so the heap holds what it does on a console.

extern Gfx D_800C6108[];

void func_80072C34(Gfx** arg0, s32 arg1);
s16 func_8002451C(s32, void*, s32);
void func_8002456C(s16);

static u16 backdrop[SCREEN_WIDTH * SCREEN_HEIGHT] __attribute__((aligned(64)));
static s16 backdrop_capture = -1;

static void slot_machine_backdrop_draw(Gfx** gfx) {
    gSPDisplayList((*gfx)++, D_800C6108);
    func_80072C34(gfx, (s32) backdrop);
}

// The setup's start: the capture drawn at each frame's end, where the game's window freeze draws its own.
void slot_machine_backdrop_start(void) {
    backdrop_capture = func_8002451C(0, &slot_machine_backdrop_draw, 6);
}

// The game has its picture: the capture ends, and the sprite's picture is the one returned.
s32 slot_machine_backdrop_taken(void) {
    if (backdrop_capture >= 0) {
        func_8002456C(backdrop_capture);
        backdrop_capture = -1;
    }
    return (s32) backdrop;
}
