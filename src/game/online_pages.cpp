// Online in Mario Party 1's own menus: the natives patches/online_pages.c calls (patches/syms.ld). The room and its
// pages are the engine's (lib/mario-party-engine/src/netplay/room_pages.h, one set of pages for every game); here a
// page becomes the bytes the game's message boxes take, wrapped to the box by the game's own letter widths, and the
// patch's presses go back to the pages.
//
// Shown only where the start menu's Online is (game_pages_on), and never in a match, whose copies must all see the
// same menus.
//
// Desktop builds only, as online play is; the web build has the natives as stubs that say "off".

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "recomp.h"
#include "librecomp/helpers.hpp"

#ifndef __EMSCRIPTEN__

#include "engine_native.h"
#include "menu.h"
#include "room_pages.h"

namespace {

using netplay::PageChoice;
using netplay::RoomPage;
using netplay::RoomPages;

// The message boxes' text codes (src/6D4E0.c's func_8006E318). The colours are the box's as patches/online_pages.c
// sets it up: the game's message boxes', and grey in the place of their magenta.
constexpr char GREY = 0x04, YELLOW = 0x07, WHITE = 0x08;
constexpr char NEW_LINE = 0x0A, CHOICE = 0x0C, CHOICE_END = 0x0D, TAB = 0x0E, SPACE = 0x10;
constexpr char A_BUTTON = 0x21, B_BUTTON = 0x22, STICK = 0x28;

// The box: how wide a line can be (patches/online_pages.c's BOX_TEXT_W), a choice's place after the cursor's, and how
// many lines fit the screen.
constexpr int LINE_WIDTH = 232;
constexpr int TAB_WIDTH = 12;
constexpr int MOST_ROWS = 13;

constexpr uint32_t LETTER_WIDTHS = 0x800C5E34u;  // D_800C5E34, u8 by text code

// A page as the patch keeps it (patches/online_pages.c's OnlinePage, the same fields in the same order, words).
enum : int { VERSION = 0, SCREEN = 4, CURSOR = 8, CHOICES = 12, ROWS = 16, CANNOT = 20, TURNS = 24, TYPING = 28 };

std::vector<int> shown_ids;  // the choices of the page the patch shows

// ASCII to the text codes; a character the letters don't have is left out.
std::string to_game(const std::string& text) {
    std::string out;
    bool open_quote = true;
    for (char c : text) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
            out += c;
            continue;
        }
        switch (c) {
            case ' ': out += SPACE; break;
            case '-':
            case '_': out += char(0x3D); break;
            case '\'': out += char(0x5C); break;
            case '(': out += char(0x5D); break;
            case ')': out += char(0x5E); break;
            case '/': out += char(0x5F); break;
            case ':':
            case ';': out += char(0x7B); break;
            case ',': out += char(0x82); break;
            case '.': out += char(0x85); break;
            case '"': out += open_quote ? char(0xC0) : char(0xC1); open_quote = !open_quote; break;
            case '!': out += char(0xC2); break;
            case '?': out += char(0xC3); break;
            default: break;
        }
    }
    return out;
}

int width(const uint8_t* rdram, const std::string& codes) {
    int w = 0;
    for (char c : codes) {
        w += rdram[((LETTER_WIDTHS + uint8_t(c)) ^ 3) - 0x80000000u];
    }
    return w;
}

// The text in lines no wider than the box, broken at spaces (a word wider than the box, anywhere).
std::vector<std::string> wrapped(const uint8_t* rdram, const std::string& text, int most) {
    std::vector<std::string> lines(1);
    std::string codes = to_game(text) + SPACE;
    std::string word;
    for (char c : codes) {
        if (c != SPACE) {
            if (width(rdram, word + c) > most) {
                if (!lines.back().empty()) lines.emplace_back();
                lines.back() = word;
                lines.emplace_back();
                word.clear();
            }
            word += c;
            continue;
        }
        std::string longer = lines.back().empty() ? word : lines.back() + SPACE + word;
        if (width(rdram, longer) > most) {
            lines.push_back(word);
        } else {
            lines.back() = longer;
        }
        word.clear();
    }
    return lines;
}

