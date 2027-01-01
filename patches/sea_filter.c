#include "patches.h"
#include "rt64_extended_gbi.h"

// Bombs Away's and Shy Guy Says' seas, smooth at a high resolution (n64hub/mario-party-recomp#379). Each sea is a
// sprite, a picture as wide as the screen behind the 3D, whose texture the game draws with its average filter
// (G_TF_AVERAGE, from the sprite's own data; no code of the game's sets it). RT64 draws that at Texture Filtering =
// Original with the N64's 3-point filter, so each sea texel, 20 to 50 pixels wide at 4K, showed a diagonal ridge, row
// after row across the water. While either plays, a sprite as wide as the screen is drawn with true bilinear
// (G_EX_BILERP_ALL, since RT64's G_EX_BILERP_ONLY takes only a bilerp texture), from the start of func_80068410, which
// draws one sprite, to its end (us.toml's hooks on it), and nothing else is: the 3D, the HUD's sprites and any other
// scene keep the filter they had. At Nearest, RT64 points every texture anyway.
// - 0x22, Bombs Away
// - 0x28, Shy Guy Says
//
// Shy Guy Says' picture (sky, clouds and a sea darkening toward the shore, CI8 with a 256-colour RGBA16 palette, about
// 160 x 170) shades its sea in bands, and where two bands meet its artists mixed their colours in rows of dots: a
// checkerboard, or a single row of every second, third, fourth, sixth or eighth texel. On a TV each was a dot under the
// blur, but at 4K each is some 25 pixels, and smoothed they show as rows of diamonds or blotches, stripes across the
// water under the translucent 3D sea (n64hub/mario-party-recomp#439, n64hub/mario-party-trinity-recomp#1003). There, at
// Texture Filtering = Original, the picture is drawn from a full-colour copy (RGBA32, in the patches' memory) in which
// each dot, and the texels around it, is the average of its 3 x 3 neighbours (weighted 1 2 1), so dots of two colours
// are their mix; any other texel keeps its colour. A row of dots is one that repeats itself every 2 to 8 texels over at
// least half the picture's width, as no cloud does, and its dots are where neighbours in it differ, by at most two steps
// (of 32) in each channel. A neighbour further than three steps from the texel it is averaged into (an edge in the
// picture) is left out of it, and a texel beside a transparent one is kept. The copy is made again only when the
// picture's texels or palette change.
//
// The sprite is drawn by the game as strips (a load of 12 rows of the picture, then a rectangle of it), which the HUD
// then shapes for the window (lib/mario-party-engine's hud.cpp), so the commands are rewritten after it, at the
// sprite's end: copied into a list of the patches' own, which the game's list calls in their place, with the picture's
// CI8 loads and its palette's lookup (G_TT_RGBA16, set back after) replaced by loads of the copy. RT64 keeps the
// console's 4 KB of texture memory, which holds 1024 texels of RGBA32, so a strip wider than that is drawn as
// rectangles side by side, each loading its columns and one more on either side for the filter. A sprite drawn any
// other way (a flipped or RT64 rectangle, a load the rewrite doesn't know) is left as the game drew it. At Nearest the
// picture is drawn as it is, its dots those of the console's own picture.
static const u8 sea_scenes[] = { 0x22, 0x28 };
#define SHY_GUY_SAYS 0x28

s32 recomp_texture_filter_original(void);

static s32 sea_overlay = -1;
static s32 sea_scene = FALSE;
static s32 sea_sprite = FALSE;
static Gfx* dither_start = NULL;

void sea_filter_overlay(s32 overlay) {
    u32 i;

    sea_overlay = overlay;
    sea_scene = FALSE;
    for (i = 0; i < sizeof(sea_scenes); i++) {
        if (sea_scenes[i] == overlay) {
            sea_scene = TRUE;
        }
    }
}

// func_80068410(gfx, sprite)'s start: a sprite's frames at 0x4C (their first word, 12 bytes each), the one shown an
// s16 at 0x52, its width a u16 at 4 of it, times the sprite's x scale, a float at 0x14.
void sea_filter_sprite(Gfx** gfx, u8* sprite) {
    u8* frames;
    u8* frame;

    sea_sprite = FALSE;
    dither_start = NULL;
    if (!sea_scene) {
        return;
    }
    frames = *(u8**)(sprite + 0x4C);
    if (frames == NULL) {
        return;
    }
    frame = *(u8**)frames + *(s16*)(sprite + 0x52) * 12;
    if (*(u16*)(frame + 4) * *(f32*)(sprite + 0x14) >= 320.0f) {
        sea_sprite = TRUE;
        gEXEnable((*gfx)++);
        gEXForceTrueBilerp((*gfx)++, G_EX_BILERP_ALL);
        if ((sea_overlay == SHY_GUY_SAYS) && recomp_texture_filter_original()) {
            dither_start = *gfx;
        }
    }
}

