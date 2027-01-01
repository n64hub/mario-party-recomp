// Crazy Cutter (overlay 0x0D) in a window wider than 4:3, laid out as the window's own: each player's quarter of the
// ground widened out to the window's side, the figure to cut out in its middle, plain ground beside it, and the line of
// barriers across the middle carried on to the window's sides.
//
// What the game draws (its setup func_800F6B04_CrazyCutter, camera 0 straight down, 7000 away, fov 10, so 5.1036
// world units to a 4:3 pixel):
// - Under the ground, 80 sprites of 32x32 tiles, 10 columns by 8 rows over 4:3, that show only through what the players
//   cut out. Ids at 0x800FD170 (s8), x at 0x800FD1C0 and y at 0x800FD300 (s32 each).
// - The ground: a sprite a quarter, each of its own load of the round's picture (file 0x1F0000 with 9, 10 or 11, by the
//   round at 0x800FD480), 160x121 CI8, the figure in its middle (columns 34 to 129), plain ground at its sides, and the
//   picture repeats seamlessly across: the quarters abut at x 160. The cutting writes a clear colour into each one's
//   own pixels. Ids at 0x800FD160 (s8), centres x at 0x800FD440 and y at 0x800FD450 (s32 each), 80 and 240 by 60 and
//   180.
// - The props: one model (form file 0x1F0006), flat quads on the ground: a line of barriers and cones across the
//   middle, x -800 to 800, z within 83 of it, and a line of cones and poles down the middle, x within 97, z out to 600.
//   Its cones' lamps blink by a texture animation of its own.
// Each frame func_800F6F00_CrazyCutter puts the sprites back at those places, down by the shake at 0x800FD54A on odd
// frames (0x800FD54C) while the shake's word at 0x800FD548 is 1 or 2, and the props as far in z.
//
// The play: each player's place is a world position in its quarter, from origin x at 0x800FCCF0 (-690, 140, -690, 140)
// and z at 0x800FCD00. Where it cuts is that position projected to the screen (Convert3DTo2D, 4:3) less its quarter's
// corner (160 for the right ones, 120 for the lower), in func_800F9694_CrazyCutter and again in
// func_800F8598_CrazyCutter. The players' scores are at screen x 0x800FCFA8 (s16 pairs, 56 and 216). The figure that
// pops out of a cut-out quarter is a model of its own, made at the quarter's middle by func_800F9968_CrazyCutter: world
// x at 0x800FD084 (-400, 400, -400, 400) and z at 0x800FD094.
//
// So in a window wider than 4:3, with the screen spanning x -side to 320 + side, each quarter moves out by d = side /
// 2: the left ones' ground, its tiles, origin, score and popped-out figure d to the left, the right ones' as far right,
// and the cut point d the other way (crazy_cutter_cut). Beside each quarter's ground, out to the window's side and
// across the middle, strips of its plain ground at its own size: a load of the round's picture of its own, its columns
// 0 to 33 and 130 to 159 (fewer at a width under 32 pixels a side) packed into a picture up to 64 wide and 120 high,
// which repeats as the ground does (159 beside 0); the strips across the middle start at the left quarter's edge and
// end at the right one's, so they meet both seamlessly. The props' line of barriers goes on in two more copies of
// itself, 1600 (its length) either side, in the props' own display list: its vertices copied and moved, the line down
// the middle left out, so the copies shake and blink with it.
#include "patches.h"

#define CUTTER_SHAKING (*(s32*)0x800FD548)
#define CUTTER_SHAKE (*(s16*)0x800FD54A)
#define CUTTER_FRAME (*(s32*)0x800FD54C)
#define CUTTER_ROUND (*(s32*)0x800FD480)
#define CUTTER_ROUND_FILES ((s32*)0x800FD010)
#define CUTTER_TILE_IDS ((s8*)0x800FD170)
#define CUTTER_TILE_X ((s32*)0x800FD1C0)
#define CUTTER_TILE_Y ((s32*)0x800FD300)
#define CUTTER_TILES 80
#define CUTTER_GROUND_IDS ((s8*)0x800FD160)
#define CUTTER_GROUND_X ((s32*)0x800FD440)
#define CUTTER_GROUND_Y ((s32*)0x800FD450)
#define CUTTER_ORIGIN_X ((f32*)0x800FCCF0)
#define CUTTER_SCORE_XY ((s16*)0x800FCFA8)
#define CUTTER_FIGURE_X ((f32*)0x800FD084)
// The game's sprite pictures, by the id InitSprite returns.
#define CUTTER_PICTURES ((u8**)0x800EC700)
// World units to a 4:3 pixel on the ground: 7000 * tan(5 degrees) * 4/3 / 160.
#define CUTTER_UNITS 5.1036f

