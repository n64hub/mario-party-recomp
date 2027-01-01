// A board's background to a picture wider than 4:3. A board is a map of 64x48 tiles (src/48D90.c's
// LoadBackgroundIndex), which the game streams in from the ROM as its camera moves: func_8004A950 picks the 6x6 tiles
// under the camera's 320x240, func_8004A890 gives each a slot of the 40 it has and sends it to a thread that reads it
// (func_8004A31C) and one that decompresses it (func_8004A394), and func_8004ACEC draws them, each as two 64x24
// rectangles (func_8004AAA8), before the board's 3D. RT64's Aspect Ratio Expand widens the 3D but can't draw tiles the
// game never drew, and RT64 keeps a 4:3 picture's rectangles inside 4:3, so the board drew in a 4:3 box with its 3D
// spaces and characters out past it on black.
//
// Here the game picks 11 columns of tiles, two more on the left and three more on the right (enough for 21:9 at any
// scroll), up to 16 in a wider window (five more on each side at 32:9: pick_columns), and a row more above and below
// (what a frame RT64 draws between two of the game's can reach), from 168 slots (the game's 40 and 128 more here),
// through queues as long, and draws them through lib/mario-party-engine's board_back.c: as quads at their places on the
// map, in a list of their own with black behind them, kept to the picture's aspect and moved by an interpolated scroll,
// so the window's sides show more of the map, and the board pans with its 3D spaces. A tile holds its compressed bytes
// until it is decompressed, on the game's 128 KB temporary heap (MallocTemp), which the game sized for its 36: a
// board's start sends every tile in the picture at once, and on DK's Jungle Adventure, whose tiles are the largest, 88
// of them filled the heap, MallocTemp gave the next one NULL, and the thread that reads it wrote it to address 0. So
// one in a slot past the game's holds them in board_back_archive's buffer for the slot, and the game's func_8004A56C,
// which frees them once a tile is decompressed, leaves those. A tile past the game's 6x6 that still takes the heap (in
// one of the game's slots) is sent only while fewer than EXTRA_IN_FLIGHT are on their way there.
//
// The game keeps its board camera where a 320x240 picture stays on the map (func_8004A1B0, which every board's camera
// goes through), so at the map's edge the wider picture ran past it, where there are no tiles, and a black strip
// opened at the window's side as the camera panned there: the rules tutorial's small board reaches its edges at every
// turn. Here the camera is kept where the wider picture stays on the map (lib/mario-party-engine's
// src/aspect_ratio.cpp gives its width), so it stops short of the edge by as much as the window shows past 4:3, and
// all a 4:3 picture showed there is still on screen. A map narrower than the picture keeps its camera in its middle,
// with black at both sides, and one no wider than 320 is the game's own. Everything else is the game's as it was.
//
// The board camera pans the board in quarter pixels here, where the game rounded its pan to whole ones
// (func_8004B208): the 3D's viewport keeps the quarter pixels and the map is drawn at the same part of a pixel past
// the game's whole-pixel scroll, which still picks the tiles. Rounded, a pan moved 1 and 2 pixels a frame in turn, and
// at a high resolution and frame rate the board's speed changed with every frame of the game's.
//
// Mini-Game Island's screens before and after a minigame (CLEAR!, MISS!) load a 320x240 picture behind them as a map of
// 5x5 tiles through the same code, so a wide window kept black at their sides, and Chance Time its space, under a 3D
// stage that reaches the window's sides by itself, and the results screens their standings' backdrop. With nothing
// beside the map to draw, a
// map no wider than the picture is zoomed about the screen's middle until it reaches the window's sides in the scenes
// widescreen.c names (background_zoomed_to_sides), its shape kept: as much more of its top and bottom is cut off as the
// window is wider than 4:3.
// With Settings > Graphics > 2D Backgrounds on Zoom to Fill (the default; src/game/config.cpp's
// recomp_zoom_2d_backgrounds), so is one in any overlay from 0x36 on, the boards' and their events' (Bowser's and Boo's
// visits, the star from Toad, the board's introduction and ending); on 4:3 those keep the game's picture whole, with
// black at its sides. The 3D of Eternal Star's opening stands on such a map and is zoomed with it
// (widescreen_map_zoomed).

