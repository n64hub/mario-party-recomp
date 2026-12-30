// Online in the game's own menus: an Online line in the Warp Pipe's list in Mushroom Village (func_800F731C's "What
// will you do?"), which opens online play's screen over the village (the engine's src/netplay/room_overlay.h). Where
// online play isn't on, and in a match, the list is the game's, untouched.
//
// us.toml's hooks call online_pipe_list, online_pipe_first and online_pipe_chosen from the pipe's part of
// func_800F731C.

#include "patches.h"

// The engine's (lib/mario-party-engine/src/netplay/room_natives.cpp): online play's screen over the game.
u32 mp_online_on(void);       // there is online play, and this isn't a match
u32 mp_online_show(void);     // opens it; 0 when it can't
u32 mp_online_showing(void);  // until the player leaves it
s32 mp_online_sound(void);    // the next sound for the game to play: online_sounds' places, from 1, 0 for none

// The message boxes' (6D4E0.c); func_80071C8C and func_80071E80, the decomp's own, open and close a village box.
extern s16 func_8006FCC0(s16 win);   // a message box's state: 0 idle
extern void func_8006EB40(s16 win);  // clears its text
extern TextWindow* D_800ED4B0;       // the boxes

// The game's PlaySound, by its address: its name in the build is Windows' too, so the game's is renamed (us.toml).
#define play_sound ((s32 (*)(s32))0x800602AC)

#define CODE_NEW_LINE 0x0A
#define CODE_CHOICE 0x0C
#define CODE_CHOICE_END 0x0D
#define CODE_SPACE 0x10

// Where a village list of five lines starts in its box, 90 high.
#define LIST_FIVE_Y 12

static u8 list_text[256];
static s32 list_online = -1;  // the Online line's place in the list shown (-1 none)

// The game's list `string` with Online before its last line, "Hear Game Rules.", in that line's own layout; the
// string as it is where there is no Online. `win` is the list's box, which shows four lines: a list of five (Continue
// Last Game there) starts higher in it.
void* online_pipe_list(s16 win, s32 string) {
    // "Play Online (Experimental).": the word goes once it is well tested.
    static const u8 online[] = {'P', 'l', 'a', 'y', CODE_SPACE, 'O', 'n', 'l', 'i', 'n', 'e', CODE_SPACE, 0x5D,
        'E', 'x', 'p', 'e', 'r', 'i', 'm', 'e', 'n', 't', 'a', 'l', 0x5E, 0x85};
    u8* text;
    s32 length, last, line, i, n;

    list_online = -1;
    if (!mp_online_on()) {
        return (void*)string;
    }
    text = func_8005B7E8(string);
    last = -1;
    for (length = 0; text[length] != 0; length++) {
        if (text[length] == CODE_CHOICE) {
            last = length;
            list_online++;
        }
    }
    for (line = last; line > 0 && text[line - 1] != CODE_NEW_LINE; line--) {
    }
    if (last < 0 || length + (last - line) + (s32)sizeof(online) + 4 > (s32)sizeof(list_text)) {
        list_online = -1;
        func_8005B838(text);
        return (void*)string;
    }
    n = 0;
    for (i = 0; i <= last; i++) {
        list_text[n++] = text[i];  // up to the last line's choice, which becomes Online's
    }
    for (i = 0; i < (s32)sizeof(online); i++) {
        list_text[n++] = online[i];
    }
    list_text[n++] = CODE_CHOICE_END;
    list_text[n++] = CODE_NEW_LINE;
    for (i = line; i <= length; i++) {
        list_text[n++] = text[i];
    }
    func_8005B838(text);
    if (list_online >= 2) {
        TextWindow* box = &D_800ED4B0[win];
        box->unk_26 = box->unk_2E = LIST_FIVE_Y;
        box->unk_2A = 5 * 14;
    }
    return list_text;
}

// The list's line the cursor starts on, with Online in it.
s32 online_pipe_first(s32 choice) {
    return list_online >= 0 && choice >= list_online ? choice + 1 : choice;
}

// Online play's screen, until the player leaves it, with the game's own sounds. A match that starts doesn't come back:
// the game starts again into it.
static void online_screen(void) {
    static const u8 online_sounds[] = {0x3A, 0x3B, 0xF5, 0xF7, 0xF8};  // opened, closed, moved, chosen, back
    s32 sound;

    if (!mp_online_show()) {
        return;
    }
    while (mp_online_showing()) {
        HuPrcVSleep();
        sound = mp_online_sound();
        if (sound != 0) {
            play_sound(online_sounds[sound - 1]);
        }
    }
}

// What the player chose in the list: online play's screen opens here, and the list again after it; the game gets its
// own lines' numbers.
s32 online_pipe_chosen(s16 win, s32 choice) {
    if (list_online < 0) {
        return choice;
    }
    while (choice == list_online) {
        func_80071E80(win, TRUE);
        online_screen();
        func_8006EB40(win);
        LoadStringIntoWindow(win, list_text, -1, -1);
        while (func_8006FCC0(win) != 0) {
            HuPrcVSleep();
        }
        func_80071C8C(win, TRUE);
        choice = func_8006FCF0(win, list_online, 0);
    }
    return choice > list_online ? choice - 1 : choice;
}
