// Online in the game's own menus: an Online line in the Warp Pipe's list in Mushroom Village (func_800F731C's "What
// will you do?"), and the rooms it opens in the game's own message boxes, with its own cursor and sounds. What the pages
// say and what a press does is the engine's (src/game/online_pages.cpp); where online play isn't on, and in a match,
// the list is the game's, untouched.
//
// us.toml's hooks call online_pipe_list, online_pipe_first and online_pipe_chosen from the pipe's part of
// func_800F731C.

#include "patches.h"

// src/game/online_pages.cpp's natives (syms.ld).
typedef struct OnlinePage {
    u32 version;
    u32 screen;
    s32 cursor;
    s32 choices;
    s32 rows;
    u32 cannot;  // a bit for each choice that can't be chosen now
    u32 turns;   // a bit for each setting: left and right change it
    s32 typing;
} OnlinePage;

u32 mp1_online_on(void);
void mp1_online_open(void);
u32 mp1_online_update(void);
u32 mp1_online_page(OnlinePage* page, u8* text, u32 size);
void mp1_online_choose(s32 choice);
void mp1_online_turn(s32 choice, s32 by);
void mp1_online_type(s32 what);

// The message boxes' (6D4E0.c); func_80071C8C and func_80071E80, the decomp's own, open and close a village box.
extern s16 func_8006FCC0(s16 win);              // a box's state: 0 idle, 1 its text is being written, 6 choosing
extern s32 func_8006E318(s16 win);              // writes a box's text on
extern void func_8006EB40(s16 win);             // clears its text
extern void func_8006E070(s16 win, s32 speed);  // 0: the text at once
extern void func_8006E154(s16 win, s16 alpha);  // the frame's
extern void func_80071788(s32 win, s16 choice);  // makes a choice one that can't be chosen
extern s16 func_80071278(TextWindow* win);      // this frame's presses on the box's controllers
extern TextWindow* D_800ED4B0;                  // the boxes

#define PRESS_A 0x8000
#define PRESS_B 0x4000
#define PRESS_START 0x1000
#define PRESS_UP 0x0800
#define PRESS_DOWN 0x0400
#define PRESS_LEFT 0x0200
#define PRESS_RIGHT 0x0100

// The game's PlaySound, by its address: its name in the build is Windows' too, so the game's is renamed (us.toml).
#define play_sound ((s32 (*)(s32))0x800602AC)

#define SOUND_OPEN 0x3A
#define SOUND_CLOSE 0x3B
#define SOUND_MOVE 0xF5
#define SOUND_CHOOSE 0xF7
#define SOUND_BACK 0xF8

#define STATE_WRITING 1
#define STATE_CHOOSING 6

#define CODE_NEW_LINE 0x0A
#define CODE_CHOICE 0x0C
#define CODE_CHOICE_END 0x0D
#define CODE_SPACE 0x10

// The room's box: its size around its lines, a line's height (the letters' 12 and 2 between), and the text's width
// (src/game/online_pages.cpp's LINE_WIDTH, and room for the last letter).
#define BOX_TEXT_W 240
#define BOX_W (BOX_TEXT_W + 8)
#define BOX_H(rows) ((rows) * 14 + 6)

// Where a village list of five lines starts in its box, 90 high.
#define LIST_FIVE_Y 12

static u8 list_text[256];
static u8 page_text[1024];
static s32 list_online = -1;  // the Online line's place in the list shown (-1 none)

