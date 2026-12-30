#include "patches.h"

// Platform Peril's sky without its steps (n64hub/mario-party-trinity-recomp#914). The sky is a sprite behind the 3D, a
// 320 x 240 picture (CI4, a 16-colour RGBA16 palette) of nothing but a blue that lightens downward: each row is one
// colour, and the 14 colours it has are one step of green apart (of 32, 5 bits), in bands of about 18 rows. The TV's
// blur hid the edges between them; at 4K each band is some 165 pixels, and its edge is a line across the sky.
//
// Where Background Colors is Full Color (lib/mario-party-engine's src/background_colors.cpp), the sprite is drawn from
// a copy with all 8 bits of each colour (RGBA32, in the patches' memory) which blends from band to band: halfway
// between two bands' colours at the row where they meet, evenly from there to the next such row, so no row is more than
// half a step from the colour the game's picture has there, but the first and last bands' outer rows, which go on at
// the slope they are left with. At Original it is the game's own.
//
// Every column is the same, so the copy is SKY_COLUMNS wide and the sprite's x scale that much larger: 4 x 240 texels
// of 32 bits fit the texture memory at once, and func_80068410, which draws a sprite of any format, draws it as one
// rectangle where the game's own is several, one a load. It is given the copy by the sprite's own words, from its
// start to its end (us.toml's hooks on it), after the HUD's code has read the picture's size there, and they are put
// back before anything else reads them. A sprite that isn't such a picture is drawn as it is.
#define PLATFORM_PERIL 0x18

#define SKY_WIDTH 320
#define SKY_HEIGHT 240
#define SKY_COLUMNS 4
#define SKY_WIDER (SKY_WIDTH / SKY_COLUMNS)

// A sprite's picture data (its pointer at 0x4C of the sprite): the frames, the palette, the bits a texel.
#define DATA_WORDS 8
#define DATA_FRAMES 0
#define DATA_PALETTE 3
#define DATA_BITS 0x18

typedef struct SpriteFrame {
    void* texels;
    u16 width;
    u16 height;
    u16 centre_x;
    u16 centre_y;
} SpriteFrame;

s32 recomp_background_colors_full(void);

static s32 sky_scene = FALSE;
static u32 sky_texture[SKY_HEIGHT * SKY_COLUMNS] __attribute__((aligned(64)));
// The picture sky_texture was made from, NULL for none, and whether it is one to blend.
static u8* sky_texels = NULL;
static u16* sky_palette = NULL;
static s32 sky_blends = FALSE;

static u32 sky_data[DATA_WORDS] __attribute__((aligned(8)));
static SpriteFrame sky_frame;

// The sprite drawn from the copy, NULL for none, and its own words.
static u8* sky_sprite = NULL;
static u32* sky_sprite_data;
static f32 sky_sprite_scale;

void sky_gradient_overlay(s32 overlay) {
    sky_scene = (overlay == PLATFORM_PERIL);
    sky_texels = NULL;
    sky_sprite = NULL;
}

static s32 sky_channel(u16 colour, s32 shift) {
    s32 c = (colour >> shift) & 0x1F;

    return (c << 3) | (c >> 2);
}

// One channel (its shift in RGBA16) of a row, blended: of the bands' colours and first rows (starts[bands] is the row
// after the last), in the one that has the row.
static u32 sky_blend(const u16* colours, const s16* starts, s32 bands, s32 band, s32 row, s32 shift) {
    // The stretch between two edges the row is in, or the nearest: a first or last band has one edge only.
    s32 at = (band == 0) ? 1 : ((band == bands - 1) ? bands - 2 : band);
    // The colours at its edges, doubled.
    s32 from = sky_channel(colours[at - 1], shift) + sky_channel(colours[at], shift);
    s32 to = sky_channel(colours[at], shift) + sky_channel(colours[at + 1], shift);
    s32 rows = starts[at + 1] - starts[at];
    s32 value = from * 2 * rows + (to - from) * (2 * (row - starts[at]) + 1);

    if (value <= 0) {
        return 0;
    }
    value = (value + 2 * rows) / (4 * rows);
    return (value > 255) ? 255 : value;
}

