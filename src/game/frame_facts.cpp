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
// The sound effects' players. Starting a sound effect (func_80010ED4, func_80010C78) gives the number of the player
// the sound got, which the game keeps to change the sound or stop it (objmain keeps one for each kind of sound,
// D_800D89B2), and asks func_800115C8 whether that player still plays (a word the sound thread clears as the sound
// ends): the sound fade module (func_800607E8's, from 0x800608EC) ends a fade on the frame it reads 0 there, and
// Minigame House, Mushroom Bank and Options House wait for a jingle to end with it. The player a sound gets depends on
// which sounds the sound thread has ended, too: this game's sound bank has its players handed out by func_8000E448,
// which takes one whose sound has ended. So in tests of four PCs the fade's volume parted on the minigame instructions
// screen, one PC ending it two frames after the others, and on a board one PC's sound got player 1 and the others'
// player 0 (objmain's D_800D89B2[5]).
//
// Here the game gets a stand-in number from 0 to STAND_INS-1 in place of the player, the lowest not in use: playing at
// the facts' frame (each stand-in whose sound plays is a fact, stand_in_plays), or started since or the frame before
// (a sound the sound thread is slow to take shows in the facts a frame late). The real player is kept with it, and
// the game's calls that take a player (the stop, func_800117AC, and the setters func_800123DC, func_8001249C and
// func_80012574) are given the real one by us.toml's hooks at their starts; a stand-in whose sound has ended does
// nothing there, as the real player did once its sound had ended. The sound library makes those calls itself as well,
// with real players (a sound's chained players, and the sound thread's own sounds, from func_8000F4E0 and
// func_8000F844), and starts sounds itself: us.toml's hooks before those calls let them through as they are.
// func_800115C8 answers "plays" while the stand-in is in use, on every PC the same. Only the latest start on a player
// counts in the facts: a stand-in for a sound its player has started again since (a sound with a fixed player) still
// reaches the player, as the console's number did, but is no longer in use, or a sound started each frame would fill
// every stand-in.
//
// Most sounds have a fixed player, one the bank names: func_8000E448 hands out only the first FREE_PLAYERS players (2),
// and gives a sound whose entry names one of the 11 after them that one. Sounds which share a fixed player take over
// from each other on it, and the game counts on that: it stops the one that plays with the number it kept from any of
// them. So a stand-in for a fixed player reaches it whatever plays there now, as the console's number did. On Chance
// Time's stage each of the three blocks starts its rattle and keeps its number, and the block that is hit starts the
// next, faster rattle while others still roll; the last block stops the rattle with the number of its own first one.
// One of the first two players goes to whichever sound came next, so a stand-in for one ends with its own sound.
//
// Everything a player hears stays as it was: the game hears of a song's end a frame or an input delay later at most.

#include <cstdint>
#include <cstring>

#include "recomp.h"

// src/game/netplay.cpp's: how many frames back the facts were taken (0 offline).
extern "C" uint32_t mp1_facts_age();
// src/game/netplay.cpp's: whether an online match is on.
extern "C" int mp1_in_match();