// One line, cut to the box: a choice stays one line, so the cursor's moves and the box's height stay simple.
std::string cut(const uint8_t* rdram, const std::string& text, int most) {
    std::string codes = to_game(text);
    while (!codes.empty() && width(rdram, codes) > most) codes.pop_back();
    return codes;
}

// How to type with a controller, under an entry.
std::vector<std::string> entry_help() {
    auto s = [](const char* t) { return to_game(t); };
    return {
        STICK + s(" Up and Down: change the letter"),
        A_BUTTON + s(" Next letter   ") + B_BUTTON + s(" Erase"),
        s("START: Done"),
    };
}

// The page's text; rows, how many lines it has. The choices always fit: the lines above them give way.
std::string page_text(const uint8_t* rdram, const RoomPage& p, int& rows) {
    std::string out;
    std::vector<std::string> below;
    if (p.typing) {
        below = entry_help();
    }
    int keep = 1 + (p.typing ? 1 + int(below.size()) : int(p.choices.size()));
    int left = std::max(0, MOST_ROWS - keep);

    rows = 1;
    out += YELLOW;
    out += cut(rdram, p.title, LINE_WIDTH);
    out += WHITE;
    for (const std::string& line : p.lines) {
        for (const std::string& part : wrapped(rdram, line, LINE_WIDTH)) {
            if (left-- <= 0) break;
            out += NEW_LINE;
            out += part;
            rows++;
        }
    }
    if (p.typing) {
        // The letter up and down turn is yellow (a space, which has nothing to show, as a dash).
        std::string entry = to_game(p.entry);
        int at = std::clamp(p.entry_at, 0, std::max(0, int(entry.size()) - 1));
        out += NEW_LINE;
        out += TAB;
        for (int i = 0; i < int(entry.size()); i++) {
            if (i == at) out += YELLOW;
            out += i == at && entry[i] == SPACE ? char(0x3D) : entry[i];
            if (i == at) out += WHITE;
        }
        rows++;
        for (const std::string& line : below) {
            out += NEW_LINE;
            out += line;
            rows++;
        }
        return out;
    }
    for (const PageChoice& c : p.choices) {
        out += NEW_LINE;
        out += TAB;
        out += CHOICE;
        if (!c.can) out += GREY;
        out += cut(rdram, c.text, LINE_WIDTH - TAB_WIDTH);
        if (!c.can) out += WHITE;
        out += CHOICE_END;
        rows++;
    }
    return out;
}

}  // namespace

// u32 mp1_online_on(void): whether the game's menus have Online.
extern "C" void mp1_online_on(uint8_t* rdram, recomp_context* ctx) {
    _return<uint32_t>(ctx, mp_netplay_menu::game_pages_on() && mp_netplay::session() == nullptr);
}

// void mp1_online_open(void): the first page.
extern "C" void mp1_online_open(uint8_t* rdram, recomp_context* ctx) {
    mp_netplay_menu::game_pages().open();
}

// u32 mp1_online_update(void): once a frame; 0 once the player has left Online, 1 while a page shows, 2 once the match
// has started, in a new copy of the game: this one is quitting.
extern "C" void mp1_online_update(uint8_t* rdram, recomp_context* ctx) {
    RoomPages& pages = mp_netplay_menu::game_pages();
    switch (pages.update()) {
        case RoomPages::State::Closed: _return<uint32_t>(ctx, 0); return;
        case RoomPages::State::Open: _return<uint32_t>(ctx, 1); return;
        case RoomPages::State::Started: break;
    }
    std::string why;
    if (mp_netplay::restart_into_match(pages.take_match(), why)) {
        _return<uint32_t>(ctx, 2);
        return;
    }
    pages.open(why);
    pages.update();
    _return<uint32_t>(ctx, 1);
}

