// What a picture wider than 4:3 needs besides RT64's Aspect Ratio Expand, which widens the 3D: a camera's view drawn to
// the window's edges, its 3D moving with the board under it. The engine's patches/camera_view.c says how; here are
// Mario Party's two functions that start a camera's view, src/1DE40.c's func_8001D658 (its viewport and projection)
// and func_8001D7DC (its scissor). A board pans its 3D by moving its camera's viewport (src/48D90.c's func_8004B208).

#include "patches.h"
#include "../lib/mario-party-engine/patches/camera_view.h"
#include "../lib/mario-party-engine/patches/board_back.h"
#include "rt64_extended_gbi.h"

// The overlay playing, as widescreen_overlay was last told (-1 before the first).
static s32 current_overlay = -1;

// Key-pa-Way's hall, its walls carried on each frame (key_pa_way_corners, below), -1 for none.
static s16 key_pa_way_hall = -1;

// Balloon Burst's room, its side walls moved out to the window's sides each frame (balloon_burst_room_widened,
// below), -1 for none.
static s16 balloon_burst_room = -1;
// Running of the Bulb's hall, its corners carried on each frame (running_of_the_bulb_corners, below), -1 for none.
static s16 running_of_the_bulb_hall = -1;

// The end credits' starfields' sprite groups, drawn again past 4:3 (widescreen_credits_stars, below), -1 for none.
#define CREDITS_STARS_GROUPS 3
static s16 credits_stars[CREDITS_STARS_GROUPS] = { -1, -1, -1 };

void widescreen_stage_copies_placed(void);

// A half or a quarter of a screen split between players is widened out to the window's side too (CAMERA_VIEW_SPLIT).
static s32 widened(unk_Struct00* camera) {
    if (camera_view_split(camera->unkD8.x, camera->unkD8.z)) {
        return CAMERA_VIEW_SPLIT;
    }
    return camera_view_widened(camera->unkD8.x, camera->unkD8.z);
}

// The widest the scene playing is zoomed whole to fill, its width over its height (zoomed_scenes, below), 0 for none.
static f32 scene_zoomed = 0.0f;
// The widest the scene playing reaches unzoomed: 4:3 for a picture of the screen's size (zoomed_scenes), its 3D's
// widest for a scene whose 3D alone is zoomed past where it ends (Crane Game, below).
static f32 scene_unzoomed = 4.0f / 3.0f;
// The line of the 4:3 screen the scene playing is zoomed about (zoomed_scenes' centre).
static s32 scene_centre = SCREEN_HEIGHT / 2;

// How much the map behind the scene playing is zoomed (widescreen_map_zoomed), 1 for not.
static f32 map_zoom = 1.0f;

f32 mp_aspect_ratio(void);

// Natives of lib/mario-party-engine's src/model_ids.cpp: a camera's view and projection as it is set up, which tell
// whether it cut to another shot, and a picture behind its models that cuts with it (1 where the picture moved on, 0
// where it cut), which returns whether the camera cut.
void mp_model_camera(s32 camera, Mtx* view, Mtx* projection);
s32 mp_model_camera_backdrop(s32 panned);

// How much the scene playing is zoomed whole: as much as the window is wider than it reaches unzoomed, up to its
// widest (zoomed_scenes, Crane Game), or as much as the map its 3D stands on (scene_on_map, below), 1 for not.
static f32 scene_zoom(void) {
    f32 widest = mp_aspect_ratio();

    if (scene_zoomed <= 0.0f) {
        return map_zoom;
    }
    if (widest > scene_zoomed) {
        widest = scene_zoomed;
    }
    return (widest > scene_unzoomed) ? widest / scene_unzoomed : 1.0f;
}