#include "patches.h"
#include "PR/os.h"
#include "engine/mallocblock.h"
#include "engine/data.h"
#include "../lib/mario-party-engine/patches/board_back.h"

#define TILE_WIDTH 64
#define TILE_HEIGHT 48
#define GAME_COLUMNS 6
#define GAME_ROWS 6
#define COLUMNS BOARD_BACK_COLUMNS
#define TOP_ROWS 1
#define ROWS (TOP_ROWS + GAME_ROWS + 1)
#define GAME_SLOTS 40
#define SLOTS (GAME_SLOTS + COLUMNS * ROWS)
#define SLOT_BYTES 0x1800
#define EXTRA_IN_FLIGHT 12

// src/48D90.c's own.
typedef struct {
    /* 0x00 */ u16 unk0;
    /* 0x02 */ s16 unk2;
    /* 0x04 */ void* data;
    /* 0x08 */ HuArchive* archive;
    /* 0x0C */ s32 dirTblSize;
    /* 0x10 */ u8* bytes;
} unk20;

typedef struct unkStruct19 {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ char unk_10[0x2C];
} unkStruct19;

extern unkStruct19* D_800C4F78;
extern u8 D_800C4F7C;
extern s16 D_800D6730;
extern s16 D_800D6732;
extern s16 D_800D6734;
extern s16 D_800D6736;
extern s16 D_800D6738;
extern unk20 D_800D6740[GAME_SLOTS];
extern unk20* D_800D6A60[GAME_COLUMNS][GAME_ROWS];
extern OSMesgQueue D_800D6AF0;
extern OSThread D_800D6BA8;
extern OSThread D_800D7560;
extern s32 D_800D7710;
extern OSMesgQueue D_800D7F20;
extern OSMesgQueue D_800D7FD8;
extern OSMesgQueue D_800D8090;
extern OSMesg D_800D80A8;
extern Gfx D_800C4F80[];
extern u8 D_800D62D0[];

void func_8004A31C(void);
void func_8004A394(void);
void func_8004A510(void);
void func_8004A530(void);
void func_8004A56C(void);
void func_8007FAC0(void);
u16 func_8004A814(s32 arg0, s32 arg1);
u32 func_8004A844(u16 arg0);
u8* func_8004A868(u16 arg0);
void func_80023728(void*);
f32 mp_aspect_ratio(void);
s32 recomp_zoom_2d_backgrounds(void);
s32 widescreen_current_overlay(void);
s32 widescreen_map_zoomed(f32 zoom);

// The slots past the game's 40, and their tiles.
static unk20 extra_slots[SLOTS - GAME_SLOTS];
static u8 extra_slot_data[SLOTS - GAME_SLOTS][SLOT_BYTES] __attribute__((aligned(16)));
// The tiles to draw, as the game's D_800D6A60 with more columns: [column][row].
static unk20* grid[COLUMNS][ROWS];
// The columns picked, and how many of them are left of the game's (pick_columns).
static s32 columns, left_columns;
// The three queues' messages, as many as there are slots.
static OSMesg read_messages[SLOTS];
static OSMesg decompress_messages[SLOTS];
static OSMesg done_messages[SLOTS];
_Static_assert(SLOTS - GAME_SLOTS <= BOARD_BACK_ARCHIVES, "a buffer for each slot past the game's");

static unk20* slot(s32 i) {
    return (i < GAME_SLOTS) ? &D_800D6740[i] : &extra_slots[i - GAME_SLOTS];
}

RECOMP_PATCH void func_8004A41C(void) {
    // @recomp The decompress thread fills the HVQ2 decoder's tables (src/7CD60.c's D_800E6F30 and D_800E7730) as it
    // starts, before it waits for its first tile, so when they fill is when that thread first runs, which online was
    // a frame or two later on one PC than on another. They are constants: filled here first, on the game's thread,
    // they are the same on every PC at every frame, and the thread's own fill writes the same values over them.
    func_8007FAC0();
    // @recomp Queues as long as there are slots.
    osCreateMesgQueue(&D_800D6AF0, read_messages, SLOTS);
    osCreateMesgQueue(&D_800D7F20, decompress_messages, SLOTS);
    osCreateMesgQueue(&D_800D7FD8, done_messages, SLOTS);
    osCreateMesgQueue(&D_800D8090, &D_800D80A8, 2);
    D_800D7710 = 1;
    osCreateThread(&D_800D7560, 0x64, (void*)&func_8004A394, 0, &D_800D7F20, 1);
    osStartThread(&D_800D7560);
    osCreateThread(&D_800D6BA8, 0x65, (void*)&func_8004A31C, 0, &D_800D7560, 4);
    osStartThread(&D_800D6BA8);
}

