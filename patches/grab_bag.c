// Grab Bag (overlay 0x1C): a real doorway for the players to come in by.
//
// In its introduction the four players run in through Bowser's stone door, in the room's far right diagonal wall, from a
// queue behind it that starts 636 to 1722 from the room's middle, and the gate falls behind them. The game had no way
// through there: the wall (the tower, file 0x2F000C) is whole behind the door's frame (0x190003), and what looks like a
// passage is one flat picture of it (0x190004, two triangles, a 32x32 texture) hung 14 in front of the wall, so each
// player came up out of the painted stone.
//
// So the wall is opened behind the frame, and a passage runs back from it past the end of the queue, its sides and roof
// in the wall's bricks and its floor the room's floor going on, dark further in. The picture is no longer drawn.
//
// Places here are along the wall (u, right as seen from the room), up (y) and out from the middle (d). The wall runs
// from (279, -678) to (677, -282) in x and z: u -282 to 279, d 677. The picture spanned u -82 to 113, y 0 to 253, which
// the opening keeps; the frame's posts stand at d 623 to 654, their inner edges within it.
#include "patches.h"

#define DOOR_LEFT (-82.0f)
#define DOOR_RIGHT 113.0f
#define DOOR_TOP 253.0f
#define DOOR_FLOOR 2.0f // the room's own floor

// The wall's corners, the height of its top, and its texture's s across it and t up it (12 repeats).
#define WALL_LEFT_X 279
#define WALL_LEFT_Z (-678)
#define WALL_RIGHT_X 677
#define WALL_RIGHT_Z (-282)
#define WALL_LEFT_U (-282.0f)
#define WALL_RIGHT_U 279.0f
#define WALL_TOP 3500.0f
#define WALL_S 1024.0f
#define WALL_T 12288.0f
#define WALL_FOOT_T 12000 // the wall's foot, not the floor's corner at the same place

// The passage starts at the back of the frame's posts, a little in front of the wall.
#define RINGS 7
static const s16 ring_d[RINGS] = { 654, 720, 800, 900, 1040, 1300, 1900 };
static const u8 ring_light[RINGS] = { 150, 125, 98, 68, 36, 10, 0 };

#define CMD_VTX 0x01
#define CMD_CULLDL 0x03
#define CMD_TRI1 0x05
#define CMD_TRI2 0x06
#define CMD_QUAD 0x07
#define CMD_ENDDL 0xDF

#define TOWER_LIST_LONGEST 512
#define DOOR_STATE_LONGEST 48
#define DOOR_LIST_LONGEST (DOOR_STATE_LONGEST + 64)

static Gfx door_list[DOOR_LIST_LONGEST];
static unk2C0C0StructE0 door_jambs[8] __attribute__((aligned(8)));
static unk2C0C0StructE0 door_sides[4][RINGS * 2] __attribute__((aligned(8))); // left, right, roof, floor
static unk2C0C0StructE0 door_end[4] __attribute__((aligned(8)));

static s16 door_s16(f32 x) {
    return (s16)(x < 0.0f ? x - 0.5f : x + 0.5f);
}

static s32 door_near(s32 a, s32 b) {
    return a - b >= -3 && a - b <= 3;
}

static f32 wall_t(f32 y) {
    return WALL_T * (WALL_TOP - y) / (WALL_TOP - DOOR_FLOOR);
}

static void door_vertex(unk2C0C0StructE0* v, f32 u, f32 y, f32 d, f32 s, f32 t, u8 light) {
    v->unk_00 = door_s16((u + d) * 0.70710678f);
    v->unk_02 = door_s16(y);
    v->unk_04 = door_s16((u - d) * 0.70710678f);
    v->unk_08 = door_s16(s);
    v->unk_0A = door_s16(t);
    v->unk_0C.r = light;
    v->unk_0C.g = light;
    v->unk_0C.b = light;
    v->unk_0F = 255;
}

static s8 jamb_normal(u8 left, u8 right, f32 on) {
    return (s8)door_s16((s8)left + ((s8)right - (s8)left) * on);
}