RECOMP_PATCH void func_8001D658(s16 index, Gfx** gfx) {
    unk_Struct00* camera = &D_800C3110[index];
    Mtx* projection = &camera->unkF8 + (D_800F3FA8 * 2);
    unk_Struct00* frame = (void*)camera + (D_800F3FA8 * 16);
    Vp* viewport = (Vp*)(&camera->unk58 + (D_800F3FA8 * 8));
    f32 zoom = scene_zoom();

    // @recomp A scene zoomed whole (zoomed_scenes, below) has its 3D zoomed as its picture is, about the screen's middle
    // across and its centre line down (the viewport's units are quarter pixels).
    frame->unk58 = camera->unk24.x * zoom;
    frame->unk5A = camera->unk24.y * zoom;
    frame->unk5C = camera->unk24.z;
    frame->unk60 = SCREEN_WIDTH * 2 + (camera->unk30.x - SCREEN_WIDTH * 2) * zoom;
    frame->unk62 = scene_centre * 4 + (camera->unk30.y - scene_centre * 4) * zoom;
    frame->unk64 = camera->unk30.z;

    // @recomp A cut of the camera to another shot, neither its models nor its projection interpolated across it. The
    // engine told the models' jump by each part's own, but the projection was still interpolated: as Bowl Over's view
    // cut at its end to a shot with another lens, a frame between drew the new shot at a zoom partway from the old one.
    mp_model_camera(index, projection + 1, projection);
    if (mp_model_camera_backdrop(1)) {
        camera_view_cut();
    }
    // @recomp A widened camera's viewport in the middle, what it was moved by in its projection.
    camera_view_projection(gfx, index, viewport, camera->unk4C, projection, widened(camera));
    // @recomp The stages carried on past their edges by copies kept with them (stage_copies, below).
    widescreen_stage_copies_placed();
    gSPMatrix((*gfx)++, (void*)projection + 0x80000040, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
}

RECOMP_PATCH void func_8001D7DC(s16 index, Gfx** gfx) {
    unk_Struct00* camera = &D_800C3110[index];

    // @recomp The whole screen, or the border, to the window's edges, and a split screen's piece to the window's side; a
    // bottom at the screen's last line (239, Tightrope Treachery's) as the screen's bottom.
    camera_view_split_scissor(gfx, camera->unkD8.x, camera->unkD8.y, camera->unkD8.z, camera->unkD8.w);
}

// The scenes drawn at 4:3 (board_back.h's board_back_scene_widest, at 4:3), the HUD inside 4:3, whose sides a backdrop
// zoomed out to the window's sides fills while Settings > Graphics > 2D Backgrounds is on Zoom to Fill (black on
// Original), by their overlay (OvlLoad, overlays.c, calls widescreen_overlay as each loads):
// - 0x21, Tipsy Tourney: its clouds are a picture of the screen's size behind the four players' views, zoomed out to
//   the window's sides (widescreen_tipsy_clouds, below), and the four views are widened over the clouds as any split
//   screen's are (the engine's camera_view_split), each board in the middle of its quarter of the window at its own
//   shape (n64hub/mario-party-trinity-recomp#829: they were stretched with the clouds). The paste timer's red line
//   across the middle, between the upper and the lower views, ended at 4:3's left edge and its tube at 4:3's right;
//   the line's two ends and the tube are moved, at their size, to the window's sides, and the stream between them is
//   drawn on across (tipsy_line_carried, below).
static const u8 overlays_backdrop_4x3[] = { 0x21 };

// The scenes whose 2D picture keeps the size and place of 4:3 while the window's sides carry its edges' colour out to
// them (overlays_sides_carried, below), so the window is filled and nothing is stretched, by their overlay:
// - 0x81, the title: its picture, the logo and the characters on white, is a 2D picture of the screen's size.
//   Stretched over a wide window, the characters and the logo were drawn as much wider as the window is. Its sides are
//   white from top to bottom.
// - 0x67 and 0x66, the logos at boot (Nintendo 64, Nintendo, Hudson), each on black: 0x67 is the scene the game starts
//   with (gameman.c), and goes on to 0x66. Stretched over a wide window, each logo was drawn as much wider as the
//   window is. Their sides are black.
static const u8 overlays_picture_4x3[] = { 0x66, 0x67, 0x81 };

// The scenes zoomed whole while Settings > Graphics > 2D Backgrounds is on Zoom to Fill, as Mario Party 2's are: their
// 2D picture of the screen's size and their 3D are zoomed together about the screen's middle across (and their centre
// line down) until they reach the window's sides, their top and bottom cut off by as much, up to their widest (the
// width over the height past which the window is black, board_back_scene_widest), where what the players need still
// shows. The engine's src/hud.cpp zooms the picture (recomp_hud_scene_zoom, about recomp_hud_scene_centre's line) and
// func_8001D658 (above) the camera's viewport. At Original they are drawn at 4:3 with black at the window's sides.
// - 0x04, Treasure Divers, and 0x30, Deep Sea Divers: the sky, the sea and the reef far off are a 2D picture of the
//   screen's size, and the sea the players swim in, its surface, the sand and the rocks, is 3D that ends at 4:3's
//   edges. Stretched over a wide window, the picture's sea went on past them beside the water's tinted box, its horizon
//   and reef no longer meeting the 3D's. So past the zoom (from 4:3 on in Treasure Divers) the picture's outer halves
//   (ZOOMED_SCENE_PATTERN, 160 of its 320 columns) are copied on past its sides mirrored (the engine's
//   recomp_hud_scene_pattern and _sides), its islands, sea and reef going on through its edges, with the 3D water's
//   tinted box carried on in front of them (stage_edges, below), so the sea behind it is tinted out to the window's
//   sides as in the middle, up to ZOOMED_SCENE_WIDEST, black past it. Copied on before the water was carried, the
//   picture's sea showed untinted, a bright green, beside the water's box.
//   Treasure Divers is not zoomed (widest 4:3): the boat and its sail, the sky over them, the swimmers at the surface
//   and the sea's floor fill 4:3's height, and zoomed to 16:9 the sail, the sky and the floor were cut off.
//   Deep Sea Divers' players stand in their boats from line 35 and its lowest chests reach down to 210, and zoomed
//   1.335 times (1.78, a 16:9 window's) about line 130 lines 33 to 212 show; past 1.78 the zoom stays at 1.78. Its 3D
//   rock, its ledges and the wall behind them, is carried on to the sides as well (stage_edges' note).
typedef struct {
    u8 overlay;
    f32 widest;
    s16 centre;
} ZoomedScene;

static const ZoomedScene zoomed_scenes[] = {
    { 0x04, 4.0f / 3.0f, SCREEN_HEIGHT / 2 },
    { 0x30, 1.78f, 130 },
};

#define ZOOMED_SCENE_WIDEST 4.0f
#define ZOOMED_SCENE_PATTERN 160

void recomp_hud_scene_zoom(f32 widest);
void recomp_hud_scene_centre(s32 line);
void recomp_hud_scene_pattern(s32 width);
void recomp_hud_scene_sides(s32 mirror, s32 floor_top, s32 floor_rows, s32 floor_lists);

// 0x03, Buried Treasure: its dirt is a 2D picture of the screen's size (sprite 0x150001, drawn by
// func_800F9700_BuriedTreasure's rectangles, below) that the digging takes pixels out of where a player is
// (func_800F92D4_BuriedTreasure), the players kept inside 4:3 (func_800F8C84_BuriedTreasure), up to 16 lines from the
// screen's top and bottom: zoomed to a 16:9 window's sides, 30 lines would be cut off each. Its dirt is bands of earth
// and rock running across it, so while 2D Backgrounds is on Zoom to Fill the dirt goes on past 4:3's sides mirrored,
// as it was before the digging began (buried_dirt_sides), the bands meeting themselves at each edge, out to 4.0 (one
// copy each side), black past it, and the tunnels the players at the sides come in by go on level to the window's edges
// (widescreen_buried_tunnels). At Original it is drawn at 4:3 with black at the window's sides.
#define BURIED_TREASURE_WIDEST 4.0f
// Whether the dirt's sides are saved since the minigame loaded (buried_dirt_save, below).
static s32 buried_dirt_saved;

// The minigames whose 3D ends short of a wide window's edges, and the widest each is drawn, its width over its height:
// where its stage, floor or sea ends at its narrowest across the minigame's play, at a 32:9 window. The engine draws one
// to the window's edges up to that width and black past it (board_back_scene_widest), the camera's view stopping there,
// so a window no wider shows it as before, and a wider one shows black bars rather than the frame's clear around the
// stage's edges. A floor seen in perspective is narrowest at its far edge, and the widest is that edge's. Three seas
// are widened past theirs once each is made (widen_object and widen_model, below).
// - 0x0C, Pedal Power: the back wall, off the middle, ends at 1.8 on its right.
// - 0x0E, Face Lift: its barbed wire's copies' own frames and uprights, a wire's width out from the middle, 2.6
//   (widescreen_face_lift_wire, below).
// - 0x11, Bowl Over: the lane in the lower view ends at 3.1.
// - 0x12, Ground Pound: the hill's top edge, 2.05.
// - 0x17, Box Mountain Mayhem: the floor's near corners, 1.85.
// - 0x1C, Grab Bag: the floor's near edge, 2.65 (narrower in the opening zoom, under START).
// - 0x1F, Tightrope Treachery: the sea's far edge under the sky, 1.8.
// - 0x24, Flower Shower: the field's edge, 2.15.
// - 0x2A, the 2 VS 2 field's near edge, 1.7.
typedef struct {
    u8 overlay;
    f32 widest;
} ShortScene;

static const ShortScene short_scenes[] = {
    { 0x0C, 1.8f },  { 0x0E, 2.6f },  { 0x11, 3.1f },  { 0x12, 2.05f }, { 0x17, 1.85f },
    { 0x1C, 2.65f }, { 0x1F, 1.8f },  { 0x24, 2.15f }, { 0x2A, 1.7f },
};

// 0x23, Crane Game: the cabinet's 3D ends at its back wall's ends, 1.6 (CRANE_GAME_WIDEST), and a wider window showed
// black beside it. While 2D Backgrounds is on Zoom to Fill its 3D is zoomed whole past that, about the screen's middle
// across and CRANE_GAME_CENTRE's line down, until it reaches the window's sides, its top and bottom cut off by as much,
// up to CRANE_GAME_ZOOMED, black past it (scene_zoom and func_8001D658, above); at 4:3 it is drawn to 1.6, black
// past it, as a short scene's is. There is no picture of the screen's size behind it to zoom with it.
#define CRANE_GAME_WIDEST 1.6f
#define CRANE_GAME_ZOOMED 2.0f
#define CRANE_GAME_CENTRE 120

// The scenes whose 3D in the screen's bottom lines shows what a TV's overscan hid, by their overlay: the engine cuts
// their 3D at the console's overscan border's bottom edge (camera_view.h's camera_view_border_bottom), so the picture
// behind it shows in the 12 lines under it, the rest of the 3D still out to the window's edges.
// - 0x7B, Mini-Game Stadium's results after each minigame, and 0x80, its results at the end: the camera keeps the
//   whole screen every camera starts with (InitCameras), and each player's coins are a column of coins that rises out
//   of the podium as they are counted. The column goes on down through the podium and out under it, and the podiums'
//   feet are at the border's bottom edge, so under them the window showed the columns' lower ends.
static const u8 overlays_border_bottom[] = { 0x7B, 0x80 };

// The scenes whose background, a map of the screen's size, is zoomed until it reaches a wide window's sides
// (background.c's background_zoomed_to_sides):
// - 0x01, Chance Time: its backdrop, a 320x240 picture of space, is behind a 3D stage that reaches the window's sides
//   by itself.
// - Mini-Game Island's 0x71, 0x72, 0x77, 0x78 and 0x7D, whose screens before and after a minigame (CLEAR!, MISS!) draw a
//   320x240 picture behind them, which kept black at the window's sides.
// - The results screens, whose standings (RESULTS, each player's stars and coins) are over a picture of the screen's
//   size: 0x40 (ResultsScene), 0x64 (ResultsEternalStar2), Mini-Game Stadium's 0x7B (after each minigame) and 0x80
//   (at the end), and 0x7C (UnknownResultsScreen).
static const u8 overlays_zoomed_to_sides[] = { 0x01, 0x40, 0x64, 0x71, 0x72, 0x77, 0x78, 0x7B, 0x7C, 0x7D, 0x80 };

static void face_lift_wire_forgotten(void);
static void stage_copies_forgotten(void);
static void tipsy_line_forgotten(void);
static void slot_curtains_forgotten(void);
static void bandstand_curtains_forgotten(void);

// What the window's sides show beside a 4:3 scene, rather than black, by its overlay. What else the scene draws keeps
// its 4:3 size and place, and a wipe covers the window.
// - Carried: 0x81, the title, whose picture is white at both edges from top to bottom, and 0x67 and 0x66, the logos at
//   boot, black at both (overlays_picture_4x3, above): the engine's src/hud.cpp (the native recomp_hud_picture_sides)
//   carries the picture's edges out to the window's sides.
// - Zoomed: 0x21, Tipsy Tourney, whose clouds behind its four views, a pattern with nothing in it to keep whole, are a
//   picture of the screen's size its own code draws (func_800F8500_TipsyTourney, in strips): us.toml's hooks there have
//   the engine's src/hud.cpp zoom it about the screen's middle until it reaches the window's sides
//   (mp_hud_zoomed_picture_start and _end), its top and bottom cut off by as much, and the views are widened over it
//   (widescreen_tipsy_clouds, below). As the boards' maps, only while Settings > Graphics > 2D Backgrounds is on Zoom
//   to Fill.
#define SIDES_BLACK 0
#define SIDES_CARRIED 1
#define SIDES_FILLED 2
static const u8 overlays_sides_carried[] = { 0x66, 0x67, 0x81 };

void recomp_hud_picture_sides(s32 sides);
s32 recomp_zoom_2d_backgrounds(void);

// The sides of the overlay playing (overlays_sides_carried).
static s32 overlay_sides = SIDES_BLACK;

// A scene whose 320x240 picture is zoomed out to the window's sides while its picture stays 4:3 for what is drawn
// over it (Tipsy Tourney's clouds) tells this as it draws it: the engine's board_back.h's board_back_zoom_held, and its sides the map's to src/hud.cpp.
void widescreen_backdrop_zoomed(s32 zoomed) {
    board_back_zoom_held(zoomed);
    recomp_hud_picture_sides(zoomed ? SIDES_FILLED : overlay_sides);
}

// Tipsy Tourney's clouds about to be drawn (us.toml's hook on func_800F8500_TipsyTourney): zoomed past 4:3 while the
// setting says so.
void widescreen_tipsy_clouds(void) {
    widescreen_backdrop_zoomed(recomp_zoom_2d_backgrounds());
}

s32 widescreen_current_overlay(void) {
    return current_overlay;
}

// The scene whose 3D is zoomed with the map it stands on: Eternal Star's opening (0x62 plays every board's, and the game
// keeps which board it is). Its map is a picture of the screen's size, on whose teleporter Bowser, his beam and Baby
// Bowser stand, and Koopa Troopa on its ground (n64hub/mario-party-trinity-recomp#886: at the console's size over the
// zoomed map, they floated beside them). While background.c zooms the map to the window's sides, func_8001D658 (above)
// zooms the 3D by as much about the same middle. The other seven boards' openings keep their 3D at the console's size
// over their zoomed maps, players and all (n64hub/mario-party-trinity-recomp#926).
#define OVERLAY_BOARD_OPENING 0x62
#define BOARD_ETERNAL_STAR 7

// The game's setup of the players' dice, which says none shows a number (src/3F5B0.c).
void func_8003FCD4(void);

static s32 scene_on_map(void) {
    return current_overlay == OVERLAY_BOARD_OPENING && GwSystem.curBoardIndex == BOARD_ETERNAL_STAR;
}

// That scene as it loads: the dice set up at once, as the game does partway through it, since background.c looks for
// the numbers they show from its first frame, and would find sprite groups of an earlier scene there, or 0 at boot.
static void on_map_loaded(void) {
    map_zoom = 1.0f;
    if (scene_on_map()) {
        func_8003FCD4();
    }
}

// The map behind the scene as it is drawn each frame (background.c), zoomed by zoom, 1 for not. Returns whether the
// scene's 3D is zoomed with it.
s32 widescreen_map_zoomed(f32 zoom) {
    s32 on_map = scene_on_map();

    map_zoom = on_map ? zoom : 1.0f;
    return on_map;
}

void widescreen_overlay(s32 overlay) {
    f32 widest = 0.0f;
    s32 border_bottom;
    s32 zoomed;
    s32 pattern;
    u32 i;

    current_overlay = overlay;
    on_map_loaded();
    key_pa_way_hall = -1;
    balloon_burst_room = -1;
    running_of_the_bulb_hall = -1;
    credits_stars[0] = credits_stars[1] = credits_stars[2] = -1;

    for (i = 0; i < sizeof(overlays_backdrop_4x3); i++) {
        if (overlays_backdrop_4x3[i] == overlay) {
            widest = 4.0f / 3.0f;
        }
    }
    for (i = 0; i < sizeof(overlays_picture_4x3); i++) {
        if (overlays_picture_4x3[i] == overlay) {
            widest = 4.0f / 3.0f;
        }
    }
    for (i = 0; i < sizeof(short_scenes) / sizeof(short_scenes[0]); i++) {
        if (short_scenes[i].overlay == overlay) {
            widest = short_scenes[i].widest;
        }
    }
    scene_zoomed = 0.0f;
    scene_centre = SCREEN_HEIGHT / 2;
    pattern = 0;
    for (i = 0; i < sizeof(zoomed_scenes) / sizeof(zoomed_scenes[0]); i++) {
        if (zoomed_scenes[i].overlay == overlay) {
            scene_zoomed = recomp_zoom_2d_backgrounds() ? zoomed_scenes[i].widest : 0.0f;
            scene_centre = zoomed_scenes[i].centre;
            widest = recomp_zoom_2d_backgrounds() ? ZOOMED_SCENE_WIDEST : 4.0f / 3.0f;
            pattern = ZOOMED_SCENE_PATTERN;
        }
    }
    if (overlay == 0x03) {
        widest = recomp_zoom_2d_backgrounds() ? BURIED_TREASURE_WIDEST : 4.0f / 3.0f;
        // Its tunnels' picture, a sprite under the dirt, held at 4:3 with it: stretched over the window, as RT64 draws
        // one of the screen's width, a tunnel showed another layer's colours than the dirt around it.
        scene_zoomed = 4.0f / 3.0f;
    }
    buried_dirt_saved = FALSE;
    // src/hud.cpp zooms a scene's picture of the screen's size; Crane Game's 3D alone is zoomed.
    recomp_hud_scene_zoom(scene_zoomed);
    scene_unzoomed = 4.0f / 3.0f;
    if (overlay == 0x23) {
        widest = CRANE_GAME_WIDEST;
        if (recomp_zoom_2d_backgrounds()) {
            scene_zoomed = CRANE_GAME_ZOOMED;
            scene_unzoomed = CRANE_GAME_WIDEST;
            scene_centre = CRANE_GAME_CENTRE;
            widest = CRANE_GAME_ZOOMED;
        }
    }
    recomp_hud_scene_centre(scene_centre);
    recomp_hud_scene_pattern(pattern);
    recomp_hud_scene_sides(pattern != 0, 0, 0, 0);
    board_back_scene_widest(widest);
    face_lift_wire_forgotten();
    stage_copies_forgotten();
    tipsy_line_forgotten();
    zoomed = FALSE;
    for (i = 0; i < sizeof(overlays_zoomed_to_sides); i++) {
        if (overlays_zoomed_to_sides[i] == overlay) {
            zoomed = TRUE;
        }
    }
    background_zoomed_to_sides(zoomed);
    border_bottom = FALSE;
    for (i = 0; i < sizeof(overlays_border_bottom); i++) {
        if (overlays_border_bottom[i] == overlay) {
            border_bottom = TRUE;
        }
    }
    camera_view_border_bottom(border_bottom);
    // Tipsy Tourney's views keep their shape with its clouds at 4:3 too (2D Backgrounds on 4:3).
    camera_view_split_4x3(overlay == 0x21);
    overlay_sides = SIDES_BLACK;
    for (i = 0; i < sizeof(overlays_sides_carried); i++) {
        if (overlays_sides_carried[i] == overlay) {
            overlay_sides = SIDES_CARRIED;
        }
    }
    widescreen_backdrop_zoomed(FALSE);
}

// The sprites the sprite manager has loaded, each's first frame's texels first.
typedef struct {
    u8* texels;
} LoadedFrame;
typedef struct {
    LoadedFrame* frame;
    u8 unk_04[8];
    u16* palette;
} LoadedSprite;
extern LoadedSprite* D_800EC700[];
extern s16 D_800FC198_BuriedTreasure[6];
extern s16 D_800FC024_BuriedTreasure; // Not 0 while the players can't be moved: walking in, and once it is over.

#define BURIED_DIRT_WIDTH 320
#define BURIED_DIRT_HEIGHT 244
#define BURIED_DIRT_ROWS (BURIED_DIRT_HEIGHT / 4)
#define BURIED_TUNNEL_HEIGHT 240
// How far in from 4:3's edge a tunnel is looked for, half of what a player digs around themselves, and the columns at
// the edge no player digs once the game has begun.
#define BURIED_TUNNEL_LOOK 12
#define BURIED_TUNNEL_EDGE 2

// Buried Treasure's dirt as it was before the digging began, mirrored across (its first column last), saved from the
// game's sprite the first time it is drawn after the minigame loads (widescreen_overlay forgets it), one copy for the
// left side (0) and one for the right (1), as each side's tunnel is opened in its own (widescreen_buried_tunnels), and
// the list that draws them a screen's width to each side of 4:3, from the window's centre (gEXSetRectAlign, as Face
// Lift's backdrop, below): 61 rows of 2 copies, each 7 commands to load, 2 to align and 3 to draw. A mirrored copy
// against each side of the game's own meets it column for column, its bands and rocks going on through the edge. Built
// once, as it doesn't change: what the window's width changes is the scissor around it, in the game's list.
static u16 buried_dirt_sides[2][BURIED_DIRT_HEIGHT][BURIED_DIRT_WIDTH] __attribute__((aligned(8)));
static Gfx buried_dirt_list[BURIED_DIRT_ROWS * 24 + 4];
static u8 buried_tunnel_rows[2][BURIED_TUNNEL_HEIGHT];
static s32 buried_walked_in;

static void buried_dirt_save(u16* texels) {
    Gfx* list = buried_dirt_list;
    s32 x;
    s32 y;
    s32 i;

    for (y = 0; y < BURIED_DIRT_HEIGHT; y++) {
        for (x = 0; x < BURIED_DIRT_WIDTH; x++) {
            buried_dirt_sides[0][y][x] = buried_dirt_sides[1][y][x] =
                texels[y * BURIED_DIRT_WIDTH + (BURIED_DIRT_WIDTH - 1 - x)];
        }
    }
    for (y = 0; y < BURIED_TUNNEL_HEIGHT; y++) {
        buried_tunnel_rows[0][y] = buried_tunnel_rows[1][y] = FALSE;
    }
    buried_walked_in = FALSE;
    for (i = 0; i < BURIED_DIRT_ROWS; i++) {
        gDPLoadTextureTile(list++, buried_dirt_sides[0], G_IM_FMT_RGBA, G_IM_SIZ_16b, BURIED_DIRT_WIDTH, 0, 0, i * 4,
                           BURIED_DIRT_WIDTH - 1, i * 4 + 3, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP,
                           G_TX_NOMASK, 2, G_TX_NOLOD, G_TX_NOLOD);
        // The left copy a pixel wider at its right, under the game's own drawn after it: RT64 left a column of the
        // window's black between a copy and the game's own otherwise (Face Lift's backdrop, below).
        gEXSetRectAlign(list++, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, (-160 - 320) * 4, 0, (-160 - 320 + 1) * 4, 0);
        gSPTextureRectangle(list++, 0, (i * 4) * 4, 320 * 4, (i * 4 + 4) * 4, G_TX_RENDERTILE, 0, 0, 0x0400, 0x0400);
        gDPLoadTextureTile(list++, buried_dirt_sides[1], G_IM_FMT_RGBA, G_IM_SIZ_16b, BURIED_DIRT_WIDTH, 0, 0, i * 4,
                           BURIED_DIRT_WIDTH - 1, i * 4 + 3, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP,
                           G_TX_NOMASK, 2, G_TX_NOLOD, G_TX_NOLOD);
        gEXSetRectAlign(list++, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, (-160 + 320) * 4, 0, (-160 + 320) * 4, 0);
        gSPTextureRectangle(list++, 0, (i * 4) * 4, 320 * 4, (i * 4 + 4) * 4, G_TX_RENDERTILE, 0, 0, 0x0400, 0x0400);
    }
    gEXSetRectAlign(list++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
    gSPEndDisplayList(list++);
    buried_dirt_saved = TRUE;
}

// The tunnels of the players who come in from the left and the right go on to the window's edges: two of the four start
// 8 pixels outside 4:3, at its sides, and dig their way in, so on a wide window each tunnel began at 4:3's edge with
// whole dirt past it. Digging clears a texel's alpha, and the tunnels' picture (sprite 0x150002, 320x240 in 256
// colours, each layer of the dirt darker) shows through from under it. That picture is held at 4:3 as the dirt is
// (widescreen_overlay), so a row dug at 4:3's edge takes that picture's row, mirrored as the dirt is, across that
// side's copy. What a player digs is round, so the edge's own column has fewer rows dug than the tunnel is high: a row
// counts once any of the first columns in from the edge is dug (BURIED_TUNNEL_LOOK), and is dug out to the edge in the
// game's dirt too, in the columns no player digs in the game itself (BURIED_TUNNEL_EDGE; one is kept 16 pixels from the
// edge and digs 12 around themselves, at most 2 ahead). Only until the players can be moved, as one may dig in the
// others later. us.toml calls it after each dig (func_800F92D4_BuriedTreasure).
void widescreen_buried_tunnels(void) {
    LoadedSprite* tunnels = D_800EC700[D_800FC198_BuriedTreasure[2]];
    u16* dirt = (u16*)D_800EC700[D_800FC198_BuriedTreasure[1]]->frame->texels;
    u8* row;
    u16* edge;
    s32 inward;
    s32 side;
    s32 x;
    s32 y;

    if (D_800FC024_BuriedTreasure == 0) {
        buried_walked_in = TRUE;
    }
    if (!buried_dirt_saved || buried_walked_in || (board_back_widest() <= 4.0f / 3.0f) ||
        (mp_aspect_ratio() <= 4.0f / 3.0f)) {
        return;
    }
    for (side = 0; side < 2; side++) {
        inward = (side == 0) ? 1 : -1;
        for (y = 0; y < BURIED_TUNNEL_HEIGHT; y++) {
            if (buried_tunnel_rows[side][y]) {
                continue;
            }
            edge = &dirt[y * BURIED_DIRT_WIDTH + side * (BURIED_DIRT_WIDTH - 1)];
            for (x = 0; (x < BURIED_TUNNEL_LOOK) && (edge[x * inward] & 1); x++) {
            }
            if (x == BURIED_TUNNEL_LOOK) {
                continue;
            }
            buried_tunnel_rows[side][y] = TRUE;
            for (x = 0; x < BURIED_TUNNEL_EDGE; x++) {
                edge[x * inward] &= ~1;
            }
            row = &tunnels->frame->texels[y * BURIED_DIRT_WIDTH];
            for (x = 0; x < BURIED_DIRT_WIDTH; x++) {
                buried_dirt_sides[side][y][x] = tunnels->palette[row[BURIED_DIRT_WIDTH - 1 - x]] | 1;
            }
        }
    }
}

// Buried Treasure's dirt, a sprite of 320x244 the game draws as 61 rectangles 4 lines high, each the screen's width.
// RT64 stretches a rectangle that covers the screen's whole width over a wide window by itself, and the scene's black
// sides covered only so much of it: over a window as wide as 32:9 the dirt still showed stretched inside 4:3, its
// tunnels away from the players digging them. Its rectangles are kept to 4:3 (G_EX_ASPECT_ADJUST), as the console
// draws them, the players' 3D over them where it was. Past 4:3's sides, while the scene is drawn wider than 4:3
// (BURIED_TREASURE_WIDEST, above), the dirt before the digging goes on mirrored (buried_dirt_list), but for the two
// tunnels that come in from the sides (widescreen_buried_tunnels), under a scissor out to the window's sides, or the
// scene's widest, placed from its centre. With their three commands and the copies' five the list is 627 of the 1024
// the game allocates for it.
RECOMP_PATCH void func_800F9700_BuriedTreasure(Gfx* arg0) {
    u8* timg = D_800EC700[D_800FC198_BuriedTreasure[1]]->frame->texels;
    f32 wide = mp_aspect_ratio();
    f32 widest = board_back_widest();
    f32 past;
    s32 reach;
    s16 i;

    if (!buried_dirt_saved) {
        buried_dirt_save((u16*)timg);
    }

    gDPPipeSync(arg0++);
    gDPSetCycleType(arg0++, G_CYC_1CYCLE);
    gSPSetGeometryMode(arg0++, G_TEXTURE_GEN_LINEAR);
    gDPSetCombineMode(arg0++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gDPSetRenderMode(arg0++, G_RM_ZB_XLU_SURF, G_RM_NOOP2);
    gDPSetTextureFilter(arg0++, G_TF_POINT);
    gDPSetTexturePersp(arg0++, G_TP_NONE);
    gDPSetColorDither(arg0++, G_CD_DISABLE);

    // @recomp The rectangles kept to 4:3.
    gEXEnable(arg0++);
    gEXSetRectAspect(arg0++, G_EX_ASPECT_ADJUST);

    // @recomp The dirt mirrored past 4:3's sides out to the window's, or to the scene's widest where that is narrower,
    // the scissor a pixel past it and two more at the window's edges (Face Lift's backdrop, below).
    if ((widest > 4.0f / 3.0f) && (widest < wide)) {
        wide = widest;
        reach = 0;
    } else {
        reach = 2;
    }
    past = 120.0f * wide - 160.0f;
    if (buried_dirt_saved && (widest > 4.0f / 3.0f) && (past >= 1.0f)) {
        reach += 160 + (s32)(past + 0.999f);
        gEXPushScissor(arg0++);
        gEXSetScissor(arg0++, G_SC_NON_INTERLACE, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, -reach, 0, reach, 240);
        gSPDisplayList(arg0++, buried_dirt_list);
        gEXPopScissor(arg0++);
    }

    for (i = 0; i < 61; i++) {
        gDPLoadTextureTile(arg0++, timg, G_IM_FMT_RGBA, G_IM_SIZ_16b, 320, 0, 0, i * 4, 319, i * 4 + 3, 0,
                           G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, 2, G_TX_NOLOD,
                           G_TX_NOLOD);
        gSPTextureRectangle(arg0++, 0, (i * 4) * 4, 320 * 4, (i * 4 + 4) * 4, G_TX_RENDERTILE, 0, 0, 0x0400, 0x0400);
    }

    gEXSetRectAspect(arg0++, G_EX_ASPECT_AUTO);
    gSPEndDisplayList(arg0++);
}

f32 mp_aspect_ratio(void);

// Face Lift's backdrop (overlay 0x0E), its object's frame function. The backdrop (func_800F9BC8_FaceLift) is a sprite
// of 80x60 drawn as 6 strips of 80x10, each 4 times down and 4 times across the screen, so it repeats every 320
// pixels across: it ended at 4:3's edges, and a wide window showed black past them, beside the faces' quarters drawn
// out to its sides (CAMERA_VIEW_SPLIT). What it adds to the game's display list (after the list it calls first, which
// sets the drawing up) is copied into a list of its own, and that is drawn again a screen's width to each side, as
// many times as the window needs, from the window's centre (gEXSetRectAlign) under a scissor of the whole window,
// also placed from its centre. Two lists, one for each frame the renderer may still be reading. The rest is the game's
// own function.
#define FACE_LIFT_GFX (*(Gfx**)0x800F37DC)
#define FACE_LIFT_BACKDROP_MOST 400

static Gfx face_lift_backdrop[2][FACE_LIFT_BACKDROP_MOST + 1];
static s32 face_lift_backdrop_list;

void func_80079078(s16);
void func_800F9BC8_FaceLift(void);

static void face_lift_backdrop_wide(Gfx* start) {
    Gfx* end = FACE_LIFT_GFX;
    Gfx* list = face_lift_backdrop[face_lift_backdrop_list];
    f32 wide = mp_aspect_ratio();
    f32 widest = board_back_widest();
    f32 past;
    s32 reach;
    s32 count;
    s32 i;
    s32 times;
    s32 most;

    // As wide as the window, or as the scene's widest where that is narrower. The scissor reaches the whole pixel past
    // that (cut off at the one before, a column of black showed at each of a 21:9 window's edges), and two more at a
    // window's edges, past which nothing shows.
    if ((widest > 4.0f / 3.0f) && (widest < wide)) {
        wide = widest;
        reach = 0;
    } else {
        reach = 2;
    }
    past = 120.0f * wide - 160.0f;
    if (past < 1.0f) {
        return;
    }
    reach += 160 + (s32)(past + 0.999f);
    // The list the backdrop calls first sets the drawing up, and it still holds: the copy starts after it.
    if ((start < end) && ((start->words.w0 >> 24) == G_DL)) {
        start++;
    }
    count = end - start;
    if ((count <= 0) || (count > FACE_LIFT_BACKDROP_MOST)) {
        return;
    }
    for (i = 0; i < count; i++) {
        list[i] = start[i];
    }
    gSPEndDisplayList(&list[count]);
    face_lift_backdrop_list ^= 1;
    for (most = 1; most * 320.0f < past; most++) {
    }

    // The copies go first and the game's own backdrop after them, in place of what it added (now in the list), so it
    // isn't drawn twice and the list grows by no more than it did when the copies went after it.
    end = start;
    gEXEnable(end++);
    gEXPushScissor(end++);
    // Placed from the centre: one aligned to the window's edges still cut the copies off at 4:3's.
    gEXSetScissor(end++, G_SC_NON_INTERLACE, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, -reach, 0, reach, 240);
    // Each rectangle's right edge a pixel further: RT64 left a column of the window's black at 4:3's left edge between
    // the left copy and the game's own. That pixel shows the texel past the strip's right end, so it must lie under a
    // picture drawn after it: the left copies from the outermost in, then the right ones from the innermost out, then
    // the game's own. Drawn after the game's own, the left copy's put that texel over 4:3's first column, a light dot at
    // the foot of each 60-line tile.
    for (times = most; times >= 1; times--) {
        gEXSetRectAlign(end++, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, (-160 - 320 * times) * 4, 0,
                        (-160 - 320 * times + 1) * 4, 0);
        gSPDisplayList(end++, list);
    }
    for (times = 1; times <= most; times++) {
        gEXSetRectAlign(end++, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, (-160 + 320 * times) * 4, 0,
                        (-160 + 320 * times + 1) * 4, 0);
        gSPDisplayList(end++, list);
    }
    gEXSetRectAlign(end++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
    gEXPopScissor(end++);
    gSPDisplayList(end++, list);
    FACE_LIFT_GFX = end;
}

// Face Lift's barbed wire, a cross between the four quarters with a frame round the middle's face, is one model (form
// 0x200003, made in func_800F8DC8_FaceLift at 3.8 times its size). Its arms end a little past 4:3's sides, so in a wide
// window they stopped short of the quarters drawn out to its edges. A copy of it lies against each end of its arms,
// placed each frame where the wire is plus or minus its width, and hidden and shown with it, drawn by the wire's camera
// alone (unk_02, which func_80025F10 sets), so its arms go on through the copies' arms. The wire's vertices are one
// piece of it, 149 pixels across a picture 823 high, drawn 8 times across (its arms 600 from the middle), so its
// width is 8 of its vertices' x from end to end, times its x scale. A copy's own frame and upright are a wire's width
// out from the middle, past a window's side up to about 2.6:1 (Face Lift's widest in short_scenes, above). us.toml's
// hook calls widescreen_face_lift_wire once the wire is made; widescreen_overlay forgets it as each scene loads. They
// take 2 more of the game's 128 forms.
#define FACE_LIFT_WIRE_PIECES 8.0f

static s16 face_lift_wire = -1;
static s16 face_lift_wire_copies[2];
static f32 face_lift_wire_width;

static s32 skate_lava_vertices(unk2C0C0StructC0* data);

void widescreen_face_lift_wire(s16 model) {
    unk2C0C0StructC0* data;
    unk2C0C0StructE0* buffer;
    s32 lo = 0x7FFF;
    s32 hi = -0x8000;
    s32 count;
    s32 v;
    s32 side;

    face_lift_wire = -1;
    if (model < 0) {
        return;
    }
    data = D_800F2B7C[model].unk_6C;
    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    buffer = data->unk_04 != NULL ? data->unk_04 : data->unk_08[0];
    if (buffer == NULL) {
        return;
    }
    count = skate_lava_vertices(data);
    for (v = 0; v < count; v++) {
        lo = buffer[v].unk_00 < lo ? buffer[v].unk_00 : lo;
        hi = buffer[v].unk_00 > hi ? buffer[v].unk_00 : hi;
    }
    if (hi <= lo) {
        return;
    }
    face_lift_wire_width = FACE_LIFT_WIRE_PIECES * (f32)(hi - lo);
    for (side = 0; side < 2; side++) {
        face_lift_wire_copies[side] = func_80023FC8(model);
    }
    face_lift_wire = model;
}

static void face_lift_wire_forgotten(void) {
    face_lift_wire = -1;
}

static void face_lift_wire_placed(void) {
    unk_ovl_2D_struct* own;
    s32 side;

    if (face_lift_wire < 0) {
        return;
    }
    own = &D_800F2B7C[face_lift_wire];
    for (side = 0; side < 2; side++) {
        unk_ovl_2D_struct* copy;

        if (face_lift_wire_copies[side] < 0) {
            continue;
        }
        copy = &D_800F2B7C[face_lift_wire_copies[side]];
        copy->unk_02 = own->unk_02;
        copy->unk_20 = own->unk_20;
        copy->unk_24 = own->unk_24 + (side == 0 ? -1.0f : 1.0f) * face_lift_wire_width * own->unk_3C;
        copy->unk_28 = own->unk_28;
        copy->unk_2C = own->unk_2C;
        copy->unk_30 = own->unk_30;
        copy->unk_34 = own->unk_34;
        copy->unk_38 = own->unk_38;
        copy->unk_3C = own->unk_3C;
        copy->unk_40 = own->unk_40;
        copy->unk_44 = own->unk_44;
    }
}

RECOMP_PATCH void func_800F9B38_FaceLift(omObjData* object) {
    Gfx* start;

    if (*(s16*)0x800FC962 == 2) {
        func_80079078((*(s16*)0x800FC964 + 29) / 30);
    }
    // @recomp The wire's copies where the wire is.
    face_lift_wire_placed();
    // @recomp The backdrop to the window's edges.
    start = FACE_LIFT_GFX;
    func_800F9BC8_FaceLift();
    face_lift_backdrop_wide(start);
    if ((*(u16*)0x800FC3D2 != 0) && (((u8*)object)[0x4D] == 0)) {
        ((u8*)object)[0x4D] = 1;
    }
}

// Piranha's Pursuit (overlay 0x31) in a picture wider than 4:3. Its ground, the dirt track and the grass behind it, is
// one object (its models from file 0x450000, set up in func_800FA878_PiranhasPursuit) that the game moves to the
// track's scroll each frame and slides only the texture of (func_800FAEE8_PiranhasPursuit: the scroll over 24 times
// its x scale), and the camera aims up to 300 units behind it, so at 4:3 its left end is just past the picture's edge
// and a wider one showed black beside it, below the jungle. us.toml's hook calls this each frame before the game
// reads the ground's x scale: the ground as many times wider as the picture is than 4:3, which reaches as far past
// each side as the wider view does (its texture stretched as much), and the game's own scale of 1 at 4:3.
void widescreen_piranhas_ground(omObjData* ground) {
    ground->scale.x = play_aspect_ratio() * (3.0f / 4.0f);
}

// The game slides that texture by writing new texture coordinates into the ground's vertices each frame
// (func_80027C1C), which the renderer's in-between frames cannot carry on, so at a display rate above the game's 30
// the track and the grass behind the ferns stepped at 30 a second while the trees, the ferns and the players on
// them, moved by their matrices, glided. Instead the texture is left where the model has it (us.toml's hook zeroes
// the slide) and the ground is moved: three pieces, the game's own and two copies of it, each its own width apart,
// placed where the game's slid texture stands, which is the scroll times 1 less a texel's 3300 * 32 / 4095 units
// over 24 (the texture moves a little behind the scroll), so the track looks as it did on every frame the game
// draws. The pieces are at that place plus a whole number of widths, the one behind the scroll, the one under it and
// the one ahead; piece n always the same of the three (n modulo 3), so when the scroll passes half a width only the
// one left behind moves, three widths on to the front. Its texture repeats every half width, so in the one frame
// the renderer draws it halfway there, one and a half widths on, it lies on the others with the same texture. The
// game's own piece is placed through the object, whose position the game gives the model after this (and takes
// back from the scroll at the next frame's start); us.toml's hook calls this as the frame function returns. The
// copies are made with the trees' (widescreen_piranhas_trees_copied).
#define PIRANHAS_GROUND_WIDTH 3300.0f
#define PIRANHAS_GROUND_TEXEL (3300.0f * 32.0f / 4095.0f)
#define PIRANHAS_GROUND_SLIDE 24.0f

static s16 piranhas_ground_copies[2];

void widescreen_piranhas_ground_placed(omObjData* ground) {
    unk_ovl_2D_struct* own = &D_800F2B7C[ground->model[0]];
    f32 width = PIRANHAS_GROUND_WIDTH * ground->scale.x;
    f32 scroll = ground->trans.x;
    f32 texture = scroll * (1.0f - PIRANHAS_GROUND_TEXEL / PIRANHAS_GROUND_SLIDE);
    f32 under = (scroll - texture) / width;
    s32 nearest = (s32) (under < 0.0f ? under - 0.5f : under + 0.5f);
    s32 n;

    for (n = nearest - 1; n <= nearest + 1; n++) {
        s32 piece = ((n % 3) + 3) % 3;
        f32 x = texture + width * n;
        unk_ovl_2D_struct* copy;

        if (piece == 0) {
            ground->trans.x = x;
            continue;
        }
        if (piranhas_ground_copies[piece - 1] < 0) {
            continue;
        }
        copy = &D_800F2B7C[piranhas_ground_copies[piece - 1]];
        copy->unk_24 = x;
        copy->unk_28 = own->unk_28;
        copy->unk_2C = own->unk_2C;
        copy->unk_30 = own->unk_30;
        copy->unk_34 = own->unk_34;
        copy->unk_38 = own->unk_38;
        copy->unk_3C = ground->scale.x;
        copy->unk_40 = own->unk_40;
        copy->unk_44 = own->unk_44;
    }
}

// Its 14 trees and bushes along the back of the track, forms 1 to 14 of the same object, which the game keeps within
// the track's scroll plus or minus 1500: each frame (func_800FAEE8_PiranhasPursuit's loop at 0x800FAFA8) it moves one
// that has fallen behind the scroll minus 1500 on by 3000, so they repeat every 3000. With the camera aimed up to 300
// behind the scroll, a picture wider than about 2:1 reached past the ring's left end, the jungle's 2D backdrop alone
// beyond it. A copy of each a ring's width to its left and one to its right, placed each frame where the game's own one
// is, carries them on as they repeat, to the scroll plus or minus 4500, past a 32:9 picture's edges. us.toml's hooks
// call these once the setup (func_800FA878_PiranhasPursuit) has made the 14, and after the frame's loop has moved them.
// At 4:3 the copies are out of the view. They and the ground's two take 30 of the game's 128 forms, of which the
// minigame uses 92.
#define PIRANHAS_TREES 14
#define PIRANHAS_RING 3000.0f

static s16 piranhas_copies[PIRANHAS_TREES][2];
static s32 piranhas_tree_wrap[PIRANHAS_TREES];
static f32 piranhas_tree_last_x[PIRANHAS_TREES];
static f32 piranhas_tree_rot_y[PIRANHAS_TREES];
static s32 piranhas_tree_slot_n[PIRANHAS_TREES][3];

// The jungle's 2D backdrop (below, widescreen_piranhas_backdrop), reset with the copies as the minigame starts.
static s32 piranhas_backdrop_known;
static s32 piranhas_backdrop_swapped;
static f32 piranhas_backdrop_last;
void recomp_hud_sprite_nudge(void* sprite, s32 quarters, s32 fresh);
void recomp_hud_sprite_trail(void* sprite, s32 pixels);

void widescreen_piranhas_trees_copied(omObjData* object) {
    u8* entries = *(u8**) 0x80101124;
    s32 i;
    s32 side;

    for (i = 0; i < PIRANHAS_TREES; i++) {
        unk_ovl_2D_struct* own = &D_800F2B7C[object->model[1 + i]];
        for (side = 0; side < 2; side++) {
            piranhas_copies[i][side] = func_80023FC8(object->model[1 + i]);
        }
        piranhas_tree_wrap[i] = 0;
        piranhas_tree_last_x[i] = (entries != NULL) ? *(f32*) (entries + i * 0x3C + 0x10) : own->unk_24;
        piranhas_tree_rot_y[i] = own->unk_34;
        piranhas_tree_slot_n[i][0] = -999;
        piranhas_tree_slot_n[i][1] = -999;
        piranhas_tree_slot_n[i][2] = -999;
    }
    for (side = 0; side < 2; side++) {
        piranhas_ground_copies[side] = func_80023FC8(object->model[0]);
    }
    piranhas_backdrop_known = FALSE;
    piranhas_backdrop_swapped = FALSE;
    recomp_hud_sprite_nudge(0, 0, 0);
}

void widescreen_piranhas_trees(omObjData* object) {
    u8* entries = *(u8**) 0x80101124;
    f32 center_x = object->trans.x - 150.0f;
    s32 i;

    if (entries == NULL) {
        return;
    }

    for (i = 0; i < PIRANHAS_TREES; i++) {
        unk_ovl_2D_struct* own = &D_800F2B7C[object->model[1 + i]];
        f32 game_x = *(f32*) (entries + i * 0x3C + 0x10);
        f32 game_z = *(f32*) (entries + i * 0x3C + 0x18);
        f32 delta = game_x - piranhas_tree_last_x[i];
        f32 base_x;
        f32 under;
        s32 nearest;
        s32 n;

        if (delta > 1500.0f) {
            piranhas_tree_wrap[i]++;
        } else if (delta < -1500.0f) {
            piranhas_tree_wrap[i]--;
        }
        piranhas_tree_last_x[i] = game_x;

        base_x = game_x - (f32) piranhas_tree_wrap[i] * PIRANHAS_RING;
        under = (center_x - base_x) / PIRANHAS_RING;
        nearest = (s32) (under < 0.0f ? under - 0.5f : under + 0.5f);

        for (n = nearest - 1; n <= nearest + 1; n++) {
            s32 slot = ((n % 3) + 3) % 3;
            f32 world_x = base_x + (f32) n * PIRANHAS_RING;
            unk_ovl_2D_struct* target;
            s32 wrapped = (piranhas_tree_slot_n[i][slot] != -999) && (piranhas_tree_slot_n[i][slot] != n);

            piranhas_tree_slot_n[i][slot] = n;

            if (slot == 0) {
                target = own;
            } else {
                if (piranhas_copies[i][slot - 1] < 0) {
                    continue;
                }
                target = &D_800F2B7C[piranhas_copies[i][slot - 1]];
                target->unk_20 = own->unk_20;
                target->unk_48 = own->unk_48;
                target->unk_28 = own->unk_28;
                target->unk_30 = own->unk_30;
                target->unk_38 = own->unk_38;
                target->unk_3C = own->unk_3C;
                target->unk_40 = own->unk_40;
                target->unk_44 = own->unk_44;
            }
            // Each copy a little apart in depth, and turned a third round on the frame its slot moves a ring on, so
            // RT64 pairs no copy with another's place nor with its own of the frame before, and slides none across.
            target->unk_2C = game_z + (f32) (i * 3 + slot) * 0.2f;
            target->unk_34 = piranhas_tree_rot_y[i] + (wrapped ? 120.0f : 0.0f);
            target->unk_24 = world_x;
        }
    }
}

// The jungle's 2D backdrop behind the trees is two sprite groups (D_80101128_PiranhasPursuit), each one picture 320
// wide, stretched over the window like the game's other full-screen pictures. The frame function places the first at
// x and the second at x + 320, x a float kept within -320 to 0 that falls about 1.5 a frame (0x800FB4FC on), each at
// the whole pixel (trunc). So at a display rate above the game's 30 it stepped 2, 1, 2, 1 pixels a frame, which the
// renderer's in-between frames carried on unevenly, a jitter; and as x passed -320 and was put back by 320, both
// pictures jumped by 320 at once and the renderer, taking each for the other moved, slid them across the window for a
// frame, a flicker. us.toml's hook calls this there with x: it gives the game back the groups to draw, the two swapped
// each time x is put back, so the picture on the window carries straight on and only the one past its edge jumps,
// asks the engine to mark that one as new (recomp_hud_sprite_nudge, so it isn't slid), and to shift both pictures'
// texels by the part of a pixel below x in quarter pixels, their rectangles staying on whole pixels, which is where
// the renderer draws them in the game's frames (a part that rounds to four quarters is the next whole pixel at none);
// the hook then gives the game that whole pixel (widescreen_piranhas_backdrop_whole), so the two still meet. The one
// that jumps is drawn once more, for that frame, where it would be had it gone on, two pictures' widths back from where
// it jumped to (recomp_hud_sprite_trail): it jumps while still up to a frame's scroll inside the window's edge, and the
// renderer, drawing it only where it jumped to, left that sliver of the edge bare in the frames between, the black
// behind the backdrop showing there. Neither picture is placed wholly off the window, where the game, dropping a
// sprite wholly off the screen, would not draw it, nor so its trail: x is taken as put back already from -319 (the
// game's x, -fmod of the scroll by 320, is often -319.99 for what would be 0), where the first picture's whole pixel
// would be -320, and the whole pixel is at most -1, the second picture's 319, the quarters making up the rest (up to
// 8). At -320 and 320 the copy that was leaving the window's left edge went undrawn, its trail too, at 3 of the 15
// wraps of a run of the race, and the left edge was bare for those frames between.
static s16 piranhas_backdrop_order[2];
static s32 piranhas_backdrop_whole;
extern s16 D_80101128_PiranhasPursuit[2];
extern u8* D_800EE330[];

// The x it is placed by: the game's is where the camera is heading (f22 plus D_801012D4, the x it also hands
// func_800F6C78_PiranhasPursuit), a little ahead of Center.x, where the camera is. A 4:3 picture keeps the game's, as
// the console draws it; a wider one takes Center.x.
f32 widescreen_piranhas_backdrop_basis(f32 x) {
    if (play_aspect_ratio() * (3.0f / 4.0f) <= 1.001f) {
        return x;
    }
    return Center.x;
}

s16* widescreen_piranhas_backdrop(f32 x) {
    s32 fresh = -1;
    s32 whole;
    s32 quarters;
    s32 i;

    if (x < -319.0f) {
        x += 320.0f;
    }
    whole = (s32) x;
    if (piranhas_backdrop_known && (x > piranhas_backdrop_last + 160.0f)) {
        piranhas_backdrop_swapped = !piranhas_backdrop_swapped;
        fresh = 1;
    } else if (piranhas_backdrop_known && (x < piranhas_backdrop_last - 160.0f)) {
        piranhas_backdrop_swapped = !piranhas_backdrop_swapped;
        fresh = 0;
    }
    piranhas_backdrop_known = TRUE;
    piranhas_backdrop_last = x;
    piranhas_backdrop_order[0] = D_80101128_PiranhasPursuit[piranhas_backdrop_swapped ? 1 : 0];
    piranhas_backdrop_order[1] = D_80101128_PiranhasPursuit[piranhas_backdrop_swapped ? 0 : 1];

    if ((f32) whole > x) {
        whole--;
    }
    quarters = (s32) ((x - (f32) whole) * 4.0f + 0.5f);
    if (quarters == 4) {
        quarters = 0;
        whole++;
    }
    if (whole > -1) {
        quarters += (whole + 1) * 4;
        whole = -1;
    }
    piranhas_backdrop_whole = whole;
    for (i = 0; i < 2; i++) {
        u8* group = (piranhas_backdrop_order[i] < 0) ? NULL : D_800EE330[piranhas_backdrop_order[i]];

        if (group == NULL) {
            continue;
        }
        recomp_hud_sprite_nudge(*(void**) (group + 0xC), quarters, fresh == i);
        if (fresh == i) {
            recomp_hud_sprite_trail(*(void**) (group + 0xC), (fresh == 1) ? -640 : 640);
        }
    }
    return piranhas_backdrop_order;
}

// The whole pixel the game places the two pictures from, for us.toml's hook, after widescreen_piranhas_backdrop.
f32 widescreen_piranhas_backdrop_whole(void) {
    return (f32) piranhas_backdrop_whole;
}

// Its obstacles, the hanging vines, the logs and the boulders, 25 laid along the track (func_800FB5D4_PiranhasPursuit),
// are hidden by their frame function (func_800FBE00_PiranhasPursuit) while one is more than 1300 from the scroll, which
// at 4:3 is just past the picture's edges, so a wider picture showed them appear and vanish inside it. us.toml's hook
// gives that test this reach instead, the 1300 as many times longer as the picture is wider than 4:3: the view at the
// obstacles' depth widens by that much on each side, the camera's aim behind the scroll with it, so they come and go
// past the wider picture's edges, and at 4:3 the game's own 1300.
f32 widescreen_piranhas_obstacle_reach(void) {
    return 1300.0f * play_aspect_ratio() * (3.0f / 4.0f);
}

// Its rain: 64 drops falling across the view, each set going at a random x 1400 wide round 100, as the drops start and
// as each falls out of the view (func_800FCABC_PiranhasPursuit and func_800FCE78_PiranhasPursuit), and drawn as
// lines (G_LINE3D, func_800FC9C4_PiranhasPursuit), which CMakeLists.txt's RT64_DRAW_LINES draws. A picture wider than
// 4:3 had rain only in its 4:3 middle; us.toml's hooks call this as each drop's x is stored, and spread it as far
// round 100 as the picture is wider than 4:3.
f32 widescreen_piranhas_rain_x(f32 x) {
    f32 wider = play_aspect_ratio() * (3.0f / 4.0f);

    if (wider <= 1.0f) {
        return x;
    }
    return 100.0f + (x - 100.0f) * wider;
}

// Bobsled Run's racers on the progress bar between its two views: each frame func_800F6F20_BobsledRun places each
// team's three sprite groups at x = its progress (a float, 0 to 1, D_800FF2A8_BobsledRun's first word for the one
// team and the same 0x48 on for the other) times 262 plus 20, its start mark (the groups at 0x800FFADA, y 0x68 and
// 0x6C) at x - 2 and its two heads (the s16s at 0x24 and 0x26 of the team's 0x48) at x + 12 and x + 2, each at the
// whole pixel (trunc). A racer crosses the bar in about a minute, a pixel every two to four game frames, so at a
// display rate above the game's 30 they stood still for frames and then slid a pixel, which the bar, stretched over a
// wider picture, made a third more: a step every few game frames, while the views below them moved on every frame.
// us.toml's hook calls this after the game has placed them: it asks the engine to draw each one's texels the part of
// a pixel below its x further right, in quarter pixels (recomp_hud_sprite_nudge), their rectangles staying on whole
// pixels, so a racer moves a quarter pixel at a time with its progress. The engine moves each sprite over the bar out
// across a wider picture by its own x, so the heads came out further right of their sled than the game puts them, by
// the picture's share of the 14 and 4 pixels between them: it is told that they go with their team's sled, the start
// mark's group (recomp_hud_bar_follow), and moves them as far as it. The six s16s are basic sprites' indexes
// (func_80019060's, D_800ED60C, 0x24 bytes each), not groups': each one's group is the s16 at 4 in it. Read as groups'
// they are other sprites' wherever the scene has groups that no basic sprite made.
typedef struct {
    f32 progress;
    u8 unk_04[0x20];
    s16 heads[2];
    u8 unk_28[0x20];
} BobsledTeam;

extern BobsledTeam D_800FF2A8_BobsledRun[2];
// Slot Machine's name at this address, which is Bobsled Run's start marks' basic sprites in its overlay.
extern s16 D_800FFADA_SlotMachine[2];

void recomp_hud_bar_follow(void* group, void* lead);

#define BASIC_SPRITES (*(u8**)0x800ED60C)

static u8* widescreen_basic_group(s16 id) {
    s16 index = ((id < 0) || (BASIC_SPRITES == NULL)) ? -1 : *(s16*)(BASIC_SPRITES + id * 0x24 + 0x4);

    return (index < 0) ? NULL : D_800EE330[index];
}

static void widescreen_bobsled_nudge(s16 id, s16 sled, f32 x) {
    u8* group = widescreen_basic_group(id);
    s32 whole = (s32) x;

    if ((group == NULL) || (x < 0.0f)) {
        return;
    }
    recomp_hud_sprite_nudge(*(void**) (group + 0xC), (s32) ((x - (f32) whole) * 4.0f + 0.5f), 0);
    if (id != sled) {
        recomp_hud_bar_follow(group, widescreen_basic_group(sled));
    }
}

void widescreen_bobsled_racers(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        f32 x = D_800FF2A8_BobsledRun[i].progress * 262.0f + 20.0f;

        s16 sled = D_800FFADA_SlotMachine[i];

        widescreen_bobsled_nudge(sled, sled, x - 2.0f);
        widescreen_bobsled_nudge(D_800FF2A8_BobsledRun[i].heads[0], sled, x + 12.0f);
        widescreen_bobsled_nudge(D_800FF2A8_BobsledRun[i].heads[1], sled, x + 2.0f);
    }
}

// Limbo Dance (overlay 0x29)'s scenery along the course, the torches, the Toads, the bushes and the trees and ferns
// behind them, is 35 props (D_800FF220_LimboDance, made in func_800FA418_LimboDance), each a form of its own, which
// the game keeps within the course's scroll plus or minus 1050: each frame (func_800FB058_LimboDance's loop) it moves
// one that has fallen behind the scroll minus 1050 on by 2100, so they repeat every 2100. The camera follows the
// scroll, and a picture wider than 4:3 reached past the ring's ends, so props popped out at its left edge and in at its
// right as the players went on. A copy of each a ring's width away carries them on as they repeat: each prop has two
// places, its own x and that x 2100 on the camera's middle's other side (the middle taken as the course's x plus 130,
// LIMBO_CAMERA_AHEAD, where the camera looks as it follows the scroll), and the game's form and its copy each
// keep one of them. When the game moves a prop on by 2100 its new x is where its copy already stands, so the two swap
// forms' places only in name: whichever form already stands at a place stays there, and only the one that was out past
// the ring's far end goes on to the new other place (limbo_slot_x). A form that goes on by more than 500 in a frame is
// turned 180 degrees for that one frame, so the renderer's check for a form turned more than 75 degrees draws it where
// it is rather than sliding it across the picture from where it was (model_ids.cpp); the next frame turns it back. The
// copies of the 3 Toads (props 3 to 5) are set to play their drumming as the game's own are (func_80025EB4). One copy
// each is enough as long as the picture's half width at a prop's depth is under 2100. The 5 ferns in front of the
// course, 400 in front of it, have no copy (so near the camera the picture is narrower than the ring there at any
// width), but get the same turn when the game moves them on, so they don't slide across either. us.toml's hooks call
// these once the setup has made the props and after the frame's loop has moved them. The 30 copies take 30 of the
// game's 128 forms, of which the minigame uses 91.
#define LIMBO_PROPS 35
#define LIMBO_RING 2100.0f
#define LIMBO_CAMERA_AHEAD 130.0f
#define LIMBO_TORCH 2
#define LIMBO_TOAD_FIRST 3
#define LIMBO_TOAD_LAST 5
#define LIMBO_SPRITE_GROUP_BASE 0x004C4900u

typedef struct {
    /* 0x00 */ s16 kind; // 2 a torch, with its flame and two glows
    /* 0x02 */ char unk02[0x26];
    /* 0x28 */ Vec3f pos;
    /* 0x34 */ char unk34[0xC];
    /* 0x40 */ s16 model;
    /* 0x42 */ s16 sprite[3]; // a torch's flame and glows, in the minigame's sprites (below)
    /* 0x48 */ char unk48[0x18];
} LimboProp; // sizeof 0x60
extern LimboProp* D_800FF220_LimboDance;

// A torch's flame and its two glows are sprites of the minigame's own (D_80103298, a list of D_800FF1FC_LimboDance
// made in func_800FB93C_LimboDance, 16 long, the torches' 9 the only ones it uses), which the game moves to the torch
// as the torch moves on. The copies of the torches' have places of their own added to the end of the list, 9 more, so
// that the game's draw (func_800FE3CC_LimboDance) makes room for each's matrix: us.toml's hook asks for them as the
// list is made (widescreen_limbo_sprites). Until the torch's is there, and once it is gone, a copy is marked used and
// hidden (its first word not -1, LIMBO_SPRITE_HIDDEN), so the game never takes its place for a sprite of its own. As
// the draw starts (widescreen_limbo_sprites_placed) each copy is made its torch's sprite again, its display lists and
// vertices included, and the torch's own and the copy are put at the torch's two places (limbo_slot_x, above), so the
// flame stays with whichever form of the torch stands there. The game draws the sprites in one display list of its
// container form's (D_800FF218_LimboDance, built anew in one of 3 buffers, D_800FE9B0_LimboDance the one this frame),
// a matrix (G_MTX, 0xDA) and a call (0xDE) for each sprite in use in the list's order, then its end (0xDF). Its
// matrices have no ids of their own, so the renderer matched them by order, and a sprite shown or hidden, or moved on
// by 2100, slid another's flame across the picture. As the draw ends (widescreen_limbo_sprites_drawn) that list is
// copied into one of the patch's with each sprite's matrix and call in a matrix group of its own, by the sprite's
// place in the list, drawn where it is (not slid) in the frame it goes on by more than 500. The game frees a sprite's
// lists and vertices when it ends one (func_800FDE38_LimboDance: at the minigame's end, each), and those of a copy are
// its torch's, so us.toml's hook there turns a copy's away (widescreen_limbo_sprite_freed).
#define LIMBO_TORCHES 3
#define LIMBO_SPRITE_COPIES (LIMBO_TORCHES * 3)
#define LIMBO_SPRITE_MAX 32
#define LIMBO_SPRITE_DL_LENGTH 256
#define LIMBO_SPRITE_HIDDEN 0x20
#define LIMBO_SPRITE_WORDS (0x5C / 4)

typedef struct {
    /* 0x00 */ s32 list; // -1 when unused
    /* 0x04 */ char unk04[0x24];
    /* 0x28 */ u8 flags;
    /* 0x29 */ char unk29[0xF];
    /* 0x38 */ Vec3f pos;
    /* 0x44 */ char unk44[0x18];
} LimboSprite; // sizeof 0x5C
extern LimboSprite* D_80103298;
extern s32 D_800FF1FC_LimboDance; // the list's length
extern s32 D_800FF218_LimboDance; // the form whose display list draws the sprites
extern s32 D_800FE9B0_LimboDance; // which of its 3 display list buffers the frame builds
extern f32 D_800FE9B4_LimboDance; // taken for the course's x before its object is there

extern void func_80025EB4(s16, s32, s32);

static s16 limbo_copies[LIMBO_PROPS];
static f32 limbo_slot_x[LIMBO_PROPS][2];
static f32 limbo_base_yaw[LIMBO_PROPS];
static u8 limbo_slot_inited[LIMBO_PROPS];
static f32 limbo_sprite_prev_x[LIMBO_SPRITE_MAX];
static u8 limbo_sprite_x_inited[LIMBO_SPRITE_MAX];
static Gfx limbo_sprite_dl[3][LIMBO_SPRITE_DL_LENGTH];
static s32 limbo_sprites; // the list's own length, the copies' after it

s32 widescreen_limbo_sprites(s32 length) {
    s32 i;

    limbo_sprites = length & 0xFF;
    for (i = 0; i < LIMBO_SPRITE_MAX; i++) {
        limbo_sprite_x_inited[i] = 0;
    }
    return limbo_sprites + LIMBO_SPRITE_COPIES;
}

static void limbo_sprite_hidden(LimboSprite* sprite) {
    sprite->list = 0;
    sprite->flags = LIMBO_SPRITE_HIDDEN;
}

void widescreen_limbo_sprites_made(void) {
    s32 i;

    for (i = 0; i < LIMBO_SPRITE_COPIES; i++) {
        limbo_sprite_hidden(&D_80103298[limbo_sprites + i]);
    }
}

s32 widescreen_limbo_sprite_freed(s32 index) {
    s16 sprite = index;

    if (sprite >= limbo_sprites && sprite < limbo_sprites + LIMBO_SPRITE_COPIES) {
        limbo_sprite_hidden(&D_80103298[sprite]);
        return -1;
    }
    return index;
}

// Its course, the dirt track with the grass before and behind it, is the first model of the minigame's object (made in
// func_800FA418_LimboDance), which the game moves to the scroll each frame (func_800FB058_LimboDance gives the object
// the scroll as its x) and slides only the texture of (func_80027C1C), so its ends stand still in the picture. It is a
// little wider than a 16:9 picture: a wider one showed black under its back corners, and at 32:9 past the dirt's ends
// too, under the Toads and torches carried on there. A copy of it lies against each of its ends, placed each frame
// where the course is plus or minus its width (its vertices' x from end to end, times the object's x scale), and
// hidden and shown with it. The copies share its vertices (func_80023FC8 hands the copy the same model data), so they
// show the same slid texture as it slides. They take 2 more of the game's 128 forms: with the 30 above, 123 of them.
static omObjData* limbo_ground;
static s16 limbo_ground_copies[2];
static f32 limbo_ground_width;

static void limbo_ground_copied(omObjData* object) {
    unk2C0C0StructC0* data = D_800F2B7C[object->model[0]].unk_6C;
    unk2C0C0StructE0* buffer;
    s32 lo = 0x7FFF;
    s32 hi = -0x8000;
    s32 count;
    s32 v;
    s32 side;

    limbo_ground = NULL;
    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    buffer = data->unk_04 != NULL ? data->unk_04 : data->unk_08[0];
    if (buffer == NULL) {
        return;
    }
    count = skate_lava_vertices(data);
    for (v = 0; v < count; v++) {
        lo = buffer[v].unk_00 < lo ? buffer[v].unk_00 : lo;
        hi = buffer[v].unk_00 > hi ? buffer[v].unk_00 : hi;
    }
    if (hi <= lo) {
        return;
    }
    limbo_ground_width = (f32)(hi - lo);
    for (side = 0; side < 2; side++) {
        limbo_ground_copies[side] = func_80023FC8(object->model[0]);
    }
    limbo_ground = object;
}

static void limbo_ground_placed(void) {
    omObjData* ground = limbo_ground;
    unk_ovl_2D_struct* own;
    s32 side;

    if (ground == NULL) {
        return;
    }
    own = &D_800F2B7C[ground->model[0]];
    for (side = 0; side < 2; side++) {
        unk_ovl_2D_struct* copy;

        if (limbo_ground_copies[side] < 0) {
            continue;
        }
        copy = &D_800F2B7C[limbo_ground_copies[side]];
        copy->unk_20 = own->unk_20;
        copy->unk_24 = ground->trans.x + (side == 0 ? -1.0f : 1.0f) * limbo_ground_width * ground->scale.x;
        copy->unk_28 = ground->trans.y;
        copy->unk_2C = ground->trans.z;
        copy->unk_30 = own->unk_30;
        copy->unk_34 = own->unk_34;
        copy->unk_38 = own->unk_38;
        copy->unk_3C = ground->scale.x;
        copy->unk_40 = ground->scale.y;
        copy->unk_44 = ground->scale.z;
    }
}

void widescreen_limbo_scenery_copied(omObjData* object) {
    s32 i;

    limbo_ground_copied(object);
    for (i = 0; i < LIMBO_PROPS; i++) {
        LimboProp* prop = &D_800FF220_LimboDance[i];

        limbo_copies[i] = -1;
        limbo_slot_inited[i] = 0;
        limbo_base_yaw[i] = prop->model > 0 ? D_800F2B7C[prop->model].unk_34 : 0.0f;
        if (prop->model != 0 && prop->pos.z < 0.0f) {
            limbo_copies[i] = func_80023FC8(prop->model);
            if (i >= LIMBO_TOAD_FIRST && i <= LIMBO_TOAD_LAST && limbo_copies[i] >= 0) {
                func_80025EB4(limbo_copies[i], 2, 2);
            }
        }
    }
}

static f32 limbo_abs(f32 v) {
    return v < 0.0f ? -v : v;
}

// Turning an off-screen teleporting form by 180 degrees for 1 tick triggers model_ids.cpp's >75-degree turn check
// (far == true -> G_EX_COMPONENT_SKIP) without altering scale, visibility, or submodule code.
static void limbo_form_placed(s16 src_idx, s16 dst_idx, f32 base_yaw, f32 x, s32 jumped) {
    unk_ovl_2D_struct* src;
    unk_ovl_2D_struct* dst;

    if (src_idx <= 0 || dst_idx < 0) {
        return;
    }
    src = &D_800F2B7C[src_idx];
    dst = &D_800F2B7C[dst_idx];
    if (dst_idx != src_idx) {
        dst->unk_28 = src->unk_28;
        dst->unk_2C = src->unk_2C;
        dst->unk_30 = src->unk_30;
        dst->unk_38 = src->unk_38;
        dst->unk_3C = src->unk_3C;
        dst->unk_40 = src->unk_40;
        dst->unk_44 = src->unk_44;
    }
    dst->unk_24 = x;
    dst->unk_34 = jumped ? (base_yaw + 180.0f) : base_yaw;
}

void widescreen_limbo_sprites_placed(void) {
    s32 torch = 0;
    s32 i;
    s32 k;
    s32 w;

    if (D_800FF220_LimboDance == NULL || D_80103298 == NULL) {
        return;
    }
    for (i = 0; i < LIMBO_PROPS && torch < LIMBO_TORCHES; i++) {
        LimboProp* prop = &D_800FF220_LimboDance[i];

        if (prop->kind != LIMBO_TORCH) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            s16 idx = prop->sprite[k];
            LimboSprite* copy = &D_80103298[limbo_sprites + torch * 3 + k];

            if (limbo_copies[i] < 0 || !limbo_slot_inited[i] || idx < 0 || idx >= limbo_sprites ||
                D_80103298[idx].list == -1) {
                limbo_sprite_hidden(copy);
                continue;
            }
            for (w = 0; w < LIMBO_SPRITE_WORDS; w++) {
                ((u32*)copy)[w] = ((u32*)&D_80103298[idx])[w];
            }
            D_80103298[idx].pos.x = limbo_slot_x[i][0];
            copy->pos.x = limbo_slot_x[i][1];
        }
        torch++;
    }
}

void widescreen_limbo_sprites_drawn(void) {
    s32 container = D_800FF218_LimboDance;
    s32 buf = D_800FE9B0_LimboDance;
    s32 total = D_800FF1FC_LimboDance;
    Gfx* src;
    Gfx* dst;
    s32 active[LIMBO_SPRITE_MAX];
    s32 active_count = 0;
    s32 draw_idx = 0;
    s32 s;

    if (container <= 0 || buf < 0 || buf >= 3 || total <= 0) {
        return;
    }
    if (D_800F2B7C[container].unk_6C == NULL || D_800F2B7C[container].unk_6C->unk_00 == NULL) {
        return;
    }
    src = (Gfx*)D_800F2B7C[container].unk_6C->unk_00[0];
    if (src == NULL) {
        return;
    }
    for (s = 0; s < total && s < LIMBO_SPRITE_MAX; s++) {
        if (D_80103298[s].list != -1 && (D_80103298[s].flags & LIMBO_SPRITE_HIDDEN) == 0) {
            active[active_count++] = s;
        }
    }

    dst = limbo_sprite_dl[buf];
    gEXEnable(dst++);
    while (1) {
        u32 w0 = src->words.w0;
        u32 w1 = src->words.w1;
        u8 op = (u8)(w0 >> 24);
        src++;

        // A sprite's matrix and call take 5 commands here (its group's 2, the two, and the group's end): a list that
        // would not fit, or has no end, is left the game's own.
        if (dst + 5 > limbo_sprite_dl[buf] + LIMBO_SPRITE_DL_LENGTH) {
            return;
        }

        if (op == 0xDA && draw_idx < active_count) {
            s32 slot = active[draw_idx++];
            f32 cur_x = D_80103298[slot].pos.x;
            s32 jumped = limbo_sprite_x_inited[slot] && (limbo_abs(cur_x - limbo_sprite_prev_x[slot]) > 500.0f);
            u8 pos_mode = jumped ? G_EX_COMPONENT_SKIP : G_EX_COMPONENT_INTERPOLATE;
            u8 rot_mode = jumped ? G_EX_COMPONENT_SKIP : G_EX_COMPONENT_AUTO;
            limbo_sprite_prev_x[slot] = cur_x;
            limbo_sprite_x_inited[slot] = 1;

            gEXMatrixGroup(dst, LIMBO_SPRITE_GROUP_BASE + (u32)slot, G_EX_INTERPOLATE_DECOMPOSE, G_EX_PUSH,
                           G_MTX_MODELVIEW, pos_mode, rot_mode, rot_mode, rot_mode, rot_mode,
                           G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE,
                           G_EX_ASPECT_AUTO, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO);
            dst += 2;
            dst->words.w0 = w0;
            dst->words.w1 = w1;
            dst++;
            if ((src->words.w0 >> 24) == 0xDE) {
                *dst++ = *src++;
            }
            gEXPopMatrixGroup(dst++, G_MTX_MODELVIEW);
            continue;
        }

        dst->words.w0 = w0;
        dst->words.w1 = w1;
        dst++;
        if (op == 0xDF) {
            break;
        }
    }
    D_800F2B7C[container].unk_6C->unk_00[0] = limbo_sprite_dl[buf];
}

void widescreen_limbo_scenery(void) {
    f32 center = (limbo_ground != NULL ? limbo_ground->trans.x : D_800FE9B4_LimboDance) + LIMBO_CAMERA_AHEAD;
    s32 i;

    for (i = 0; i < LIMBO_PROPS; i++) {
        LimboProp* prop = &D_800FF220_LimboDance[i];
        f32 px = prop->pos.x;
        f32 other_x;
        f32 target0;
        f32 target1;
        s32 jump0 = 0;
        s32 jump1 = 0;

        // Foreground ferns (z > 0) have no widescreen copy; skip RT64 interpolation when they wrap +2100 off-screen.
        if (limbo_copies[i] < 0) {
            if (prop->model > 0) {
                if (!limbo_slot_inited[i]) {
                    limbo_slot_inited[i] = 1;
                } else {
                    jump0 = limbo_abs(px - limbo_slot_x[i][0]) > 500.0f;
                }
                limbo_slot_x[i][0] = px;
                limbo_form_placed(prop->model, prop->model, limbo_base_yaw[i], px, jump0);
            }
            continue;
        }

        other_x = px < center ? px + LIMBO_RING : px - LIMBO_RING;
        if (!limbo_slot_inited[i]) {
            target0 = px;
            target1 = other_x;
            limbo_slot_inited[i] = 1;
        } else if (limbo_abs(px - limbo_slot_x[i][0]) < 100.0f || limbo_abs(other_x - limbo_slot_x[i][1]) < 100.0f) {
            target0 = px;
            target1 = other_x;
            jump0 = limbo_abs(target0 - limbo_slot_x[i][0]) > 500.0f;
            jump1 = limbo_abs(target1 - limbo_slot_x[i][1]) > 500.0f;
        } else {
            target0 = other_x;
            target1 = px;
            jump0 = limbo_abs(target0 - limbo_slot_x[i][0]) > 500.0f;
            jump1 = limbo_abs(target1 - limbo_slot_x[i][1]) > 500.0f;
        }
        limbo_slot_x[i][0] = target0;
        limbo_slot_x[i][1] = target1;

        limbo_form_placed(prop->model, prop->model, limbo_base_yaw[i], target0, jump0);
        limbo_form_placed(prop->model, limbo_copies[i], limbo_base_yaw[i], target1, jump1);
    }
    limbo_ground_placed();
}

// Musical Mushroom (overlay 0x0B)'s floor, the grass and the sand ring the players run round on, is one model, its
// stage object's (file 0x1D0000, made in func_800F9D70_MusicalMushroom), a square about 2880 wide on the origin. The
// camera's settled view looks down past the square's left and right sides at the top of a picture wider than 4:3, and its
// opening turn round the stage past its edges, where the frame's clear showed black. Widening the floor would take the
// sand ring out from under the players and the mushrooms with it, so it keeps its size, and a copy of it lies beside
// each of its sides and corners, the grass going on at its own scale. The floor is one quad, its shade going from dark
// along its far edge to light along its near one and alike from left to right. So a copy to its left or right lies as the
// floor does, its shade going on from the floor's (its grass tiles from side to side), and those past its far and near
// edges are turned half round, so that dark meets dark and light meets light. A side's copy turned as well had its light
// end at the back, a bright patch in each top corner of a wide picture. (A mirrored copy, with a scale below 0, is not
// drawn.) They are a little lower than the floor, so that the game's own floor is the one drawn where they overlap, and
// each copy's sand ring is over 2200 from the middle, past what the camera sees at 16:9 (at 32:9 part of the side
// copies' rings shows at the picture's edges). us.toml's hook calls this once the setup has made the floor; nothing moves
// them after. They take 8 of the game's 128 forms, of which the minigame uses 88.
#define MUSHROOM_FLOOR_STEP 2874.0f
#define MUSHROOM_FLOOR_BELOW 2.0f

void widescreen_musical_floor(omObjData* stage) {
    s32 x;
    s32 z;

    for (x = -1; x <= 1; x++) {
        for (z = -1; z <= 1; z++) {
            s16 copy;

            if (x == 0 && z == 0) {
                continue;
            }
            copy = func_80023FC8(stage->model[0]);
            if (copy < 0) {
                continue;
            }
            D_800F2B7C[copy].unk_24 = x * MUSHROOM_FLOOR_STEP;
            D_800F2B7C[copy].unk_28 = -MUSHROOM_FLOOR_BELOW;
            D_800F2B7C[copy].unk_2C = z * MUSHROOM_FLOOR_STEP;
            D_800F2B7C[copy].unk_34 = z == 0 ? 0.0f : 180.0f; // its turn about the up axis, in degrees
        }
    }
}

// The stone tower's two side walls (widescreen_tower, below: x -677 and 677, from z -279 to 280, 3500 high) end where
// its near sides begin, a little inside a wide picture's sides, and the floor and the copy's floor went on past their
// ends to the picture's lower corners, so the room looked open there. Each side wall's near corners, its top's and its
// foot's, are carried on toward the camera, TOWER_WALL_ON times the wall's length past its old end, with the texture's
// s carried on at the wall's own rate, so the bricks keep their size and go on unbroken past the old ends (its s runs 0
// to 1022 along the wall, its 32x32 texture once). The model's tiles clamp as well as repeat, so s past the texture's
// edge smeared its edge texels along the carried-on wall in streaks: they are set to repeat only (stage_tiles_wrapped),
// read to the list's end as the vertices are. The two files' corners are a unit or two apart, so the
// wall is found from the model's own shape, a few units either way: its top and foot are the model's highest and
// lowest, its near corner the top on its side nearest the camera, and its far corner the top at the same x furthest
// from it, whose s that is the wall's gives the rate (the diagonal wall beside it has a top at the same corner, with
// another s). A foot at the near corner is the wall's, not the floor's (at the same corner, with another s), when its
// s is the top's. The model's one list is about 200 commands long, its texture loads between each few triangles, and
// the side walls' near corners are past its first 128 (vertices 32-33 and 42-43 of 47 in 0x190000), so it is read to
// TOWER_LIST_LONGEST. The walls carried on stay in their planes, out past the old ends from the camera. It is done
// only with the copy, for a window wider than 4:3 when the minigame starts: at 4:3 the picture's sides are at about
// the old ends, and the long thin triangles drew a dark line down one wall's diagonal there (about a hundred pixels
// more of black at 960x720 in Hot Bob-omb; none at 21:9, under ten at 1000 to 1152 wide). A wall already
// longer than twice its distance from the middle has been carried on, so a second call changes nothing; the copy
// under the tower draws from the same vertices, so its walls are carried on with it, behind the tower's.
#define TOWER_WALL_ON 10
#define TOWER_LIST_LONGEST 512

static s32 model_vertices(unk2C0C0StructC0* data, s32 longest);
static s16 stage_s16(f32 x);
static void stage_tiles_wrapped(unk2C0C0StructC0* data, s32 which, s32 longest);

static s32 tower_near(s32 a, s32 b, s32 by) {
    return a - b >= -by && a - b <= by;
}

static s32 tower_at(const unk2C0C0StructE0* v, s32 x, s32 y, s32 z, s32 by) {
    return tower_near(v->unk_00, x, by) && tower_near(v->unk_02, y, by) && tower_near(v->unk_04, z, by);
}

// One side wall's near corners carried on in the buffer (side -1 left, 1 right), its top and foot the model's highest
// and lowest; the number moved.
static s32 tower_wall_carried_on(unk2C0C0StructE0* buffer, s32 count, s32 side, s32 top, s32 foot) {
    s32 by = top / 200 + 2;
    s32 near = -1;
    s32 far = -1;
    s32 moved = 0;
    s32 on;
    s32 i;
    s32 k;
    f32 rate;

    // The near corner: the wall's top on that side nearest the camera; the far one: the furthest at the same x.
    for (i = 0; i < count; i++) {
        if (tower_near(buffer[i].unk_02, top, by) && buffer[i].unk_00 * side > by &&
            (near < 0 || buffer[i].unk_04 > buffer[near].unk_04)) {
            near = i;
        }
    }
    if (near < 0) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (tower_near(buffer[i].unk_02, top, by) && tower_near(buffer[i].unk_00, buffer[near].unk_00, by) &&
            buffer[i].unk_04 < buffer[near].unk_04 - by) {
            if (far < 0 || buffer[i].unk_04 < buffer[far].unk_04 - by) {
                far = i;
            } else if (tower_near(buffer[i].unk_04, buffer[far].unk_04, by)) {
                s32 d = buffer[i].unk_08 - buffer[near].unk_08;
                s32 best = buffer[far].unk_08 - buffer[near].unk_08;

                if ((d < 0 ? -d : d) > (best < 0 ? -best : best)) {
                    far = i;
                }
            }
        }
    }
    // A wall already carried on (longer than twice its distance from the middle) stays as it is.
    if (far < 0 || buffer[near].unk_04 - buffer[far].unk_04 > 2 * buffer[near].unk_00 * side) {
        return 0;
    }
    rate = (f32)(buffer[far].unk_08 - buffer[near].unk_08) / (f32)(buffer[far].unk_04 - buffer[near].unk_04);
    on = buffer[near].unk_04 + (buffer[near].unk_04 - buffer[far].unk_04) * TOWER_WALL_ON;
    if (rate * rate < 0.25f || on > 30000) {
        return 0;
    }
    // The feet at the near corner whose s is one of the tops' there, then the tops: the feet first, while the tops
    // are still where they are found (a foot may come before or after its top in the buffer).
    {
        s32 x = buffer[near].unk_00;
        s32 z = buffer[near].unk_04;
        s32 pass;

        for (pass = 0; pass < 2; pass++) {
            for (i = 0; i < count; i++) {
                unk2C0C0StructE0* v = &buffer[i];
                s32 wall = pass == 1 && tower_at(v, x, top, z, by);

                if (pass == 0 && tower_at(v, x, foot, z, by)) {
                    for (k = 0; k < count && !wall; k++) {
                        wall = tower_at(&buffer[k], x, top, z, by) && tower_near(buffer[k].unk_08, v->unk_08, 2);
                    }
                }
                if (!wall) {
                    continue;
                }
                v->unk_08 = stage_s16(v->unk_08 + rate * (f32)(on - v->unk_04));
                v->unk_04 = on;
                moved++;
            }
        }
    }
    return moved;
}

static void tower_walls_carried_on(unk2C0C0StructC0* data) {
    s32 count;
    s32 i;
    s32 j;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    count = model_vertices(data, TOWER_LIST_LONGEST);
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];
        s32 top = -32768;
        s32 foot = 32767;
        s32 v;

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (v = 0; v < count; v++) {
            top = buffer[v].unk_02 > top ? buffer[v].unk_02 : top;
            foot = buffer[v].unk_02 < foot ? buffer[v].unk_02 : foot;
        }
        if (top - foot < 100) {
            continue;
        }
        tower_wall_carried_on(buffer, count, -1, top, foot);
        tower_wall_carried_on(buffer, count, 1, top, foot);
    }
    for (i = 0; i < 8 && ((u32)data->unk_00[i] >> 24) == 0x80; i++) {
        stage_tiles_wrapped(data, i, TOWER_LIST_LONGEST);
    }
}