RECOMP_PATCH void func_8004A5BC(void) {
    s32 i;

    osJamMesg(&D_800D6AF0, 0, 0);
    osJamMesg(&D_800D7F20, 0, 0);
    func_8004A510();
    func_8004A530();
    osRecvMesg(&D_800D8090, 0, 1);
    osRecvMesg(&D_800D8090, 0, 1);
    // @recomp Every slot.
    for (i = 0; i < SLOTS; i++) {
        unk20* s = slot(i);
        if (s->archive != NULL) {
            if (!board_back_own_archive(s->archive)) {
                FreeTemp(s->archive);
            }
            s->archive = NULL;
        }
    }
}

RECOMP_PATCH void func_8004A684(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        unk20* s = slot(i);
        s->unk0 = 0;
        s->unk2 = -1;
        // @recomp The game's 40 from its heap, as before, the others from here.
        s->data = (i < GAME_SLOTS) ? func_80023668(SLOT_BYTES) : extra_slot_data[i - GAME_SLOTS];
        s->archive = NULL;
    }
    bzero(&D_800D6A60, sizeof(D_800D6A60));
    bzero(grid, sizeof(grid));
}

RECOMP_PATCH void func_8004A6F8(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        unk20* s = slot(i);
        if ((s->archive == NULL) && (s->unk0 == 0)) {
            s->unk2 = -1;
        }
        s->unk0 = 0;
    }
}

RECOMP_PATCH void func_8004A73C(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        unk20* s = slot(i);
        s->unk0 = 0;
        s->unk2 = -1;
        // @recomp Only the game's 40 came from its heap.
        if ((i < GAME_SLOTS) && (s->data != NULL)) {
            func_80023728(s->data);
        }
        s->data = NULL;
    }
}

// func_8004A56C: the decompressed tiles' compressed bytes freed.
RECOMP_PATCH void func_8004A56C(void) {
    unk20* s;

    while (osRecvMesg(&D_800D7FD8, (OSMesg*)&s, 0) == 0) {
        if (s != NULL) {
            // @recomp Not board_back_archive's.
            if (!board_back_own_archive(s->archive)) {
                FreeTemp(s->archive);
            }
            s->archive = NULL;
        }
    }
}

// The tiles the two threads have finished, while one waits for the last sent (tile_sent).
static OSMesg finished[SLOTS];

// A tile sent, waited for until the threads have read and decompressed it. On a console, and as the game had it here,
// the board went on while they did, and func_8004A56C frees what they have finished by the time it looks, once a
// frame: so how many tiles of the frame were still out (each one's compressed bytes still on the heap, and counted in
// tile_slot's in_flight) depended on how fast the computer ran them, and with it which tiles the extra slots take, and
// where on the temporary heap the next frame's allocations land, which differ from one computer to another (the
// determinism notes this fix follows, from an online-play port of the game: patches/determinism.c). Here every tile
// is finished before the game goes on, and the drain finds the same tiles finished at every frame on every computer.
// It takes the finished ones off the queue as they come, the threads finish them in the order they were sent, and
// puts them back, in order, once this one is among them, for the drain to free as before.
static void tile_sent(unk20* sent) {
    s32 count = 0;
    s32 i;

    do {
        osRecvMesg(&D_800D7FD8, &finished[count], OS_MESG_BLOCK);
        count++;
    } while ((finished[count - 1] != sent) && (count < SLOTS));
    for (i = 0; i < count; i++) {
        osSendMesg(&D_800D7FD8, finished[i], OS_MESG_NOBLOCK);
    }
}