// A corner of the wall left beside the opening, on the wall's own line between its two feet, with its light.
static void jamb_vertex(unk2C0C0StructE0* v, const unk2C0C0StructE0* left, const unk2C0C0StructE0* right, f32 u, f32 y) {
    f32 on = (u - WALL_LEFT_U) / (WALL_RIGHT_U - WALL_LEFT_U);

    v->unk_00 = door_s16(left->unk_00 + (right->unk_00 - left->unk_00) * on);
    v->unk_02 = door_s16(y);
    v->unk_04 = door_s16(left->unk_04 + (right->unk_04 - left->unk_04) * on);
    v->unk_08 = door_s16(left->unk_08 + (right->unk_08 - left->unk_08) * on);
    v->unk_0A = door_s16(wall_t(y));
    // Its light is its normal's, a signed byte an axis.
    v->unk_0C.r = (u8)jamb_normal(left->unk_0C.r, right->unk_0C.r, on);
    v->unk_0C.g = (u8)jamb_normal(left->unk_0C.g, right->unk_0C.g, on);
    v->unk_0C.b = (u8)jamb_normal(left->unk_0C.b, right->unk_0C.b, on);
    v->unk_0F = 255;
}

// The wall's foot at one of its corners in a buffer of the tower's vertices, by its place and its texture's s there (the
// wall beside it has a foot at the same corner with another s, and the floor a corner with another t); -1 without one.
static s32 wall_foot(const unk2C0C0StructE0* buffer, s32 count, s32 x, s32 z, s32 s) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (door_near(buffer[i].unk_00, x) && door_near(buffer[i].unk_02, 2) && door_near(buffer[i].unk_04, z) &&
            door_near(buffer[i].unk_08, s) && buffer[i].unk_0A >= WALL_FOOT_T) {
            return i;
        }
    }
    return -1;
}

// The rings' quads: each side's vertices in pairs, first the one on the left to someone inside the passage facing that
// side with their head toward the passage's far end, so that the quads face inward.
static Gfx* door_side_drawn(Gfx* list, unk2C0C0StructE0* side) {
    s32 i;

    gSPVertex(list++, side, RINGS * 2, 0);
    for (i = 0; i < RINGS - 1; i++) {
        s32 a = i * 2;

        gSP2Triangles(list++, a, a + 1, a + 3, 0, a, a + 3, a + 2, 0);
    }
    return list;
}