// The stone tower of Hot Bob-omb (overlay 0x07, file 0x190000), Bash 'n' Cash (0x10, the same file) and Grab Bag (0x1C,
// file 0x2F000C, the same tower's shape) is an octagon 732 from its middle to each corner, with a floor and walls 3500
// high on its five far sides only, from 112.5 degrees left of straight back to 112.5 right. The camera stands outside the
// octagon on its near side (Hot Bob-omb's at (193, 1093, 1069) about a tower at z -100, almost in the plane of the
// missing near left side), so a picture wider than 4:3 looks past the ends of the side walls and the floor's near
// edges, at the frame's clear: at 16:9, 44% of the band left of 4:3 in Hot Bob-omb, and about a fifth of each side's in
// Bash 'n' Cash. No wall can go on round the near sides, which the camera sees edge on or from behind, so a copy of the
// whole tower is laid under it, as much wider in x and in z as the window is wider than 4:3, and a little more
// (TOWER_SPARE): its walls are further out than the tower's, behind them where both are seen, and its floor lower,
// under it, so that the game's tower is drawn as before and the copy only past its walls' ends and its floor's edges.
// Stretching the tower itself would have moved its walls away from Bowser's door (a model apart) and widened the bricks
// inside 4:3. The copy's scale is the window's when the minigame starts. The side walls' near ends, which the copy
// leaves open, are carried on toward the camera with it (tower_walls_carried_on, above). us.toml's hooks call this at the
// end of each one's setup, with the object and the slot of its tower; nothing moves the tower, nor the copy, after. It
// takes one of the game's 128 forms.
#define TOWER_SPARE 1.1f
#define TOWER_BELOW 4.0f

