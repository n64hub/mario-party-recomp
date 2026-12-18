// What the game reads from the sound thread, read once a game frame instead (online play's "facts", the engine's
// docs/netplay.md). The sound thread (func_800130E8) moves the music's state on as it makes sound, in real time:
// D_800CDAEC, the song player's state (0 stopped, 1 playing, 2 stopping), which func_8000BB30 sets from the sequence
// player's as a song ends, and D_800CEAA0, how many sound effects play, which func_8000EC14 counts again at each of its
// steps. The game's thread reads them back: omMain marks the music stopped (func_8006086C, through func_8000C144) and
// waits for the sound before it changes scenes (func_8000B198), and three of the song's functions do something only
// while it plays. So one PC read a song's end, or the last sound effect's, a frame before or after another, and two
// PCs playing together parted: objmain's music flags (D_800C5998) and everything after them, on the title, in a test
// of three PCs.
//
// Here those reads give one frame's facts. Each game frame, as patches/netplay.c's func_80013E84 hands the engine the
// controllers, it hands it this PC's facts too (mp1_facts_here), and online the engine gives back every PC's joined
// (a bit set on one PC is set for all), from a frame each PC had reported (its input delay back, which is the PC's
// own). The game's reads then answer from those (mp1_facts_agreed): the same on every PC. Offline the facts are this
// PC's, from the frame's start.
//
// A song the game asks for, starts or stops sets the state itself, on the game's thread, and facts from before that
// are about the song before it: func_8000BEEC asks for a song (the state 1, and the song's flag 1, "loading", which the
// sound thread clears once the song's bank and sequence are in), func_8000C64C starts a paused one again and
// func_8000C1B8 stops it (2) and clears the flags. So each PC's facts tell the song's state and whether it loads along
// with which of the game's song commands they are after (their count, by 4: a command the facts don't have yet shows
// as one they say nothing about). Until every PC's facts are after the latest command, the game reads what that
// command set; then the earliest the PCs report (loading, playing, then stopping, then stopped). The loading flag was
// the second way PCs parted on the title: a song that had loaded on one PC and not yet on another read "stopped" on
// the first (func_8000C144 falls through to the state, which the facts still had from before it played) and "loading"
// on the second, and only the first marked the music stopped.
//
// func_8000C64C still asks the flag itself whether to start the song now or leave that to the sound thread once it has
// loaded: what it writes is the sound's own (noise, src/game/netplay.cpp), and either way the song plays.
//
// Everything a player hears stays as it was: the game hears of a song's end a frame or an input delay later at most.

#include <cstdint>

#include "recomp.h"

namespace {

constexpr uint32_t SONG_STATE = 0x800CDAEC;  // D_800CDAEC
constexpr uint32_t SONG_FLAGS = 0x800CDAF0;  // D_800CDAF0: 1 loading (the sound thread clears it)
constexpr uint32_t SOUNDS_PLAYING = 0x800CEAA0;  // D_800CEAA0

// The facts' bits: for each of the 4 song commands (count & 3), "not after it yet", "playing", "stopping" and
// "loading"; then "sound effects play".
constexpr uint32_t not_yet(uint32_t k) { return 1u << (k * 4); }
constexpr uint32_t playing(uint32_t k) { return 2u << (k * 4); }
constexpr uint32_t stopping(uint32_t k) { return 4u << (k * 4); }
constexpr uint32_t loading(uint32_t k) { return 8u << (k * 4); }
constexpr uint32_t SOUNDS = 1u << 16;

// The game's song commands so far, the state and the loading flag the latest one set, and the frame's facts. All
// game-thread state, the same on every PC that plays the same frames.
uint32_t commands = 0;
uint32_t commanded = 0;
bool commanded_loading = false;
uint32_t facts = 0;

// Whether the song loads, as the game reads it: what the latest command set until every PC's facts are after it, then
// whether any PC's song loads.
bool song_loading() {
    uint32_t k = commands & 3;
    if (facts & not_yet(k)) {
        return commanded_loading;
    }
    return (facts & loading(k)) != 0;
}

}  // namespace

// The song's state as the game reads it: what the latest command set until every PC's facts are after it, then the
// earliest the PCs report.
extern "C" uint32_t mp1_song_view() {
    uint32_t k = commands & 3;
    if (facts & not_yet(k)) {
        return commanded;
    }
    if (facts & playing(k)) {
        return 1;
    }
    if (facts & stopping(k)) {
        return 2;
    }
    return 0;
}

// From us.toml's hooks, as the game's song commands set the song's state (to `state`) and its loading flag.
extern "C" void mp1_song_set(uint32_t state, uint32_t load) {
    commands++;
    commanded = state;
    commanded_loading = load != 0;
}

// From us.toml's hook on func_8000C1B8 as it clears the flags without stopping the song (it wasn't playing): the
// state stays what the game read.
extern "C" void mp1_song_flags_cleared() {
    mp1_song_set(mp1_song_view(), 0);
}

// u32 mp1_song_state(void): for patches/frame_facts.c's func_8000C144, past the game's own flag 2: 0x200 while the
// song loads, as the game's, else its state.
extern "C" void mp1_song_state(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = (gpr)(int32_t)(song_loading() ? 0x200 : mp1_song_view());
}

// Whether sound effects play, as the game reads it (func_8000B198 asks only whether any do).
extern "C" uint32_t mp1_sounds_view() {
    return (facts & SOUNDS) != 0 ? 1 : 0;
}

// u32 mp1_facts_here(void): this PC's facts now, from patches/netplay.c's func_80013E84 at the frame's start.
extern "C" void mp1_facts_here(uint8_t* rdram, recomp_context* ctx) {
    uint32_t k = commands & 3;
    int32_t song = MEM_W(0, (int32_t)SONG_STATE);
    uint32_t out = 0;
    for (uint32_t other = 0; other < 4; other++) {
        if (other != k) {
            out |= not_yet(other);
        }
    }
    if (song == 1) {
        out |= playing(k);
    } else if (song == 2) {
        out |= stopping(k);
    }
    if (MEM_W(0, (int32_t)SONG_FLAGS) & 1) {
        out |= loading(k);
    }
    if (MEM_W(0, (int32_t)SOUNDS_PLAYING) != 0) {
        out |= SOUNDS;
    }
    ctx->r2 = (gpr)(int32_t)out;
}

// void mp1_facts_agreed(u32 facts): the frame's facts the game reads, every PC's joined online (this PC's offline).
extern "C" void mp1_facts_agreed(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    facts = uint32_t(ctx->r4);
}