namespace {

constexpr uint32_t SONG_STATE = 0x800CDAEC;  // D_800CDAEC
constexpr uint32_t SONG_FLAGS = 0x800CDAF0;  // D_800CDAF0: 1 loading (the sound thread clears it)
constexpr uint32_t SOUNDS_PLAYING = 0x800CEAA0;  // D_800CEAA0
constexpr uint32_t PLAYERS = 0x800CEA94;  // D_800CEA94: the sound effects' players, 0x2C bytes each
constexpr uint32_t PLAYER_COUNT = 0x800CEA9C;  // D_800CEA9C: how many (13)
constexpr uint32_t SOUND_FLAGS = 0x800CEAA4;  // D_800CEAA4: 1 paused, 0x8000 the sound effects are set up
constexpr uint32_t FREE_PLAYERS = 0x800C18DC;  // D_800C18DC: how many of the players, the first, any sound may get
constexpr uint32_t CURRENT_PROCESS = 0x800E23D0;  // processcur
constexpr uint32_t SOUND_BANK = 0x800CEA90;  // D_800CEA90: the sound bank's header (+2: how many sounds)
constexpr int32_t STAND_INS = 15;  // the facts' bits left
constexpr int32_t MAX_PLAYERS = 32;
constexpr int32_t NO_PLAYER = -2;
constexpr uint32_t NEVER = 0xFFFFFFFFu;

// The facts' bits: for each of the 4 song commands (count & 3), "not after it yet", "playing", "stopping" and
// "loading"; then "sound effects play".
constexpr uint32_t not_yet(uint32_t k) { return 1u << (k * 4); }
constexpr uint32_t playing(uint32_t k) { return 2u << (k * 4); }
constexpr uint32_t stopping(uint32_t k) { return 4u << (k * 4); }
constexpr uint32_t loading(uint32_t k) { return 8u << (k * 4); }
constexpr uint32_t SOUNDS = 1u << 16;
constexpr uint32_t stand_in_plays(int32_t v) { return 1u << (17 + v); }

// The game's song commands so far, the state and the loading flag the latest one set, and the frame's facts. All
// game-thread state, the same on every PC that plays the same frames.
uint32_t commands = 0;
uint32_t commanded = 0;
bool commanded_loading = false;
uint32_t facts = 0;

// The frame this one is, counted from the first, and the frame the facts are from: this one offline, the facts' age
// back online (the engine's, the same on every PC).
uint32_t frame_now = 0;
uint32_t facts_from = 0;

// Each stand-in's real player (-1 for a sound that got none), sound, the start on its player it was given for (see
// starts), and the frame the game started it on (NEVER once the game stops it). With every stand-in in use, the next is
// taken in turn (next_taken). The real players' starts are counted here (starts), game's and sound library's alike.
int32_t real_of[STAND_INS] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
int16_t sound_of[STAND_INS];
uint32_t start_of[STAND_INS];
uint32_t started[STAND_INS] = { NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER,
                                NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER };
int32_t next_taken = 0;
uint32_t starts[MAX_PLAYERS];

// Set by us.toml's hooks before the sound library's own calls (mp1_library_call): the next start or call that takes
// a player is the library's, with a real player.
bool library_call = false;

// Whether the song loads, as the game reads it: what the latest command set until every PC's facts are after it, then
// whether any PC's song loads.
bool song_loading() {
    uint32_t k = commands & 3;
    if (facts & not_yet(k)) {
        return commanded_loading;
    }
    return (facts & loading(k)) != 0;
}

int32_t player_count(uint8_t* rdram) {
    if (MEM_W(0, (int32_t)PLAYERS) == 0) {
        return 0;
    }
    int32_t n = MEM_W(0, (int32_t)PLAYER_COUNT);
    return n < 0 ? 0 : n > MAX_PLAYERS ? MAX_PLAYERS : n;
}

int32_t player_entry(uint8_t* rdram, int32_t r) {
    return int32_t(uint32_t(MEM_W(0, (int32_t)PLAYERS)) + uint32_t(r) * 0x2C);
}

// A stand-in's real player, or NO_PLAYER once the player's sound has ended (its state, +0xC, 0) or, unless it is a
// fixed one, the player has gone to another sound (+0x14).
int32_t real_player(uint8_t* rdram, int32_t v) {
    if (v < 0 || v >= STAND_INS) {
        return NO_PLAYER;
    }
    int32_t r = real_of[v];
    if (r < 0 || r >= player_count(rdram)) {
        return NO_PLAYER;
    }
    int32_t entry = player_entry(rdram, r);
    if (MEM_W(0x0C, entry) == 0) {
        return NO_PLAYER;
    }
    bool fixed = r >= MEM_W(0, (int32_t)FREE_PLAYERS);
    if (!fixed && MEM_H(0x14, entry) != sound_of[v]) {
        return NO_PLAYER;
    }
    return r;
}

// Playing at the facts' frame, or started since or the frame before.
bool in_use(int32_t v) {
    return (facts & stand_in_plays(v)) != 0 || (started[v] != NEVER && facts_from <= started[v] + 1);
}

int32_t stand_in_new(int32_t real, int16_t sound) {
    int32_t v = 0;
    while (v < STAND_INS && in_use(v)) {
        v++;
    }
    if (v == STAND_INS) {
        v = next_taken;
        next_taken = (next_taken + 1) % STAND_INS;
    }
    real_of[v] = real;
    sound_of[v] = sound;
    start_of[v] = (real >= 0 && real < MAX_PLAYERS) ? starts[real] : 0;
    started[v] = frame_now;
    return v;
}

// Whether the sound library takes `sound` at all (func_80010ED4's and func_80010C78's first test): set up, and a sound
// the bank has. A sound it refuses gives -1 on every PC, which the game keeps.
bool sound_taken(uint8_t* rdram, int16_t sound) {
    uint32_t bank = uint32_t(MEM_W(0, (int32_t)SOUND_BANK));
    return (MEM_W(0, (int32_t)SOUND_FLAGS) & 0x8000) != 0 && bank != 0 && sound >= 0 && sound < MEM_H(2, (int32_t)bank);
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

// s32 mp1_player_state(s16 player): for patches/frame_facts.c's func_800115C8, whether the stand-in's sound plays: 1
// while it is in use, else 0 (the game's callers only test it against 0).
extern "C" void mp1_player_state(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    int32_t v = int16_t(ctx->r4);
    ctx->r2 = (v >= 0 && v < STAND_INS && in_use(v)) ? 1 : 0;
}

// s16 mp1_stand_in_of(s16 sound): for patches/frame_facts.c's func_80060758, the lowest stand-in in use for `sound`,
// else -1.
extern "C" void mp1_stand_in_of(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    int16_t sound = int16_t(ctx->r4);
    int32_t found = -1;
    for (int32_t v = 0; v < STAND_INS && found < 0; v++) {
        if (sound_of[v] == sound && in_use(v)) {
            found = v;
        }
    }
    ctx->r2 = (gpr)found;
}

// void mp1_library_call(void): from us.toml's hooks before the sound library's own starts and calls that take a
// player, and patches/frame_facts.c's func_80060758: the next is given a real player, and gives one.
extern "C" void mp1_library_call(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
    library_call = true;
}

// From us.toml's hooks at the ends of func_80010ED4 and func_80010C78: the player the sound got (*player, -1 for
// none) as a stand-in, unless the sound library started it.
extern "C" void mp1_player_started(uint8_t* rdram, gpr* player, gpr sound) {
    int32_t real = int16_t(*player);
    if (real >= 0 && real < MAX_PLAYERS) {
        starts[real]++;
    }
    if (library_call) {
        library_call = false;
        return;
    }
    if (real < 0 && !sound_taken(rdram, int16_t(sound))) {
        return;
    }
    *player = (gpr)stand_in_new(real, int16_t(sound));
}

// From us.toml's hooks at the starts of func_800117AC (the stop, `stop` 1), func_800123DC, func_8001249C and
// func_80012574: the stand-in the game gave (*player) as its real player. 0 when its sound has ended: the call then
// does nothing. The game's stop frees the stand-in on every PC, whether this PC's sound had ended already or not.
extern "C" int mp1_player_take(uint8_t* rdram, gpr* player, int stop) {
    if (library_call) {
        library_call = false;
        return 1;
    }
    int32_t v = int16_t(*player);
    if (stop && v >= 0 && v < STAND_INS) {
        started[v] = NEVER;
    }
    int32_t r = real_player(rdram, v);
    if (r < 0) {
        return 0;
    }
    *player = (gpr)r;
    return 1;
}

// From us.toml's hooks as a call that takes or gives a real player returns, and mp1_sound_done: in a match, the current
// process's stack below `top` set to 0. The sound library keeps real players in its stack frames (func_8000E448 makes a
// list of the players whose sounds have ended, func_80010ED4 and the stop keep theirs in registers what they call
// saves) and leaves them there. They are this PC's own, and the next function on that stack may never write those
// words: a process asleep in it then holds a value that differs between two PCs in step, and online play's check reads
// them as apart until the function returns (seen in Mario Party 3, whose library is alike). Nothing reads the stack
// below the stack pointer before writing it. The stack is a block of the process's own heap, as the engine's
// patches/process.c has it (prc_wipe_dead_stack): the process's heap at 0x18 and its stack's top at 0x28, a block's
// size at 0 and the next block at 0xC. Any other stack (the sound thread's own calls) is left as it is.
extern "C" void mp1_sound_call_done(uint8_t* rdram, gpr top) {
    if (!mp1_in_match()) {
        return;
    }
    auto w = [rdram](uint32_t at) { return uint32_t(MEM_W(0, (gpr)(int32_t)at)); };
    auto in_ram = [](uint32_t at) { return at >= 0x80000000u && at < 0x80800000u && (at & 3) == 0; };
    uint32_t process = w(CURRENT_PROCESS), sp = uint32_t(top);
    if (!in_ram(process) || !in_ram(sp)) {
        return;
    }
    uint32_t heap = w(process + 0x18), base = w(process + 0x28), block = heap;
    for (int k = 0; k < 8 && in_ram(block); k++) {
        uint32_t from = block + 16, to = block + w(block);
        if (base >= from && base < to) {
            if (sp > from && sp <= base) {
                std::memset(rdram + (from - 0x80000000u), 0, sp - from);
            }
            return;
        }
        block = w(block + 0xC);
        if (block == heap) {
            return;
        }
    }
}

// void mp1_sound_done(void): the same for patches/frame_facts.c's func_80060758, below its own stack pointer.
extern "C" void mp1_sound_done(uint8_t* rdram, recomp_context* ctx) {
    mp1_sound_call_done(rdram, ctx->r29);
}

// u32 mp1_facts_here(void): this PC's facts now, from patches/netplay.c's func_80013E84 at the frame's start (once a
// frame).
extern "C" void mp1_facts_here(uint8_t* rdram, recomp_context* ctx) {
    frame_now++;
    facts_from = frame_now;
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
    for (int32_t v = 0; v < STAND_INS; v++) {
        int32_t r = real_player(rdram, v);
        if (r >= 0 && starts[r] == start_of[v]) {  // a stand-in for its player's latest start
            out |= stand_in_plays(v);
        }
    }
    ctx->r2 = (gpr)(int32_t)out;
}

// void mp1_facts_agreed(u32 facts): the frame's facts the game reads, every PC's joined online (this PC's offline).
extern "C" void mp1_facts_agreed(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    facts = uint32_t(ctx->r4);
    uint32_t age = mp1_facts_age();
    facts_from = frame_now > age ? frame_now - age : 0;
}