void widescreen_tower(omObjData* room, s32 slot) {
    f32 times = play_aspect_ratio() * TOWER_SPARE / (4.0f / 3.0f);
    s16 copy;

    if (times <= TOWER_SPARE) {
        return;
    }
    tower_walls_carried_on(D_800F2B7C[room->model[slot]].unk_6C);
    copy = func_80023FC8(room->model[slot]);
    if (copy < 0) {
        return;
    }
    D_800F2B7C[copy].unk_24 = room->trans.x;
    D_800F2B7C[copy].unk_28 = room->trans.y - TOWER_BELOW;
    D_800F2B7C[copy].unk_2C = room->trans.z;
    D_800F2B7C[copy].unk_3C = times;
    D_800F2B7C[copy].unk_40 = 1.0f;
    D_800F2B7C[copy].unk_44 = times;
}

// The seas and fields of short_scenes that are widened in x as they are made, so that they reach a wide window's edges
// (board_back_stage_widened_at, which moves the scene's widest out with them, for the shape the game plays by,
// play_aspect_ratio, as the scale stays in the game's memory): a sea or a field with nothing standing at its edges,
// which reads the same wider. A room's walls, a stage built for 4:3 and a painted backdrop keep their cap, and
// so does Ground Pound's forest floor, whose texture showed smeared stretched that far, bare of the trees past the
// middle, Flower Shower's field, whose rocky rim around the pond showed stretched with it, and Tightrope Treachery's sea,
// which keeps its width whatever its object's or its model's scale. us.toml's hooks call these in each one's setup, once
// the stage is made; the game never writes these scales again.
static void widen_object(omObjData* object, f32 widest) {
    object->scale.x *= board_back_stage_widened_at(widest, play_aspect_ratio());
}

static void widen_model(s16 model, f32 widest) {
    D_800F2B7C[model].unk_3C *= board_back_stage_widened_at(widest, play_aspect_ratio());
}

// Hammer Drop's sea, a grid of 6x6 squares the game builds in code (func_800FA2E0_HammerDrop) from x -2400 to 2400.
void widescreen_hammer_sea(s16 model) {
    widen_model(model, 1.65f);
}

// Bumper Balls' sea, a grid built the same way (func_800FB2EC_BumperBalls) from x -1200 to 1200, the island apart.
void widescreen_bumper_sea(s16 model) {
    widen_model(model, 1.6f);
}

// Mushroom Mixup's sea, its first model (file 0x2C0003), whose texture the game scrolls.
void widescreen_mushroom_sea(omObjData* sea) {
    widen_object(sea, 1.55f);
}

// Platform Peril (overlay 0x18): a platform that has fallen away is parked by its frame function
// (func_800F8220_PlatformPeril or func_800F87A0_PlatformPeril), once it has fallen past y -5000, at (-5000, -5000,
// -5000) and still drawn, which the camera, looking down the path from above, has just past the bottom left of a 4:3
// picture. A wider one showed the parked platforms popping in and out at its bottom left as the camera swayed.
// us.toml's hooks call this at the end of both, with the platform's object: a parked platform's models hidden, as
// the game hides the players it parks once they fall. Only its models parked with it, within a few hundred units of
// that spot (its side piece sits beside it): one of the object's slots names the sky, which stays at the origin,
// and hiding every slot's model hid the sky too.
#define PLATFORM_PARKED -5000.0f
#define PLATFORM_PARKED_NEAR 1000.0f

static s32 platform_parked_near(f32 at) {
    return at > PLATFORM_PARKED - PLATFORM_PARKED_NEAR && at < PLATFORM_PARKED + PLATFORM_PARKED_NEAR;
}

void widescreen_platform_parked(omObjData* platform) {
    s32 i;

    if (platform->trans.x != PLATFORM_PARKED || platform->trans.y != PLATFORM_PARKED ||
        platform->trans.z != PLATFORM_PARKED) {
        return;
    }
    for (i = 0; i < platform->mdlcnt; i++) {
        s16 index = platform->model[i];
        unk_ovl_2D_struct* model;

        if (index < 0) {
            continue;
        }
        model = &D_800F2B7C[index];
        if (platform_parked_near(model->unk_24) && platform_parked_near(model->unk_28) &&
            platform_parked_near(model->unk_2C)) {
            func_800258EC(index, 4, 4);
        }
    }
}

// A board's characters and props (the players, a Koopa by the path) are hidden once they're off the
// screen: func_8003DE60 (src/3E560.c) projects each one's place onto the 320 by 240 screen, the board's pan and all
// (func_8004B730), and hides its models past X 370 or -50, Y 290 or -20, 4:3's edges and 50 units more, so that one
// whose middle has just left the screen still shows the half of it that hasn't. A wider picture reaches past 4:3's
// sides by 120 times its aspect less 160 units (53 at 16:9), so one was hidden while it still showed at the window's
// sides, a third of a Koopa there one frame and nothing the next. us.toml's hook calls this with the projected place
// between the projection and the test: its X moved toward the middle by as far as the window reaches past 4:3's
// edges, so it is hidden 50 units past the window's, and at 4:3 left where it was. Not past the middle, which the test
// never hides.
void widescreen_board_shown(f32* screen) {
    f32 past = 120.0f * play_aspect_ratio() - 160.0f;

    if (past <= 0.0f) {
        return;
    }
    if (screen[0] > 160.0f) {
        screen[0] = (screen[0] - past > 160.0f) ? screen[0] - past : 160.0f;
    } else {
        screen[0] = (screen[0] + past < 160.0f) ? screen[0] + past : 160.0f;
    }
}

// A sprite the game places on a 3D point: func_80066DF4 (src/65770.c) projects the point through a camera onto its
// viewport and puts the sprite there, in the console's 320 by 240. A half or a quarter of a split screen is widened
// (widened, above), its middle moved out from the window's, so the point is drawn further out than the game had it on
// the 4:3 piece: Desert Dash's stick bubbles stood toward the window's middle from their team, 27 of the console's
// pixels at 16:9 and 133 at 32:9. us.toml's hook calls this after the sprite's X is written: it is moved to where the
// piece draws the point (the engine's camera_view_split_x). A camera not split, and a split one at 4:3, leave it.
void widescreen_sprite_projected(unk_Struct00* camera, s16* place) {
    Vp* viewport;
    f32 x;

    if (widened(camera) != CAMERA_VIEW_SPLIT) {
        return;
    }
    viewport = (Vp*)(&camera->unk58 + (D_800F3FA8 * 8));
    x = camera_view_split_x(viewport->vp.vtrans[0] / 4.0f, place[0]);
    place[0] = (s16)((x < 0.0f) ? x - 0.5f : x + 0.5f);
}

// Mushroom Mixup's Bloopers: a player who falls in is dragged off by one (func_800FB238_MushroomMixup, its frame
// function, one each of two objects), which swims out to the side the player fell on and is hidden with the player
// once past x 1000 or -1000, just off a 4:3 picture's edge: in a wider one both vanished in the sea short of the
// window's sides. us.toml's hook calls this where the game has measured that, with the Blooper object, its player and
// whether it is past 1000 (the game's own answer): the player's bit in D_800FC8A0, which the mushrooms and the round
// wait on to go on, is cleared there as the game would, and the Blooper and the player are hidden only once past the
// game's 1000 as many times farther out as the picture is wider than 4:3. A Blooper is the game's to give again once
// hidden, so while another player who fell in waits for one (a bit in D_800FC9A0, which a Blooper clears as it takes
// its player) it is hidden at 1000, as the game does, and that player's drag starts no later than before.
extern u16 D_800FC8A0_MushroomMixup;
extern u16 D_800FC9A0_MushroomMixup;

s32 widescreen_blooper_gone(omObjData* blooper, s32 player, s32 past_4x3) {
    f32 edge = 1000.0f * play_aspect_ratio() * (3.0f / 4.0f);

    if (!past_4x3) {
        return 0;
    }
    D_800FC8A0_MushroomMixup &= ~(1 << player);
    return (D_800FC9A0_MushroomMixup != 0) || (blooper->trans.x >= edge) || (blooper->trans.x <= -edge);
}

// Bumper Balls (overlay 0x1E)'s Bloopers: a player who falls in is fetched by one (func_800F87F4_BumperBalls, its frame
// function, one for each player), which the game puts at x -1200 or 1200 on the side the player fell, at the player's
// z (-1360 or 1360 if the player is already past it), swims in to the player, takes them and swims back out to that x,
// where the two stay for the rest of the round, still drawn. That x is past a 4:3 picture's sides however the camera
// pans with the players; a wider picture reaches past it, and showed the Bloopers and the players they took stuck at
// its sides. us.toml's hook calls this with that x as the game has picked it, before it places the Blooper there and
// keeps it to swim back to: as many times further out as the picture is wider than 4:3, so the Blooper comes in from
// past the window's side and takes its player back past it, as it does at 4:3 (the sea reaches 1600 past the
// island's, patches/water_edge.c). Its speed (*speed, 10 towards the island, which it swims in and back out at) is
// scaled as much, so the swim is the game's scaled about the sea's middle: a player who fell in waits nearly as long as
// at 4:3, longer only by how far out they fell times how much wider the picture is, over the faster speed (with the x
// alone the Blooper took the whole extra way at 10). Nothing else reads a Blooper's place or how far it has got: the
// round goes on without it. At 4:3 the x and the speed are the game's.
f32 widescreen_bumper_blooper_x(f32 x, f32 *speed) {
    f32 wider = play_aspect_ratio() * (3.0f / 4.0f);

    if (wider <= 1.0f) {
        return x;
    }
    *speed *= wider;
    return x * wider;
}

// Bombs Away (overlay 0x22)'s Blooper: one, that fetches the players knocked into the sea in turn
// (func_800FB2E4_BombsAway, its frame function). It is put at x -800 or 800 on the side the player fell, swims in to
// the player, drags them out towards x -1000 or 1000 and is hidden with them within 50 of it: just off a 4:3 picture's
// sides, and inside a wider one, where the Blooper appeared in the open sea and the two of them vanished in it.
// us.toml's hooks multiply both of those x's, and the speed it swims at each way, by this: how many times wider than
// 4:3 the picture is, so it comes in from past the window's side and takes the player back out past it. The faster
// swim keeps a player waiting longer than at 4:3 only by how far out they fell, and nothing but the next player in the
// sea waits on the Blooper: the round goes on without it. At 4:3 this is 1 and all of it is the game's.
f32 widescreen_bombs_blooper_times(void) {
    f32 wider = play_aspect_ratio() * (3.0f / 4.0f);

    return (wider > 1.0f) ? wider : 1.0f;
}

// Tightrope Treachery (overlay 0x1F)'s Blooper: once the player on the rope has fallen in, it comes for them
// (func_800FB3F4_TightropeTreachery, its frame function). The game puts it at x 900 or -900, on the side they fell,
// swims it in to them and then off with them towards 1000 or -1000, and hides both within 10 of that: past a 4:3
// picture's side, but well inside a wider one's, where the two vanished in the open sea. us.toml's hooks multiply by
// this the x it starts at, the x it swims to, its speed both ways and the 10, so the swim is the game's scaled about
// the sea's middle: it starts and ends past the picture's side as it does at 4:3 and takes about as long. Nothing else
// waits on how far it has got: the minigame ends on a count of its own. The picture is no wider than short_scenes has
// it for the sea (1.8), whatever the window. At 4:3 this is 1 and the swim is the game's.
f32 widescreen_tightrope_blooper(void) {
    f32 wider = play_aspect_ratio() * (3.0f / 4.0f);

    if (wider <= 1.0f) {
        return 1.0f;
    }
    return (wider < 1.8f * (3.0f / 4.0f)) ? wider : 1.8f * (3.0f / 4.0f);
}

// Treasure Divers (overlay 0x04)'s far fish: two shoals of three that swim across behind the reef
// (func_800FCC24_TreasureDivers starts one, func_800FD00C_TreasureDivers moves them), put at x -1690 or 1690 at z -950
// to -1150 and begun again once past -1700 or 1700. The camera is 2195 back with 45 degrees from top to bottom, so at
// z -1150 a picture reaches 1356 times its aspect to either side: 1808 at 4:3, just past where they start, but 2411 at
// 16:9, where they came and went in the open sea. us.toml's hooks give this each of those x's: in a wider picture it is
// as much further out as the picture reaches there, and DIVERS_FISH_LENGTH more, so that a whole fish is past the
// window's side. At 4:3 it is the game's. Nothing the players meet moves: the shark turns back short of 4:3's sides (x
// 1250 of its 1448 at z -500) and so does what drifts at z -200 (1150 of 1282), and neither comes nearer a wider one's.
#define DIVERS_FISH_REACH 1356.0f
#define DIVERS_FISH_LENGTH 320.0f

f32 widescreen_divers_fish_x(f32 x) {
    f32 past = play_aspect_ratio() - 4.0f / 3.0f;
    f32 out;

    if (past <= 0.01f) {
        return x;
    }
    out = past * DIVERS_FISH_REACH + DIVERS_FISH_LENGTH;
    return (x < 0.0f) ? x - out : x + out;
}

// Hot Rope Jump (overlay 0x2E): the four players wait on one spot, x and z -800, running in place, while the camera is
// close on the first flames (the game's state 0, 60 frames once the fade is over), then run in to their places by the
// rope (state 1). The spot is past a 4:3 picture's left side throughout; a wider one showed the four of them there, one
// inside the other. us.toml's hook calls this at the end of a player's frame function (func_800F7F14_HotRopeJump),
// with the player's object and the place they run to: their model and its shadow, the object's first two, are hidden
// while they wait, as nobody is seen at 4:3 until they run in. By then the camera has moved, and the spot is past the
// side of a picture up to 2.45 wide. In a wider one still they are drawn further back along their way, as many times
// as it takes for the way to start past the window's side, and nearer their own place the further they get, on it from
// where the game slows them down. Only what is drawn moves: the game's places, speeds and frames are its own.
#define ROPE_WAIT -800.0f
#define ROPE_SLOWS 70.0f
#define ROPE_FILLS 2.45f
#define ROPE_WIDTH_A_TIME 2.2f
extern s32 D_800FE454_HotRopeJump;

// The player just placed further back, and where: from their frame function to omMain's write after it.
static omObjData* rope_drawn;
static f32 rope_x;
static f32 rope_z;

void widescreen_rope_players(omObjData* player, f32* to) {
    f32 aspect = play_aspect_ratio();
    s32 hidden = (D_800FE454_HotRopeJump == 0) && (aspect > 4.0f / 3.0f + 0.01f);
    f32 left;
    f32 back;
    s32 i;

    if (D_800FE454_HotRopeJump > 1) {
        return;
    }
    for (i = 0; i < 2; i++) {
        func_800258EC(player->model[i], 4, hidden ? 4 : 0);
    }
    left = (to[0] - player->trans.x) - ROPE_SLOWS;
    if ((D_800FE454_HotRopeJump != 1) || (aspect <= ROPE_FILLS) || (left <= 0.0f)) {
        return;
    }
    back = (aspect - ROPE_FILLS) / ROPE_WIDTH_A_TIME * left / (to[0] - ROPE_WAIT - ROPE_SLOWS);
    rope_drawn = player;
    rope_x = player->trans.x + (ROPE_WAIT - to[0]) * back;
    rope_z = player->trans.z + (ROPE_WAIT - to[2]) * back;
    func_80025798(player->model[1], rope_x, 0.0f, rope_z);
}

// The body's place: omMain sets an object's first model to the object's own place right after its frame function, and
// us.toml's hook just after that calls this with the object.
void widescreen_rope_player_drawn(omObjData* player) {
    if (rope_drawn == player) {
        func_80025798(player->model[0], rope_x, player->trans.y, rope_z);
    }
    rope_drawn = NULL;
}

// Skateboard Scamper (overlay 0x16)'s lava is one model, the camera's object's (file 0x280007, made in
// func_800F8158_SkateBoardSkamper): a flat square 1500 wide on y 0, in 7 strips of one display list, that the game keeps
// at x -600 and moves down the course with the players, its texture sliding. At 4:3 its edges are just past the
// picture's; a wider picture showed black past them, the frame's clear: at the top left beside the start's ramp as
// READY and GO show, and at the top right beyond its far corner as the players go on. The bridge, the start and the
// goal are models of their own, and the lava's square is laid under them. us.toml's hook calls this once the setup has
// made it: the square larger in x and z by 3 times what the picture is wider than 4:3 by (twice its size at 16:9, 6
// times at 32:9), and its vertices' texture coordinates as many times further from their middle, so its lava keeps the
// size it had as it reaches the wider picture's corners. The vertices are in each of the model's buffers (it repeats one in every
// slot); a coordinate stays inside the 16 bits it is kept in, the square no larger than that allows. At 4:3 it keeps
// its size.
//
// The times are a whole number, the next one up (3 at 1.9:1, a 4096x2160 window). Each of the square's 6x6 tiles has
// texture coordinates of its own, 0 to 42.7 texels across it, and a tile's edge meets its neighbour's 32 texels on, one
// whole repeat of the 32x32 lava, so the pattern runs on across it. Scaled 2.27 times, that step was 72.5 texels, and at
// every tile's edge the lava's pattern broke off in a straight line, a grid of seams across the lava.
#define SKATE_LAVA_MORE 3.0f
#define SKATE_LAVA_LIST_LONGEST 128
#define CMD_VTX_SKATE 0x01u
#define CMD_ENDDL_SKATE 0xDFu

static f32 skate_lava_factor(void) {
    f32 k = 1.0f + SKATE_LAVA_MORE * (play_aspect_ratio() * (3.0f / 4.0f) - 1.0f);

    // 16:9's 2 may come out a hair over 2 in floats: that is still 2.
    return k <= 1.001f ? 1.0f : (f32)((s32)(k - 0.001f) + 1);
}

// The number of vertices the model's lists draw from, the highest G_VTX's first and count, in each list's first
// SKATE_LAVA_LIST_LONGEST commands (model_vertices: in its first longest).
static s32 model_vertices(unk2C0C0StructC0* data, s32 longest);

static s32 skate_lava_vertices(unk2C0C0StructC0* data) {
    return model_vertices(data, SKATE_LAVA_LIST_LONGEST);
}

static s32 model_vertices(unk2C0C0StructC0* data, s32 longest) {
    s32 most = 0;
    s32 i;
    s32 c;

    for (i = 0; i < 8; i++) {
        u32* list = (u32*)data->unk_00[i];

        if (((u32)list >> 24) != 0x80) {
            break;
        }
        for (c = 0; c < longest && (list[c * 2] >> 24) != CMD_ENDDL_SKATE; c++) {
            u32 w0 = list[c * 2];

            if ((w0 >> 24) == CMD_VTX_SKATE) {
                s32 last = (s32)((list[c * 2 + 1] & 0xFFFFFF) / sizeof(unk2C0C0StructE0)) + (s32)((w0 >> 12) & 0xFF);

                if (last > most) {
                    most = last;
                }
            }
        }
    }
    return most;
}

void widescreen_skate_lava(omObjData* camera) {
    unk_ovl_2D_struct* lava = &D_800F2B7C[camera->model[0]];
    unk2C0C0StructC0* data = lava->unk_6C;
    f32 k = skate_lava_factor();
    s32 count;
    s32 i;
    s32 j;
    s32 v;
    s32 axis;

    if (k <= 1.0f || data == NULL || data->unk_00 == NULL) {
        return;
    }
    count = skate_lava_vertices(data);
    // The texture coordinates' middles, and the most k can be with each still inside 16 bits.
    for (i = 0; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (axis = 0; axis < 2; axis++) {
            s32 lo = 0x7FFF;
            s32 hi = -0x8000;
            f32 middle;
            f32 half;

            for (v = 0; v < count; v++) {
                s16 st = axis == 0 ? buffer[v].unk_08 : buffer[v].unk_0A;

                lo = st < lo ? st : lo;
                hi = st > hi ? st : hi;
            }
            middle = (lo + hi) * 0.5f;
            half = (hi - lo) * 0.5f;
            // Down to a whole number, as skate_lava_factor's.
            if (half > 0.0f && (32767.0f - (middle < 0.0f ? -middle : middle)) / half < k) {
                k = (f32)(s32)((32767.0f - (middle < 0.0f ? -middle : middle)) / half);
            }
        }
    }
    if (k <= 1.0f) {
        return;
    }
    for (i = 0; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = 0; j < i; j++) {
            if (data->unk_08[j] == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (axis = 0; axis < 2; axis++) {
            s32 lo = 0x7FFF;
            s32 hi = -0x8000;
            s32 middle;

            for (v = 0; v < count; v++) {
                s16 st = axis == 0 ? buffer[v].unk_08 : buffer[v].unk_0A;

                lo = st < lo ? st : lo;
                hi = st > hi ? st : hi;
            }
            // In whole units, so every two coordinates end exactly k times as far apart.
            middle = (lo + hi) / 2;
            for (v = 0; v < count; v++) {
                s16* st = axis == 0 ? &buffer[v].unk_08 : &buffer[v].unk_0A;

                *st = (s16)(middle + (*st - middle) * (s32)k);
            }
        }
    }
    // The game sets the model's scale from its object's each frame.
    camera->scale.x *= k;
    camera->scale.z *= k;
    lava->unk_3C *= k;
    lava->unk_44 *= k;
}

// Its goal, the gate the course ends at, is shown (func_800FA3B4_SkateBoardSkamper) once the course's scroll is within
// 3000 of it, which at 4:3 is past the picture's top; a wider picture saw its posts appear inside its top right.
// us.toml's hook gives that test this reach instead, the 3000 as many times longer as the lava is larger (6000 at
// 16:9), and the game's own 3000 at 4:3.
f32 widescreen_skate_goal_reach(void) {
    return 3000.0f * skate_lava_factor();
}

// Coin Block Blitz (overlay 0x14)'s stage is one model, its stage object's (file 0x260000, made in
// func_800F9208_CoinBlockBlitz): the field, 1240 square on y -4, a stone wall along its left side (x -560) and one
// along its back (z -549), each a single quad 1268 tall, the cliffs down from its front and right edges, and the lower
// ground at their feet (y -327), a quad in front and one to the right, each 260 to 290 wide. The camera never moves
// (func_800F6D08_CoinBlockBlitz). At 4:3 the walls' ends and the lower ground's are just past the picture's sides; a
// wider picture showed black past them, the frame's clear: at the bottom left below the left wall's near end, and at
// the top right past the back wall's right end, above the lower ground. us.toml's hook calls this once the setup has
// made the model, and it moves those quads' outer corners out (the walls' tops up, their bottoms down to below the
// lower ground, the left wall on toward the camera, the back wall and the right lower ground on to the right), far
// enough to reach a 32:9 picture's edges with some to spare. Each corner's texture coordinates go on at its quad's own
// rate, so the stones and the grass keep their size and every coordinate already on the screen stays where it was; the
// textures repeat (64x64, wrapped), and every coordinate stays inside its 16 bits. Nothing the players stand on or touch
// moves: the walls' new parts are behind the field's back and left edges from the camera, and the lower ground's below
// it. It is done whatever the window's width, as the stage is made once and the window can be widened while it plays:
// at 4:3 all of it is off the picture. The model's buffers all hold one copy of its vertices; a corner is moved only
// where it holds the model's own value, so a second call changes nothing.
typedef struct {
    u16 index;
    s16 from[3];
    s16 to[3];
    s16 st[2];
} StageCorner;

static const StageCorner coin_block_corners[] = {
    // The left wall, x -560, from z -549 on to 2100 toward the camera, and from y -500 to 1700.
    { 0, { -560, 1264, -549 }, { -560, 1700, -549 }, { 4086, -1393 } },
    { 1, { -560, 1264, 688 }, { -560, 1700, 2100 }, { -4664, -1393 } },
    { 2, { -560, -4, 688 }, { -560, -500, 2100 }, { -4673, 5681 } },
    { 3, { -560, -4, -549 }, { -560, -500, -549 }, { 4086, 5681 } },
    // The back wall, z -549, from x -560 on to 2700 to the right, and from y -500 to 1700.
    { 4, { 680, 1264, -549 }, { 2700, 1700, -549 }, { 10783, -1393 } },
    { 5, { -560, 1264, -549 }, { -560, 1700, -549 }, { -9, -1393 } },
    { 6, { -560, -4, -549 }, { -560, -500, -549 }, { 0, 5681 } },
    { 7, { 680, -4, -549 }, { 2700, -500, -549 }, { 10742, 5681 } },
    // The lower ground right of the field, y -328, from x 899 on to 2700 to the right.
    { 13, { 1189, -328, 750 }, { 2700, -328, 750 }, { 4508, 987 } },
    { 14, { 1190, -329, -570 }, { 2700, -329, -570 }, { 4508, 4089 } },
};

// Each corner moved where the model's buffers hold it, each buffer once (several of the model's may be one).
static s32 stage_corners_moved(unk2C0C0StructC0* data, const StageCorner* corners, u32 count) {
    s32 moved = 0;
    s32 i;
    s32 j;
    u32 c;

    if (data == NULL) {
        return 0;
    }
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (c = 0; c < count; c++) {
            const StageCorner* corner = &corners[c];
            unk2C0C0StructE0* v = &buffer[corner->index];

            if (v->unk_00 != corner->from[0] || v->unk_02 != corner->from[1] || v->unk_04 != corner->from[2]) {
                continue;
            }
            v->unk_00 = corner->to[0];
            v->unk_02 = corner->to[1];
            v->unk_04 = corner->to[2];
            v->unk_08 = corner->st[0];
            v->unk_0A = corner->st[1];
            moved++;
        }
    }
    return moved;
}

// The model's list's tiles (list which, in its first longest commands) that clamp their texture (G_TX_CLAMP, in s and t)
// and repeat it (a mask), set to repeat it only: texture coordinates carried on past the texture's edge then go on
// through it again, rather than smearing its edge texels out.
#define CMD_SETTILE_STAGE 0xF5u
static void stage_tiles_wrapped(unk2C0C0StructC0* data, s32 which, s32 longest) {
    u32* list;
    s32 c;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    list = (u32*)data->unk_00[which];
    if (((u32)list >> 24) != 0x80) {
        return;
    }
    for (c = 0; c < longest && (list[c * 2] >> 24) != CMD_ENDDL_SKATE; c++) {
        u32 w1 = list[c * 2 + 1];

        // w1: cmt (bits 18-19), maskt (14-17), cms (8-9), masks (4-7).
        if ((list[c * 2] >> 24) == CMD_SETTILE_STAGE && ((w1 >> 14) & 0xF) != 0 && ((w1 >> 4) & 0xF) != 0) {
            list[c * 2 + 1] = w1 & ~((2u << 18) | (2u << 8));
        }
    }
}

// The Divers' seas, by their overlay and the file of the model: the water's tinted box, the wall at z 0 the players swim
// in front of (the picture behind it seen through it), its quads laid in columns from its left edge at x -edge to its
// right at edge. Its two edge columns are carried on to -to and to (stage_edges_carried), the rest as it was.
// - 0x04, Treasure Divers' water (0x160005), quads 161 wide from x -807 to 807, which reached 1.84 (the width over the
//   height): carried to 2400, 5.46.
// - 0x30, Deep Sea Divers' water (0x440004), quads 708 wide from x -3539 to 3539, which reached 3.1: carried to 8000,
//   7.0. To 5000 (4.38 about the middle), a 32:9 window still showed the picture's untinted sea in a strip at its left
//   side, the camera's view not centred on the water. Its 3D rock, which ended in straight cuts, goes on to the sides
//   too: the ledges (0x440002, cut at about 2.4; divers_ledges, below) and the wall behind them (cut at about 2.1;
//   divers_back_copies_made, below).
typedef struct {
    u8 overlay;
    u32 file;
    s16 edge;
    s16 to;
} StageEdge;

static const StageEdge stage_edges[] = {
    { 0x04, 0x160005, 807, 2400 },
    { 0x30, 0x440004, 3539, 8000 },
};