// The full-colour copy, at most 160 x 192 texels, two so the one the last frame drew from is never rewritten under it.
#define DITHER_TEXELS (160 * 192)
// The most texels a row of dots takes to repeat.
#define DITHER_PERIOD 8
// The commands of a sprite's draw the rewrite takes, and the list it makes of them (two, one a frame).
#define DITHER_COMMANDS 512
#define DITHER_LIST 1024
// G_SETOTHERMODE_H of G_MDSFT_TEXTLUT, its 2 bits.
#define DITHER_TEXTLUT 0xE3001001
#define DITHER_CI8 ((G_IM_FMT_CI << 2) | G_IM_SIZ_8b)

static u32 dither_textures[2][DITHER_TEXELS] __attribute__((aligned(64)));
static u8 dither_marks[DITHER_TEXELS];
static u32 dither_sums[2];
static u32 dither_keys[2][3];
static s32 dither_texture_slot = -1;
static Gfx dither_lists[2][DITHER_LIST] __attribute__((aligned(8)));
static s32 dither_list_slot = 0;

static void* dither_pointer(u32 address) {
    return (void*)((address & 0x00FFFFFF) | 0x80000000);
}

static u32 dither_channel(u32 colour, s32 shift) {
    u32 c = (colour >> shift) & 0x1F;

    return (c << 3) | (c >> 2);
}

// Whether two RGBA16 colours are at most steps apart in each of red, green and blue.
static s32 dither_close(u32 a, u32 b, s32 steps) {
    s32 shift;

    for (shift = 1; shift <= 11; shift += 5) {
        s32 d = (s32)((a >> shift) & 0x1F) - (s32)((b >> shift) & 0x1F);
        if ((d > steps) || (d < -steps)) {
            return FALSE;
        }
    }
    return TRUE;
}

// Marks the dots of row y, and the texels around each, where the row repeats (the header says how).
static void dither_row(u8* texels, u16* palette, s32 width, s32 y) {
    u8* row = &texels[y * width];
    s32 period;

    for (period = 2; period <= DITHER_PERIOD; period++) {
        s32 start = 0;
        s32 end;

        for (end = period; end <= width; end++) {
            s32 x;

            if ((end < width) && (row[end] == row[end - period])) {
                continue;
            }
            // Columns start to end - 1 repeat.
            if ((end - start) * 2 >= width) {
                for (x = start; x < end - 1; x++) {
                    u32 a = palette[row[x]];
                    u32 b = palette[row[x + 1]];
                    s32 dx;
                    s32 dy;

                    if ((a == b) || !(a & 1) || !(b & 1) || !dither_close(a, b, 2)) {
                        continue;
                    }
                    for (dy = -1; dy <= 1; dy++) {
                        for (dx = -1; dx <= 2; dx++) {
                            if ((x + dx >= 0) && (x + dx < width)) {
                                dither_marks[(y + dy) * width + x + dx] = TRUE;
                            }
                        }
                    }
                }
            }
            start = end - period + 1;
        }
    }
}

