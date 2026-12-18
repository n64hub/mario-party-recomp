// A message box's text, hidden while the box opens and closes (the General tab's Message Box Text, at Hide During
// Animation; at Original the game's own). The rule is lib/mario-party-engine's patches/window_text.c, the same in the
// three games; here are this game's calls to it.
//
// A message box (TextWindow, D_800ED4B0's slots) is a group of 20 sprites: the frame is member 0, the text layers 1 to
// 10 (pictures the game draws the text into, func_8006F718, which shows each as it draws on it), the arrow 11 and the
// portraits after it. Each step of a box opening or closing sets its scale through func_8006DE20, which keeps it in
// TextWindow +0xEC and +0xF0 and sets it on members 0 to 10: the swing a board's host comes in with (Koopa's welcome,
// ShowTextWindow, 0 to 1 in ten steps while it turns, and HideTextWindow back), the zoom (func_80071C8C, 0 to 1 in
// tenths, and func_80071E80), and a box's size set once (func_800714F0's results screen dimmer). So that function tells
// the engine each box's height scale, and the sprite manager's show (func_80067480) and hide (func_800674BC) ask it
// about a text layer.
//
// func_8006DE20, func_80067480 and func_800674BC are not in the decomp (INCLUDE_ASM); the ones here do what the game's
// do (their recompiled code).

#include "patches.h"
#include "engine_names.h"
#include "../lib/mario-party-engine/patches/window_text.h"

#define WINDOW_SPRITES 11

RECOMP_PATCH void func_8006DE20(s16 winId, f32 sx, f32 sy) {
    TextWindow* win = &D_800ED4B0[winId];
    s16 group = win->unk_44;
    s16 i;

    *(f32*)((u8*)win + 0xEC) = sx;
    *(f32*)((u8*)win + 0xF0) = sy;
    for (i = 0; i < WINDOW_SPRITES; i++) {
        func_80067354(group, i, sx, sy);
    }
    window_text_scaled(winId, group, sy);
}

// Shows a sprite: takes attr off its attributes.
RECOMP_PATCH void func_80067480(s16 group, s16 member, s32 attr) {
    u8* sprite = WINDOW_TEXT_SPRITE(group, member);
    s32 value;

    attr = window_text_showing(group, member, attr);
    value = *(s32*)(sprite + 0x48) & ~attr;
    *(s32*)(sprite + 0x48) = value;
    *(s32*)(sprite + 0x20) = value;
}

// Hides a sprite: puts attr on its attributes.
RECOMP_PATCH void func_800674BC(s16 group, s16 member, s32 attr) {
    u8* sprite = WINDOW_TEXT_SPRITE(group, member);
    s32 value;

    window_text_hiding(group, member, attr);
    value = *(s32*)(sprite + 0x48) | attr;
    *(s32*)(sprite + 0x48) = value;
    *(s32*)(sprite + 0x20) = value;
}