// func_8004A890: the slot holding a tile, or a free one it is sent to be read into, or NULL if there is none or it
// isn't the game's own and too many are on their way on the heap.
static unk20* tile_slot(u16 arg0, s32 games) {
    unk20* free_slot = NULL;
    void* archive = NULL;
    s32 free_index = 0;
    s32 in_flight = 0;
    u32 size;
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        unk20* s = slot(i);
        if (s->unk2 == -1) {
            free_slot = s;
            free_index = i;
        } else if (s->unk2 == arg0) {
            s->unk0 = 1;
            return s;
        }
        in_flight += (s->archive != NULL) && !board_back_own_archive(s->archive);
    }

    if (free_slot == NULL) {
        return NULL;
    }
    size = func_8004A844(arg0);
    // @recomp A slot past the game's has its own buffer for them, and one past the game's 6x6 takes the heap only while
    // few are on their way there.
    if (free_index >= GAME_SLOTS) {
        archive = board_back_archive(free_index - GAME_SLOTS, size);
    }
    if ((archive != NULL) || games || (in_flight < EXTRA_IN_FLIGHT)) {
        free_slot->unk0 = 1;
        free_slot->unk2 = arg0;
        free_slot->bytes = func_8004A868(arg0);
        free_slot->dirTblSize = size;
        free_slot->archive = (archive != NULL) ? archive : MallocTemp(size);
        osSendMesg(&D_800D6AF0, free_slot, 0);
        tile_sent(free_slot);
        return free_slot;
    }
    return NULL;
}

RECOMP_PATCH unk20* func_8004A890(u16 arg0) {
    return tile_slot(arg0, TRUE);
}

// The picture's half-width, in the 320x240 screen's pixels, that the camera keeps on the map: 160 at 4:3, more in a
// wider window, as far as the map has room for.
static f32 camera_half_width(void) {
    f32 half = 120.0f * play_aspect_ratio();

    if (half > D_800D6736) {
        half = D_800D6736;
    }
    if (half < 160.0f) {
        half = 160.0f;
    }
    return half;
}

// func_8004A1B0: the camera's place on the screen at the scale the map is drawn at, kept where the picture stays on the
// map; what it was kept from, a bit for each edge.
RECOMP_PATCH u16 func_8004A1B0(Vec2f* arg0, f32 arg1) {
    // @recomp The picture's half-width for 4:3's 160 across.
    f32 half = camera_half_width();
    u16 ret = 0;

    if (arg0->x <= ((-D_800D6736 + half) / arg1) + 160.0f) {
        arg0->x = ((-D_800D6736 + half) / arg1) + 160.0f;
        ret |= 1;
    }
    if (arg0->x >= ((D_800D6736 - half) / arg1) + 160.0f) {
        arg0->x = ((D_800D6736 - half) / arg1) + 160.0f;
        ret |= 2;
    }
    if (arg0->y <= ((-D_800D6738 + 120.0f) / arg1) + 120.0f) {
        arg0->y = ((-D_800D6738 + 120.0f) / arg1) + 120.0f;
        ret |= 4;
    }
    if (arg0->y >= ((D_800D6738 - 120.0f) / arg1) + 120.0f) {
        arg0->y = ((D_800D6738 - 120.0f) / arg1) + 120.0f;
        ret |= 8;
    }
    return ret;
}

extern f32 D_800D672C;
extern f32 D_800D80B4;
extern f32 D_800D80B8;
extern Vec2f D_800D80BC;
extern Vec2f D_800D80C4;
extern Vec3f D_800D80CC;
extern Vec3f D_800D80D8;
extern Vec3f D_800D80E4;
extern Vec3f D_800D80F0;
void func_8004A19C(s16 x, s16 y);

// The part of a pixel the board camera's pan is past the whole pixels of the game's scroll (D_800D6732, D_800D6734),
// in x and y, and the scroll it was set with: the map is drawn that much further, in step with the 3D's viewport.
static f32 pan_part[2];
static s16 pan_scroll[2];