static u32* dither_texture(u8* texels, u16* palette, s32 width, s32 height) {
    s32 count = width * height;
    u32 sum = 0x811C9DC5;
    u32* out;
    s32 slot;
    s32 i;
    s32 x;
    s32 y;

    for (i = 0; i < count; i++) {
        sum = (sum ^ texels[i]) * 0x01000193;
    }
    for (i = 0; i < 256; i++) {
        sum = (sum ^ palette[i]) * 0x01000193;
    }
    slot = dither_texture_slot;
    if ((slot >= 0) && (dither_sums[slot] == sum) && (dither_keys[slot][0] == (u32)texels) &&
        (dither_keys[slot][1] == (u32)palette) && (dither_keys[slot][2] == (u32)((width << 16) | height))) {
        return dither_textures[slot];
    }
    slot = (slot == 0) ? 1 : 0;
    out = dither_textures[slot];

    for (i = 0; i < count; i++) {
        u32 c = palette[texels[i]];
        out[i] = (dither_channel(c, 11) << 24) | (dither_channel(c, 6) << 16) | (dither_channel(c, 1) << 8) |
                 ((c & 1) ? 0xFF : 0);
        dither_marks[i] = FALSE;
    }
    for (y = 1; y < height - 1; y++) {
        dither_row(texels, palette, width, y);
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            u32 centre = palette[texels[y * width + x]];
            u32 r = 0;
            u32 g = 0;
            u32 b = 0;
            u32 weight = 0;
            s32 kept = FALSE;
            s32 dx;
            s32 dy;

            if (!dither_marks[y * width + x] || !(centre & 1)) {
                continue;
            }
            for (dy = -1; dy <= 1 && !kept; dy++) {
                for (dx = -1; dx <= 1; dx++) {
                    s32 nx = x + dx;
                    s32 ny = y + dy;
                    u32 c;
                    u32 w;

                    nx = (nx < 0) ? 0 : ((nx >= width) ? width - 1 : nx);
                    ny = (ny < 0) ? 0 : ((ny >= height) ? height - 1 : ny);
                    c = palette[texels[ny * width + nx]];
                    if (!(c & 1)) {
                        kept = TRUE;
                        break;
                    }
                    if (!dither_close(centre, c, 3)) {
                        continue;
                    }
                    w = ((dx == 0) ? 2 : 1) * ((dy == 0) ? 2 : 1);
                    r += dither_channel(c, 11) * w;
                    g += dither_channel(c, 6) * w;
                    b += dither_channel(c, 1) * w;
                    weight += w;
                }
            }
            if (kept || (weight == 0)) {
                continue;
            }
            out[y * width + x] = (((r + weight / 2) / weight) << 24) | (((g + weight / 2) / weight) << 16) |
                                 (((b + weight / 2) / weight) << 8) | 0xFF;
        }
    }

    dither_sums[slot] = sum;
    dither_keys[slot][0] = (u32)texels;
    dither_keys[slot][1] = (u32)palette;
    dither_keys[slot][2] = (u32)((width << 16) | height);
    dither_texture_slot = slot;
    return out;
}

// The screen x (10.2) where texel column c starts in a rectangle from ulx with s at s0 (S10.5) and dsdx (S5.10), on a
// whole pixel.
static s32 dither_x(s32 c, s32 ulx, s32 s0, s32 dsdx) {
    s32 x = ulx + ((c * 32 - s0) * 128) / dsdx;

    return ((x + 2) >> 2) << 2;
}