// u32 mp1_online_page(OnlinePage* page, u8* text, u32 size): 0 while the page is the one `page` holds; else 1, with the
// page's text at `text` and the rest in `page`. The cursor stays on its choice, wherever that is now (a player joined),
// and on another page starts where the page says.
extern "C" void mp1_online_page(uint8_t* rdram, recomp_context* ctx) {
    gpr page = ctx->r4;
    gpr text = ctx->r5;
    size_t size = size_t(uint32_t(ctx->r6));
    const RoomPage& p = mp_netplay_menu::game_pages().page();
    if (uint32_t(MEM_W(VERSION, page)) == p.version) {
        _return<uint32_t>(ctx, 0);
        return;
    }

    int at = int(MEM_W(CURSOR, page));
    int id = uint32_t(MEM_W(SCREEN, page)) == p.screen && at >= 0 && at < int(shown_ids.size()) ? shown_ids[at] : p.at;
    int cursor = 0;
    uint32_t cannot = 0, turns = 0;
    shown_ids.clear();
    for (size_t i = 0; i < p.choices.size() && i < 24; i++) {  // the box takes 24
        shown_ids.push_back(p.choices[i].id);
        if (p.choices[i].id == id) cursor = int(i);
        if (!p.choices[i].can) cannot |= 1u << i;
        if (p.choices[i].turns) turns |= 1u << i;
    }

    int rows = 0;
    std::string codes = page_text(rdram, p, rows);
    if (size == 0) {
        _return<uint32_t>(ctx, 0);
        return;
    }
    size_t n = std::min(codes.size(), size - 1);
    for (size_t i = 0; i < n; i++) {
        MEM_B(i, text) = codes[i];
    }
    MEM_B(n, text) = 0;

    MEM_W(VERSION, page) = int32_t(p.version);
    MEM_W(SCREEN, page) = int32_t(p.screen);
    MEM_W(CURSOR, page) = cursor;
    MEM_W(CHOICES, page) = int32_t(shown_ids.size());
    MEM_W(ROWS, page) = rows;
    MEM_W(CANNOT, page) = int32_t(cannot);
    MEM_W(TURNS, page) = int32_t(turns);
    MEM_W(TYPING, page) = p.typing;
    _return<uint32_t>(ctx, 1);
}

// void mp1_online_choose(s32 choice): the player chose it; -1, B.
extern "C" void mp1_online_choose(uint8_t* rdram, recomp_context* ctx) {
    int choice = int(ctx->r4);
    if (choice < 0) {
        mp_netplay_menu::game_pages().back();
    } else if (choice < int(shown_ids.size())) {
        mp_netplay_menu::game_pages().choose(shown_ids[choice]);
    }
}

// void mp1_online_turn(s32 choice, s32 by): left (-1) or right (1) on a setting.
extern "C" void mp1_online_turn(uint8_t* rdram, recomp_context* ctx) {
    int choice = int(ctx->r4);
    if (choice >= 0 && choice < int(shown_ids.size())) {
        mp_netplay_menu::game_pages().turn(shown_ids[choice], int(ctx->r5));
    }
}

// void mp1_online_type(s32 what): on an entry: 1 or -1 turns the letter, 2 the next one, -2 erases one, 3 done.
extern "C" void mp1_online_type(uint8_t* rdram, recomp_context* ctx) {
    RoomPages& pages = mp_netplay_menu::game_pages();
    int what = int(ctx->r4);
    switch (what) {
        case 1:
        case -1: pages.entry_turn(what); break;
        case 2: pages.entry_next(); break;
        case -2: pages.entry_erase(); break;
        case 3: pages.entry_done(); break;
        default: break;
    }
}

#else  // __EMSCRIPTEN__: a page can't start the game again into a match, so its menus have no Online.

extern "C" void mp1_online_on(uint8_t* rdram, recomp_context* ctx) { ctx->r2 = 0; }
extern "C" void mp1_online_open(uint8_t* rdram, recomp_context* ctx) {}
extern "C" void mp1_online_update(uint8_t* rdram, recomp_context* ctx) { ctx->r2 = 0; }
extern "C" void mp1_online_page(uint8_t* rdram, recomp_context* ctx) { ctx->r2 = 0; }
extern "C" void mp1_online_choose(uint8_t* rdram, recomp_context* ctx) {}
extern "C" void mp1_online_turn(uint8_t* rdram, recomp_context* ctx) {}
extern "C" void mp1_online_type(uint8_t* rdram, recomp_context* ctx) {}

#endif