// The board camera's process (src/48D90.c's func_8004B208): each frame it moves the camera's place on the screen
// (D_800D80C4, in quarter pixels) toward where the board's focus should be, at most D_800D672C pixels a frame, and pans
// the board by moving the 3D's viewport there and scrolling the map by as much. The game rounded both down to whole
// pixels. A pan at a speed between them, as most are, then moved the board 1 and 2 pixels a frame in turn: at 30 frames
// a second on a console's 320x240 that is the finest the screen shows, but at a high resolution, with RT64 drawing the
// frames between at the display's rate, the board's speed changed every frame of the game's, and on a 120 Hz display
// its pan juddered where Mario Party 2's and 3's (whose viewports keep their quarter pixels) glide. Here the viewport
// keeps the quarter pixels the console's viewport holds, and the map is drawn at the same part of a pixel past the
// game's whole-pixel scroll (map_left, map_top), which still picks its tiles.
RECOMP_PATCH void func_8004B208(void) {
    Vec3f vec2;
    Vec2hu halfs;
    Vec3f vec;
    f32 temp_f4;
    f32 var_f2, var_f0;

    while (TRUE) {
        f32 temp_f0 = func_800A13C0(&D_800D80CC, &D_800D80D8);
        if (temp_f0 < 5000.0f) {
            var_f2 = 80.0f;
            var_f0 = 8000.0f;
        } else if (temp_f0 < 15000.0f) {
            var_f2 = 1000.0f;
            var_f0 = 20000.0f;
        } else {
            var_f2 = 3000.0f;
            var_f0 = 28000.0f;
        }
        func_8001D494(0, ((f32*)D_800C4F78)[4], var_f2, var_f0);
        func_8001D420(0, &D_800D80CC, &D_800D80D8, &D_800D80E4);
        func_8001D57C(0);
        vec.x = ((((D_800D80BC.x - 160.0f) * D_800D80B8 * -4.0f) + 640.0f) - D_800D80C4.x) / D_800D80B4;
        vec.y = ((((D_800D80BC.y - 120.0f) * D_800D80B8 * -4.0f) + 480.0f) - D_800D80C4.y) / D_800D80B4;
        vec.z = 0;
        temp_f4 = func_800A1200(&vec) / 4.0f;
        if (temp_f4 <= 1.0f) {
            D_800D6730 = (u16)D_800D6730 & 0xFFFD;
            D_800D80C4.x = ((D_800D80BC.x - 160.0f) * D_800D80B8 * -4.0f) + 640.0f;
            D_800D80C4.y = ((D_800D80BC.y - 120.0f) * D_800D80B8 * -4.0f) + 480.0f;
        } else {
            D_800D6730 = (u16)D_800D6730 | 2;
            if ((D_800D672C >= 0.0f) && (D_800D672C < temp_f4)) {
                func_8003D408(&vec);
                func_800A0F00(&vec, D_800D672C * 4.0f, &vec);
            }
            D_800D80C4.x += vec.x;
            D_800D80C4.y = D_800D80C4.y + vec.y;
        }
        halfs.x = (u16)(s32)(D_800D80C4.x / 4.0f);
        halfs.y = (u16)(s32)(D_800D80C4.y / 4.0f);
        // @recomp The viewport at the pan's quarter pixels, not its whole pixels ((s32)(x / 4) * 4), and the map's
        // scroll's part of a pixel past them kept for it.
        vec2.x = (f32)(s16)(s32)D_800D80C4.x;
        vec2.y = (f32)(s16)(s32)D_800D80C4.y;
        vec2.z = 511.5f;
        pan_part[0] = vec2.x / 4.0f - (f32)(s16)halfs.x;
        pan_part[1] = vec2.y / 4.0f - (f32)(s16)halfs.y;
        func_8001D520(0, &D_800D80F0, &vec2);
        func_8004A19C(-halfs.x + 0xA0, -halfs.y + 0x78);
        pan_scroll[0] = D_800D6732;
        pan_scroll[1] = D_800D6734;
        HuPrcVSleep();
    }
}

// Where the picture's left edge is on the map, and the game's first column of tiles there.
static s32 left_edge(void) {
    return D_800D6736 + D_800D6732 - 160;
}

// Where the map's left edge is drawn: the game's whole-pixel scroll, less the part of a pixel the board camera's pan is
// past it (func_8004B208), while the scroll is still the one the pan set (a scene without the board camera's process
// sets its own).
static f32 map_left(void) {
    return (f32)left_edge() - ((D_800D6732 == pan_scroll[0]) ? pan_part[0] : 0.0f);
}