// The model's vertices at x -edge or edge, in quads of 4 vertices one after another, moved to -to or to, each one's s
// carried on at the rate its quad's other vertex on the same row has to it, so the texture keeps its size and goes on
// across the wider column (its tiles set to repeat, stage_tiles_wrapped); y, z and t stay. A vertex is moved only where
// it holds its edge's x, so a second call changes nothing, and each buffer once.
static void stage_edges_carried(unk2C0C0StructC0* data, s16 edge, s16 to) {
    s32 count;
    s32 i;
    s32 j;
    s32 q;
    s32 k;
    s32 n;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    count = model_vertices(data, SKATE_LAVA_LIST_LONGEST) & ~3;
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (q = 0; q < count; q += 4) {
            for (k = 0; k < 4; k++) {
                unk2C0C0StructE0* v = &buffer[q + k];
                s32 x = v->unk_00 == edge ? to : (v->unk_00 == -edge ? -to : 0);

                if (x == 0) {
                    continue;
                }
                for (n = 0; n < 4; n++) {
                    unk2C0C0StructE0* u = &buffer[q + n];

                    if (u->unk_02 == v->unk_02 && u->unk_04 == v->unk_04 && u->unk_00 != v->unk_00 &&
                        u->unk_00 != edge && u->unk_00 != -edge && u->unk_00 != to && u->unk_00 != -to) {
                        s32 s = u->unk_08 + (v->unk_08 - u->unk_08) * (x - u->unk_00) / (v->unk_00 - u->unk_00);

                        if (s >= -0x8000 && s <= 0x7FFF) {
                            v->unk_00 = x;
                            v->unk_08 = s;
                        }
                        break;
                    }
                }
            }
        }
    }
}

// The model's quads that span it whole, from x -edge to edge (a vertex at each on the same row: the same y and z),
// widened to run from -to to to, the s of each pair carried on at the rate the pair has between them, so the texture
// keeps its size and goes on past where it ended (its tiles set to repeat, stage_tiles_wrapped); y, z and t stay. A
// pair is moved only while it is at -edge and edge, so a second call changes nothing, and each buffer once.
static void stage_spans_widened(unk2C0C0StructC0* data, s16 edge, s16 to) {
    s32 count;
    s32 i;
    s32 j;
    s32 q;
    s32 k;
    s32 n;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    count = model_vertices(data, SKATE_LAVA_LIST_LONGEST) & ~3;
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (q = 0; q < count; q += 4) {
            for (k = 0; k < 4; k++) {
                unk2C0C0StructE0* v = &buffer[q + k];

                if (v->unk_00 != -edge) {
                    continue;
                }
                for (n = 0; n < 4; n++) {
                    unk2C0C0StructE0* u = &buffer[q + n];

                    if (u->unk_00 == edge && u->unk_02 == v->unk_02 && u->unk_04 == v->unk_04) {
                        s32 middle = (v->unk_08 + u->unk_08) / 2;
                        s32 reach = (u->unk_08 - v->unk_08) * to / (2 * edge);

                        if (middle - reach >= -0x8000 && middle - reach <= 0x7FFF && middle + reach >= -0x8000 &&
                            middle + reach <= 0x7FFF) {
                            v->unk_00 = -to;
                            v->unk_08 = middle - reach;
                            u->unk_00 = to;
                            u->unk_08 = middle + reach;
                        }
                        break;
                    }
                }
            }
        }
    }
}

// Deep Sea Divers' rock ledges (overlay 0x30, file 0x440002): a model of parts, each placed by a node of its own, the
// four ledges its parts 0 and 1 (the left ones) and 6 and 8 (the right ones, their nodes turned half round). Each ledge
// runs out toward the side it is on from a pointed end in the middle to a straight cut at its outer end, which in the
// part's own x is its lowest, at -cut: the left ones' nodes keep the part's x, the right ones' turn it round. In a
// window wider than about 2.4 those cuts stood short of the sides, the back wall's cut behind them (carried on by
// divers_back_copies_made) and the picture's reef past that. So the vertices of a ledge's cut (those within
// LEDGE_CUT_DEPTH of -cut, a few standing a little proud of the rest) are carried LEDGE_REACH further out, its sides
// drawn on as they run there; each one's texture coordinates are carried on at the rate its sides' faces give them
// along x (the faces of its triangles reaching in past the cut, their rates averaged), and the part's tiles set to
// repeat (stage_tiles_wrapped), so the rock keeps its texture's size as it goes on. A part is changed only while its
// lowest x is still -cut, so a second call changes nothing.
typedef struct {
    u8 part;
    s16 cut;
} LedgeCut;

static const LedgeCut divers_ledges[] = {
    { 0, 569 },
    { 1, 473 },
    { 6, 615 },
    { 8, 503 },
};

#define LEDGE_CUT_DEPTH 60
#define LEDGE_REACH 5000
#define LEDGE_TRIANGLES 64
#define CMD_TRI1_STAGE 0x05u
#define CMD_TRI2_STAGE 0x06u

static void ledge_carried(unk2C0C0StructC0* data, s32 part, s16 cut) {
    static s16 tris[LEDGE_TRIANGLES][3];
    s16 slot[64];
    u32* list;
    s32 count = 0;
    s32 c;
    s32 i;
    s32 j;
    s32 k;

    if (data == NULL || data->unk_00 == NULL || data->unk_04 == NULL) {
        return;
    }
    list = (u32*)data->unk_00[part];
    if (((u32)list >> 24) != 0x80) {
        return;
    }
    for (i = 0; i < 64; i++) {
        slot[i] = -1;
    }
    for (c = 0; c < SKATE_LAVA_LIST_LONGEST && (list[c * 2] >> 24) != CMD_ENDDL_SKATE; c++) {
        u32 w0 = list[c * 2];
        u32 w1 = list[c * 2 + 1];
        u32 op = w0 >> 24;

        if (op == CMD_VTX_SKATE) {
            s32 n = (w0 >> 12) & 0xFF;
            s32 end = (w0 >> 1) & 0x7F;
            s32 first = (s32)((w1 & 0xFFFFFF) / sizeof(unk2C0C0StructE0));

            for (k = 0; k < n; k++) {
                if (end - n + k >= 0 && end - n + k < 64) {
                    slot[end - n + k] = first + k;
                }
            }
        } else if (op == CMD_TRI1_STAGE || op == CMD_TRI2_STAGE) {
            for (j = 0; j < (op == CMD_TRI2_STAGE ? 2 : 1); j++) {
                u32 w = j == 0 ? w0 : w1;

                if (count >= LEDGE_TRIANGLES) {
                    return;
                }
                for (k = 0; k < 3; k++) {
                    s32 at = ((w >> (16 - k * 8)) & 0xFF) / 2;

                    if (at >= 64 || slot[at] < 0) {
                        return;
                    }
                    tris[count][k] = slot[at];
                }
                count++;
            }
        }
    }
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];
        s32 lowest = 0x7FFF;

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (j = 0; j < count; j++) {
            for (k = 0; k < 3; k++) {
                if (buffer[tris[j][k]].unk_00 < lowest) {
                    lowest = buffer[tris[j][k]].unk_00;
                }
            }
        }
        if (lowest != -cut) {
            continue;
        }
        // Each cut vertex's rates first, from the buffer as it was, then each one moved: a vertex can be in more than
        // one triangle, and a triangle hold more than one of them.
        {
            static s16 moved[LEDGE_TRIANGLES * 3];
            static f32 rate_s[LEDGE_TRIANGLES * 3];
            static f32 rate_t[LEDGE_TRIANGLES * 3];
            s32 moving = 0;
            s32 m;

            for (j = 0; j < count; j++) {
                for (k = 0; k < 3; k++) {
                    s16 v = tris[j][k];

                    if (buffer[v].unk_00 > -cut + LEDGE_CUT_DEPTH) {
                        continue;
                    }
                    for (m = 0; m < moving && moved[m] != v; m++) {
                    }
                    if (m < moving) {
                        continue;
                    }
                    moved[moving] = v;
                    {
                        f32 ds = 0.0f;
                        f32 dt = 0.0f;
                        s32 faces = 0;
                        s32 t;

                        for (t = 0; t < count; t++) {
                            unk2C0C0StructE0* a = &buffer[tris[t][0]];
                            unk2C0C0StructE0* b = &buffer[tris[t][1]];
                            unk2C0C0StructE0* e = &buffer[tris[t][2]];
                            f32 e1[3];
                            f32 e2[3];
                            f32 g11;
                            f32 g12;
                            f32 g22;
                            f32 det;
                            f32 p;
                            f32 q;

                            if (tris[t][0] != v && tris[t][1] != v && tris[t][2] != v) {
                                continue;
                            }
                            if (a->unk_00 <= -cut + LEDGE_CUT_DEPTH && b->unk_00 <= -cut + LEDGE_CUT_DEPTH &&
                                e->unk_00 <= -cut + LEDGE_CUT_DEPTH) {
                                continue;
                            }
                            e1[0] = b->unk_00 - a->unk_00;
                            e1[1] = b->unk_02 - a->unk_02;
                            e1[2] = b->unk_04 - a->unk_04;
                            e2[0] = e->unk_00 - a->unk_00;
                            e2[1] = e->unk_02 - a->unk_02;
                            e2[2] = e->unk_04 - a->unk_04;
                            g11 = e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2];
                            g12 = e1[0] * e2[0] + e1[1] * e2[1] + e1[2] * e2[2];
                            g22 = e2[0] * e2[0] + e2[1] * e2[1] + e2[2] * e2[2];
                            det = g11 * g22 - g12 * g12;
                            if (det <= 0.000001f * g11 * g22) {
                                continue;
                            }
                            // x's direction laid in the face's plane, as p e1 + q e2: the texture coordinates' change
                            // along it.
                            p = (g22 * e1[0] - g12 * e2[0]) / det;
                            q = (g11 * e2[0] - g12 * e1[0]) / det;
                            ds += p * (b->unk_08 - a->unk_08) + q * (e->unk_08 - a->unk_08);
                            dt += p * (b->unk_0A - a->unk_0A) + q * (e->unk_0A - a->unk_0A);
                            faces++;
                        }
                        rate_s[moving] = faces > 0 ? ds / faces : 0.0f;
                        rate_t[moving] = faces > 0 ? dt / faces : 0.0f;
                    }
                    moving++;
                }
            }
            for (m = 0; m < moving; m++) {
                unk2C0C0StructE0* v = &buffer[moved[m]];
                s32 s = v->unk_08 - (s32)(rate_s[m] * LEDGE_REACH);
                s32 t = v->unk_0A - (s32)(rate_t[m] * LEDGE_REACH);

                v->unk_00 -= LEDGE_REACH;
                if (s >= -0x8000 && s <= 0x7FFF && t >= -0x8000 && t <= 0x7FFF) {
                    v->unk_08 = s;
                    v->unk_0A = t;
                }
            }
        }
    }
}

void widescreen_coin_block_stage(omObjData* stage) {
    stage_corners_moved(D_800F2B7C[stage->model[0]].unk_6C, coin_block_corners, ARRAY_COUNT(coin_block_corners));
}

// Coin Block Bash (overlay 0x15) stands on the same stage as Blitz, the same walls and lower ground in the world, so
// it showed the same black past them at 16:9. Its file (0x270000) is another one, though: its VTX1's scale is 0.88175
// and its root node moves it by (-219.2, 413.3, -204.9), so the game keeps the corners as round(VTX1 x 0.88175), not
// Blitz's numbers, and in an order of its own. So find each quad by its four corners (in any order, a unit either way)
// among the vertices the model's lists draw from, and carry its outer corners out, with texture coordinates carried
// on from the quad's own: in the world the walls from y -500 up to 4000, the left wall on to z 6000, and the back
// wall and the lower ground on to x 2700, so 32:9 shows none of their ends. At 21:9 and 32:9 the left wall, carried
// on toward the camera, was cut along Bash's near plane as well, which near_plane.c holds in. Once moved, a
// quad's corners no longer match, so a second run changes nothing. us.toml calls this from the stage's setup
// (func_800FDCF8_CoinBlockBash) once it has loaded the stage into model[0].
typedef struct {
    // The plane's two axes the texture runs along (0 x, 1 y, 2 z).
    u8 u;
    u8 v;
    s16 from[4][3];
    s16 to[4][3];
} StageQuad;

static const StageQuad coin_block_bash_quads[] = {
    // The left wall, x -340 (-560 in the world), on toward the camera and up and down.
    { 2, 1,
      { { -340, 851, -344 }, { -340, 851, 893 }, { -340, -417, 893 }, { -340, -417, -344 } },
      { { -340, 3587, -344 }, { -340, 3587, 6205 }, { -340, -913, 6205 }, { -340, -913, -344 } } },
    // The back wall, z -344 (-549 in the world), on to the right and up and down.
    { 0, 1,
      { { 900, 851, -344 }, { -340, 851, -344 }, { -340, -417, -344 }, { 900, -417, -344 } },
      { { 2919, 3587, -344 }, { -340, 3587, -344 }, { -340, -913, -344 }, { 2919, -913, -344 } } },
    // The lower ground right of the field, y -742 (-328 in the world), on to the right.
    { 0, 2,
      { { 1119, -741, 955 }, { 1410, -742, 955 }, { 1411, -742, -365 }, { 1119, -742, -368 } },
      { { 1119, -741, 955 }, { 2919, -742, 955 }, { 2919, -742, -365 }, { 1119, -742, -368 } } },
};

// Whether the vertex is at the corner, a unit either way.
static s32 stage_corner_at(const unk2C0C0StructE0* v, const s16* corner) {
    s32 d0 = v->unk_00 - corner[0];
    s32 d1 = v->unk_02 - corner[1];
    s32 d2 = v->unk_04 - corner[2];

    return d0 >= -1 && d0 <= 1 && d1 >= -1 && d1 <= 1 && d2 >= -1 && d2 <= 1;
}

static s16 stage_s16(f32 x) {
    x = x < 0.0f ? x - 0.5f : x + 0.5f;
    return x < -32768.0f ? -32768 : x > 32767.0f ? 32767 : (s16)x;
}

// The quad's corners at buffer[0..3], the one at each of its corners in which[], if they are there.
static s32 stage_quad_at(const unk2C0C0StructE0* buffer, const StageQuad* quad, s32 which[4]) {
    s32 used = 0;
    s32 k;
    s32 n;

    for (k = 0; k < 4; k++) {
        for (n = 0; n < 4; n++) {
            if (!(used & (1 << n)) && stage_corner_at(&buffer[n], quad->from[k])) {
                break;
            }
        }
        if (n == 4) {
            return 0;
        }
        used |= 1 << n;
        which[k] = n;
    }
    return 1;
}

static void stage_quad_moved(unk2C0C0StructE0* buffer, const StageQuad* quad, const s32 which[4]) {
    f32 p[3][2];
    f32 st[3][2];
    f32 det;
    s32 k;
    s32 n;

    // The texture's s and t as s = a u + b v + c over the quad's plane, from three of its corners.
    for (k = 0; k < 3; k++) {
        const unk2C0C0StructE0* v = &buffer[which[k]];
        const s16 at[3] = { v->unk_00, v->unk_02, v->unk_04 };

        p[k][0] = at[quad->u];
        p[k][1] = at[quad->v];
        st[k][0] = v->unk_08;
        st[k][1] = v->unk_0A;
    }
    det = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
    if (det == 0.0f) {
        return;
    }
    for (k = 0; k < 4; k++) {
        unk2C0C0StructE0* v = &buffer[which[k]];
        f32 du = quad->to[k][quad->u] - p[0][0];
        f32 dv = quad->to[k][quad->v] - p[0][1];
        // (du, dv) in the corners' frame: du = x (p1 - p0).u + y (p2 - p0).u, and the same for v.
        f32 x = (du * (p[2][1] - p[0][1]) - dv * (p[2][0] - p[0][0])) / det;
        f32 y = (dv * (p[1][0] - p[0][0]) - du * (p[1][1] - p[0][1])) / det;
        f32 s[2];

        for (n = 0; n < 2; n++) {
            s[n] = st[0][n] + x * (st[1][n] - st[0][n]) + y * (st[2][n] - st[0][n]);
        }
        v->unk_00 = quad->to[k][0];
        v->unk_02 = quad->to[k][1];
        v->unk_04 = quad->to[k][2];
        v->unk_08 = stage_s16(s[0]);
        v->unk_0A = stage_s16(s[1]);
    }
}

void widescreen_coin_block_bash_stage(omObjData* stage) {
    unk2C0C0StructC0* data = D_800F2B7C[stage->model[0]].unk_6C;
    s32 count;
    s32 i;
    s32 j;
    s32 k;
    s32 w;
    u32 q;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    count = skate_lava_vertices(data);
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (q = 0; q < ARRAY_COUNT(coin_block_bash_quads); q++) {
            for (w = 0; w + 4 <= count; w++) {
                s32 which[4];

                if (stage_quad_at(&buffer[w], &coin_block_bash_quads[q], which)) {
                    for (k = 0; k < 4; k++) {
                        which[k] += w;
                    }
                    stage_quad_moved(buffer, &coin_block_bash_quads[q], which);
                    break;
                }
            }
        }
    }
}

// The stages that end short of a wide window's sides and go on past there in copies of themselves, by their overlay
// and the file their model is loaded from (LoadFormFile or func_800174C0, whose start and end us.toml hooks:
// widescreen_form_file, then widescreen_form_loaded with the model made). As the stone tower's (widescreen_tower), a
// copy is the model's own form copied (func_80023FC8), its vertices and textures shared. A row's copy is one of two:
// - x 0: two tiles, the model laid again either side of itself, a model's width away (its vertices' x extent, by its
//   scale), at its size. Memory Match's field and Pipe Maze's brick wall have props on them that a stretched copy would
//   stretch; side by side, the field, its trees and the wall's lamps go on as they are. Bombs Away's sea is one the
//   minigame moves: every other point of its 8 by 5 squares goes some 40 up and down in waves, all but its rim. Side by
//   side the still rims meet, in the same water (a square is one whole picture of it).
//   Shy Guy Says' sea is the same model, moved the same way.
// - otherwise: one wider copy laid behind it, scaled about the model's origin x times in x and z times in z and lowered
//   by `below`: where both are seen the game's model is in front, a wall's copy behind the wall and a floor's under
//   the floor, so the game's model is drawn as before and the copy only past its edges, a wall or a floor going on
//   in the same stones, tiles or sand, larger by the scale. z is more than 1 where the end is also at the stage's near
//   or far edge: Desert Dash's far ground.
// Bombs Away's sea has both. Seen through one sheet of it the background is green and streaked; a wider one under it
// makes it the deeper, calmer blue it was up to v0.2.141, which is the look to keep (trinity#1003). But that sheet's
// waves are at other places, so it rises through the game's sea all over the picture, at 4:3 too, and drawn in its
// turn it was a second water line across the Blooper and the players in the sea (trinity#1004). So it is `first`: drawn
// before every other part of a model (FORM_DRAWN_FIRST), it colours the background alone, as the water leaves no depth,
// and the Blooper and the players are drawn over it, in the game's own one sheet of water.
// Only a stage: a copy kept with a model the game moves (Bombs Away's Blooper, 0x350008) is drawn wide about it.
// The game never moves these stages, but each copy is kept with its model each frame anyway
// (widescreen_stage_copies_placed, from func_8001D658): its place, turn and scale, and whether the game hides it. A
// window no wider than 4:3 sees none of a copy, so the copies are made whatever the window's width, as the window can
// be widened while the minigame plays. Each takes one of the game's 128 forms.
typedef struct {
    u8 overlay;
    u32 file;
    f32 x;
    f32 z;
    f32 below;
    u8 first;
} StageCopy;

static const StageCopy stage_copies[] = {
    { 0x00, 0x120000, 0.0f, 1.0f, 0.0f },  // Memory Match
    { 0x09, 0x1B0000, 0.0f, 1.0f, 0.0f },  // Pipe Maze
    { 0x22, 0x350001, 0.0f, 1.0f, 0.0f },  // Bombs Away
    { 0x22, 0x350001, 3.0f, 1.0f, 4.0f, TRUE },
    { 0x28, 0x350001, 0.0f, 1.0f, 0.0f },  // Shy Guy Says
    { 0x27, 0x3B0000, 3.0f, 3.0f, 4.0f },  // Desert Dash
};

#define STAGE_COPIES_MOST 16
#define FORM_HIDDEN 4
// A form whose parts are drawn before all others of their layer. The game has no use for this bit of a form's flags; the
// hook in func_8002D2CC (us.toml) reads it.
#define FORM_DRAWN_FIRST 0x40000000

// The copies made in the overlay playing: each one's model, its copy and its row.
static struct {
    s16 model;
    s16 copy;
    // A tile's way from its model, the model's width before its scale left (negative) or right, and 0 for a wider copy.
    f32 step;
    // Whether it is the model's mirror image, its scale across below 0.
    s32 mirrored;
    const StageCopy* row;
} stage_copies_made[STAGE_COPIES_MOST];
static s32 stage_copies_count = 0;

// The file the model being loaded comes from, as the loader starts.
static u32 form_file = 0;

// Treasure Divers' sea floor (overlay 0x04): the sand (0x160000), the coral (0x160001 and 0x160002), the rocks the
// chests stand on (0x160003 and 0x160004) and the weeds (0x160006 and 0x160007), all placed about x 0 and scaled 2. The
// sand ends in a cut at x -847 and one at 851, past 4:3's sides but short of a wider window's: at its back a 16:9
// window shows out to about 1400. So as each piece loads, a mirrored copy of it is laid past either cut, turned over
// about the cut itself: the sand meets its copy at its own edge, at the same height and in the same place of its
// texture, and the rocks, the coral and the weeds go on past it at their own sizes. Past those copies the sand alone
// goes on in a second pair, not mirrored, each meeting the first pair's far edge, to x -4243 and 4247: a 32:9 window
// shows out to about 2850 at the sand's back. The water's box (0x160005) is carried out by stage_edges, and the boat
// (0x160008) is the one boat.
// A mirrored copy shows the camera its faces' backs, which a piece's materials leave out (MATERIAL_CULL_BACK), so that
// is taken off them: a piece's own backs are behind its fronts, so it draws as before.
#define DIVERS_FLOOR_SAND 0x160000
#define DIVERS_FLOOR_LEFT 847
#define DIVERS_FLOOR_RIGHT 851
#define MATERIAL_CULL_BACK 0x2000

static const u32 divers_floor_files[] = {
    DIVERS_FLOOR_SAND, 0x160001, 0x160002, 0x160003, 0x160004, 0x160006, 0x160007,
};

static const StageCopy divers_floor_row = { 0x04, 0, 0.0f, 1.0f, 0.0f };

// The right arch (0x160004) stands with one point of its right foot, (228, 32, 194) in the model, 18 in front of the
// water's sheet at z 0, so that tip was drawn without the water over it: a hard-edged dark patch, which 4:3's side cut
// off and a wider window shows. The point is set back behind the sheet (its z 178: about 13 behind), the faces round it
// with it.
#define DIVERS_ARCH 0x160004
#define DIVERS_ARCH_TIP_BACK 178

static void divers_arch_tip_set_back(unk2C0C0StructC0* data) {
    s32 count = model_vertices(data, SKATE_LAVA_LIST_LONGEST);
    s32 i;
    s32 v;

    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        for (v = 0; buffer != NULL && v < count; v++) {
            if (buffer[v].unk_00 == 228 && buffer[v].unk_02 == 32 && buffer[v].unk_04 == 194) {
                buffer[v].unk_04 = DIVERS_ARCH_TIP_BACK;
            }
        }
    }
}

static void divers_floor_copied(s16 model) {
    unk2C0C0StructC0* data = D_800F2B7C[model].unk_6C;
    s32 floor_width = 2 * (DIVERS_FLOOR_LEFT + DIVERS_FLOOR_RIGHT);
    s32 i;

    for (i = 0; i < ARRAY_COUNT(divers_floor_files) && divers_floor_files[i] != form_file; i++) {
    }
    if (i == ARRAY_COUNT(divers_floor_files) || data == NULL) {
        return;
    }
    if (form_file == DIVERS_ARCH) {
        divers_arch_tip_set_back(data);
    }
    for (i = 0; i < data->unk_6A; i++) {
        data->unk_80[i].unk_14 &= ~MATERIAL_CULL_BACK;
    }
    for (i = 0; i < (form_file == DIVERS_FLOOR_SAND ? 4 : 2); i++) {
        s32 left = (i & 1) == 0;
        s16 copy;

        if (stage_copies_count >= STAGE_COPIES_MOST) {
            return;
        }
        copy = func_80023FC8(model);
        if (copy < 0) {
            return;
        }
        stage_copies_made[stage_copies_count].model = model;
        stage_copies_made[stage_copies_count].copy = copy;
        stage_copies_made[stage_copies_count].step =
            i < 2 ? (left ? -2 * DIVERS_FLOOR_LEFT : 2 * DIVERS_FLOOR_RIGHT) : (left ? -floor_width : floor_width);
        stage_copies_made[stage_copies_count].mirrored = i < 2;
        stage_copies_made[stage_copies_count].row = &divers_floor_row;
        stage_copies_count++;
    }
}

// Deep Sea Divers' back wall (overlay 0x30), the purple rock behind the ledges: a picture 160 columns wide laid on
// quads, not a model from a file (so not in stage_copies, which widescreen_form_loaded fills), 20 rows of 4 from x
// -1900 to 1900 at z -2000, the form scaled 2. In a window wider than about 2.1 it stood short of the sides in straight
// cuts. Once the minigame has made it, a mirrored copy is laid against either side, the picture's width away: the wall
// goes on to the sides in its own rock at its own size, meeting each copy at its own edge, so the shading is alike on
// both sides of the join (the picture is lighter at its left end than at its right, and a copy not mirrored met it in a
// step of light and dark). A mirrored copy (its scale across below 0) shows the camera its faces' backs, which the
// wall's list leaves out (G_CULL_BACK), so that is taken off the list (divers_back_cull_lifted): the camera sees the
// wall only from the front, so the wall itself draws as before.
#define DIVERS_BACK_HALF 1900
#define DIVERS_BACK_Z -2000
#define DIVERS_BACK_LIST_LONGEST 512
#define CMD_GEOMETRYMODE_DIVERS 0xD9u
#define GEOMETRY_CULL_BACK 0x400u

static const StageCopy divers_back_row = { 0x30, 0, 0.0f, 1.0f, 0.0f };
static s32 divers_back_copied = FALSE;

static void stage_copies_forgotten(void) {
    stage_copies_count = 0;
    divers_back_copied = FALSE;
    slot_curtains_forgotten();
    bandstand_curtains_forgotten();
}

// Whether the form is the Divers' back wall: its first list's first vertices a row of 5 from x -1900 to 1900 at
// z -2000.
static s32 divers_back_is(unk_ovl_2D_struct* form) {
    unk2C0C0StructC0* data = form->unk_6C;
    u32* list;
    s32 c;

    if (((u32)data >> 24) != 0x80 || ((u32)data->unk_00 >> 24) != 0x80) {
        return FALSE;
    }
    list = (u32*)data->unk_00[0];
    if (((u32)list >> 24) != 0x80) {
        return FALSE;
    }
    for (c = 0; c < SKATE_LAVA_LIST_LONGEST && (list[c * 2] >> 24) != CMD_ENDDL_SKATE; c++) {
        if ((list[c * 2] >> 24) == CMD_VTX_SKATE) {
            u32 at = list[c * 2 + 1];
            unk2C0C0StructE0* v = (unk2C0C0StructE0*)at;

            if ((at >> 24) != 0x80 || ((list[c * 2] >> 12) & 0xFF) != 5) {
                return FALSE;
            }
            return v[0].unk_00 == -DIVERS_BACK_HALF && v[4].unk_00 == DIVERS_BACK_HALF &&
                   v[0].unk_04 == DIVERS_BACK_Z && v[4].unk_04 == DIVERS_BACK_Z;
        }
    }
    return FALSE;
}

// The wall's list drawing its faces from behind as well as in front.
static void divers_back_cull_lifted(unk_ovl_2D_struct* form) {
    u32* list = (u32*)form->unk_6C->unk_00[0];
    s32 c;

    for (c = 0; c < DIVERS_BACK_LIST_LONGEST && (list[c * 2] >> 24) != CMD_ENDDL_SKATE; c++) {
        if ((list[c * 2] >> 24) == CMD_GEOMETRYMODE_DIVERS) {
            list[c * 2 + 1] &= ~GEOMETRY_CULL_BACK;
        }
    }
}

// Each frame until it is found: the back wall's two copies, kept with it from then on as stage_copies' are.
static void divers_back_copies_made(void) {
    s16 m;
    s32 side;

    for (m = 0; m < 128; m++) {
        if (!divers_back_is(&D_800F2B7C[m])) {
            continue;
        }
        divers_back_copied = TRUE;
        divers_back_cull_lifted(&D_800F2B7C[m]);
        for (side = -1; side <= 1; side += 2) {
            s16 copy;

            if (stage_copies_count >= STAGE_COPIES_MOST) {
                return;
            }
            copy = func_80023FC8(m);
            if (copy < 0) {
                return;
            }
            stage_copies_made[stage_copies_count].model = m;
            stage_copies_made[stage_copies_count].copy = copy;
            stage_copies_made[stage_copies_count].step = side * 2.0f * DIVERS_BACK_HALF;
            stage_copies_made[stage_copies_count].mirrored = TRUE;
            stage_copies_made[stage_copies_count].row = &divers_back_row;
            stage_copies_count++;
        }
        return;
    }
}

