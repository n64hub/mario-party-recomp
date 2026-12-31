#include "patches.h"

// Shy Guy Says' (overlay 0x28) 3D sea is one translucent sheet, a grid of 8 x 5 quads of 800 x 800 (in its model's own
// coordinates x -3200 to 3200, z -2000 to 2000, the camera 459 above it at z 1960 looking down its length), whose
// 32 x 32 texture repeats once or so to a quad. Each frame the game writes the grid's vertices from the model's
// (func_800FAED8_ShyGuySays): every vertex off its outer edge sways along x, and every other one, in a checkerboard,
// rises and falls by a ninth of a quad (88), the same near the camera as at the horizon. There the camera sees the
// sheet at 7 degrees, no steeper than the waves, so the far faces tip almost edge-on to it, squeezing the texture's
// soft spots into bundles of thin lines that bend with the waves, and at the waves' height some tip past it: the sheet
// then lies over itself and is blended twice, a bright line. On a TV both were a blur of a line or two; at a window's
// resolution they are sharp lines and arcs over the water (n64hub/mario-party-trinity-recomp#1003).
//
// So a vertex's rise is held to the angle the camera sees its row of the flat sea at: from the camera's height over the
// row's distance, times SEA_STEEPNESS, and never more than the game's. The rows, far to near, keep 0.22, 0.29, 0.44
// and 0.91 of their waves, and no face is seen at under half the flat sea's angle, at 16:9 or 32:9. The sway, the
// waves' timing and the texture's scrolling are the game's. The barrels' and ropes' heights are read back from these
// vertices (func_800FB190_ShyGuySays), so they still float on the sea drawn, and bob as much less as it does.
//
// Bombs Away (overlay 0x22) has the same sheet under a camera of its own, with the same lines in its far water: 774
// above it in play, but 86 above it in the opening shot of the ship, where a fifth of the faces in view were turned
// away. So there the camera is read each frame; the rows keep 0.28, 0.34, 0.44 and 0.64 of their waves in play, and
// the far sea lies nearly flat in the opening. Nothing reads that sea's height back.

#define SEA_STEEPNESS 1.5f
#define SHY_GUY_CAMERA_HEIGHT 459.0f
#define SHY_GUY_CAMERA_Z 1960.0f
#define BOMBS_SEA_Z -925.26f // where the sheet's model stands in the world

extern u8 D_800F37F0;
extern u8 D_800F64F8;
extern f32 D_800FD5D0_ShyGuySays; // the waves' phase, in degrees
extern f32 D_800FD5D4_ShyGuySays; // the texture's scroll
extern f32 D_800FD5D8_ShyGuySays;
void func_800FAED8_ShyGuySays(s16 model, s32 phase);

extern u16 D_800FFB20_BombsAway[]; // [1] is the waves' phase, in degrees
extern f32 D_800FFB24_BombsAway;   // the texture's scroll
extern f32 D_800FFB28_BombsAway;
void func_800FF674_BombsAway(s16 model, u16 phase);

// The current frame's vertices, which the game has just written, against the model's own still ones. The camera's
// height and z are in the sheet's own coordinates.
static void sea_waves_lowered(s16 model, f32 camera_height, f32 camera_z) {
    unk2C0C0StructC0* data = D_800F2B7C[model].unk_6C;
    unk2C0C0StructE0* still = data->unk_04;
    unk2C0C0StructE0* moved = data->unk_08[D_800F37F0];
    s32 count = (u16)data->unk_72;
    f32 most = SEA_STEEPNESS * camera_height;
    s32 i;

    if (most <= 0.0f) {
        return;
    }
    for (i = 0; i < count; i++) {
        f32 distance = camera_z - still[i].unk_04;

        if (distance > most) {
            moved[i].unk_02 = still[i].unk_02 + (s16)((moved[i].unk_02 - still[i].unk_02) * most / distance);
        }
    }
}

// Shy Guy Says' sea, once a frame.
RECOMP_PATCH void func_800FA960_ShyGuySays(omObjData* arg0) {
    if (func_8005FD5C() + D_800F64F8 == 0) {
        D_800FD5D8_ShyGuySays -= 1.0;
    }
    func_80027C1C(arg0->model[0], D_800FD5D4_ShyGuySays, D_800FD5D8_ShyGuySays, 0x20, 0x20);
    if (func_8005FD5C() + D_800F64F8 == 0) {
        D_800FD5D0_ShyGuySays += 1.5;
    }
    if (D_800FD5D0_ShyGuySays > 360.0) {
        D_800FD5D0_ShyGuySays -= 360.0;
    }
    func_800FAED8_ShyGuySays(arg0->model[0], (s32)D_800FD5D0_ShyGuySays);
    sea_waves_lowered(arg0->model[0], SHY_GUY_CAMERA_HEIGHT, SHY_GUY_CAMERA_Z);
}

// Bombs Away's sea, once a frame.
RECOMP_PATCH void func_800FDB78_BombsAway(omObjData* arg0) {
    func_800FF674_BombsAway(arg0->model[0], D_800FFB20_BombsAway[1] % 361);
    sea_waves_lowered(arg0->model[0], D_800F32A0->coords.y, D_800F32A0->coords.z - BOMBS_SEA_Z);
    func_80027C1C(arg0->model[0], D_800FFB24_BombsAway, D_800FFB28_BombsAway, 0x20, 0x20);
    if (func_8005FD5C() + D_800F64F8 == 0) {
        D_800FFB20_BombsAway[1]++;
        D_800FFB24_BombsAway += 0.3;
    }
}