static s32 first_column(void) {
    return left_edge() / TILE_WIDTH;
}

// Where its top edge is, and the game's first row.
static s32 top_edge(void) {
    return D_800D6738 + D_800D6734 - 120;
}

static s32 first_row(void) {
    return top_edge() / TILE_HEIGHT;
}

static f32 map_top(void) {
    return (f32)top_edge() - ((D_800D6734 == pan_scroll[1]) ? pan_part[1] : 0.0f);
}

// The columns that cover the picture past the game's 320 on each side (board_back_side), wherever its first column's
// edge falls (up to 63 pixels left of the 320), and what a pan moves it in a frame: 8 pixels of the map more on the left
// and 48 on the right, which 21:9 has had. 2 and 11 up to 21:9, 5 and 16 at 32:9. The tiles picked take the game's heap,
// so by the shape the game plays by, which every copy in a match agreed.
static void pick_columns(void) {
    f32 past = board_back_side(play_aspect_ratio());
    s32 side = (s32)past;

    if (side < past) {
        side++;
    }
    left_columns = (side + 8 + TILE_WIDTH - 1) / TILE_WIDTH;
    columns = left_columns + (TILE_WIDTH - 1 + 320 + side + 48 + TILE_WIDTH - 1) / TILE_WIDTH;
}

RECOMP_PATCH void func_8004A950(void) {
    s32 n, i, j;
    s32 column0;
    s32 row0 = first_row() - TOP_ROWS;

    pick_columns();
    column0 = first_column() - left_columns;

    // @recomp Columns past the game's six on each side and a row above and below them, the game's own first so that
    // they come first when there are too few slots: its rows, then the one below and the one above, and in each its
    // columns, then the ones right and left.
    for (n = 0; n < ROWS; n++) {
        s32 row;
        i = (n + TOP_ROWS) % ROWS;
        row = row0 + i;
        for (j = left_columns; j < columns + left_columns; j++) {
            s32 k = j % columns;
            s32 column = column0 + k;
            s32 games = (k >= left_columns) && (k < left_columns + GAME_COLUMNS) && (i >= TOP_ROWS) &&
                        (i < TOP_ROWS + GAME_ROWS);
            if ((column < 0) || (row < 0) || (column >= D_800C4F78->unk8) || (row >= D_800C4F78->unkC)) {
                grid[k][i] = NULL;
            } else {
                grid[k][i] = tile_slot(func_8004A814(column, row), games);
            }
        }
    }
    for (i = 0; i < GAME_ROWS; i++) {
        for (j = 0; j < GAME_COLUMNS; j++) {
            D_800D6A60[j][i] = grid[j + left_columns][i + TOP_ROWS];
        }
    }
}

// A command as the game writes it (the combiner and render modes func_8004ACEC sets).
static void gfx_words(Gfx** gfx, u32 w0, u32 w1) {
    Gfx* g = (*gfx)++;
    g->words.w0 = w0;
    g->words.w1 = w1;
}

// The tile at (j, i) in the grid, or NULL past the grid or where there is none.
static u8* tile_data(s32 j, s32 i) {
    return ((j >= 0) && (i >= 0) && (j < columns) && (i < ROWS) && (grid[j][i] != NULL))
               ? grid[j][i]->data : NULL;
}

// Whether the scene's background, a map of the screen's size, is zoomed until it reaches the window's sides
// (background_zoomed_to_sides).
static s32 zoomed_to_sides;

void recomp_hud_sprite_zoom(void* sprite, f32 zoom);
extern u8* D_800EE330[];

// A sprite group drawn over the map as part of its picture (background_zoom_group), whose sprites are zoomed with it,
// or -1. Forgotten as each scene loads.
static s16 zoom_group = -1;

void background_zoomed_to_sides(s32 zoomed) {
    zoomed_to_sides = zoomed;
    zoom_group = -1;
    recomp_hud_sprite_zoom(NULL, 0.0f);
}

// A sprite group's count of sprites (a u16) and its sprites' addresses.
#define GROUP_COUNT 0x0A
#define GROUP_SPRITES 0x0C