// Slot Machine's curtains (overlay 0x02): a drape either side of the stage, a form at x 500 and one at -500 turned about
// y by 180 (the left), both at z 300, 160 vertices each, which the game animates in three buffers of their own, one
// written each frame in turn. Closed, a drape's vertices run from x -546 to -44 about its form: from past the stage's
// middle out to 456 either side. The game parts them over about 1.3 seconds to x -176 to 2, each gathered at the
// stage's side, its outer edge at 502, as wide as the picture was held (1.45: black bars beside the curtains at 16:9).
// Now each drape goes on outward in copies of itself (its form copied, its vertices shared, so each copy opens and
// closes with it), laid end to end a drape's width apart, overlapping by SLOT_CURTAIN_OVERLAP and each a little further
// behind (so where two overlap the nearer is in front, with no line of black between them as they part); and the
// drapes and their copies move outward as they part, by as much of the way as they have parted, until open their outer
// edge is at the window's side (the window's shape over 1.45, times 502) rather than 1.45's. Closed, the curtains fill
// the window; open, they stand at its sides. The game never moves the drapes; one it puts elsewhere is moved from there.
#define SLOT_CURTAIN_X 500.0f
#define SLOT_CURTAIN_Z 300.0f
#define SLOT_CURTAIN_VERTICES 160
#define SLOT_CURTAIN_CLOSED_IN -546.0f
#define SLOT_CURTAIN_OPEN_IN -176.0f
#define SLOT_CURTAIN_OPEN_OUT 502.0f
#define SLOT_CURTAIN_WIDEST 1.45f
#define SLOT_CURTAIN_COPIES 3
#define SLOT_CURTAIN_OVERLAP 8.0f
#define SLOT_CURTAIN_BEHIND 4.0f

// The drapes' forms, left and right, -1 until found; each one's x where the game put it, and where it was last moved.
static s16 slot_curtains[2] = { -1, -1 };
static f32 slot_curtain_home[2];
static f32 slot_curtain_moved[2];
static s16 slot_curtain_copies[2][SLOT_CURTAIN_COPIES];

// The room behind the machine (file 0x140001: the floor, and a curtain down either side), drawn live (us.toml's patches
// at func_800F99E0_SlotMachine). Its side curtains, seven pleats from z -935 to -500 at x 845 to 898 either way, end
// where the drapes in front hid it at 4:3; in a wider window the end showed, floor and black past it. So there two
// copies of the room carry them on toward the camera, the first a curtain's length on and the second to just behind the
// drapes, which covers up to about 2.6. In a window wider than SLOT_ROOM_WIDER a third, where the second is and drawn
// SLOT_ROOM_OUT times as wide, stands its curtains further out, from about 2.3 to 3.7: past them the wall behind the
// room showed as a blue strip beside the drapes. The copies are SLOT_ROOM_BELOW lower, so that their floors, and the
// light laid on them, are under the room's own.
#define SLOT_ROOM_FILE 0x140001
#define SLOT_ROOM_COPIES 3
#define SLOT_ROOM_BELOW 10.0f
#define SLOT_ROOM_WIDER 2.5f
#define SLOT_ROOM_OUT 1.45f

static s16 slot_room = -1;
static s16 slot_room_copies[SLOT_ROOM_COPIES];

static void slot_curtains_forgotten(void) {
    slot_curtains[0] = -1;
    slot_curtains[1] = -1;
    slot_room = -1;
}

static void slot_room_kept(s16 model) {
    s32 i;

    slot_room = model;
    for (i = 0; i < SLOT_ROOM_COPIES; i++) {
        slot_room_copies[i] = func_80023FC8(model);
    }
}

static void slot_room_placed(void) {
    static const f32 nearer[SLOT_ROOM_COPIES] = { 435.0f, 760.0f, 760.0f };
    static const f32 from[SLOT_ROOM_COPIES] = { 4.0f / 3.0f + 0.01f, 4.0f / 3.0f + 0.01f, SLOT_ROOM_WIDER };
    unk_ovl_2D_struct* room;
    s32 i;

    if (slot_room < 0) {
        return;
    }
    room = &D_800F2B7C[slot_room];
    for (i = 0; i < SLOT_ROOM_COPIES; i++) {
        unk_ovl_2D_struct* copy;
        s32 wide = play_aspect_ratio() > from[i];

        if (slot_room_copies[i] < 0) {
            continue;
        }
        copy = &D_800F2B7C[slot_room_copies[i]];
        if (copy->unk_6C == NULL) {
            continue;
        }
        copy->unk_20 = (copy->unk_20 & ~FORM_HIDDEN) |
                       (wide && room->unk_6C != NULL ? room->unk_20 & FORM_HIDDEN : FORM_HIDDEN);
        copy->unk_24 = room->unk_24;
        copy->unk_28 = room->unk_28 - SLOT_ROOM_BELOW * (i == 2 ? 2.0f : 1.0f);
        copy->unk_2C = room->unk_2C + nearer[i];
        copy->unk_3C = room->unk_3C * (i == 2 ? SLOT_ROOM_OUT : 1.0f);
    }
}

// The drape's vertices' lowest and highest x, as the average of its three buffers': the one drawn is one of them, at
// most a frame of the parting from that.
static s32 slot_curtain_pose(unk2C0C0StructC0* data, f32* in, f32* out) {
    f32 lo = 0.0f;
    f32 hi = 0.0f;
    s32 buffers = 0;
    s32 b;
    s32 v;

    for (b = 0; b < 3; b++) {
        unk2C0C0StructE0* buffer = data->unk_08[b];
        s32 low = 0x7FFF;
        s32 high = -0x8000;

        if (((u32)buffer >> 24) != 0x80) {
            continue;
        }
        for (v = 0; v < SLOT_CURTAIN_VERTICES; v++) {
            low = buffer[v].unk_00 < low ? buffer[v].unk_00 : low;
            high = buffer[v].unk_00 > high ? buffer[v].unk_00 : high;
        }
        lo += (f32)low;
        hi += (f32)high;
        buffers++;
    }
    if (buffers == 0 || hi <= lo) {
        return FALSE;
    }
    *in = lo / buffers;
    *out = hi / buffers;
    return TRUE;
}

// Each frame until both are found: the drapes, and their copies.
static void slot_curtains_found(void) {
    s16 m;
    s32 side;
    s32 j;

    for (m = 0; m < 128; m++) {
        unk_ovl_2D_struct* form = &D_800F2B7C[m];
        unk2C0C0StructC0* data = form->unk_6C;

        if (((u32)data >> 24) != 0x80 || ((u32)data->unk_00 >> 24) != 0x80 || form->unk_2C != SLOT_CURTAIN_Z ||
            (form->unk_24 != SLOT_CURTAIN_X && form->unk_24 != -SLOT_CURTAIN_X) ||
            skate_lava_vertices(data) != SLOT_CURTAIN_VERTICES) {
            continue;
        }
        side = form->unk_24 < 0.0f ? 0 : 1;
        if (slot_curtains[side] >= 0) {
            continue;
        }
        slot_curtains[side] = m;
        slot_curtain_home[side] = form->unk_24;
        slot_curtain_moved[side] = form->unk_24;
        for (j = 0; j < SLOT_CURTAIN_COPIES; j++) {
            slot_curtain_copies[side][j] = func_80023FC8(m);
        }
    }
}

static void slot_curtains_placed(void) {
    f32 wider = play_aspect_ratio() / SLOT_CURTAIN_WIDEST;
    s32 side;
    s32 j;

    if (slot_curtains[0] < 0 || slot_curtains[1] < 0) {
        slot_curtains_found();
    }
    if (wider < 1.0f) {
        wider = 1.0f;
    }
    for (side = 0; side < 2; side++) {
        unk_ovl_2D_struct* model;
        f32 out = side == 0 ? -1.0f : 1.0f;
        f32 in;
        f32 edge;
        f32 parted;
        f32 step;

        if (slot_curtains[side] < 0) {
            continue;
        }
        model = &D_800F2B7C[slot_curtains[side]];
        if (((u32)model->unk_6C >> 24) != 0x80 || !slot_curtain_pose(model->unk_6C, &in, &edge)) {
            for (j = 0; j < SLOT_CURTAIN_COPIES; j++) {
                if (slot_curtain_copies[side][j] >= 0) {
                    D_800F2B7C[slot_curtain_copies[side][j]].unk_20 |= FORM_HIDDEN;
                }
            }
            continue;
        }
        if (model->unk_24 != slot_curtain_moved[side]) {
            slot_curtain_home[side] = model->unk_24;
        }
        parted = (SLOT_CURTAIN_CLOSED_IN - in) / (SLOT_CURTAIN_CLOSED_IN - SLOT_CURTAIN_OPEN_IN);
        parted = parted < 0.0f ? 0.0f : (parted > 1.0f ? 1.0f : parted);
        model->unk_24 = slot_curtain_home[side] + out * parted * SLOT_CURTAIN_OPEN_OUT * (wider - 1.0f);
        slot_curtain_moved[side] = model->unk_24;
        step = (edge - in) * model->unk_3C - SLOT_CURTAIN_OVERLAP;
        for (j = 0; j < SLOT_CURTAIN_COPIES; j++) {
            unk_ovl_2D_struct* copy;

            if (slot_curtain_copies[side][j] < 0) {
                continue;
            }
            copy = &D_800F2B7C[slot_curtain_copies[side][j]];
            if (copy->unk_6C == NULL) {
                continue;
            }
            copy->unk_20 = (copy->unk_20 & ~FORM_HIDDEN) | (model->unk_20 & FORM_HIDDEN);
            copy->unk_24 = model->unk_24 + out * (j + 1) * step;
            copy->unk_28 = model->unk_28;
            copy->unk_2C = model->unk_2C - (j + 1) * SLOT_CURTAIN_BEHIND;
            copy->unk_30 = model->unk_30;
            copy->unk_34 = model->unk_34;
            copy->unk_38 = model->unk_38;
            copy->unk_3C = model->unk_3C;
            copy->unk_40 = model->unk_40;
            copy->unk_44 = model->unk_44;
        }
    }
}

// Mario Bandstand (overlay 0x26): the stage (file 0x3A0000) is framed by a valance over it, a red curtain either side
// (one form at x -600 and one at 600, a curtain 348 wide) and the drapes that part (at -500 and 500), the game's list
// of forms at 0x800FD2A8 (the s16s at 0, 4, 8 and 12, and the one at 10). Its back wall, floor, front and steps each
// end at x -698 and 698, which the camera, once moved in for play, sees at about 1.55 (the width over the height),
// and once the drapes have opened (their blend at 0x800FD2A0 at 1) and the camera has moved in, the game hides the
// frame (func_800F7C1C's 2), showing it again only as the camera pulls back (its 3): at 4:3 it is past the picture's
// sides then. So at 16:9 there was black at the sides for most of the minigame. Now:
// - the stage's quads that span it whole are carried on to x -1400 and 1400 as it loads (stage_spans_widened), the
//   wall's paint and the floor's planks going on at their size behind the curtains and past them;
// - in a window wider than 4:3, the frame stays drawn while the drapes are open (the game's own showing and hiding is
//   left as it is at 4:3, and while the drapes move);
// - each side curtain has a copy laid outward beside it, a curtain's width on less BANDSTAND_CURTAIN_OVERLAP and a
//   little behind it, kept with it each frame (its place, turn, scale, and whether it is hidden).
// In a 32:9 window the picture is then filled to its sides all through, the intro's closed drapes and the audience
// included, so it is no longer in short_scenes (it was, at 1.55).
#define BANDSTAND_FRAME ((s16*)0x800FD2A8)
#define BANDSTAND_DRAPES_OPEN (*(f32*)0x800FD2A0)
#define BANDSTAND_STAGE_FILE 0x3A0000
#define BANDSTAND_STAGE_EDGE 698
#define BANDSTAND_STAGE_TO 1400
#define BANDSTAND_CURTAIN_WIDTH 348.0f
#define BANDSTAND_CURTAIN_OVERLAP 8.0f
#define BANDSTAND_CURTAIN_BEHIND 4.0f

// The side curtains' copies, left and right, -1 until made.
static s16 bandstand_curtain_copies[2] = { -1, -1 };

static void bandstand_curtains_forgotten(void) {
    bandstand_curtain_copies[0] = -1;
    bandstand_curtain_copies[1] = -1;
}

static s32 bandstand_form(s16 m) {
    return m > 0 && m < 128 && ((u32)D_800F2B7C[m].unk_6C >> 24) == 0x80;
}