// One of the sprite's rectangles (G_TEXRECT and its two halves), from the copy's columns cs to ce and rows ct to et (the
// game's tile 0), as rectangles side by side that each fit the texture memory.
static Gfx* dither_rect(Gfx* out, Gfx* limit, u32 image, s32 width, s32 cs, s32 ct, s32 ce, s32 et, Gfx* rect) {
    u32 w0 = rect[0].words.w0;
    u32 w1 = rect[0].words.w1;
    u32 half1 = rect[1].words.w1;
    u32 half2 = rect[2].words.w1;
    s32 lrx = (w0 >> 12) & 0xFFF;
    s32 lry = w0 & 0xFFF;
    s32 ulx = (w1 >> 12) & 0xFFF;
    s32 uly = w1 & 0xFFF;
    s32 s0 = (s16)(half1 >> 16);
    s32 dsdx = (s16)(half2 >> 16);
    s32 cap = 1024 / (et - ct + 1);
    s32 piece;
    s32 c0;
    s32 c1;

    if ((((w1 >> 24) & 7) != G_TX_RENDERTILE) || (dsdx <= 0) || (cap < 3)) {
        return NULL;
    }
    piece = (ce - cs + 1 <= cap) ? ce - cs + 1 : cap - 2;
    for (c0 = cs; c0 <= ce; c0 = c1) {
        s32 x0;
        s32 x1;
        s32 l0;
        s32 l1;
        s32 s;
        u32 line;

        c1 = c0 + piece;
        if (c1 > ce + 1) {
            c1 = ce + 1;
        }
        x0 = (c0 == cs) ? ulx : dither_x(c0, ulx, s0, dsdx);
        x1 = (c1 > ce) ? lrx : dither_x(c1, ulx, s0, dsdx);
        x0 = (x0 < ulx) ? ulx : ((x0 > lrx) ? lrx : x0);
        x1 = (x1 < ulx) ? ulx : ((x1 > lrx) ? lrx : x1);
        if (x1 <= x0) {
            continue;
        }
        if (out + 11 > limit) {
            return NULL;
        }
        l0 = (c0 - 1 < cs) ? cs : c0 - 1;
        l1 = (c1 > ce) ? ce : c1;
        s = s0 + ((x0 - ulx) * dsdx) / 128;
        line = (((l1 - l0 + 1) * G_IM_SIZ_32b_LINE_BYTES) + 7) >> 3;

        gDPPipeSync(out++);
        gDPSetTextureImage(out++, G_IM_FMT_RGBA, G_IM_SIZ_32b, width, image);
        gDPSetTile(out++, G_IM_FMT_RGBA, G_IM_SIZ_32b, line, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
        gDPLoadSync(out++);
        gDPLoadTile(out++, G_TX_LOADTILE, l0 << 2, ct << 2, l1 << 2, et << 2);
        gDPPipeSync(out++);
        gDPSetTile(out++, G_IM_FMT_RGBA, G_IM_SIZ_32b, line, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0,
                   0);
        gDPSetTileSize(out++, G_TX_RENDERTILE, l0 << 2, ct << 2, l1 << 2, et << 2);
        out->words.w0 = (G_TEXRECT << 24) | (x1 << 12) | lry;
        out->words.w1 = (G_TX_RENDERTILE << 24) | (x0 << 12) | uly;
        out++;
        out->words.w0 = G_RDPHALF_1 << 24;
        out->words.w1 = ((s & 0xFFFF) << 16) | (half1 & 0xFFFF);
        out++;
        out->words.w0 = G_RDPHALF_2 << 24;
        out->words.w1 = half2;
        out++;
    }
    return out;
}

// The sprite's commands, start to end, drawn from the copy (the header says how), or left as they are.
static void dither_sprite(Gfx* start, Gfx* end) {
    s32 count = end - start;
    Gfx* list = dither_lists[dither_list_slot];
    Gfx* limit = list + DITHER_LIST - 8;
    Gfx* out = list;
    u32 image = 0;
    u32 palette = 0;
    u32 last_image = 0;
    u32 last_w0 = 0;
    s32 width = 0;
    s32 height = 0;
    s32 rects = 0;
    u32 last_tile[2] = { 0, 0 };
    u32 load_image[2] = { 0, 0 };
    u32 load_tile[2] = { 0, 0 };
    u32 load_tlut[2] = { 0, 0 };
    u32 lookup = 0;
    s32 lookup_set = FALSE;
    s32 cs = -1;
    s32 ct = 0;
    s32 ce = 0;
    s32 et = 0;
    u32* texture;
    s32 i;

    if ((count < 2) || (count > DITHER_COMMANDS)) {
        return;
    }
    // What it draws: one CI8 picture, its palette, and rectangles of it, among commands the rewrite knows.
    for (i = 0; i < count; i++) {
        u32 w0 = start[i].words.w0;
        u32 w1 = start[i].words.w1;

        switch (w0 >> 24) {
            case G_SETTIMG:
                if (((w0 >> 19) & 0x1F) == DITHER_CI8) {
                    if ((image != 0) && (image != w1)) {
                        return;
                    }
                    image = w1;
                    width = (w0 & 0xFFF) + 1;
                }
                last_image = w1;
                last_w0 = w0;
                break;
            case G_LOADTLUT:
                if (((last_w0 >> 19) & 3) != G_IM_SIZ_16b) {
                    return;
                }
                palette = last_image;
                break;
            case G_LOADTILE:
                if ((w1 & 0xFFF) >> 2 >= (u32)height) {
                    height = ((w1 & 0xFFF) >> 2) + 1;
                }
                break;
            case G_TEXRECT:
                if ((i + 2 >= count) || ((start[i + 1].words.w0 >> 24) != G_RDPHALF_1) ||
                    ((start[i + 2].words.w0 >> 24) != G_RDPHALF_2)) {
                    return;
                }
                rects++;
                i += 2;
                break;
            case RT64_EXTENDED_OPCODE:
                if (((w0 & 0xFFFFFF) != G_EX_FORCETRUEBILERP_V1) && ((w0 & 0xFFFFFF) != G_EX_SETRECTASPECT_V1)) {
                    return;
                }
                break;
            case G_NOOP:
            case G_SPNOOP:
            case G_SETOTHERMODE_L:
            case G_SETOTHERMODE_H:
            case G_RDPLOADSYNC:
            case G_RDPPIPESYNC:
            case G_RDPTILESYNC:
            case G_SETSCISSOR:
            case G_SETTILE:
            case G_SETTILESIZE:
            case G_SETCOMBINE:
            case G_SETPRIMCOLOR:
            case G_SETENVCOLOR:
            case G_SETBLENDCOLOR:
            case G_SETFOGCOLOR:
            case G_TEXTURE:
            case G_GEOMETRYMODE:
                break;
            default:
                return;
        }
    }
    if ((image == 0) || (palette == 0) || (rects == 0) || (width > 1024) || (width * height > DITHER_TEXELS) ||
        (width < 3) || (height < 3)) {
        return;
    }
    texture = dither_texture(dither_pointer(image), dither_pointer(palette), width, height);

    // The list: the picture's loads and its palette's lookup left out, each rectangle drawn from the copy.
    for (i = 0; i < count; i++) {
        u32 w0 = start[i].words.w0;
        u32 w1 = start[i].words.w1;

        if (out >= limit) {
            return;
        }
        switch (w0 >> 24) {
            case G_SETTIMG:
                if (((w0 >> 19) & 0x1F) == DITHER_CI8) {
                    continue;
                }
                last_image = w1;
                last_w0 = w0;
                break;
            case G_SETTILE:
                if (((w0 >> 19) & 0x1F) == DITHER_CI8) {
                    continue;
                }
                last_tile[0] = w0;
                last_tile[1] = w1;
                break;
            case G_LOADTILE:
                continue;
            case G_SETTILESIZE:
                if (((w1 >> 24) & 7) == G_TX_RENDERTILE) {
                    if (((w0 | w1) & 0x3003) != 0) {
                        return;
                    }
                    cs = (w0 >> 14) & 0x3FF;
                    ct = (w0 >> 2) & 0x3FF;
                    ce = (w1 >> 14) & 0x3FF;
                    et = (w1 >> 2) & 0x3FF;
                    if ((ce < cs) || (et < ct) || (ce >= width) || (et >= height)) {
                        return;
                    }
                }
                continue;
            case G_LOADTLUT:
                load_image[0] = last_w0;
                load_image[1] = last_image;
                load_tile[0] = last_tile[0];
                load_tile[1] = last_tile[1];
                load_tlut[0] = w0;
                load_tlut[1] = w1;
                break;
            case G_SETOTHERMODE_H:
                if (w0 == DITHER_TEXTLUT) {
                    lookup = w1;
                    lookup_set = TRUE;
                    out->words.w0 = w0;
                    out->words.w1 = G_TT_NONE;
                    out++;
                    continue;
                }
                break;
            case G_TEXRECT:
                if (cs < 0) {
                    return;
                }
                out = dither_rect(out, limit, (u32)texture, width, cs, ct, ce, et, &start[i]);
                if (out == NULL) {
                    return;
                }
                i += 2;
                continue;
        }
        out->words.w0 = w0;
        out->words.w1 = w1;
        out++;
    }
    // The copy filled the texture memory the palette was loaded into: it's loaded again for what follows, and the
    // lookup set back.
    if (load_tlut[0] != 0) {
        out->words.w0 = load_image[0];
        out->words.w1 = load_image[1];
        out++;
        gDPTileSync(out++);
        out->words.w0 = load_tile[0];
        out->words.w1 = load_tile[1];
        out++;
        gDPLoadSync(out++);
        out->words.w0 = load_tlut[0];
        out->words.w1 = load_tlut[1];
        out++;
        gDPPipeSync(out++);
    }
    if (lookup_set) {
        out->words.w0 = DITHER_TEXTLUT;
        out->words.w1 = lookup;
        out++;
    }
    gSPEndDisplayList(out++);

    gSPDisplayList(start, list);
    for (i = 1; i < count; i++) {
        start[i].words.w0 = G_NOOP << 24;
        start[i].words.w1 = 0;
    }
    dither_list_slot ^= 1;
}

// Its end, the same list.
void sea_filter_sprite_drawn(Gfx** gfx) {
    if (sea_sprite) {
        sea_sprite = FALSE;
        if (dither_start != NULL) {
            dither_sprite(dither_start, *gfx);
            dither_start = NULL;
        }
        gEXForceTrueBilerp((*gfx)++, G_EX_BILERP_NONE);
    }
}
