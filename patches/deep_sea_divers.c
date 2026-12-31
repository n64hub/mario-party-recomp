// Deep Sea Divers (overlay 0x30): the picture behind its water, and the lines its divers hang on.
//
// The picture (file 0x440006, 160x320 CI8, drawn twice as wide): its first and its last column are paler than the ones
// beside them. At 4:3 they lie at the screen's edges, where a TV's overscan hid them. Past 1.78 the picture goes on
// mirrored past its sides (patches/widescreen.c's zoomed_scenes), so each of them met its own mirror image: a pale line
// down the sky and the sea near either side of the window. They take their neighbours' colours as the minigame makes
// the picture's sprite, so it goes on through its edges unbroken, and ends at them without a line.
//
// The lines: func_800FE378_DeepSeaDivers draws one, a curve of 17 points from the diver to the tip of the rod in the
// boat, from its record at 0x80100610 (48 bytes each, the diver's number their index): its length at 0x8, and at 0x2C
// its two ends' places, the diver's first. The curve's middle hangs straight under the diver's end by what the line is
// longer than the way between them, and 50 more. The game ties the diver's end to the diver's own place, which is
// between the feet: the line ran down through the body and came out between the legs in a loop. While a line is drawn,
// its end is put on the diver's back instead, following the torso as it turns and swims, with no more slack than hangs
// behind the body. The game's own numbers are put back after, so how far a diver gets is as it was.
#include "patches.h"

extern u8* D_800EE330[];

void guTranslateF(float mf[4][4], float x, float y, float z);

#define DIVERS_PICTURE_GROUP (*(s16*)0x8010179E)
#define DIVERS_PICTURE_WIDTH 160
#define DIVERS_PICTURE_HEIGHT 320

typedef struct {
    u8* pixels;
    u16 width;
    u16 height;
} DiversPicture;

void deep_sea_divers_picture(void) {
    u8* sprite = *(u8**)(D_800EE330[DIVERS_PICTURE_GROUP] + 0xC);
    DiversPicture* picture = **(DiversPicture***)(sprite + 0x4C);
    u8* row = picture->pixels;
    s32 y;

    if (picture->width != DIVERS_PICTURE_WIDTH || picture->height != DIVERS_PICTURE_HEIGHT) {
        return;
    }
    for (y = 0; y < DIVERS_PICTURE_HEIGHT; y++, row += DIVERS_PICTURE_WIDTH) {
        row[0] = row[1];
        row[DIVERS_PICTURE_WIDTH - 1] = row[DIVERS_PICTURE_WIDTH - 2];
    }
}

typedef struct {
    s16 flags;
    s16 form;
    s16 last;
    s16 phase;
    f32 length;
    f32 unk_0C;
    f32 swing;
    Vec3f boat;
    Vec3f diver;
    u8* points;
} DiversLine;

#define DIVERS_LINES ((DiversLine*)0x80100610)
#define DIVERS_COUNT 2
// The players' objects, each diver's after the player's in its boat.
#define DIVERS_OBJECT(diver) (*(u8**)(0x80101784 + 8 * (diver)))

// Where on the back, from the torso's own middle: up it and behind it.
#define LINE_BACK_UP 18.0f
#define LINE_BACK_BEHIND 26.0f
#define LINE_SLACK_MOST 60.0f

static Vec3f line_end;
static f32 line_length;
static DiversLine* line_moved = NULL;

void deep_sea_divers_line_start(DiversLine* line) {
    s32 diver = line - DIVERS_LINES;
    Vec3f* end = (Vec3f*)(line->points + 0x8);
    Vec3f* rod = (Vec3f*)(line->points + line->last * 0x20 + 0x8);
    unk2C0C0Struct50* torso;
    unk_ovl_2D_struct* form;
    u8* object;
    Mat4 back;
    f32 slack;
    f32 x;
    f32 y;
    f32 z;

    line_moved = NULL;
    if (diver < 0 || diver >= DIVERS_COUNT) {
        return;
    }
    object = DIVERS_OBJECT(diver);
    if (((u32)object >> 24) != 0x80) {
        return;
    }
    form = &D_800F2B7C[**(s16**)(object + 0x40)];
    if (((u32)form->unk_6C >> 24) != 0x80 || ((u32)form->unk_6C->unk_A0 >> 24) != 0x80) {
        return;
    }
    torso = form->unk_6C->unk_A0;

    guTranslateF(back, 0.0f, 0.0f, 0.0f);
    MtxRotate(back, form->unk_30, form->unk_34, form->unk_38);
    MtxTranslate(back, torso->unk_38.x, torso->unk_38.y, torso->unk_38.z);
    MtxRotate(back, torso->unk_44.x, torso->unk_44.y, torso->unk_44.z);
    MtxTranslate(back, 0.0f, LINE_BACK_UP, -LINE_BACK_BEHIND);

    line_moved = line;
    line_end = *end;
    line_length = line->length;

    x = rod->x - end->x;
    y = rod->y - end->y;
    z = rod->z - end->z;
    slack = line->length - sqrtf(x * x + y * y + z * z);
    if (slack < 0.0f) {
        slack = 0.0f;
    } else if (slack > LINE_SLACK_MOST) {
        slack = LINE_SLACK_MOST;
    }
    end->x += back[3][0];
    end->y += back[3][1];
    end->z += back[3][2];
    x = rod->x - end->x;
    y = rod->y - end->y;
    z = rod->z - end->z;
    line->length = sqrtf(x * x + y * y + z * z) + slack;
}

void deep_sea_divers_line_end(void) {
    if (line_moved != NULL) {
        *(Vec3f*)(line_moved->points + 0x8) = line_end;
        line_moved->length = line_length;
        line_moved = NULL;
    }
}