static void bandstand_frame_placed(void) {
    static const u8 frame[] = { 0, 2, 4, 5, 6 };
    static const u8 curtains[2] = { 4, 5 };
    s32 wide = play_aspect_ratio() > 4.0f / 3.0f + 0.01f;
    u32 i;

    if (wide && BANDSTAND_DRAPES_OPEN >= 1.0f) {
        for (i = 0; i < ARRAY_COUNT(frame); i++) {
            if (bandstand_form(BANDSTAND_FRAME[frame[i]])) {
                D_800F2B7C[BANDSTAND_FRAME[frame[i]]].unk_20 &= ~FORM_HIDDEN;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        s16 m = BANDSTAND_FRAME[curtains[i]];
        unk_ovl_2D_struct* curtain;
        unk_ovl_2D_struct* copy;
        f32 out;

        if (!bandstand_form(m)) {
            continue;
        }
        if (bandstand_curtain_copies[i] < 0) {
            bandstand_curtain_copies[i] = func_80023FC8(m);
            if (bandstand_curtain_copies[i] < 0) {
                continue;
            }
        }
        curtain = &D_800F2B7C[m];
        copy = &D_800F2B7C[bandstand_curtain_copies[i]];
        if (copy->unk_6C == NULL) {
            continue;
        }
        out = curtain->unk_24 < 0.0f ? -1.0f : 1.0f;
        copy->unk_20 = (copy->unk_20 & ~FORM_HIDDEN) | (wide ? curtain->unk_20 & FORM_HIDDEN : FORM_HIDDEN);
        copy->unk_24 = curtain->unk_24 + out * (BANDSTAND_CURTAIN_WIDTH * curtain->unk_3C - BANDSTAND_CURTAIN_OVERLAP);
        copy->unk_28 = curtain->unk_28;
        copy->unk_2C = curtain->unk_2C - BANDSTAND_CURTAIN_BEHIND;
        copy->unk_30 = curtain->unk_30;
        copy->unk_34 = curtain->unk_34;
        copy->unk_38 = curtain->unk_38;
        copy->unk_3C = curtain->unk_3C;
        copy->unk_40 = curtain->unk_40;
        copy->unk_44 = curtain->unk_44;
    }
}

// Slot Machine's spotlight: while it is on, the game dims the stage either side of its beam with two sprites of its
// group at D_800FFA2E_SlotMachine, a column of 2 by 240 texels drawn 122 times as wide (244), the right one from the
// beam's edge to past 4:3's right side (x 203, out to 325), the left one from the beam's other edge to past its left
// (x -41, from -163), which it moves with the beam. Drawn as they are, in a wider window the right one stopped short
// of the window's right side and the left one of a window's left side wider than about 1.9: as the spotlight came on,
// a band of the stage beside it, undimmed, as bright as it was. So while one is drawn (us.toml's hooks at
// func_80068410's start, after the engine's own, and its end, which puts it back), the edge past 4:3's side goes on
// past the window's (as far again as the window reaches past 4:3, to an even pixel), the beam's edge where it was. Its
// width isn't the engine's to see: one as wide as the screen would be drawn as a picture behind the scene, stretched,
// its edge at the beam stretched off it (as the game's last dimming, the whole screen, still is). One reaching past
// neither side, or both, is drawn as before.
extern s16 D_800FFA2E_SlotMachine;

static u8* slot_dark_sprite = NULL;
static s16 slot_dark_x;
static f32 slot_dark_scale;

// Mario Bandstand's cursor, the outlined square that goes over a note on the card as it comes up (its group's id at
// 0x800FD6AE, one sprite of 18 by 18), is parked by func_800FBD8C_MarioBandstand at (340, 199) between notes: just
// past 4:3's right side, which the game counts on to hide it. In a wide window that is inside the picture, and the
// square showed, outlined in cyan, on the curtain left of the stage. While it is parked (wholly past 4:3's right side)
// it is drawn from x -400 instead, past the left side of any window up to 32:9, where the sprite manager drops it, and
// put back after (widescreen_slot_dark_end).
#define BANDSTAND_CURSOR_GROUP (*(s16*)0x800FD6AE)
#define BANDSTAND_CURSOR_AWAY -400

static void bandstand_cursor_parked(u8* sprite) {
    u8* group;
    u8* data;
    u8* frame;
    f32 width;
    s16 x;

    if (mp_aspect_ratio() <= (4.0f / 3.0f) + 0.001f || BANDSTAND_CURSOR_GROUP < 0 || BANDSTAND_CURSOR_GROUP >= 256) {
        return;
    }
    group = D_800EE330[BANDSTAND_CURSOR_GROUP];
    if (group == NULL || *(s16*)(group + 0xA) < 1 || *(u8**)(group + 0xC) != sprite) {
        return;
    }
    data = *(u8**)(sprite + 0x4C);
    if (data == NULL) {
        return;
    }
    frame = *(u8**)data + *(s16*)(sprite + 0x52) * 12;
    width = *(u16*)(frame + 0x4) * *(f32*)(sprite + 0x14);
    x = *(s16*)(sprite + 0x4);
    if (x - width / 2.0f <= 320.0f) {
        return;
    }
    slot_dark_sprite = sprite;
    slot_dark_x = x;
    slot_dark_scale = *(f32*)(sprite + 0x14);
    *(s16*)(sprite + 0x4) = BANDSTAND_CURSOR_AWAY;
}

void widescreen_slot_dark_start(u8* sprite) {
    u8* group;
    u8* data;
    u8* frame;
    f32 width;
    f32 left;
    f32 right;
    s32 beyond;
    s16 x;
    s32 m;

    slot_dark_sprite = NULL;
    if (current_overlay == 0x26) {
        bandstand_cursor_parked(sprite);
        return;
    }
    if (current_overlay != 0x02 || D_800FFA2E_SlotMachine < 0 || D_800FFA2E_SlotMachine >= 256) {
        return;
    }
    group = D_800EE330[D_800FFA2E_SlotMachine];
    if (group == NULL) {
        return;
    }
    for (m = 0; m < 2 && *(u8**)(group + 0xC + m * 4) != sprite; m++) {
    }
    data = *(u8**)(sprite + 0x4C);
    if (m == 2 || data == NULL) {
        return;
    }
    frame = *(u8**)data + *(s16*)(sprite + 0x52) * 12;
    width = *(u16*)(frame + 0x4) * *(f32*)(sprite + 0x14);
    beyond = (s32)(120.0f * mp_aspect_ratio() - 160.0f) + 2;
    beyond = beyond > 320 ? 320 : beyond & ~1;
    if (width <= 0.0f || width >= 320.0f || beyond <= 2) {
        return;
    }
    x = *(s16*)(sprite + 0x4);
    left = x - width / 2.0f;
    right = x + width / 2.0f;
    if (right >= 320.0f && left > 0.0f) {
        x += beyond / 2;
    } else if (left <= 0.0f && right < 320.0f) {
        x -= beyond / 2;
    } else {
        return;
    }
    slot_dark_sprite = sprite;
    slot_dark_x = *(s16*)(sprite + 0x4);
    slot_dark_scale = *(f32*)(sprite + 0x14);
    *(s16*)(sprite + 0x4) = x;
    *(f32*)(sprite + 0x14) = slot_dark_scale * (width + beyond) / width;
}

void widescreen_slot_dark_end(void) {
    if (slot_dark_sprite != NULL) {
        *(s16*)(slot_dark_sprite + 0x4) = slot_dark_x;
        *(f32*)(slot_dark_sprite + 0x14) = slot_dark_scale;
        slot_dark_sprite = NULL;
    }
}

// Slot Machine's two spots that roam the closed curtain before the machine shows, meet on it, and shrink away. The game
// draws each as two things: a hole in a darkness over the whole screen, a sprite of 320 by 240 whose texels (4-bit, one
// of three buffers in turn) func_800F9534_SlotMachine paints each frame, and a pale circle over the hole, a small
// sprite. In a wide window the darkness is stretched over it, as a sprite as wide as the screen is, and the circles
// keep their shape and their place in 4:3's middle: the holes came out oval, and away from their circles the further
// from the middle they were. So the holes are painted narrower and nearer the middle by as much as the stretch widens
// them, and come out round, under their circles, the darkness still out to the window's sides.
//
// The function is the game's but for that, and for painting the holes a texel at a time rather than two, and wiping the
// buffer whole rather than the squares the last two holes were in, which move when the window's shape does. At 4:3 a
// hole of full size is the game's to the texel.
#define SLOT_HOLE_RADIUS 38
extern u8 D_800FE130_SlotMachine[];  // the hole: 76 by 76 texels of 4 bits, 0 where the darkness is clear
extern s32 D_800FECC4_SlotMachine;   // not painted yet
extern u8* D_800FFA18_SlotMachine;   // the sprite's own texels, put back when the minigame ends
extern s32 D_800FFA24_SlotMachine;   // the buffer to paint
extern u8* D_800FFA54_SlotMachine[]; // the three buffers
u8* func_800675F4(s16 group, s16 member);

static void slot_hole_paint(u8* texels, s32 width, s32 height, s32 x, s32 y, f32 scale, f32 squash) {
    s32 size = (s32)(2 * SLOT_HOLE_RADIUS * scale);
    s32 top = y - (s32)(SLOT_HOLE_RADIUS * scale);
    f32 across = scale * squash;
    f32 middle = (squash < 1.0f) ? width / 2 + (x - width / 2) * squash : (f32)(x & ~1);
    s32 left = (s32)(middle - SLOT_HOLE_RADIUS * across);
    s32 right = (s32)(middle + SLOT_HOLE_RADIUS * across) + 1;
    s32 row;
    s32 column;

    left = left < 0 ? 0 : left;
    right = right > width ? width : right;
    for (row = 0; row < size; row++) {
        u8* line = texels + (top + row) * width / 2;
        u8* mask = D_800FE130_SlotMachine + (s32)(row / scale) * SLOT_HOLE_RADIUS;

        if (top + row < 0 || top + row >= height) {
            continue;
        }
        for (column = left; column < right; column++) {
            f32 from = (column + 0.5f - middle) / across + SLOT_HOLE_RADIUS;
            s32 at = (s32)from;
            s32 dark;

            if (from < 0.0f || at >= 2 * SLOT_HOLE_RADIUS) {
                continue;
            }
            dark = (at & 1) ? mask[at / 2] & 0xF : mask[at / 2] >> 4;
            line[column / 2] &= (column & 1) ? 0xF0 | dark : (dark << 4) | 0xF;
        }
    }
}

RECOMP_PATCH void func_800F9534_SlotMachine(s16 group, s32 radius, s32 x1, s32 y1, s32 x2, s32 y2, f32 scale) {
    u8* sprite = func_800675F4(group, 0);
    u8* frame = **(u8***)(sprite + 0x4C) + *(s16*)(sprite + 0x52) * 12;
    u8* texels = D_800FFA54_SlotMachine[D_800FFA24_SlotMachine];
    s32 width = *(u16*)(frame + 0x4);
    s32 height = *(u16*)(frame + 0x6);
    f32 squash = (4.0f / 3.0f) / mp_aspect_ratio();
    s32 i;

    if (D_800FECC4_SlotMachine) {
        D_800FFA18_SlotMachine = *(u8**)frame;
        D_800FECC4_SlotMachine = FALSE;
    }
    for (i = 0; i < width * height / 2; i++) {
        texels[i] = 0xFF;
    }
    *(u8**)frame = texels;

    // The scale goes on down past 0 as the spots go.
    if (scale > 0.0f) {
        slot_hole_paint(texels, width, height, x1, y1, scale, squash);
        slot_hole_paint(texels, width, height, x2, y2, scale, squash);
    }
}

void widescreen_form_file(u32 file) {
    form_file = file;
}

// The model's width in x, from its lowest vertex x to its highest, before its scale.
static f32 stage_width(unk2C0C0StructC0* data) {
    unk2C0C0StructE0* buffer;
    s32 count;
    s32 lo = 0x7FFF;
    s32 hi = -0x8000;
    s32 v;

    if (data == NULL || data->unk_00 == NULL) {
        return 0.0f;
    }
    buffer = data->unk_04 != NULL ? data->unk_04 : data->unk_08[0];
    if (buffer == NULL) {
        return 0.0f;
    }
    count = skate_lava_vertices(data);
    for (v = 0; v < count; v++) {
        lo = buffer[v].unk_00 < lo ? buffer[v].unk_00 : lo;
        hi = buffer[v].unk_00 > hi ? buffer[v].unk_00 : hi;
    }
    return hi > lo ? (f32)(hi - lo) : 0.0f;
}

// Ghost Guess's cave (overlay 0x0A, file 0x1C0001) is a rock wall in a half ring behind the floor, 723 tall, from
// x 805 round to x -805, where it ends level with the floor's middle (z 0), and the floor from there on to z 826 toward
// the camera; past those, the frame's clear. Key-pa-Way's hall (overlay 0x2C, file 0x400012) is a carpet between two
// walls 1250 tall along x -700 and 700, from z -1200 to 1000, seen from above and behind. 4:3 shows none of that, so the
// minigames were held at 4:3; a wider picture showed black past the cave wall's ends and beside the hall walls' near
// ends. A copy of either would show its own end or a second hall beside the first, and a wider one would stretch the
// rocks and the torches, so instead the model's own corners move, as Coin Block Blitz's do: the cave wall's top up to
// 3000, its last stretch at either end carried on toward the camera to z 5000 as a side wall along the floor's edge, and
// the floor on to z 5000 under them, once it is loaded (widescreen_form_loaded); the hall walls on toward the camera to
// z 3200 and up to 1400, each frame (widescreen_stage_copies_placed), as the game writes the hall's corners again after
// it is loaded. Their texture coordinates go on at each quad's own rate, so the rock and the bricks keep their size;
// nothing the players stand on or touch moves, and at 4:3 none of it is on the picture.
static const StageCorner ghost_guess_corners[] = {
    // The wall's tops, up to 3000, the two at its ends carried on along its last stretch to z 5000.
    { 7, { 796, 723, 0 }, { 805, 3000, 5000 }, { 14724, -6413 } },
    { 8, { 700, 723, -393 }, { 700, 3000, -393 }, { 1013, -6381 } },
    { 10, { 398, 723, -732 }, { 398, 3000, -732 }, { -5, -6433 } },
    { 19, { 0, 723, -823 }, { 0, 3000, -823 }, { 1024, -6450 } },
    { 20, { -398, 723, -732 }, { -398, 3000, -732 }, { -4, -6450 } },
    { 30, { -700, 723, -393 }, { -700, 3000, -393 }, { 1020, -6413 } },
    { 31, { -796, 723, 0 }, { -805, 3000, 5000 }, { -12545, -6413 } },
    { 34, { -398, 723, -732 }, { -398, 3000, -732 }, { 2043, -6433 } },
    { 40, { 398, 723, -732 }, { 398, 3000, -732 }, { 2042, -6450 } },
    { 41, { 0, 723, -823 }, { 0, 3000, -823 }, { 1024, -6450 } },
    // The wall's ends at the floor, on to z 5000.
    { 6, { 805, 0, 0 }, { 805, 0, 5000 }, { 14737, 2048 } },
    { 32, { -805, 0, 0 }, { -805, 0, 5000 }, { -12558, 2048 } },
    // The floor's near edge, on to z 5000 and out past the side walls.
    { 24, { 801, 0, 826 }, { 1000, 0, 5000 }, { 4586, -15559 } },
    { 26, { -801, 0, 826 }, { -1000, 0, 5000 }, { -491, -15559 } },
    { 27, { 801, 0, 826 }, { 1000, 0, 5000 }, { 6634, -15559 } },
};

static const StageCorner key_pa_way_corners[] = {
    // The side walls' tops, up to 1400, and their near ends, on toward the camera to z 3200, past the camera's own.
    { 1, { -700, 1250, -1200 }, { -700, 1400, -1200 }, { 3066, -250 } },
    { 2, { -700, 1250, 1000 }, { -700, 1400, 3200 }, { -3064, -250 } },
    { 3, { -700, 0, 1000 }, { -700, 0, 3200 }, { -3064, 2048 } },
    { 8, { 700, 0, 1000 }, { 700, 0, 3200 }, { 6150, 2052 } },
    { 9, { 700, 1250, 1000 }, { 700, 1400, 3200 }, { 6150, -248 } },
    { 10, { 700, 1250, -1200 }, { 700, 1400, -1200 }, { 0, -248 } },
};

// Balloon Burst's room (overlay 0x13, file 0x250000) is a box 1948 wide: a floor at y -399 from x -974 to 974 and
// z -724 to 724, a side wall on each of its sides (x -974 and 974) and a back wall (z -724) up to y 1050, and a step
// down at its near edge; the window and the sky in it are quads of their own, in the back wall's middle. At 4:3 the
// side walls' near ends are at the picture's sides. A wider picture showed past them; a copy three times as wide laid
// behind the room (stage_copies) filled that with a second room's bricks, but left the room's own walls standing at
// 4:3's sides, boxed inside the copy's, and as the winner's camera closed in the copy's back wall and window, 15 behind
// the room's, showed through its back wall in a flickering patch of sky. So instead the room is as many times wider as
// the picture is wider than 4:3, each frame, as the window can be widened while the minigame plays: every corner at x
// -974 or 974 moves out with its side, the side walls with their corners, the floor, the back wall and the step with
// theirs, and so the side walls stand at the picture's sides again (the camera looks along z, from x 0). A corner's
// texture coordinate s goes on at its quad's own rate across x (none for a side wall, whose s runs along z), so the
// bricks and the flagstones keep their size, the textures repeating: the floor's and the step's tiles wrap, and the
// back wall's, which clamped in s at its 4:3 ends (0 and 2048, one copy of its texture) and so smeared its last
// column of texels out across the wider wall, is set to wrap in s too (its t kept). Nothing the players stand on
// or touch moves; the window, the sky and the middle of the back wall stay where they were. The model's buffers all
// hold one copy of these corners (the sky's alone scroll), each written whole each frame from the room as it was
// loaded.
#define BALLOON_BURST_CORNERS 24
#define BALLOON_BURST_SIDE 974
// The back wall's first corner.
#define BALLOON_BURST_BACK 20
static s16 balloon_burst_x[BALLOON_BURST_CORNERS];
static s16 balloon_burst_s[BALLOON_BURST_CORNERS];
// Each corner's s for a unit of x along its quad's edge across the room, 0 for a side wall's.
static f32 balloon_burst_rate[BALLOON_BURST_CORNERS];

static void balloon_burst_room_kept(s16 model) {
    unk2C0C0StructC0* data = D_800F2B7C[model].unk_6C;
    unk2C0C0StructE0* buffer;
    u32* list;
    s32 tile = -1;
    s32 c;
    s32 v;
    s32 w;

    if (data == NULL || data->unk_00 == NULL || skate_lava_vertices(data) < BALLOON_BURST_CORNERS) {
        return;
    }
    buffer = data->unk_04 != NULL ? data->unk_04 : data->unk_08[0];
    // The room as this file has it: the side walls' corners (12 to 19) at x 974 and -974.
    if (buffer == NULL || buffer[12].unk_00 != BALLOON_BURST_SIDE || buffer[16].unk_00 != -BALLOON_BURST_SIDE) {
        return;
    }
    for (v = 0; v < BALLOON_BURST_CORNERS; v++) {
        balloon_burst_x[v] = buffer[v].unk_00;
        balloon_burst_s[v] = buffer[v].unk_08;
        balloon_burst_rate[v] = 0.0f;
        // Its quad's corner across the room from it (the room's quads are its corners in fours), at the same y and z.
        for (w = v & ~3; w < (v & ~3) + 4; w++) {
            if (buffer[w].unk_00 == -buffer[v].unk_00 && buffer[w].unk_00 != 0 && buffer[w].unk_02 == buffer[v].unk_02 &&
                buffer[w].unk_04 == buffer[v].unk_04) {
                balloon_burst_rate[v] =
                    (f32)(buffer[v].unk_08 - buffer[w].unk_08) / (f32)(buffer[v].unk_00 - buffer[w].unk_00);
            }
        }
    }
    // The back wall's tile: the last one set (not the load tile, 7) before the list loads its corners, from 20.
    list = (u32*)data->unk_00[0];
    if (((u32)list >> 24) == 0x80) {
        for (c = 0; c < SKATE_LAVA_LIST_LONGEST && (list[c * 2] >> 24) != CMD_ENDDL_SKATE; c++) {
            u32 w0 = list[c * 2];
            u32 w1 = list[c * 2 + 1];

            if ((w0 >> 24) == CMD_SETTILE_STAGE && ((w1 >> 24) & 7) != 7) {
                tile = c;
            }
            if ((w0 >> 24) == CMD_VTX_SKATE && (w1 & 0xFFFFFF) / sizeof(unk2C0C0StructE0) == BALLOON_BURST_BACK &&
                tile >= 0) {
                list[tile * 2 + 1] &= ~(2u << 8);
                break;
            }
        }
    }
    balloon_burst_room = model;
}

static void balloon_burst_room_widened(void) {
    unk2C0C0StructC0* data = D_800F2B7C[balloon_burst_room].unk_6C;
    f32 wider = play_aspect_ratio() * (3.0f / 4.0f);
    s32 i;
    s32 j;
    s32 v;

    if (data == NULL) {
        return;
    }
    if (wider < 1.0f) {
        wider = 1.0f;
    }
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (v = 0; v < BALLOON_BURST_CORNERS; v++) {
            s32 x = balloon_burst_x[v];
            f32 moved;

            if (x != BALLOON_BURST_SIDE && x != -BALLOON_BURST_SIDE) {
                continue;
            }
            moved = x * (wider - 1.0f);
            buffer[v].unk_00 = (s16)(x * wider + (x > 0 ? 0.5f : -0.5f));
            buffer[v].unk_08 = (s16)(balloon_burst_s[v] + moved * balloon_burst_rate[v] + 0.5f);
        }
    }
}
// Running of the Bulb's hall (overlay 0x2D, file 0x410001) is a floor 796 wide, x -398 to 398, from z -2499 to 2499,
// between a brick wall 798 tall along its left edge and a brick cliff along its right edge dropping 798 to the dark,
// seen from above, behind and right as the camera runs down it toward -z. A wider picture showed black past the wall's
// top, the floor's near edge and the cliff's foot. It was filled by a copy of the hall six times as wide and half as
// deep again laid under it, which showed through where the game's hall doesn't reach: the copy's floor over the wall's
// top at the left, a smear of its stretched floor past the cliff at the right, and the copy's floor, in the hall's own
// lit colours, beating against the floor's from frame to frame (n64hub/mario-party-recomp#442). Instead the hall's own
// corners move, as Ghost Guess's do: the wall, the floor and the cliff carried on toward the camera to z 4000, past the
// camera's own, the wall's near top up to 2400 and the cliff's near foot down to -2400, their far ends kept, so the wall
// and the cliff stand taller only toward the camera and the far wall still meets them as it did; past the cliff is the
// dark it drops into. The floor's t goes ten turns of its tile back (-20480) to stay inside 16 bits at z 4000; its
// corners at z -2499 stay where they are. Texture coordinates go on at each triangle's own rate, so the bricks and the
// tiles keep their size; nothing the players stand on or touch moves, and the 4:3 picture keeps its part of the hall.
// It is done once the hall is loaded and again each frame (widescreen_stage_copies_placed), a corner only where it
// still holds the game's own value.
static const StageCorner running_of_the_bulb_corners[] = {
    // The floor's far corners, t ten turns back, and its near ones on to z 4000.
    { 26, { 398, 0, -2499 }, { 398, 0, -2499 }, { 6144, -20480 } },
    { 27, { -398, 0, -2499 }, { -398, 0, -2499 }, { 0, -20480 } },
    { 28, { -398, 0, 2499 }, { -398, 0, 4000 }, { 0, 19466 } },
    { 86, { -398, 0, 2499 }, { -398, 0, 4000 }, { -4, 19445 } },
    { 87, { 398, 0, 2499 }, { 398, 0, 4000 }, { 6126, 19376 } },
    { 88, { 398, 0, -2499 }, { 398, 0, -2499 }, { 6144, -20480 } },
    // The cliff's near end on to z 4000, its foot there down to -2400.
    { 83, { 398, 0, 2499 }, { 398, 0, 4000 }, { -6118, 4 } },
    { 84, { 398, -798, 2499 }, { 398, -2400, 4000 }, { -6118, 15390 } },
    { 96, { 398, 0, 2499 }, { 398, 0, 4000 }, { -6118, 4 } },
    // The wall's near end on to z 4000, its top there up to 2400.
    { 89, { -398, 0, 2499 }, { -398, 0, 4000 }, { -6140, 5088 } },
    { 92, { -398, 798, 2499 }, { -398, 2400, 4000 }, { -6140, -10214 } },
    { 93, { -398, 0, 2499 }, { -398, 0, 4000 }, { -6140, 5088 } },
};

// Mushroom Village's ground (overlay 0x69, file 0x90019: the lawn, the river's bed and banks, the hedge around them and
// the hillside behind it) ends 2526 to the right and 2984 toward the camera. A 16:9 picture shows a few pixels past it
// at the bottom right, and a wider one the picture's clear colour in the bottom corners, all the way up the right side
// at 32:9, and at the hillside's top left. The mesh's outer corners move out, once it is loaded
// (widescreen_form_loaded), far enough to cover a 4:1 picture. Triangles meet at those corners and their planes aren't
// all the same, so a corner between two goes on along the edge they share, or both would tilt inside the picture: the
// lawn's near left corner out under the hedge, its near middle ones on along the river's bank, and the hillside's up
// its slope. Texture coordinates go on at each triangle's own rate, so the grass keeps its size and lies where it lay;
// two pieces' s goes eight turns of the texture back (-8192, every corner of the piece) to stay inside 16 bits. The
// houses, the paths and all the player walks on stay as they are.
static const StageCorner mushroom_village_corners[] = {
    // The lawn's right edge, x 2526, on to 4726, in each of the pieces that meet there; the first, eight turns back.
    { 0, { 2526, 183, -3434 }, { 4726, 183, -3434 }, { 25806, 7168 } },
    { 1, { -4180, 183, -3434 }, { -4180, 183, -3434 }, { -8192, 7168 } },
    { 2, { -2031, 183, -1814 }, { -2031, 183, -1814 }, { 6, 707 } },
    { 3, { -911, 183, -1653 }, { -911, 183, -1653 }, { 4291, 61 } },
    { 239, { 2526, 183, 2984 }, { 4726, 183, 2984 }, { 14533, 0 } },
    { 244, { 2526, 183, -3434 }, { 4726, 183, -3434 }, { 21720, 10254 } },
    { 249, { 2526, 183, 2984 }, { 4726, 183, 2984 }, { 15560, -8 } },
    { 250, { 2526, 183, -3434 }, { 4726, 183, -3434 }, { 15560, 25592 } },
    { 253, { 2526, 183, -3434 }, { 4726, 183, -3434 }, { 17590, 11252 } },
    // Its near edge, z 2984, on to about 4180: the left corner, the middle, and the top of the river's left bank.
    { 70, { -4180, 183, 2984 }, { -5645, 183, 4179 }, { -5591, -4770 } },
    { 240, { -4180, 183, 2984 }, { -5645, 183, 4179 }, { -5591, -4770 } },
    { 145, { -112, 183, 2984 }, { -58, 190, 4184 }, { 365, -4781 } },
    { 150, { -112, 183, 2984 }, { -58, 190, 4184 }, { 1385, -4784 } },
    { 241, { -112, 183, 2984 }, { -58, 190, 4184 }, { 15721, -4784 } },
    { 84, { 322, 183, 2984 }, { 247, 183, 4184 }, { -6810, 1 } },
    { 146, { 322, 183, 2984 }, { 247, 183, 4184 }, { 1542, -4781 } },
    // The hedge along the back, its right end on with the lawn: its front, then its top, whose two triangles have s at
    // rates a little apart (2.78 and 2.88 a unit), so its near corner takes the middle and the leaves move 4 texels at
    // most.
    { 271, { 2526, 183, -3434 }, { 4726, 183, -3434 }, { 20490, 1024 } },
    { 272, { 2658, 341, -3614 }, { 4858, 341, -3614 }, { 20778, 680 } },
    { 283, { 2658, 341, -3614 }, { 4858, 341, -3614 }, { 26579, 1023 } },
    { 284, { 2785, 419, -3790 }, { 4985, 419, -3790 }, { 26582, -3 } },
    // The hillside: its near left corner up and out, and its right end on past the hedge's, eight turns back.
    { 288, { -5503, 1120, 3929 }, { -6391, 1821, 4563 }, { -1293, -2197 } },
    { 291, { -4615, 419, -3790 }, { -4615, 419, -3790 }, { -7735, 157 } },
    { 292, { 2785, 419, -3790 }, { 4985, 419, -3790 }, { 23919, 157 } },
    { 293, { 3321, 1120, -4521 }, { 6495, 1400, -4813 }, { 28899, 3698 } },
    { 294, { -3591, 1120, -4926 }, { -3591, 1120, -4926 }, { -4362, 4096 } },
};

// Pipe Maze's wall (overlay 0x09, file 0x1B0000) is 3196 wide, x -1598 to 1598, and lies again either side of itself
// in a wide window (stage_copies). Its thin side pipes, quads in front of the wall at z -954 with two pipes drawn on
// each, two quads a side in each of three bands up the wall (y 1152 to 2153, 2952 to 3954 and 4753 to 5750), run
// from x 996 out to 1572 and from -996 out to -1572, 26 short of the wall's edges, so where a copy meets the wall a
// pipe broke off for 52 before going on in the copy (n64hub/mario-party-recomp#438). Their outer ends move out to the
// wall's edges, where the copy's pipes begin: their texture coordinates kept, the pipe a twenty-second longer. At 4:3
// the ends are off the picture.
static const StageCorner pipe_maze_corners[] = {
    { 6, { 1572, 1951, -954 }, { 1598, 1951, -954 }, { 1024, 1024 } },
    { 7, { 1572, 2153, -954 }, { 1598, 2153, -954 }, { 1024, 0 } },
    { 14, { 1572, 1152, -954 }, { 1598, 1152, -954 }, { 1024, 1024 } },
    { 15, { 1572, 1354, -954 }, { 1598, 1354, -954 }, { 1024, 0 } },
    { 18, { -1572, 2153, -954 }, { -1598, 2153, -954 }, { 1017, 0 } },
    { 19, { -1572, 1951, -954 }, { -1598, 1951, -954 }, { 1017, 1024 } },
    { 26, { -1572, 1354, -954 }, { -1598, 1354, -954 }, { 1017, 0 } },
    { 27, { -1572, 1152, -954 }, { -1598, 1152, -954 }, { 1017, 1024 } },
    { 115, { 1572, 3752, -954 }, { 1598, 3752, -954 }, { 1024, 1024 } },
    { 116, { 1572, 3954, -954 }, { 1598, 3954, -954 }, { 1024, 0 } },
    { 123, { 1572, 2952, -954 }, { 1598, 2952, -954 }, { 1024, 1024 } },
    { 124, { 1572, 3150, -954 }, { 1598, 3150, -954 }, { 1024, 0 } },
    { 127, { -1572, 3954, -954 }, { -1598, 3954, -954 }, { 1017, 0 } },
    { 128, { -1572, 3752, -954 }, { -1598, 3752, -954 }, { 1017, 1024 } },
    { 135, { -1572, 3150, -954 }, { -1598, 3150, -954 }, { 1017, 0 } },
    { 136, { -1572, 2952, -954 }, { -1598, 2952, -954 }, { 1017, 1024 } },
    { 161, { 1572, 5552, -954 }, { 1598, 5552, -954 }, { 1024, 1024 } },
    { 162, { 1572, 5750, -954 }, { 1598, 5750, -954 }, { 1024, 0 } },
    { 169, { 1572, 4753, -954 }, { 1598, 4753, -954 }, { 1024, 1024 } },
    { 170, { 1572, 4950, -954 }, { 1598, 4950, -954 }, { 1024, 0 } },
    { 173, { -1572, 5750, -954 }, { -1598, 5750, -954 }, { 1017, 0 } },
    { 174, { -1572, 5552, -954 }, { -1598, 5552, -954 }, { 1017, 1024 } },
    { 181, { -1572, 4950, -954 }, { -1598, 4950, -954 }, { 1017, 0 } },
    { 182, { -1572, 4753, -954 }, { -1598, 4753, -954 }, { 1017, 1024 } },
};

// Tipsy Tourney's paste timer (0x21, the model of 0x340002, under the whole screen's camera looking straight down from
// 180 units at a field of view of 25 degrees, so 4:3's height is 79.8 units across, 120 of them to 4:3's 160 pixels):
// a red line across the middle, in four quads of 4 vertices, and its tube, one quad (36 to 39) from x 32 to 49. At 4:3
// the line ends 4 units (13 of 320 pixels) inside the screen's sides. Its one texture, 64x32, holds two pictures: a
// wavy stream from side to side in its top half, and in its bottom half the line's two ends, the left a rounded tip
// with two loose drops before it, the right the same way round without them. The quads, from the left: the left end (24
// to 27, x -49 to -29), two of the stream (28 to 35, to 10), and the right end (20 to 23, to 32).
//
// Past 4:3, while the clouds behind the views are zoomed out to the window's sides (Zoom to Fill), the left end is moved
// whole towards the window's left side, and the right end and the tube towards its right: 39.9 units more on each side
// for each unit the width over the height is past 4:3 (89 at 32:9), and 2 more, so each ends a little nearer the side
// than at 4:3. The stream between them is drawn anew at its own size (tipsy_stream_laid) in place of the game's two
// quads, which are left no width. Carrying the ends' texture on instead drew the rest of the bottom half again past
// them, drops and tips in the middle of the line, and the top half's edge as a thin line over it
// (n64hub/mario-party-trinity-recomp#1112).
//
// The stream starts at the texture's left and ends at its column 62, as the game's two quads do, and between them
// repeats columns 14 to 52: the stream is at the same height and as thick at both, so no join shows. As many repeats as
// come nearest to its own size, 64 columns to 28.6 units, take up the length: within a tenth of it at 16:9 and wider.
//
// Each frame from the places it was loaded at, so a window widened or narrowed while it plays moves them as far. These
// are the game's memory, so the width is the match's in online play (play_aspect_ratio), and 2D Backgrounds is one of
// the settings a match checks (src/game/netplay.cpp); on Original the scene and its scissor stay 4:3 and the line where
// the game put it.
#define TIPSY_LINE_FILE 0x340002
#define TIPSY_LINE_HALF 39.9f
#define TIPSY_LINE_VERTICES 40
#define TIPSY_RIGHT_FIRST 20  // the right end's 4 vertices
#define TIPSY_LEFT_FIRST 24   // the left end's
#define TIPSY_STREAM_FIRST 28 // the stream's two quads'
#define TIPSY_TUBE_FIRST 36   // the tube's
#define TIPSY_LIST_LONGEST 256
#define TIPSY_PIECES 32

// The stream's columns: its first (half a texel in, so nothing of the texture's other side shows), the two it repeats
// between and its last; and how many of them are a unit at its own size.
#define TIPSY_COLUMN_FIRST 0.5f
#define TIPSY_COLUMN_FROM 14.0f
#define TIPSY_COLUMN_TO 52.0f
#define TIPSY_COLUMN_LAST 62.0f
#define TIPSY_COLUMNS_A_UNIT (64.0f / 28.6f)
// The columns from vertex 24's s to vertex 23's, which s is measured by.
#define TIPSY_COLUMNS_ACROSS 62.5f

// The model, -1 for none, and its line's and tube's x as loaded.
static s16 tipsy_line = -1;
static s16 tipsy_line_loaded[TIPSY_LINE_VERTICES];
// A load of vertices starts at a multiple of 8, and the struct alone asks for only 2.
static unk2C0C0StructE0 tipsy_stream[TIPSY_PIECES][4] __attribute__((aligned(8)));
static Gfx tipsy_stream_list[TIPSY_LIST_LONGEST + TIPSY_PIECES * 2 + 1];

static u32* whack_quad(u32* to, const unk2C0C0StructE0* corners);

static void tipsy_line_forgotten(void) {
    tipsy_line = -1;
}

// The model's list goes on, where it ended, into one that sets the line's texture again and draws the stream's pieces:
// the list's commands before it draws the line's first quad, but for its loads of vertices, its triangles and its test
// of whether they are in view.
static s32 tipsy_stream_listed(unk2C0C0StructC0* data) {
    u32* list = (u32*)data->unk_00[0];
    u32* to = (u32*)tipsy_stream_list;
    s32 length;
    s32 first = -1; // the vertex in the first slot
    s32 line = -1;
    s32 c;
    s32 i;

    if (((u32)list >> 24) != 0x80) {
        return FALSE;
    }
    for (length = 0; length < TIPSY_LIST_LONGEST && (list[length * 2] >> 24) != CMD_ENDDL_SKATE; length++) {
        u32 w0 = list[length * 2];
        u32 op = w0 >> 24;

        if (op == 0xDE || op == 0xDA || op == 0xD8) { // another list, or a matrix: not the model as it is known
            return FALSE;
        }
        if (op == 0x01) { // G_VTX
            first = (s32)((list[length * 2 + 1] & 0xFFFFFF) / sizeof(unk2C0C0StructE0)) -
                    ((s32)((w0 >> 1) & 0x7F) - (s32)((w0 >> 12) & 0xFF));
        } else if (op >= 0x05 && op <= 0x07 && line < 0 && first >= 0) { // G_TRI1, G_TRI2, G_QUAD
            s32 vertex = first + (s32)((w0 >> 16) & 0xFF) / 2;

            if (vertex >= TIPSY_RIGHT_FIRST && vertex < TIPSY_TUBE_FIRST) {
                line = length;
            }
        }
    }
    if (length >= TIPSY_LIST_LONGEST || line < 0) {
        return FALSE;
    }
    for (c = 0; c < line; c++) {
        u32 op = list[c * 2] >> 24;

        if (op != 0x01 && op != 0x03 && !(op >= 0x05 && op <= 0x07)) {
            *to++ = list[c * 2];
            *to++ = list[c * 2 + 1];
        }
    }
    for (i = 0; i < TIPSY_PIECES; i++) {
        to = whack_quad(to, tipsy_stream[i]);
    }
    *to++ = CMD_ENDDL_SKATE << 24;
    *to++ = 0;
    list[length * 2 + 1] = (u32)tipsy_stream_list;
    list[length * 2] = 0xDE010000;
    return TRUE;
}

static void tipsy_line_kept(s16 model) {
    unk2C0C0StructC0* data = D_800F2B7C[model].unk_6C;
    unk2C0C0StructE0* buffer;
    s32 i;

    if (data == NULL || data->unk_00 == NULL || model_vertices(data, SKATE_LAVA_LIST_LONGEST) < TIPSY_LINE_VERTICES) {
        return;
    }
    buffer = data->unk_04 != NULL ? data->unk_04 : data->unk_08[0];
    if (buffer == NULL || buffer[24].unk_00 != -49 || buffer[22].unk_00 != 32 || buffer[TIPSY_TUBE_FIRST].unk_00 != 32 ||
        buffer[23].unk_08 == buffer[24].unk_08) {
        return;
    }
    // No width until tipsy_line_carried gives them one.
    for (i = 0; i < TIPSY_PIECES * 4; i++) {
        tipsy_stream[i / 4][i % 4] = buffer[TIPSY_STREAM_FIRST];
    }
    if (!tipsy_stream_listed(data)) {
        return;
    }
    for (i = TIPSY_RIGHT_FIRST; i < TIPSY_LINE_VERTICES; i++) {
        tipsy_line_loaded[i] = buffer[i].unk_00;
    }
    tipsy_line = model;
}

// The stream's pieces laid from x from to x to, as the game's quads in buffer have it: their heights on the screen and
// in the texture, and their colour. The pieces left over have no width, and with from at to none has.
static void tipsy_stream_laid(const unk2C0C0StructE0* buffer, s32 from, s32 to) {
    const unk2C0C0StructE0* left = &buffer[TIPSY_STREAM_FIRST];      // its far and near corner
    const unk2C0C0StructE0* right = &buffer[TIPSY_STREAM_FIRST + 6]; // its near and far corner
    f32 column_s = (buffer[23].unk_08 - buffer[24].unk_08) / TIPSY_COLUMNS_ACROSS;
    f32 both = (TIPSY_COLUMN_TO - TIPSY_COLUMN_FIRST) + (TIPSY_COLUMN_LAST - TIPSY_COLUMN_FROM);
    f32 repeat = TIPSY_COLUMN_TO - TIPSY_COLUMN_FROM;
    f32 more = ((to - from) * TIPSY_COLUMNS_A_UNIT - both) / repeat;
    s32 repeats = more <= 0.0f ? 0 : (s32)(more + 0.5f);
    f32 unit;
    f32 along = 0.0f;
    s32 pieces;
    s32 i;

    if (repeats > TIPSY_PIECES - 2) {
        repeats = TIPSY_PIECES - 2;
    }
    pieces = to > from ? repeats + 2 : 0;
    unit = (to - from) / (both + repeats * repeat);
    for (i = 0; i < TIPSY_PIECES; i++) {
        unk2C0C0StructE0* v = tipsy_stream[i];
        f32 start = i == 0 ? TIPSY_COLUMN_FIRST : TIPSY_COLUMN_FROM;
        f32 end = i == pieces - 1 ? TIPSY_COLUMN_LAST : TIPSY_COLUMN_TO;
        s32 k;

        // Far and near on the left, near and far on the right, as the game's quads.
        v[0] = left[0];
        v[1] = left[1];
        v[2] = left[1];
        v[3] = left[0];
        if (i >= pieces) {
            for (k = 0; k < 4; k++) {
                v[k].unk_00 = to;
            }
            continue;
        }
        if (i == pieces - 1) {
            v[2].unk_0A = right[0].unk_0A;
            v[3].unk_0A = right[1].unk_0A;
        }
        v[0].unk_00 = v[1].unk_00 = stage_s16(from + along * unit);
        v[0].unk_08 = v[1].unk_08 = stage_s16(start * column_s);
        along += end - start;
        v[2].unk_00 = v[3].unk_00 = i == pieces - 1 ? to : stage_s16(from + along * unit);
        v[2].unk_08 = v[3].unk_08 = stage_s16(end * column_s);
    }
}

static void tipsy_line_carried(void) {
    unk2C0C0StructC0* data = D_800F2B7C[tipsy_line].unk_6C;
    const s16* loaded = tipsy_line_loaded;
    f32 wide = play_aspect_ratio();
    s32 shift = 0;
    s32 laid = FALSE;
    s32 i;
    s32 j;
    s32 k;

    if (data == NULL) {
        return;
    }
    if (recomp_zoom_2d_backgrounds() && wide > 4.0f / 3.0f) {
        shift = (s32)(TIPSY_LINE_HALF * (wide - 4.0f / 3.0f)) + 2;
    }
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            buffer[TIPSY_LEFT_FIRST + k].unk_00 = loaded[TIPSY_LEFT_FIRST + k] - shift;
            buffer[TIPSY_RIGHT_FIRST + k].unk_00 = loaded[TIPSY_RIGHT_FIRST + k] + shift;
            buffer[TIPSY_TUBE_FIRST + k].unk_00 = loaded[TIPSY_TUBE_FIRST + k] + shift;
        }
        for (k = TIPSY_STREAM_FIRST; k < TIPSY_TUBE_FIRST; k++) {
            buffer[k].unk_00 = loaded[shift == 0 ? k : TIPSY_STREAM_FIRST];
        }
        if (!laid) {
            s32 from = loaded[TIPSY_STREAM_FIRST] - shift;

            tipsy_stream_laid(buffer, from, shift == 0 ? from : loaded[TIPSY_RIGHT_FIRST] + shift);
            laid = TRUE;
        }
    }
}

// Pipe Maze's instructions screen (overlay 0x6F) shows the game's chest over two green pipes, and moves it between them.
// The pipes are the row of four the game drops it into, one model (file 0xB000C) with its middle at screen x 10 in
// 4:3's 320 wide and a pipe every 76, at -104, -28, 48 and 124: the two on the left are out of a 4:3 picture, and only
// the other two are the screen's. A wider picture showed them too, one cut off by the window's edge at 16:10 and both
// whole at 21:9. So every vertex left of the model's middle goes to it, which leaves those two no width to draw, and
// the two on the right as they were (its vertices run from x -999 to 999, none between -199 and 199). Its list is 398
// commands long.
#define RULES_PIPES_FILE 0xB000C
#define RULES_PIPES_LIST_LONGEST 512

static void rules_pipes_kept(unk2C0C0StructC0* data) {
    s32 count;
    s32 i;
    s32 j;
    s32 v;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    count = model_vertices(data, RULES_PIPES_LIST_LONGEST);
    for (i = -1; i < ARRAY_COUNT(data->unk_08); i++) {
        unk2C0C0StructE0* buffer = i < 0 ? data->unk_04 : data->unk_08[i];

        if (buffer == NULL) {
            continue;
        }
        for (j = -1; j < i; j++) {
            if ((j < 0 ? data->unk_04 : data->unk_08[j]) == buffer) {
                break;
            }
        }
        if (j < i) {
            continue;
        }
        for (v = 0; v < count; v++) {
            if (buffer[v].unk_00 < 0) {
                buffer[v].unk_00 = 0;
            }
        }
    }
}

// Whack-a-Plant's room (overlay 0x0F, file 0x210000) is a floor between a back wall and two side walls at x -549 and
// 549, each a course of tall bricks (y 0 to 400) and one of small ones over it (to 602) from z -556 to 556, open toward
// the camera. That swings round the room at the start and then stands at (0, 1070, 844), looking down the room, for the
// rest. From there the side walls' tops and near ends are just past a 4:3 picture; a wider one showed them end in a
// slanted cut in each of its corners. Every line of its sight goes down and away from it, so side walls as high as the
// camera and as near reach the sides of a window of any width. The walls' own corners stay where they are: the room is
// lit by its corners' colours, darker toward the back, and a corner moved would light the bricks of a 4:3 picture anew.
// Instead each side wall is given more wall from its edges on, in its own two textures at their own size
// (whack_wall_piece): both courses on past the camera, and three more of the small bricks' over them, each set along
// from the one below so their joints do not stand in line. Each piece starts in the very colour the wall ends in. The
// courses above darken as they go up, fast at first, so the upper corners of a wide picture lie in a soft shadow and
// those of a very wide one, which reach further up, are not much darker. What goes on past the camera fades to black.
// So do the floor, on past the camera and to either side, and the back wall to either side (whack_grounds): the swing at
// the start looks out over the room's open end, and passes through its right wall, which cannot be seen from behind, and
// showed black past the hard edges there. From inside, the side walls hide what is beside them. They are all drawn from
// the end of the room's own list, each time it is loaded.
#define WHACK_ROOM_FILE 0x210000
#define WHACK_LIST_LONGEST 160
#define WHACK_PIECES 10
#define WHACK_WALL 549
#define WHACK_BACK -556
#define WHACK_FRONT 556
#define WHACK_NEAR 1360
#define WHACK_ASIDE 850
#define WHACK_CMD_VTX 0x01u
#define WHACK_CMD_TRI2 0x06u
#define WHACK_CMD_QUAD 0x07u
#define WHACK_CMD_LIST 0xDEu
#define WHACK_CMD_ENDDL 0xDFu