// Makes sky_texture from the picture. FALSE for one with a row of more than one colour, a colour that's see-through, or
// two rows further apart in colour than two steps, an edge its artists meant.
static s32 sky_make(const u8* texels, const u16* palette) {
    u16 colours[16];
    s16 starts[17];
    s32 bands = 0;
    s32 band;
    s32 row;
    s32 i;

    for (row = 0; row < SKY_HEIGHT; row++) {
        const u8* line = texels + row * (SKY_WIDTH / 2);
        u16 colour = palette[line[0] & 0xF];

        for (i = 0; i < SKY_WIDTH / 2; i++) {
            if (line[i] != (line[0] & 0xF) * 0x11) {
                return FALSE;
            }
        }
        if ((bands != 0) && (colours[bands - 1] == colour)) {
            continue;
        }
        if ((bands == 16) || !(colour & 1)) {
            return FALSE;
        }
        if (bands != 0) {
            for (i = 1; i <= 11; i += 5) {
                s32 step = ((colour >> i) & 0x1F) - ((colours[bands - 1] >> i) & 0x1F);

                if ((step > 2) || (step < -2)) {
                    return FALSE;
                }
            }
        }
        colours[bands] = colour;
        starts[bands] = row;
        bands++;
    }
    if (bands < 3) {
        return FALSE;
    }
    starts[bands] = SKY_HEIGHT;

    band = 0;
    for (row = 0; row < SKY_HEIGHT; row++) {
        u32 colour;

        if (row == starts[band + 1]) {
            band++;
        }
        colour = (sky_blend(colours, starts, bands, band, row, 11) << 24) |
                 (sky_blend(colours, starts, bands, band, row, 6) << 16) |
                 (sky_blend(colours, starts, bands, band, row, 1) << 8) | 0xFF;
        for (i = 0; i < SKY_COLUMNS; i++) {
            sky_texture[row * SKY_COLUMNS + i] = colour;
        }
    }
    return TRUE;
}

// func_80068410(gfx, sprite)'s start: the sprite's data pointer at 0x4C, its frame an s16 at 0x52, its x scale a float
// at 0x14.
void sky_gradient_sprite(u8* sprite) {
    u32* data;
    SpriteFrame* frame;
    s32 index;
    s32 i;

    sky_sprite = NULL;
    if (!sky_scene) {
        return;
    }
    data = *(u32**)(sprite + 0x4C);
    if ((data == NULL) || (*(u16*)((u8*)data + DATA_BITS) != 4)) {
        return;
    }
    index = *(s16*)(sprite + 0x52);
    frame = (SpriteFrame*)data[DATA_FRAMES] + index;
    if ((frame->width != SKY_WIDTH) || (frame->height != SKY_HEIGHT) || ((frame->centre_x % SKY_WIDER) != 0) ||
        !recomp_background_colors_full()) {
        return;
    }
    if ((sky_texels != frame->texels) || (sky_palette != (u16*)data[DATA_PALETTE])) {
        sky_texels = frame->texels;
        sky_palette = (u16*)data[DATA_PALETTE];
        sky_blends = sky_make(sky_texels, sky_palette);
    }
    if (!sky_blends) {
        return;
    }

    sky_frame.texels = sky_texture;
    sky_frame.width = SKY_COLUMNS;
    sky_frame.height = SKY_HEIGHT;
    sky_frame.centre_x = frame->centre_x / SKY_WIDER;
    sky_frame.centre_y = frame->centre_y;
    for (i = 0; i < DATA_WORDS; i++) {
        sky_data[i] = data[i];
    }
    sky_data[DATA_FRAMES] = (u32)(&sky_frame - index);
    *(u16*)((u8*)sky_data + DATA_BITS) = 32;

    sky_sprite = sprite;
    sky_sprite_data = data;
    sky_sprite_scale = *(f32*)(sprite + 0x14);
    *(u32**)(sprite + 0x4C) = sky_data;
    *(f32*)(sprite + 0x14) = sky_sprite_scale * SKY_WIDER;
}

// Its end, every way out of it.
void sky_gradient_sprite_drawn(void) {
    if (sky_sprite != NULL) {
        *(u32**)(sky_sprite + 0x4C) = sky_sprite_data;
        *(f32*)(sky_sprite + 0x14) = sky_sprite_scale;
        sky_sprite = NULL;
    }
}
