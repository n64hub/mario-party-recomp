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

#define SEA_CAMERA_HEIGHT 459.0f
#define SEA_CAMERA_Z 1960.0f
#define SEA_STEEPNESS 1.5f

extern u8 D_800F37F0;
extern u8 D_800F64F8;
extern f32 D_800FD5D0_ShyGuySays; // the waves' phase, in degrees
extern f32 D_800FD5D4_ShyGuySays; // the texture's scroll
extern f32 D_800FD5D8_ShyGuySays;
void func_800FAED8_ShyGuySays(s16 model, s32 phase);

// The current frame's vertices, which the game has just written, against the model's own still ones.
static void sea_waves_lowered(s16 model) {
    unk2C0C0StructC0* data = D_800F2B7C[model].unk_6C;
    unk2C0C0StructE0* still = data->unk_04;
    unk2C0C0StructE0* moved = data->unk_08[D_800F37F0];
    s32 count = (u16)data->unk_72;
    s32 i;

    for (i = 0; i < count; i++) {
        f32 distance = SEA_CAMERA_Z - still[i].unk_04;
        f32 most = SEA_STEEPNESS * SEA_CAMERA_HEIGHT;

        if (distance > most) {
            moved[i].unk_02 = still[i].unk_02 + (s16)((moved[i].unk_02 - still[i].unk_02) * most / distance);
        }
    }
}

// The sea's object, once a frame.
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
    sea_waves_lowered(arg0->model[0]);
}