typedef struct {
    s16 far;
    s16 near;
    s16 bottom;
    s16 top;
    // The texture's t at the bottom and at the top, and how far along the wall it is set.
    s16 bottom_t;
    s16 top_t;
    s16 along;
    // The colours' share, of 100, at the bottom and at the top.
    u8 bottom_light;
    u8 top_light;
} WhackPiece;

// The first is in the tall bricks' texture, the others in the small ones'.
static const WhackPiece whack_pieces[WHACK_PIECES] = {
    { WHACK_FRONT, WHACK_NEAR, 0, 400, 2048, 0, 0, 100, 100 },
    { WHACK_FRONT, WHACK_NEAR, 400, 602, 1024, 0, 0, 100, 100 },
    { WHACK_BACK, WHACK_FRONT, 602, 703, 1024, 512, 1152, 100, 45 },
    { WHACK_FRONT, WHACK_NEAR, 602, 703, 1024, 512, 1152, 100, 45 },
    { WHACK_BACK, WHACK_FRONT, 703, 804, 512, 0, 1152, 45, 30 },
    { WHACK_FRONT, WHACK_NEAR, 703, 804, 512, 0, 1152, 45, 30 },
    { WHACK_BACK, WHACK_FRONT, 804, 1006, 1024, 0, 640, 30, 24 },
    { WHACK_FRONT, WHACK_NEAR, 804, 1006, 1024, 0, 640, 30, 24 },
    { WHACK_BACK, WHACK_FRONT, 1006, 1208, 1024, 0, 1792, 24, 20 },
    { WHACK_FRONT, WHACK_NEAR, 1006, 1208, 1024, 0, 1792, 24, 20 },
};

// A corner of a piece of the floor or the back wall: one of the room's own, as it is, or black WHACK_ASIDE to its left
// (-1) or right (1), at WHACK_NEAR (1), or both.
typedef struct {
    u8 corner;
    s8 aside;
    s8 near;
} WhackCorner;

#define WHACK_GROUNDS 9
#define WHACK_FLOORS 5
#define WHACK_BACK_LOWS 7

// The floor's (corners 4 to 7), the back wall's tall bricks (12 to 15), and its small ones (20 to 23).
static const WhackCorner whack_ground_corners[WHACK_GROUNDS][4] = {
    { { 6, 0, 0 }, { 5, 0, 0 }, { 5, 0, 1 }, { 6, 0, 1 } },
    { { 7, 0, 0 }, { 6, 0, 0 }, { 6, 1, 0 }, { 7, 1, 0 } },
    { { 5, 0, 0 }, { 4, 0, 0 }, { 4, -1, 0 }, { 5, -1, 0 } },
    { { 6, 0, 0 }, { 6, 0, 1 }, { 6, 1, 1 }, { 6, 1, 0 } },
    { { 5, 0, 0 }, { 5, -1, 0 }, { 5, -1, 1 }, { 5, 0, 1 } },
    { { 15, 0, 0 }, { 14, 0, 0 }, { 14, 1, 0 }, { 15, 1, 0 } },
    { { 13, 0, 0 }, { 12, 0, 0 }, { 12, -1, 0 }, { 13, -1, 0 } },
    { { 21, 0, 0 }, { 20, 0, 0 }, { 20, 1, 0 }, { 21, 1, 0 } },
    { { 23, 0, 0 }, { 22, 0, 0 }, { 22, -1, 0 }, { 23, -1, 0 } },
};

static unk2C0C0StructE0 whack_vertices[2][WHACK_PIECES][4] __attribute__((aligned(8)));
static unk2C0C0StructE0 whack_grounds[WHACK_GROUNDS][4] __attribute__((aligned(8)));
static Gfx whack_list[WHACK_LIST_LONGEST];

// One piece of a side wall (side 0 left, 1 right): its four corners, in the order the room's own quads have them.
static void whack_wall_piece(s32 side, s32 piece, const unk2C0C0StructE0* room) {
    const WhackPiece* row = &whack_pieces[piece];
    s32 c;

    for (c = 0; c < 4; c++) {
        unk2C0C0StructE0* v = &whack_vertices[side][piece][c];
        // Left: near top, near bottom, far bottom, far top; right the other way round, so each faces the room.
        s32 near = (c < 2) == (side == 0);
        s32 top = c == 0 || c == 3;
        s32 z = near ? row->near : row->far;
        s32 light = z == WHACK_NEAR ? 0 : top ? row->top_light : row->bottom_light;
        s32 step = z - WHACK_FRONT;
        // The wall's corner whose colour this one takes: the near one, at the foot for the tall bricks' own, or the
        // back one at the top.
        const unk2C0C0StructE0* lit = z == WHACK_BACK ? &room[19] : (piece == 0 && !top) ? &room[1] : &room[16];

        *v = *lit;
        v->unk_00 = side == 0 ? -WHACK_WALL : WHACK_WALL;
        v->unk_02 = top ? row->top : row->bottom;
        v->unk_04 = z;
        // The textures go 4096 (the small bricks' 4101) along the wall's 1112, from the right wall's near end and to
        // the left one's.
        if (piece == 0) {
            v->unk_08 = side == 0 ? 4096 + step * 4096 / 1112 : -(step * 4096 / 1112);
        } else {
            v->unk_08 = (side == 0 ? 4101 + step * 4101 / 1112 : 2042 - step * 4102 / 1112) + row->along;
        }
        v->unk_0A = top ? row->top_t : row->bottom_t;
        v->unk_0C.r = lit->unk_0C.r * light / 100;
        v->unk_0C.g = lit->unk_0C.g * light / 100;
        v->unk_0C.b = lit->unk_0C.b * light / 100;
    }
}

static void whack_ground_piece(s32 piece, const unk2C0C0StructE0* room) {
    s32 c;

    for (c = 0; c < 4; c++) {
        const WhackCorner* row = &whack_ground_corners[piece][c];
        unk2C0C0StructE0* v = &whack_grounds[piece][c];

        *v = room[row->corner];
        if (row->aside == 0 && row->near == 0) {
            continue;
        }
        v->unk_00 += row->aside * WHACK_ASIDE;
        v->unk_04 += row->near * (WHACK_NEAR - WHACK_FRONT);
        // The floor's texture goes 8192 across its 1098, from the right, and down its 1112; the back wall's two about
        // 4096 across, from the right.
        v->unk_08 -= row->aside * WHACK_ASIDE * (piece < WHACK_FLOORS ? 8192 : 4096) / 1098;
        v->unk_0A += row->near * (WHACK_NEAR - WHACK_FRONT) * 8192 / 1112;
        v->unk_0C.r = 0;
        v->unk_0C.g = 0;
        v->unk_0C.b = 0;
    }
}

static u32* whack_quad(u32* to, const unk2C0C0StructE0* corners) {
    *to++ = (WHACK_CMD_VTX << 24) | (4 << 12) | (4 << 1);
    *to++ = (u32)corners;
    *to++ = (WHACK_CMD_QUAD << 24) | 0x000204;
    *to++ = 0x000406;
    return to;
}

static void whack_walls_carried_on(unk2C0C0StructC0* data) {
    const unk2C0C0StructE0* room;
    u32* list;
    u32* to = (u32*)whack_list;
    s32 length;
    s32 drawn = 0;
    s32 made = 0;
    s32 grounds = 0;
    s32 side;
    s32 piece;
    s32 c;

    if (data == NULL || data->unk_00 == NULL) {
        return;
    }
    room = data->unk_04 != NULL ? data->unk_04 : data->unk_08[0];
    list = (u32*)data->unk_00[0];
    // Only the room as the game made it: its left wall's two near top corners.
    if (room == NULL || ((u32)list >> 24) != 0x80 || room[0].unk_00 != -WHACK_WALL || room[0].unk_02 != 400 ||
        room[0].unk_04 != WHACK_FRONT || room[16].unk_00 != -WHACK_WALL || room[16].unk_02 != 602 ||
        room[16].unk_04 != WHACK_FRONT) {
        return;
    }
    for (length = 0; length < WHACK_LIST_LONGEST && (list[length * 2] >> 24) != WHACK_CMD_ENDDL; length++) {}
    if (length >= WHACK_LIST_LONGEST) {
        return;
    }
    for (side = 0; side < 2; side++) {
        for (piece = 0; piece < WHACK_PIECES; piece++) {
            whack_wall_piece(side, piece, room);
        }
    }
    for (piece = 0; piece < WHACK_GROUNDS; piece++) {
        whack_ground_piece(piece, room);
    }
    // The room's vertices' colours are in place of its lights, as in its own list.
    *to++ = 0xD9FDFFFF;
    *to++ = 0;
    // The commands before a load of corners, from the last quad on, set that quad's texture: before the floor's (from
    // corner 4) the floor's, before the right and back walls' lower ones (from 8) the tall bricks', before the three
    // walls' upper ones (from 16) the small ones'.
    for (c = 0; c < length; c++) {
        u32 op = list[c * 2] >> 24;
        u32 first = (list[c * 2 + 1] - 0x01000000) / sizeof(unk2C0C0StructE0);

        if (op == WHACK_CMD_TRI2 || op == WHACK_CMD_QUAD) {
            drawn = c + 1;
        }
        if (op == WHACK_CMD_VTX && (first == 4 || first == 8 || first == 16)) {
            s32 last = first == 4 ? 0 : first == 8 ? 1 : WHACK_PIECES;
            s32 last_ground = first == 4 ? WHACK_FLOORS : first == 8 ? WHACK_BACK_LOWS : WHACK_GROUNDS;
            s32 i;

            // Room for these commands, each quad's two, and the two that end the list.
            if (((u32)to - (u32)whack_list) / 8 + (c - drawn) + (last - made) * 4 + (last_ground - grounds) * 2 + 2 > WHACK_LIST_LONGEST) {
                return;
            }
            for (i = drawn; i < c; i++) {
                *to++ = list[i * 2];
                *to++ = list[i * 2 + 1];
            }
            for (; grounds < last_ground; grounds++) {
                to = whack_quad(to, whack_grounds[grounds]);
            }
            for (; made < last; made++) {
                for (side = 0; side < 2; side++) {
                    to = whack_quad(to, whack_vertices[side][made]);
                }
            }
        }
    }
    if (made != WHACK_PIECES || grounds != WHACK_GROUNDS) {
        return;
    }
    // Its lights back on, as the room's list leaves them.
    *to++ = 0xD9FFFFFF;
    *to++ = 0x00020000;
    *to++ = WHACK_CMD_ENDDL << 24;
    *to++ = 0;
    // The room's list goes on into this one where it ended.
    list[length * 2 + 1] = (u32)whack_list;
    list[length * 2] = (WHACK_CMD_LIST << 24) | 0x00010000;
}

void widescreen_form_loaded(s16 model) {
    u32 i;

    if (model < 0) {
        return;
    }
    if (current_overlay == 0x21 && form_file == TIPSY_LINE_FILE) {
        tipsy_line_kept(model);
    }
    if (current_overlay == 0x6F && form_file == RULES_PIPES_FILE) {
        rules_pipes_kept(D_800F2B7C[model].unk_6C);
    }
    for (i = 0; i < ARRAY_COUNT(stage_edges); i++) {
        if (stage_edges[i].overlay == current_overlay && stage_edges[i].file == form_file) {
            stage_edges_carried(D_800F2B7C[model].unk_6C, stage_edges[i].edge, stage_edges[i].to);
            stage_tiles_wrapped(D_800F2B7C[model].unk_6C, 0, SKATE_LAVA_LIST_LONGEST);
        }
    }
    if (current_overlay == 0x04) {
        divers_floor_copied(model);
    }
    if (current_overlay == 0x26 && form_file == BANDSTAND_STAGE_FILE) {
        stage_spans_widened(D_800F2B7C[model].unk_6C, BANDSTAND_STAGE_EDGE, BANDSTAND_STAGE_TO);
        for (i = 0; i < 8; i++) {
            stage_tiles_wrapped(D_800F2B7C[model].unk_6C, i, SKATE_LAVA_LIST_LONGEST);
        }
    }
    if (current_overlay == 0x02 && form_file == SLOT_ROOM_FILE) {
        slot_room_kept(model);
    }
    if (current_overlay == 0x30 && form_file == 0x440002) {
        for (i = 0; i < ARRAY_COUNT(divers_ledges); i++) {
            ledge_carried(D_800F2B7C[model].unk_6C, divers_ledges[i].part, divers_ledges[i].cut);
            stage_tiles_wrapped(D_800F2B7C[model].unk_6C, divers_ledges[i].part, SKATE_LAVA_LIST_LONGEST);
        }
    }
    if (current_overlay == 0x09 && form_file == 0x1B0000) {
        stage_corners_moved(D_800F2B7C[model].unk_6C, pipe_maze_corners, ARRAY_COUNT(pipe_maze_corners));
    }
    if (current_overlay == 0x0F && form_file == WHACK_ROOM_FILE) {
        whack_walls_carried_on(D_800F2B7C[model].unk_6C);
    }
    if (current_overlay == 0x0A && form_file == 0x1C0001) {
        stage_corners_moved(D_800F2B7C[model].unk_6C, ghost_guess_corners, ARRAY_COUNT(ghost_guess_corners));
        stage_tiles_wrapped(D_800F2B7C[model].unk_6C, 0, SKATE_LAVA_LIST_LONGEST);
    }
    if (current_overlay == 0x69 && form_file == 0x90019) {
        stage_corners_moved(D_800F2B7C[model].unk_6C, mushroom_village_corners, ARRAY_COUNT(mushroom_village_corners));
    }
    if (current_overlay == 0x2C && form_file == 0x400012) {
        key_pa_way_hall = model;
    }
    if (current_overlay == 0x13 && form_file == 0x250000) {
        balloon_burst_room_kept(model);
    }
    if (current_overlay == 0x2D && form_file == 0x410001) {
        running_of_the_bulb_hall = model;
        stage_corners_moved(D_800F2B7C[model].unk_6C, running_of_the_bulb_corners,
                            ARRAY_COUNT(running_of_the_bulb_corners));
    }
    for (i = 0; i < ARRAY_COUNT(stage_copies); i++) {
        const StageCopy* row = &stage_copies[i];
        s16 copy;
        s32 side;

        if (row->overlay != current_overlay || row->file != form_file || stage_copies_count >= STAGE_COPIES_MOST) {
            continue;
        }
        for (side = row->x == 0.0f ? -1 : 0; side <= (row->x == 0.0f ? 1 : 0); side += 2) {
            if (stage_copies_count >= STAGE_COPIES_MOST) {
                return;
            }
            copy = func_80023FC8(model);
            if (copy < 0) {
                return;
            }
            stage_copies_made[stage_copies_count].model = model;
            stage_copies_made[stage_copies_count].copy = copy;
            stage_copies_made[stage_copies_count].step = side * stage_width(D_800F2B7C[model].unk_6C);
            stage_copies_made[stage_copies_count].mirrored = FALSE;
            stage_copies_made[stage_copies_count].row = row;
            stage_copies_count++;
            if (row->first) {
                D_800F2B7C[copy].unk_20 |= FORM_DRAWN_FIRST;
            }
            if (side == 0) {
                break;
            }
        }
    }
}

void widescreen_stage_copies_placed(void) {
    s32 i;

    if (current_overlay == 0x21 && tipsy_line >= 0) {
        tipsy_line_carried();
    }
    if (current_overlay == 0x2C && key_pa_way_hall >= 0) {
        stage_corners_moved(D_800F2B7C[key_pa_way_hall].unk_6C, key_pa_way_corners, ARRAY_COUNT(key_pa_way_corners));
    }
    if (current_overlay == 0x13 && balloon_burst_room >= 0) {
        balloon_burst_room_widened();
    }
    if (current_overlay == 0x02) {
        slot_curtains_placed();
        slot_room_placed();
    }
    if (current_overlay == 0x26) {
        bandstand_frame_placed();
    }
    if (current_overlay == 0x30 && !divers_back_copied) {
        divers_back_copies_made();
    }
    if (current_overlay == 0x2D && running_of_the_bulb_hall >= 0) {
        stage_corners_moved(D_800F2B7C[running_of_the_bulb_hall].unk_6C, running_of_the_bulb_corners,
                            ARRAY_COUNT(running_of_the_bulb_corners));
    }

    for (i = 0; i < stage_copies_count; i++) {
        unk_ovl_2D_struct* model = &D_800F2B7C[stage_copies_made[i].model];
        unk_ovl_2D_struct* copy = &D_800F2B7C[stage_copies_made[i].copy];
        const StageCopy* row = stage_copies_made[i].row;

        if (copy->unk_6C == NULL) {
            continue;
        }
        if (model->unk_6C == NULL) {
            copy->unk_20 |= FORM_HIDDEN;
            continue;
        }
        copy->unk_20 = (copy->unk_20 & ~FORM_HIDDEN) | (model->unk_20 & FORM_HIDDEN);
        copy->unk_24 = model->unk_24 + stage_copies_made[i].step * model->unk_3C;
        copy->unk_28 = model->unk_28 - row->below;
        copy->unk_2C = model->unk_2C;
        copy->unk_30 = model->unk_30;
        copy->unk_34 = model->unk_34;
        copy->unk_38 = model->unk_38;
        copy->unk_3C = model->unk_3C * (row->x == 0.0f ? 1.0f : row->x) * (stage_copies_made[i].mirrored ? -1.0f : 1.0f);
        copy->unk_40 = model->unk_40;
        copy->unk_44 = model->unk_44 * row->z;
    }
}

// Mini-Game Island's top HUD (func_8005608C for portrait/lives, func_80056380 for coins) places its left and right
// groups at fixed 4:3 x coordinates. Reposition them each frame from their updater loops (func_80055D28, func_80055E08)
// by how much wider the picture is past 4:3 on each side, capped at 42 (0x2A) so the portrait center stays at x >= 0
// and its 1px bottom border stays intact, while WORLD remains centered and live aspect-ratio changes work cleanly.
static s32 widescreen_hud_wider(void) {
    f32 wider;
    s32 w;

    if (board_back_4x3()) {
        return 0;
    }
    wider = 120.0f * play_aspect_ratio() - 160.0f;

    if (wider <= 0.01f) {
        return 0;
    }
    w = (s32)(wider + 0.5f);
    return (w > 42) ? 42 : w;
}

void widescreen_minigame_island_hud_left(void) {
    s32 w = widescreen_hud_wider();

    func_80066DC4(*(s16*)0x800D84E0, 0, 0x2A - w, 0x22);
    func_80066DC4(*(s16*)0x800D84E8, 0, 0x2A - w, 0x22);
    func_80066DC4(*(s16*)0x800D8504, 0, 0x44 - w, 0x22);
    func_80066DC4(*(s16*)0x800D84E4, 0, 0x54 - w, 0x22);
}

void widescreen_minigame_island_hud_right(void) {
    s32 w = widescreen_hud_wider();

    func_80066DC4(*(s16*)0x800D8560, 0, 0xE2 + w, 0x22);
    func_80066DC4(*(s16*)0x800D857C, 0, 0xFC + w, 0x22);
    func_80066DC4(*(s16*)0x800D855C, 0, 0x10C + w, 0x22);
}

// Bowser's Magma Mountain draws the red eruption tint as a centered 8x8 sprite scaled to 39x29 (312x232 px).
// In widescreen, scale its width with the aspect ratio (plus a small margin so there are no edge seams).
f32 widescreen_magma_eruption_scale_x(void) {
    f32 wider = play_aspect_ratio() * (3.0f / 4.0f);
    if (wider <= 1.001f) {
        return 39.0f;
    }
    return 42.0f * wider;
}

// The end credits' starfield (overlay 0x63, StaffScene), behind the staff's names and the characters on their stars:
// three of the overlay's scenes (func_800F6F00_StaffScene, func_800F8128_StaffScene and func_800FAA4C_StaffScene) each
// make it as a group of six sprites of one picture (file 0xF0006), 160 by 128, that repeats edge to edge, two across
// and three down, so it covers 320 across, the screen from 0 to 320 once it is in place, and nothing past. Nothing else
// is drawn there, so a wider window showed in its sides whatever the frames before had left, the characters and the
// names smeared across them as they moved. The game's heap has no room left there for a group of more of them
// (func_80064EF4 gives -1), so each of the six is drawn twice more where the game draws it, once 320 to its left and
// once 320 to its right, the grid three times as wide, out to x -320 and 640 (a 32:9 window's edges): us.toml's hooks
// give each scene's group as it makes it, take it back where it kills it, and call widescreen_credits_stars_drawn after
// the sprite manager's loop (func_8006677C) draws each sprite. The engine draws a sprite that reaches past 4:3 where the
// game puts it, out in the window's side (lib/mario-party-engine/src/hud.cpp); at 4:3 these copies are off the screen.
#define CREDITS_STARS_SPAN 320

// The game's draw of one sprite into the display list gfx points to.
extern void func_80068410(Gfx** gfx, void* sprite);

void widescreen_credits_stars(s16 group) {
    s32 i;

    for (i = 0; i < CREDITS_STARS_GROUPS; i++) {
        if (credits_stars[i] < 0) {
            credits_stars[i] = group;
            return;
        }
    }
}

void widescreen_credits_stars_killed(s16 group) {
    s32 i;

    for (i = 0; i < CREDITS_STARS_GROUPS; i++) {
        if (credits_stars[i] == group) {
            credits_stars[i] = -1;
        }
    }
}

// Whether sprite is one of a starfield's.
static s32 credits_star(u8* sprite) {
    u8* group;
    s32 i, j;

    for (i = 0; i < CREDITS_STARS_GROUPS; i++) {
        if (credits_stars[i] < 0) {
            continue;
        }
        // The sprite manager's groups (0x800EE330): each one's count an s16 at 0xA, its sprites from 0xC.
        group = ((u8**)0x800EE330)[credits_stars[i]];
        if (group == NULL) {
            continue;
        }
        for (j = 0; j < *(s16*)(group + 0xA); j++) {
            if (((u8**)(group + 0xC))[j] == sprite) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

void widescreen_credits_stars_drawn(Gfx** gfx, u8* sprite) {
    s16* x;
    s16 at;

    if ((current_overlay != 0x63) || !credits_star(sprite)) {
        return;
    }
    // Its x, where the sprite manager put it for this frame (an s16 at 0x4), put back after.
    x = (s16*)(sprite + 0x4);
    at = *x;
    *x = at - CREDITS_STARS_SPAN;
    func_80068410(gfx, sprite);
    *x = at + CREDITS_STARS_SPAN;
    func_80068410(gfx, sprite);
    *x = at;
}

// The end credits' names and headings (func_800F8894_StaffScene and func_800F8380_StaffScene) and the characters
// riding stars across them (func_800F94E0_StaffScene) come in from past one of 4:3's sides and go out past one, at
// places only just past it: a window of names starts or ends at x 352 (0x160) or 32 left of 0, less its width, and
// waits there until the next comes in, so a wide window showed a name sitting in its side; and a rider appears and
// is taken away at x 1100 and 400 (their depths -780 and 680), at 4:3's edges. A new window is drawn at x 320 (and a
// group parked at 400) for a frame, off a 4:3 screen but in a wide window's side, where it showed as letters on top
// of each other. us.toml's hooks move each of these out as far again as the window reaches past 4:3: an x past 4:3's
// right side by credits_beyond (widescreen_credits_offscreen), a slide's end past a side as much further, its step
// grown so that it still takes as many frames (widescreen_credits_slide), and a rider's path stretched across, its
// 120 frames kept (widescreen_credits_rider), so the credits keep their timing.

// How far a wide window reaches past each of 4:3's sides, in the game's 320 across: 0 at 4:3.
static s32 credits_beyond(void) {
    f32 beyond = 120.0f * play_aspect_ratio() - 160.0f;

    return (beyond > 0.0f) ? (s32)beyond + 1 : 0;
}

// A group's sprite parked past the window's right side then jumps to where the game first puts it, which in a wide
// window can be past its left side or its top: RT64, drawing the frames between the game's, paired its letters with
// themselves parked and slid them from the one place to the other across the window for a frame, showing halfway. So
// every sprite the credits draw is marked for the engine (widescreen_lone_sprite, below): each is paired only
// with itself while it moves less than its longer side from one game frame to the next (the riders, and the windows
// scrolling up by 6 to 8), and takes a new pairing where it jumps (a window from its park to its first place, about
// 230 across), which RT64 pairs with nothing and draws where the game puts it.
//
// Treasure Divers' splashes and the rest of its effects are sprites of one pool, a group of one sprite for each of its
// 64 (D_800FF260_TreasureDivers, 0x20 bytes each: whether it is up, its kind and its group), kept for the whole
// minigame. Two splashes up at once are the same pictures a few frames apart, so each time the left one took its next
// picture RT64 paired it with the right one, which had had that picture the game frame before, and drew it halfway
// between the two in the frames between. Each sprite of the pool is marked the same way, so a splash stays where it is.
//
// The results screen after a minigame (0x7C) slides each player's row in, a face, a star, a coin and digits, the rows'
// stars, coins and digits alike: RT64 paired a row's coin with another row's, and drew it apart from its count for a
// frame or two. Every sprite of that screen is marked too.
struct DiversEffect {
    s16 up;
    s16 kind;
    s16 group;
    u8 rest[0x1A];
};

#define DIVERS_EFFECTS 64

extern struct DiversEffect D_800FF260_TreasureDivers[DIVERS_EFFECTS];

static s32 divers_effect_sprite(u8* sprite) {
    for (s32 i = 0; i < DIVERS_EFFECTS; i++) {
        struct DiversEffect* effect = &D_800FF260_TreasureDivers[i];
        u8* group = ((effect->up == 0) || (effect->group < 0)) ? NULL : D_800EE330[effect->group];

        if ((group != NULL) && (*(u8**)(group + 0xC) == sprite)) {
            return TRUE;
        }
    }
    return FALSE;
}

// Whether a sprite about to be drawn (func_80068410's own arguments) is paired only with itself: us.toml's hook at that
// function's start then marks it for the engine (mp_hud_sprite_unpair_moved).
s32 widescreen_lone_sprite(Gfx** gfx, u8* sprite) {
    return (current_overlay == 0x63) || (current_overlay == 0x7C) ||
           ((current_overlay == 0x04) && divers_effect_sprite(sprite));
}

// An x past 4:3's right side (a new window's 320, a parked group's 400), as far again past the window's.
s32 widescreen_credits_offscreen(s32 x) {
    return x + credits_beyond();
}

// A window's x goes by *step each frame from `from` to `to`, where the game stops it. The end past 4:3's side (`from`
// as it comes in, `to` as it goes out) is moved out by credits_beyond and *step grown so that it gets there in as many
// frames; the end is returned.
s32 widescreen_credits_slide(s32 from, s32 to, s32* step, s32 coming_in) {
    s32 beyond = credits_beyond();
    s32 sign, speed, distance, frames;

    if ((beyond == 0) || (*step == 0)) {
        return coming_in ? from : to;
    }
    sign = (*step > 0) ? 1 : -1;
    speed = *step * sign;
    distance = (to - from) * sign;
    if (distance <= 0) {
        return coming_in ? from : to;
    }
    frames = (distance + speed - 1) / speed;
    distance += beyond;
    speed = (distance + frames - 1) / frames;
    // More than frames - 1 steps, so that it takes exactly frames.
    if (distance <= (frames - 1) * speed) {
        distance = (frames - 1) * speed + 1;
    }
    *step = speed * sign;
    return coming_in ? (to - distance * sign) : (from + distance * sign);
}

// How much further than credits_beyond a rider starts past the window's side, in 4:3's pixels: about half a rider at
// its start's depth, which the game leaves showing at 4:3's edge.
#define CREDITS_RIDER_MARGIN 40.0f

// A rider's place as it starts (at) and where it is taken away (to), before the game works out its step from them.
void widescreen_credits_rider(f32* at, f32* to) {
    s32 beyond = credits_beyond();
    f32 wider;

    if ((beyond == 0) || ((at[0] != 1100.0f) && (at[0] != -1100.0f))) {
        return;
    }
    // At the start's depth x 1100 is about 160 from the middle of the picture, 4:3's edge.
    wider = 1.0f + ((f32)beyond + CREDITS_RIDER_MARGIN) / 160.0f;
    at[0] *= wider;
    to[0] *= wider;
}

extern void func_8004858C(void* obj);

// Keep the Bowser Space roulette selector off-screen in widescreen until it slides in.
void widescreen_bowser_roulette_park_offscreen(void) {
    f32 aspect = play_aspect_ratio();
    if (aspect <= (4.0f / 3.0f) + 0.001f) {
        return;
    }

    u8* obj = *(u8**)0x800D66F0;
    if (obj == NULL) {
        return;
    }

    // Extra visible pixels past the 4:3 right edge (plus margin), rounded up to a 16px slide step.
    f32 extra_px = (120.0f * aspect) - 160.0f;
    s32 steps = (s32)((extra_px + 63.0f) / 16.0f);
    f32 offset = (f32)(steps * 16);

    // Step once in state 0 (which adds 16.0f) so all roulette windows and sprites move off-screen,
    // then return to state 3 (waiting) until func_80049E60 triggers the slide-in.
    *(f32*)(obj + 0x1C) = -offset - 16.0f;
    *(u8*)(obj + 0x4C) = 0;
    func_8004858C(obj);
    *(u8*)(obj + 0x4C) = 3;
}

// Mushroom Shop: the item/board price label is parked at x = 320 (4:3's right edge) while the camera pans back to the
// counter, then slides in to x = 180 over 10 frames. In widescreen, 320 is inside the picture, so park it past the
// wider right edge and start the 10-frame slide from there.
f32 widescreen_shop_label_right(void) {
    f32 aspect = play_aspect_ratio();
    if (aspect <= 4.0f / 3.0f) {
        return 320.0f;
    }
    return 160.0f + 120.0f * aspect + 2.0f;
}