static void zoom_group_sprites(s16 index, f32 zoom) {
    u8* group = (index < 0) ? NULL : D_800EE330[index];
    u16 count;
    u16 i;

    if (group == NULL) {
        return;
    }
    count = *(u16*) (group + GROUP_COUNT);
    for (i = 0; i < count; i++) {
        recomp_hud_sprite_zoom(((void**) (group + GROUP_SPRITES))[i], zoom);
    }
}

// The sprite group at group in the game's table (-1 for none) is part of the map's picture: each frame the map is drawn
// its sprites are zoomed as the map is, about the screen's middle (lib/mario-party-engine's recomp_hud_sprite_zoom),
// so they stay on it. The board ending draws its stage over the map as five opaque sprites (the sky and the ground the
// map shows, with the flag's pole on it: party_ending.c), which were a stepped 4:3 box of the same sky and canyon at a
// smaller size over the zoomed map. Called with the group before it is freed, to forget its sprites.
void background_zoom_group(s16 group) {
    zoom_group_sprites(zoom_group, 1.0f);
    zoom_group = group;
}

// The players' dice (src/3F5B0.c), DICE_BYTES each: the sprite group of the number one stopped at, -1 for none.
#define DICE_PLAYERS 4
#define DICE_BYTES 0x44
#define DICE_NUMBER_GROUP 0x08

// The numbers the players' dice stopped at, zoomed as the 3D they are over is (widescreen_map_zoomed): sprites the game
// places at the players' heads as its camera sees them, before the zoom. The game frees them as it likes, so every
// sprite's zoom is forgotten first and the ones shown now are zoomed again, each frame before they are drawn.
static void zoom_dice_numbers(f32 zoom) {
    s32 i;

    recomp_hud_sprite_zoom(NULL, 0.0f);
    for (i = 0; i < DICE_PLAYERS; i++) {
        zoom_group_sprites(*(s16*) (D_800D62D0 + i * DICE_BYTES + DICE_NUMBER_GROUP), zoom);
    }
}

u8* recomp_background_colors(void* const* around, BoardBackColors* colors);

// The board_back.c tiles' 32-bit pixels, where Background Colors is Full Color (lib/mario-party-engine's
// src/background_tiles.cpp).
static u8* background_colors_of(void* const* around, BoardBackColors* colors) {
    return recomp_background_colors(around, colors);
}

// The boards' overlays, DK's Jungle Adventure's to the rules' board's.
#define BOARDS_FIRST 0x36
#define BOARDS_LAST 0x3E

s32 mp_model_camera_backdrop(s32 panned);

// A board's 3D spaces and characters stand on its map, and its camera moves both, so the two cut together: one drawn
// partway to the new view in a frame between and the other at it slides them apart. The engine tells the camera's cut
// by its eye's jump (widescreen.c's func_8001D658, which the game calls just before it draws the map) and the map's by
// its scroll and zoom (board_back_pans). Here either's cut is both's. Only where the 3D stands on the map (on_map: a
// scene's other than a board's): one elsewhere may stand still behind a camera that cuts.
static void cut_with_3d(f32 left, f32 top, f32 scale, s32 on_map) {
    s32 overlay = widescreen_current_overlay();

    if ((on_map || ((overlay >= BOARDS_FIRST) && (overlay <= BOARDS_LAST))) &&
        mp_model_camera_backdrop(board_back_pans(left, top, scale, FALSE))) {
        board_back_cut();
    }
}