// From us.toml's hook at the end of func_800F738C_GrabBag, once the room's three models are made (slot 0 the tower,
// 1 the picture, 2 the frame) and widescreen_tower has read the tower's list, which this carries on into its own.
void grab_bag_doorway(omObjData* room) {
    unk2C0C0StructC0* tower = D_800F2B7C[room->model[0]].unk_6C;
    unk2C0C0StructC0* picture = D_800F2B7C[room->model[1]].unk_6C;
    unk2C0C0StructE0 left;
    unk2C0C0StructE0 right;
    Gfx* game;
    Gfx* list = door_list;
    s32 end;
    s32 state;
    s32 i;
    s32 j;

    if (tower == NULL || tower->unk_00 == NULL || tower->unk_04 == NULL || tower->unk_6A != 1 || picture == NULL ||
        picture->unk_00 == NULL || picture->unk_6A != 1) {
        return;
    }
    game = tower->unk_00[0];
    if (((u32)game >> 24) != 0x80 || ((u32)picture->unk_00[0] >> 24) != 0x80) {
        return;
    }
    // The list's end, and its state before its first triangles, which are the floor's.
    for (end = 0; end < TOWER_LIST_LONGEST && (game[end].words.w0 >> 24) != CMD_ENDDL; end++) {
    }
    if (end == TOWER_LIST_LONGEST) {
        return;
    }
    for (state = 0; state < end; state++) {
        u8 op = (u8)(game[state].words.w0 >> 24);

        if (op == CMD_TRI1 || op == CMD_TRI2 || op == CMD_QUAD) {
            break;
        }
    }
    if (state == end || state > DOOR_STATE_LONGEST) {
        return;
    }
    i = wall_foot(tower->unk_04, tower->unk_72, WALL_LEFT_X, WALL_LEFT_Z, 0);
    j = wall_foot(tower->unk_04, tower->unk_72, WALL_RIGHT_X, WALL_RIGHT_Z, 1023);
    if (i < 0 || j < 0) {
        return;
    }
    left = tower->unk_04[i];
    right = tower->unk_04[j];

    // The wall ends above the opening, in each of the model's buffers (one, unless its vertices move).
    for (i = -1; i < ARRAY_COUNT(tower->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? tower->unk_04 : tower->unk_08[i];
        s32 foot;

        if (buffer == NULL) {
            continue;
        }
        while ((foot = wall_foot(buffer, tower->unk_72, WALL_LEFT_X, WALL_LEFT_Z, 0)) >= 0 ||
               (foot = wall_foot(buffer, tower->unk_72, WALL_RIGHT_X, WALL_RIGHT_Z, 1023)) >= 0) {
            buffer[foot].unk_02 = door_s16(DOOR_TOP);
            buffer[foot].unk_0A = door_s16(wall_t(DOOR_TOP));
        }
    }

    // What is left of it on either side of the opening, a little up behind the wall's new foot so no gap shows between.
    for (i = 0; i < 2; i++) {
        unk2C0C0StructE0* v = &door_jambs[i * 4];
        f32 from = i == 0 ? WALL_LEFT_U : DOOR_RIGHT;
        f32 to = i == 0 ? DOOR_LEFT : WALL_RIGHT_U;

        jamb_vertex(&v[0], &left, &right, to, DOOR_TOP + 4.0f);
        jamb_vertex(&v[1], &left, &right, from, DOOR_TOP + 4.0f);
        jamb_vertex(&v[2], &left, &right, from, DOOR_FLOOR);
        jamb_vertex(&v[3], &left, &right, to, DOOR_FLOOR);
    }
    // The passage: the wall's bricks at the wall's own size along its sides and its roof, and the room's floor going on
    // in the texture's own lines (fitted from the floor's corners beside the door).
    for (i = 0; i < RINGS; i++) {
        f32 d = ring_d[i];
        f32 s = (d - ring_d[0]) * WALL_S / (WALL_RIGHT_U - WALL_LEFT_U);
        u8 light = ring_light[i];

        door_vertex(&door_sides[0][i * 2], DOOR_LEFT, DOOR_TOP, d, s, wall_t(DOOR_TOP), light);
        door_vertex(&door_sides[0][i * 2 + 1], DOOR_LEFT, DOOR_FLOOR, d, s, wall_t(DOOR_FLOOR), light);
        door_vertex(&door_sides[1][i * 2], DOOR_RIGHT, DOOR_FLOOR, d, s, wall_t(DOOR_FLOOR), light);
        door_vertex(&door_sides[1][i * 2 + 1], DOOR_RIGHT, DOOR_TOP, d, s, wall_t(DOOR_TOP), light);
        door_vertex(&door_sides[2][i * 2], DOOR_RIGHT, DOOR_TOP, d, s, WALL_T / 16.0f, light);
        door_vertex(&door_sides[2][i * 2 + 1], DOOR_LEFT, DOOR_TOP, d, s, 0.0f, light);
        for (j = 0; j < 2; j++) {
            f32 u = j == 0 ? DOOR_LEFT : DOOR_RIGHT;
            f32 x = (u + d) * 0.70710678f;
            f32 z = (u - d) * 0.70710678f;

            door_vertex(&door_sides[3][i * 2 + j], u, DOOR_FLOOR, d, 1.594f * x - 3.8736f * z,
                        3072.0f - 3.8736f * x - 1.594f * z, light);
        }
    }
    door_vertex(&door_end[0], DOOR_RIGHT, DOOR_TOP, ring_d[RINGS - 1], 0.0f, 0.0f, 0);
    door_vertex(&door_end[1], DOOR_LEFT, DOOR_TOP, ring_d[RINGS - 1], 0.0f, 0.0f, 0);
    door_vertex(&door_end[2], DOOR_LEFT, DOOR_FLOOR, ring_d[RINGS - 1], 0.0f, 0.0f, 0);
    door_vertex(&door_end[3], DOOR_RIGHT, DOOR_FLOOR, ring_d[RINGS - 1], 0.0f, 0.0f, 0);

    // The game's list ends with the walls' texture and light set.
    gSPVertex(list++, door_jambs, 8, 0);
    gSP2Triangles(list++, 0, 1, 2, 0, 0, 2, 3, 0);
    gSP2Triangles(list++, 4, 5, 6, 0, 4, 6, 7, 0);
    gSPClearGeometryMode(list++, G_LIGHTING);
    for (i = 0; i < 3; i++) {
        list = door_side_drawn(list, door_sides[i]);
    }
    gSPVertex(list++, door_end, 4, 0);
    gSP2Triangles(list++, 0, 1, 2, 0, 0, 2, 3, 0);
    for (i = 0; i < state; i++) {
        u8 op = (u8)(game[i].words.w0 >> 24);

        if (op != CMD_VTX && op != CMD_CULLDL) {
            *list++ = game[i];
        }
    }
    gSPClearGeometryMode(list++, G_LIGHTING);
    list = door_side_drawn(list, door_sides[3]);
    gSPSetGeometryMode(list++, G_LIGHTING);
    gSPEndDisplayList(list++);

    gSPBranchList(&game[end], door_list);
    gSPEndDisplayList(picture->unk_00[0]);
}