#define STRIP_W 64
#define STRIP_H 120
#define STRIP_LEFT 34
#define STRIPS_MAX 32

typedef struct {
    u8* pixels;
    u16 width;
    u16 height;
    s16 x;
    s16 y;
} CutterFrame;

typedef struct {
    s16 id;
    s16 x;
    s16 y;
} CutterSprite;

// How far each quarter moves out and how far the window's sides are past 4:3's (0 at 4:3), set as the setup starts.
static s32 cutter_d = 0;
static s32 cutter_side = 0;
static CutterSprite cutter_strips[STRIPS_MAX];
static s32 cutter_strip_count = 0;

// From us.toml's hook as func_800F65E0_CrazyCutter, the minigame's setup, starts: where each quarter is, its origin,
// score and the place its figure pops out at moved out by d.
void crazy_cutter_layout(void) {
    f32 aspect = play_aspect_ratio();
    s32 i;

    cutter_strip_count = 0;
    cutter_d = 0;
    cutter_side = 0;
    if (aspect > 4.0f / 3.0f + 0.01f) {
        cutter_side = (s32)(120.0f * aspect - 160.0f + 0.5f);
        cutter_d = (cutter_side + 1) / 2;
    }
    for (i = 0; i < 4; i++) {
        s32 out = (i & 1) ? cutter_d : -cutter_d;

        CUTTER_ORIGIN_X[i] = ((i & 1) ? 140.0f : -690.0f) + out * CUTTER_UNITS;
        CUTTER_SCORE_XY[i * 2] = ((i & 1) ? 216 : 56) + out;
        CUTTER_FIGURE_X[i] = ((i & 1) ? 400.0f : -400.0f) + out * CUTTER_UNITS;
    }
}

// From us.toml's hooks where func_800F9694_CrazyCutter and func_800F8598_CrazyCutter have taken a quarter's corner off
// a projected point (x first, s16): the ground's corner as moved.
void crazy_cutter_cut(s16* point, s32 quarter) {
    point[0] += (quarter & 1) ? -cutter_d : cutter_d;
}

static void cutter_strip_at(s16 data, s32 x, s32 y) {
    s16 id;

    if (cutter_strip_count >= STRIPS_MAX) {
        return;
    }
    id = func_80019060(data, 0, 1);
    if (id < 0) {
        return;
    }
    func_80018D44(id, 0x4008);
    SetBasicSpritePos(id, x, y);
    ShowBasicSprite(id);
    SetBasicSpriteSize(id, 1.0f, 1.0f);
    cutter_strips[cutter_strip_count].id = id;
    cutter_strips[cutter_strip_count].x = x;
    cutter_strips[cutter_strip_count].y = y;
    cutter_strip_count++;
}