RECOMP_PATCH void func_8004ACEC(Gfx** game_gfx, s32 arg1, u8 arg2) {
    s32 column0, row0, i, j, on_map;
    f32 scale, left, top;
    s16 saved;
    Gfx** gfx;

    if ((arg2 != 0) || !(D_800D6730 & 4)) {
        return;
    }
    func_8004A56C();
    if (!(D_800D6730 & 1)) {
        return;
    }
    func_8004A6F8();
    saved = func_80061228(0, 0, 0);
    func_8004A950();
    func_80061264(saved);

    // @recomp In a list of the tiles' own, black behind them, to the window's edges. Tiles drawn see-through (the
    // board ending's, at 0x60 and 0xC0) have no black behind them, only past the map's sides: the game never clears
    // the frame, so on a console they blend over the frame before's picture and come to their full brightness. Over
    // black they were as dim as their alpha, and the game's own opaque picture of the stage drawn over them showed as
    // stair-stepped light blocks in a dark screen.
    gfx = (D_800C4F7C < 0xFF) ? board_back_begin_blended(game_gfx) : board_back_begin(game_gfx);
    gSPDisplayList((*gfx)++, D_800C4F80);
    gfx_words(gfx, 0xFB000000, 0xFFFFFF00 | D_800C4F7C);
    if (D_800C4F7C < 0xFF) {
        if (D_800D6730 & 8) {
            gfx_words(gfx, 0xFC52FEA5, 0x11FFFBFD);
        } else {
            gfx_words(gfx, 0xFCFFFFFF, 0xFFFCFA7D);
        }
        gfx_words(gfx, 0xE200001C, 0x00504240);
    } else {
        if (D_800D6730 & 8) {
            gfx_words(gfx, 0xFC52FEA5, 0x11FFF3F9);
        }
        gfx_words(gfx, 0xE200001C, 0x00552048);
    }

    // @recomp The tiles at their places on the map, moved by the scroll, or zoomed about the screen's middle until the
    // picture reaches the window's sides.
    // The map's tiles end half a pixel short of the screen's right edge, so it is zoomed a pixel wider than the window.
    scale = 1.0f;
    if ((zoomed_to_sides || (recomp_zoom_2d_backgrounds() && widescreen_current_overlay() >= 0x36)) && (D_800C4F78->unk8 * TILE_WIDTH <= 320)) {
        scale = mp_aspect_ratio() * 0.75f;
        scale = (scale > 1.0f) ? scale * (321.0f / 320.0f) : 1.0f;
    }
    on_map = widescreen_map_zoomed(scale);
    if (on_map) {
        zoom_dice_numbers(scale);
    }
    zoom_group_sprites(zoom_group, scale);
    left = map_left() + 160.0f * (1.0f - 1.0f / scale);
    top = map_top() + 120.0f * (1.0f - 1.0f / scale);
    cut_with_3d(left, top, scale, on_map);
    board_back_view(gfx, left, top, scale, FALSE, D_800C4F78->unk8 * TILE_WIDTH);
    board_back_colors(background_colors_of);
    column0 = first_column() - left_columns;
    row0 = first_row() - TOP_ROWS;
    for (i = 0; i < ROWS; i++) {
        for (j = 0; j < columns; j++) {
            if (grid[j][i] != NULL) {
                // func_8004AAA8's two 64x24 halves, each a quad (board_back.c says why).
                void* around[9];
                s32 k;

                for (k = 0; k < 9; k++) {
                    around[k] = tile_data(j + k % 3 - 1, i + k / 3 - 1);
                }
                board_back_tile_around(gfx, (column0 + j) * TILE_WIDTH, (row0 + i) * TILE_HEIGHT, around);
            }
        }
    }
    board_back_end(gfx);
    func_8004A530();
}

extern TextWindow* D_800ED4B0;

RECOMP_PATCH void func_800714F0(s16 arg0, u8 arg1, u8 arg2, u8 arg3) {
    TextWindow* textWindow = &D_800ED4B0[arg0];

    textWindow->unk_0D = arg1;
    textWindow->unk_0E = arg2;
    textWindow->unk_0F = arg3;
    func_800674F4(textWindow->unk_44, 0, arg1, arg2, arg3);
    // @recomp The results screen after a minigame (0x7C) and Mini-Game Island's CLEAR!/MISS! screen (0x7D) dim their
    // picture with a black text window of the screen's size, which a wide window stretches out to its sides with its
    // rounded corners: moved up and left and drawn larger, its corners and edges are past the window's.
    s32 ovl = widescreen_current_overlay();
    if ((ovl == 0x7C || ovl == 0x7D) && arg1 == 0 && arg2 == 0 && arg3 == 0) {
        func_80066DC4(textWindow->unk_44, 0, -32, -32);
        func_8006DE20(arg0, 2.0f, 1.3f);
    }
}