// The game's list `string` with Online before its last line, "Hear Game Rules.", in that line's own layout; the
// string as it is where there is no Online. `win` is the list's box, which shows four lines: a list of five (Continue
// Last Game there) starts higher in it.
void* online_pipe_list(s16 win, s32 string) {
    static const u8 online[] = {'P', 'l', 'a', 'y', CODE_SPACE, 'O', 'n', 'l', 'i', 'n', 'e', 0x85};
    u8* text;
    s32 length, last, line, i, n;

    list_online = -1;
    if (!mp1_online_on()) {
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

// A room's box of so many lines, in the middle of the screen: the boards' message box.
static s16 open_box(s32 rows, u8 ports) {
    s16 win = func_8006D010((320 - BOX_W) / 2, (240 - BOX_H(rows)) / 2, BOX_W, BOX_H(rows), 0, 0);

    if (win < 0) {
        return win;
    }
    func_8006E154(win, 0xC8);
    func_800717C0(win);
    func_800674F4(D_800ED4B0[win].unk_44, 4, 0x90, 0x90, 0xB0);  // grey: a choice that can't be chosen now
    func_8006DA1C(win, 0x40, 0x40);
    func_8006E070(win, 0);
    D_800ED4B0[win].unk_01 = ports;
    return win;
}

static void zoom_box(s16 win, s32 opening) {
    s32 i;

    play_sound(opening ? SOUND_OPEN : SOUND_CLOSE);
    for (i = 0; i <= 10; i++) {
        f32 scale = (opening ? i : 10 - i) / 10.0f;
        func_8006DE20(win, scale, scale);
        HuPrcVSleep();
    }
}

// The box's choice cursor on `choice`, as func_8006FCF0 starts it; the box's process moves it from there.
static void start_choosing(s16 win, s32 choice) {
    TextWindow* box = &D_800ED4B0[win];

    if (box->unk_42 == -1) {
        void* picture = DataRead(0x85);
        box->unk_42 = func_800678A4(picture);
        HuMemDirectFree(picture);
        func_80067208(box->unk_44, 11, box->unk_42, 0);
        func_8006752C(box->unk_44, 11, 0x100);
        func_80067480(box->unk_44, 11, 0xFFFF);
        func_800674BC(box->unk_44, 11, 0x1009000);
        func_80067384(box->unk_44, 11, box->unk_38 - 1);
    }
    box->unk_11 = choice;
    box->unk_00 = STATE_CHOOSING;
    box->unk_6E = 1;
    *(s16*)((u8*)box + 0x78) = 0;
}

static void write_page(s16 win, OnlinePage* page) {
    s32 i;

    func_8006EB40(win);
    LoadStringIntoWindow(win, page_text, -1, -1);
    // Written here at once, not by the box's process a frame later, so a page that changes doesn't blink.
    for (i = 0; i < 4 && func_8006FCC0(win) == STATE_WRITING; i++) {
        func_8006E318(win);
    }
    for (i = 0; i < page->choices; i++) {
        if (page->cannot & (1 << i)) {
            func_80071788(win, i);
        }
    }
    if (page->choices > 0) {
        start_choosing(win, page->cursor);
    }
}

static void type(u16 pressed) {
    if (pressed & PRESS_START) {
        play_sound(SOUND_CHOOSE);
        mp1_online_type(3);
    } else if (pressed & PRESS_B) {
        play_sound(SOUND_BACK);
        mp1_online_type(-2);
    } else if (pressed & PRESS_A) {
        play_sound(SOUND_CHOOSE);
        mp1_online_type(2);
    } else if (pressed & PRESS_UP) {
        play_sound(SOUND_MOVE);
        mp1_online_type(1);
    } else if (pressed & PRESS_DOWN) {
        play_sound(SOUND_MOVE);
        mp1_online_type(-1);
    }
}

// Online, from its first page until the player leaves it. A match that starts doesn't come back: the game starts again
// into it.
static void online_rooms(u8 ports) {
    OnlinePage page;
    s16 win = -1;
    s32 rows = 0;
    u32 state;

    page.version = 0;
    page.screen = 0;
    page.cursor = 0;
    page.choices = 0;
    page.typing = 0;
    mp1_online_open();
    while ((state = mp1_online_update()) == 1) {
        u32 screen = page.screen;

        if (win >= 0 && page.choices > 0) {
            TextWindow* box = &D_800ED4B0[win];
            if (func_8006FCC0(win) != STATE_CHOOSING) {
                mp1_online_choose((s8)box->unk_11);
                page.cursor = (s8)box->unk_11 < 0 ? page.cursor : (s8)box->unk_11;
                page.version = 0;  // the page again, with its cursor, whether it changed or not
                page.choices = 0;
                continue;
            }
            page.cursor = (s8)box->unk_11;
            if (page.turns & (1 << page.cursor)) {
                u16 pressed = func_80071278(box);
                if (pressed & (PRESS_LEFT | PRESS_RIGHT)) {
                    play_sound(SOUND_MOVE);
                    mp1_online_turn(page.cursor, pressed & PRESS_LEFT ? -1 : 1);
                }
            }
        } else if (win >= 0 && page.typing) {
            type(func_80071278(&D_800ED4B0[win]));
        }
        if (mp1_online_page(&page, page_text, sizeof(page_text))) {
            // A box fits its page; while a page stays, its box only grows (a player leaving doesn't shrink it).
            if (win < 0 || page.rows > rows || (page.screen != screen && page.rows != rows)) {
                s16 before = win;
                rows = page.rows;
                if (before >= 0) {
                    func_80070D90(before);
                }
                win = open_box(rows, ports);
                if (win < 0) {
                    break;  // no box left
                }
                write_page(win, &page);
                if (before < 0) {
                    zoom_box(win, TRUE);
                }
            } else {
                write_page(win, &page);
            }
        }
        HuPrcVSleep();
    }
    if (state == 2) {
        while (TRUE) {
            HuPrcVSleep();
        }
    }
    if (win >= 0) {
        zoom_box(win, FALSE);
        func_80070D90(win);
    }
}

// What the player chose in the list: Online's rooms open here, and the list again after them; the game gets its own
// lines' numbers.
s32 online_pipe_chosen(s16 win, s32 choice) {
    if (list_online < 0) {
        return choice;
    }
    while (choice == list_online) {
        func_80071E80(win, TRUE);
        online_rooms(D_800ED4B0[win].unk_01);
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