// From us.toml's hook once func_800F6B04_CrazyCutter has made the tiles and the ground: both moved out with their
// quarters, and the plain ground beside each quarter's.
void crazy_cutter_ground(void) {
    s32 width, left, i, row;
    s16 data;
    u8* picture;
    CutterFrame* frame;
    u8* pixels;

    if (cutter_d == 0) {
        return;
    }
    for (i = 0; i < CUTTER_TILES; i++) {
        CUTTER_TILE_X[i] += (CUTTER_TILE_X[i] < 160) ? -cutter_d : cutter_d;
        SetBasicSpritePos(CUTTER_TILE_IDS[i], CUTTER_TILE_X[i], CUTTER_TILE_Y[i]);
    }
    for (i = 0; i < 4; i++) {
        CUTTER_GROUND_X[i] = (i & 1) ? 240 + cutter_d : 80 - cutter_d;
        SetBasicSpritePos(CUTTER_GROUND_IDS[i], CUTTER_GROUND_X[i], CUTTER_GROUND_Y[i]);
    }
    // A strip as wide as the middle's gap at most (both quarters' d), in whole 8s, as the sprites' pictures are.
    width = (2 * cutter_d) & ~7;
    if (width > STRIP_W) {
        width = STRIP_W;
    }
    if (width < 8) {
        return;
    }
    left = (width * STRIP_LEFT + STRIP_W / 2) / STRIP_W;
    data = InitSprite(0x1F0000 | CUTTER_ROUND_FILES[CUTTER_ROUND]);
    if (data < 0) {
        return;
    }
    picture = CUTTER_PICTURES[data];
    frame = *(CutterFrame**)picture;
    pixels = frame->pixels;
    if ((frame->width != 160) || (frame->height < STRIP_H)) {
        return;
    }
    // Its columns 0 to left - 1 and 160 - (width - left) to 159 of each of its first 120 rows (the 121st is the next
    // quarter's first), packed in place: each pixel moves to one before it, never over one still to move.
    for (i = 0; i < width * STRIP_H; i++) {
        s32 column = i % width;

        pixels[i] = pixels[(i / width) * 160 + column + ((column < left) ? 0 : 160 - width)];
    }
    frame->width = width;
    frame->height = STRIP_H;
    frame->x = width / 2;
    frame->y = STRIP_H / 2;
    if ((*(u16*)(picture + 0x14) == 160) && (*(u16*)(picture + 0x16) == 121)) {
        *(u16*)(picture + 0x14) = width;
        *(u16*)(picture + 0x16) = STRIP_H;
    }
    for (row = 0; row < 2; row++) {
        s32 y = row * 120 + STRIP_H / 2;
        s32 x;

        // Out from each quarter's outer edge until past the window's side.
        for (x = -cutter_d; x > -cutter_side - 1; x -= width) {
            cutter_strip_at(data, x - width / 2, y);
        }
        for (x = 320 + cutter_d; x < 320 + cutter_side + 1; x += width) {
            cutter_strip_at(data, x + width / 2, y);
        }
        // Across the middle from the left quarter's edge, the last ending at the right one's.
        for (x = 160 - cutter_d; x + width < 160 + cutter_d; x += width) {
            cutter_strip_at(data, x + width / 2, y);
        }
        cutter_strip_at(data, 160 + cutter_d - width / 2, y);
    }
}

// From us.toml's hook where func_800F6F00_CrazyCutter has put its sprites back for this frame: the strips with them,
// down by the shake on the frames it moves them.
void crazy_cutter_shake(void) {
    s32 shake = (CUTTER_FRAME & 1) ? CUTTER_SHAKE : 0;
    s32 i;

    // Otherwise the game leaves its own where they are, and so these stay too.
    if ((CUTTER_SHAKING != 1) && (CUTTER_SHAKING != 2)) {
        return;
    }
    for (i = 0; i < cutter_strip_count; i++) {
        SetBasicSpritePos(cutter_strips[i].id, cutter_strips[i].x, cutter_strips[i].y + shake);
    }
}

// The props' display list with the line of barriers twice more: the game's list, then for each copy the same commands
// again, a load of the line's vertices pointed at the copy's and a load of the middle line's dropped with its
// triangles.
#define PROPS_LIST_LONGEST 256
#define PROPS_VERTICES 64
#define PROPS_LINE_Z 100
#define CMD_VTX 0x01
#define CMD_TRI1 0x05
#define CMD_TRI2 0x06
#define CMD_QUAD 0x07
#define CMD_ENDDL 0xDF

static Gfx cutter_props_list[PROPS_LIST_LONGEST * 3];
static unk2C0C0StructE0 cutter_props_vertices[2][PROPS_VERTICES] __attribute__((aligned(8)));

