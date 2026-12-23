// Tug o' War (overlay 0x32) draws its sun as a display list it builds itself each frame (func_800FAE90_TugOWar):
// one 64x64 I4 texture loaded once and set on tile 0, then one texture rectangle per texel row, each 1 to 3 pixels
// tall with its y edges on whole pixels and its x shifted by a wave, the colour the primitive yellow and the
// texture's intensity its alpha. While the intro's camera pulls back, the sun shrinks and its rows' heights change
// from one game frame to the next: rows that were 3 pixels tall become 2 and back, at different rows each frame.
//
// RT64 draws the frames between two of the game's (60 a second here against the game's 30) by pairing each texture
// rectangle with the previous frame's that looks the same (same texture and tile) and has the same size, the nearest
// first, and drawing it part way from one to the other. All of the sun's rows look the same, so where a row's height
// changed it was paired with its neighbour's, a row above or below: drawn half a pixel off, it left a gap, and the
// orange sky showed through it as a thin horizontal line across the sun (in 4 to 6 of the intro's frames between).
// Later RT64s pair the rows without a gap, but still each with a neighbour's: at 120 frames a second the sun's upper
// edge went up to 2 of 360 rows past its place and slid back in every other game frame of the pull-back.
//
// Here the sun's list is read once the function has ended it: where its rows' sizes differ from what they were the
// last time, the pair key of the tile they are drawn with is turned, as the engine's src/hud.cpp does for a sprite
// drawn at another scale (KEY_TURNED there says what the key is). The console reads nothing from those bits, so the sun
// looks the same, but RT64 (N64Recomp-browser v0.350.0 on) pairs none of its rows: in the frames between, the sun is
// drawn where the game put it in the last game frame, whole. When the rows keep their sizes (the sun still, or only its
// wave moving), the key stays what it was and RT64 pairs each row with itself as before.

#include "recomp.h"
#include "librecomp/helpers.hpp"

#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {
    constexpr uint32_t G_TEXRECT = 0xE4;
    constexpr uint32_t G_SETTILE = 0xF5;
    constexpr uint32_t G_SETTIMG = 0xFD;
    constexpr uint32_t G_ENDDL = 0xDF;
    // A bit of a tile's pair key, the top five bits of a G_SETTILE's second word (the engine's src/hud.cpp).
    constexpr uint32_t KEY_TURNED = 1u << 27;
    // The list is a few hundred commands long; past this many, it is not one this function wrote.
    constexpr int MAX_COMMANDS = 4096;

    struct Sun {
        std::vector<std::pair<uint32_t, uint32_t>> sizes;
        bool turned = false;
    };

    // By the texture the list loads, so another list the function builds keeps its own.
    std::unordered_map<uint32_t, Sun> suns;
    gpr list_start = 0;
}

// mp_tug_sun_start(list): func_800FAE90_TugOWar is about to build a list at this address.
extern "C" void mp_tug_sun_start(uint8_t* rdram, gpr list) {
    (void)rdram;
    list_start = list;
}

// mp_tug_sun_end(end): it has written the list's end command at this address.
extern "C" void mp_tug_sun_end(uint8_t* rdram, gpr end) {
    gpr start = list_start;
    list_start = 0;
    if (start == 0 || end < start || (end - start) / 8 > MAX_COMMANDS) {
        return;
    }
    uint32_t texture = 0;
    uint32_t tiles = 0;
    std::vector<std::pair<uint32_t, uint32_t>> sizes;
    for (gpr at = start; at < end; at += 8) {
        uint32_t w0 = (uint32_t)MEM_W(0, at);
        uint32_t w1 = (uint32_t)MEM_W(4, at);
        switch (w0 >> 24) {
            case G_SETTIMG:
                if (texture == 0) {
                    texture = w1;
                }
                break;
            case G_TEXRECT: {
                uint32_t lrx = (w0 >> 12) & 0xFFF, lry = w0 & 0xFFF;
                uint32_t ulx = (w1 >> 12) & 0xFFF, uly = w1 & 0xFFF;
                sizes.emplace_back(lrx - ulx, lry - uly);
                tiles |= 1u << ((w1 >> 24) & 7);
                break;
            }
        }
    }
    if (texture == 0 || sizes.empty() || ((uint32_t)MEM_W(0, end) >> 24) != G_ENDDL) {
        return;
    }
    auto found = suns.find(texture);
    if (found == suns.end()) {
        suns[texture].sizes = std::move(sizes);
        return;
    }
    Sun& sun = found->second;
    if (sun.sizes != sizes) {
        sun.turned = !sun.turned;
        sun.sizes = std::move(sizes);
    }
    if (!sun.turned) {
        return;
    }
    for (gpr at = start; at < end; at += 8) {
        uint32_t w0 = (uint32_t)MEM_W(0, at);
        uint32_t w1 = (uint32_t)MEM_W(4, at);
        if ((w0 >> 24) != G_SETTILE || !(tiles & (1u << ((w1 >> 24) & 7)))) {
            continue;
        }
        MEM_W(4, at) = (int32_t)(w1 ^ KEY_TURNED);
    }
}