// Whether the vertices a load (w0, w1) takes are all in the line across the middle; -1 if it reads past them.
static s32 cutter_load_in_line(u32 w0, u32 w1, unk2C0C0StructE0* vertices, s32 count) {
    s32 first = (s32)((w1 & 0xFFFFFF) / sizeof(unk2C0C0StructE0));
    s32 n = (s32)((w0 >> 12) & 0xFF);
    s32 v;

    if (((w1 >> 24) != 0x01) || (first + n > count)) {
        return -1;
    }
    for (v = first; v < first + n; v++) {
        if ((vertices[v].unk_04 > PROPS_LINE_Z) || (vertices[v].unk_04 < -PROPS_LINE_Z)) {
            return FALSE;
        }
    }
    return TRUE;
}

// From us.toml's hook once func_800F6B04_CrazyCutter has made the props (form), with their texture animation.
void crazy_cutter_props(s16 form) {
    unk2C0C0StructC0* data;
    unk2C0C0StructE0* vertices;
    u32* list;
    Gfx* to = cutter_props_list;
    s32 length, count, c, side, v, in_line;
    s32 lo = 0x7FFF;
    s32 hi = -0x8000;

    if ((cutter_side == 0) || (form < 0)) {
        return;
    }
    data = D_800F2B7C[form].unk_6C;
    if ((data == NULL) || (data->unk_00 == NULL)) {
        return;
    }
    vertices = (data->unk_04 != NULL) ? data->unk_04 : data->unk_08[0];
    list = (u32*)data->unk_00[0];
    if ((vertices == NULL) || (((u32)list >> 24) != 0x80)) {
        return;
    }
    // Its length, and how many vertices it loads.
    count = 0;
    for (length = 0; (length < PROPS_LIST_LONGEST) && ((list[length * 2] >> 24) != CMD_ENDDL); length++) {
        u32 w0 = list[length * 2];

        if ((w0 >> 24) == CMD_VTX) {
            s32 last = (s32)((list[length * 2 + 1] & 0xFFFFFF) / sizeof(unk2C0C0StructE0)) + (s32)((w0 >> 12) & 0xFF);

            count = (last > count) ? last : count;
        }
    }
    if ((length >= PROPS_LIST_LONGEST) || (count > PROPS_VERTICES) || (count == 0)) {
        return;
    }
    // The line's length, from its vertices.
    for (v = 0; v < count; v++) {
        if ((vertices[v].unk_04 <= PROPS_LINE_Z) && (vertices[v].unk_04 >= -PROPS_LINE_Z)) {
            lo = (vertices[v].unk_00 < lo) ? vertices[v].unk_00 : lo;
            hi = (vertices[v].unk_00 > hi) ? vertices[v].unk_00 : hi;
        }
    }
    if (hi - lo < 800) {
        return;
    }
    for (side = 0; side < 2; side++) {
        for (v = 0; v < count; v++) {
            u32* from = (u32*)&vertices[v];
            u32* copy = (u32*)&cutter_props_vertices[side][v];

            copy[0] = from[0];
            copy[1] = from[1];
            copy[2] = from[2];
            copy[3] = from[3];
            cutter_props_vertices[side][v].unk_00 += (side == 0) ? lo - hi : hi - lo;
        }
    }
    for (c = 0; c < length; c++) {
        to->words.w0 = list[c * 2];
        to->words.w1 = list[c * 2 + 1];
        to++;
    }
    for (side = 0; side < 2; side++) {
        in_line = FALSE;
        for (c = 0; c < length; c++) {
            u32 w0 = list[c * 2];
            u32 w1 = list[c * 2 + 1];
            u8 op = (u8)(w0 >> 24);

            if (op == CMD_VTX) {
                in_line = cutter_load_in_line(w0, w1, vertices, count);
                if (in_line < 0) {
                    return;
                }
                if (!in_line) {
                    continue;
                }
                w1 = (u32)&cutter_props_vertices[side][(w1 & 0xFFFFFF) / sizeof(unk2C0C0StructE0)];
            } else if (((op == CMD_TRI1) || (op == CMD_TRI2) || (op == CMD_QUAD)) && !in_line) {
                continue;
            }
            to->words.w0 = w0;
            to->words.w1 = w1;
            to++;
        }
    }
    to->words.w0 = (u32)CMD_ENDDL << 24;
    to->words.w1 = 0;
    data->unk_00[0] = cutter_props_list;
}
