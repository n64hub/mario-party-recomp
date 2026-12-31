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
// Here the game gets a stand-in number in place of the player, the same on every PC, and its calls that take a player
// (the stop, func_800117AC, and the setters func_800123DC, func_8001249C and func_80012574) are given the real one by
// us.toml's hooks at their starts; where there is none (the sound has ended) they do nothing, as the real player did
// once its sound had ended. The sound library makes those calls itself as well, with real players (a sound's chained
// players, and the sound thread's own sounds, from func_8000F4E0 and func_8000F844), and starts sounds itself:
// us.toml's hooks before those calls let them through as they are. func_800115C8 answers "plays" while the stand-in is
// in use, on every PC the same: playing at the facts' frame (a fact, stand_in_plays), or started since or the frame
// before (a sound the sound thread is slow to take shows in the facts a frame late).
//
// Most sounds have a fixed player, one the bank names: func_8000E448 hands out only the first 2 players,
// and gives a sound whose entry names one of the 11 after them that one, unless a sound of a higher priority plays there
// (then the sound isn't started, -1). A sound may have one fixed player for each character instead: the bank's second
// table gives how far apart they are, and func_80010ED4's second argument which (-1: the first). Sounds which share a
// fixed player take over from each other on it, and the game counts on that: it stops the one that plays with the number
// it kept from any of them, however long ago. On Chance Time's stage each of the three blocks starts its rattle and
// keeps its number, and the block that is hit starts the next, faster rattle while others still roll; the last block
// stops the rattle with the number of its own first one.
//
// So a sound with a fixed player gets that player's own number, as on the console (fixed_place knows it from the bank and
// the character alone), and it reaches the player whatever plays there now. A sound the library turns down gives -1, as
// on the console; online the facts say whether it is turned down, on every PC the same. (Numbers handed out in turn for
// these as well were the bug that let the rattle play on to the end of Chance Time: a block's number went to somebody's
// jump or footstep once another block's rattle had taken the player over, and the last block stopped that instead.)
//
// The first two players go to whichever sound came next, so a stand-in for one ends with its own sound: the lowest not
// in use, and with every one in use the one started longest ago that the facts don't have playing. Only the latest start
// on a player counts in the facts, or a sound started each frame would fill every stand-in; so at most two play there,
// and POOL has as many again for sounds started since: 0 and 1, the players' own numbers, then two past every player's.
//
// The game keeps a list by these numbers in two places, each with room for the 13 players only: the volumes
// (func_8006035C, 0x800F0A08) and the fades (func_80060BC8). So no number of the fixed players' may pass 12, and
// us.toml's hooks at those two starts take the two past them (mp1_player_past).
//
// Everything a player hears stays as it was: the game hears of a song's end a frame or an input delay later at most.

#include <cstdint>

#include "recomp.h"

// src/game/netplay.cpp's: how many frames back the facts were taken (0 offline).
extern "C" uint32_t mp1_facts_age();

namespace mp_netplay {
bool match_on_now();  // the engine's (src/game/netplay.cpp's own on the web)
}

namespace {

constexpr uint32_t SONG_STATE = 0x800CDAEC;  // D_800CDAEC
constexpr uint32_t SONG_FLAGS = 0x800CDAF0;  // D_800CDAF0: 1 loading (the sound thread clears it)
constexpr uint32_t SOUNDS_PLAYING = 0x800CEAA0;  // D_800CEAA0
constexpr uint32_t PLAYERS = 0x800CEA94;  // D_800CEA94: the sound effects' players, 0x2C bytes each
constexpr uint32_t PLAYER_COUNT = 0x800CEA9C;  // D_800CEA9C: how many (13)
constexpr uint32_t SOUND_FLAGS = 0x800CEAA4;  // D_800CEAA4: 1 paused, 0x8000 the sound effects are set up
constexpr uint32_t FIXED_PLAYERS = 0x800C18E0;  // D_800C18E0: how many after them the bank's sounds name
constexpr uint32_t SOUND_BANK = 0x800CEA90;  // D_800CEA90: the sound bank's header (+2: how many sounds)
constexpr uint32_t SOUND_BANK_MORE = 0x800CEA98;  // D_800CEA98: its second table, 0 for none
constexpr int32_t POOL = 4;  // the stand-ins for the free players
constexpr int32_t FIRST_FIXED = 2;  // the free players, and so the first fixed one's number
constexpr int32_t FIXED = 11;  // the fixed players: with POOL, the facts' 15 bits left
constexpr int32_t PLAYER_NUMBERS = FIRST_FIXED + FIXED;  // the numbers the game's lists have room for
constexpr int32_t NUMBERS = PLAYER_NUMBERS + POOL - FIRST_FIXED;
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
constexpr uint32_t stand_in_plays(int32_t i) { return 1u << (17 + i); }  // i < POOL
constexpr uint32_t fixed_plays(int32_t f) { return 1u << (17 + POOL + f); }  // f < FIXED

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

// Each of the pool's stand-ins: its real player (-1 for a sound that got none), sound, the start on its player it was
// given for (see starts), and the frame the game started it on (NEVER once the game stops it). The real players' starts
// are counted here (starts), game's and sound library's alike.
int32_t real_of[POOL] = { -1, -1, -1, -1 };
int16_t sound_of[POOL];
uint32_t start_of[POOL];
uint32_t started[POOL] = { NEVER, NEVER, NEVER, NEVER };
uint32_t starts[MAX_PLAYERS];

// Each fixed player as the game's own starts leave it, the same on every PC: the frame of the latest (NEVER once the
// game stops it), its sound and its priority (-1 once stopped or ended).
struct FixedPlayer {
    uint32_t started = NEVER;
    int16_t sound = -1;
    int32_t priority = -1;
    // Whether this PC's library turned the latest start down where the facts didn't. What the game's calls with the
    // number reach (sound only), never what the game reads.
    bool refused = false;
};
FixedPlayer fixed_players[FIXED];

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

// Whether the sound library takes `sound` at all (func_80010ED4's and func_80010C78's first test): set up, and a sound
// the bank has. A sound it refuses gives -1 on every PC, which the game keeps.
bool sound_taken(uint8_t* rdram, int16_t sound) {
    uint32_t bank = uint32_t(MEM_W(0, (int32_t)SOUND_BANK));
    return (MEM_W(0, (int32_t)SOUND_FLAGS) & 0x8000) != 0 && bank != 0 && sound >= 0 && sound < MEM_H(2, (int32_t)bank);
}

// A number's place among the pool's stand-ins (0, 1, then the two past the players' numbers), -1 for another number; and
// the number of one of them.
int32_t pool_place(int32_t v) {
    if (v >= 0 && v < FIRST_FIXED) {
        return v;
    }
    return v >= PLAYER_NUMBERS && v < NUMBERS ? v - FIXED : -1;
}

int32_t pool_number(int32_t i) {
    return i < FIRST_FIXED ? i : i + FIXED;
}

// A number's place among the fixed players, -1 for another number.
int32_t fixed_of(int32_t v) {
    return v >= FIRST_FIXED && v < PLAYER_NUMBERS ? v - FIRST_FIXED : -1;
}

// Where a sound with a fixed player goes: the player the bank names (named), whose sound decides whether this one is
// turned down, and the one it plays on (f), both from 0.
struct FixedPlace {
    int32_t named;
    int32_t f;
    int32_t priority;
};

// A sound's fixed player as func_8000E448 and func_80010ED4 choose it, false for one that gets a free player. Its bank
// entry (8 bytes each after the header's 4) has at +3 the player from 1 in the low half and the priority in the high
// one; its entry in the second table (8 bytes each) has at +2 the step from one character's player to the next in the
// high half, used when neither half is 0. `character` is func_80010ED4's second argument (-1: the player named).
bool fixed_place(uint8_t* rdram, int16_t sound, int16_t character, FixedPlace* place) {
    if (!sound_taken(rdram, sound)) {
        return false;
    }
    uint32_t bank = uint32_t(MEM_W(0, (int32_t)SOUND_BANK));
    uint8_t entry = MEM_BU(3, int32_t(bank + 4 + uint32_t(sound) * 8));
    int32_t f = (entry & 0xF) - 1;
    int32_t fixed = MEM_W(0, (int32_t)FIXED_PLAYERS);
    if (f < 0 || f >= FIXED || f >= fixed) {
        return false;
    }
    place->named = f;
    place->priority = entry >> 4;
    uint32_t more = uint32_t(MEM_W(0, (int32_t)SOUND_BANK_MORE));
    if (more != 0 && character != -1) {
        uint8_t step = MEM_BU(2, int32_t(more + uint32_t(sound) * 8));
        if ((step & 0xF) != 0) {
            f += (step >> 4) * character;
        }
    }
    place->f = f;
    return f >= 0 && f < FIXED;
}

// A number's real player, or NO_PLAYER once the player's sound has ended (its state, +0xC, 0), for a fixed player where
// this PC turned its latest sound down, and for one of the pool's where the player has gone to another sound (+0x14).
int32_t real_player(uint8_t* rdram, int32_t v) {
    int32_t i = pool_place(v);
    int32_t f = fixed_of(v);
    int32_t r = NO_PLAYER;
    if (i >= 0) {
        r = real_of[i];
    } else if (f >= 0 && !fixed_players[f].refused) {
        r = v;
    }
    if (r < 0 || r >= player_count(rdram)) {
        return NO_PLAYER;
    }
    int32_t entry = player_entry(rdram, r);
    if (MEM_W(0x0C, entry) == 0) {
        return NO_PLAYER;
    }
    if (i >= 0 && MEM_H(0x14, entry) != sound_of[i]) {
        return NO_PLAYER;
    }
    return r;
}

// Started at the facts' frame or since, or the frame before.
bool just_started(uint32_t frame) {
    return frame != NEVER && facts_from <= frame + 1;
}

bool fixed_in_use(int32_t f) {
    return (facts & fixed_plays(f)) != 0 || just_started(fixed_players[f].started);
}

bool pool_in_use(int32_t i) {
    return (facts & stand_in_plays(i)) != 0 || just_started(started[i]);
}

// Whether a number's sound plays: at the facts' frame, or started since or the frame before.
bool in_use(int32_t v) {
    int32_t i = pool_place(v);
    int32_t f = fixed_of(v);
    return i >= 0 ? pool_in_use(i) : f >= 0 && fixed_in_use(f);
}

int32_t stand_in_new(int32_t real, int16_t sound) {
    int32_t i = 0;
    while (i < POOL && pool_in_use(i)) {
        i++;
    }
    if (i == POOL) {
        // At most two are in the facts, one a free player (joined online, there may be more: then the first).
        i = 0;
        bool found = false;
        for (int32_t k = 0; k < POOL; k++) {
            if ((facts & stand_in_plays(k)) == 0 && (!found || started[k] < started[i])) {
                i = k;
                found = true;
            }
        }
    }
    real_of[i] = real;
    sound_of[i] = sound;
    start_of[i] = real >= 0 && real < MAX_PLAYERS ? starts[real] : 0;
    started[i] = frame_now;
    return pool_number(i);
}

// The game's start of a sound with a fixed player, which this PC's library put on `real` (-1: turned down): the player's
// number, or -1 for a sound turned down, because one of a higher priority plays where the bank sends it. Online the
// facts say so, not `real`: a start they turn down which this PC took (the other sound ended since the facts' frame)
// sets *drop, and is stopped, as the game has no number to stop it with.
int32_t fixed_started(const FixedPlace& place, int32_t real, int16_t sound, bool* drop) {
    const FixedPlayer& named = fixed_players[place.named];
    bool online = mp_netplay::match_on_now();
    bool turned_down = online ? fixed_in_use(place.named) && named.priority > place.priority : real < 0;
    if (turned_down) {
        *drop = real >= 0;
        return -1;
    }
    FixedPlayer& player = fixed_players[place.f];
    player.started = frame_now;
    player.sound = sound;
    player.priority = place.priority;
    player.refused = real < 0;
    return FIRST_FIXED + place.f;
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
    ctx->r2 = in_use(v) ? 1 : 0;
}

// s16 mp1_stand_in_of(s16 sound): for patches/frame_facts.c's func_80060758, the number `sound` plays with (the lowest
// fixed player's, else the pool's), else -1.
extern "C" void mp1_stand_in_of(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    int16_t sound = int16_t(ctx->r4);
    int32_t found = -1;
    for (int32_t f = 0; f < FIXED && found < 0; f++) {
        if (fixed_players[f].sound == sound && fixed_players[f].priority >= 0 && fixed_in_use(f)) {
            found = FIRST_FIXED + f;
        }
    }
    for (int32_t i = 0; i < POOL && found < 0; i++) {
        if (sound_of[i] == sound && pool_in_use(i)) {
            found = pool_number(i);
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
// `character` is func_80010ED4's second argument, -1 from func_80010C78, which has none. 1 when the hook must stop the
// sound at once (fixed_started's drop): *stop is then its real player.
extern "C" int mp1_player_started(uint8_t* rdram, gpr* player, gpr sound, gpr character, gpr* stop) {
    int32_t real = int16_t(*player);
    if (real >= 0 && real < MAX_PLAYERS) {
        starts[real]++;
    }
    if (library_call) {
        library_call = false;
        return 0;
    }
    if (real < 0 && !sound_taken(rdram, int16_t(sound))) {
        return 0;
    }
    FixedPlace place;
    if (!fixed_place(rdram, int16_t(sound), int16_t(character), &place)) {
        *player = (gpr)stand_in_new(real, int16_t(sound));
        return 0;
    }
    bool drop = false;
    *player = (gpr)fixed_started(place, real, int16_t(sound), &drop);
    if (drop) {
        *stop = (gpr)real;
        library_call = true;  // the stop gets the real player
    }
    return drop ? 1 : 0;
}

// From us.toml's hooks at the starts of func_8006035C (a sound's volume, kept in a list) and func_80060BC8 (its fade,
// kept in another): whether the number is past the lists' room, one of the pool's last two.
extern "C" int mp1_player_past(gpr player) {
    return int16_t(player) >= PLAYER_NUMBERS ? 1 : 0;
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
    int32_t i = pool_place(v);
    int32_t f = fixed_of(v);
    if (stop && i >= 0) {
        started[i] = NEVER;
    } else if (stop && f >= 0) {
        fixed_players[f].started = NEVER;
        fixed_players[f].priority = -1;
    }
    int32_t r = real_player(rdram, v);
    if (r < 0) {
        return 0;
    }
    *player = (gpr)r;
    return 1;
}

extern "C" void mp1_forget_lists();  // src/game/netplay.cpp

// void mp1_facts_boot(void): from patches/netplay.c's func_80013E84, at the first frame after a boot: everything above as
// the program starts with it. A match starts the game over in the program it runs in, whose own variables stay: two PCs
// whose games had asked for a different number of songs before the match then never saw the facts say "after the latest
// command" for both (not_yet, by the count's last two bits), each took the song as still loading, and the match stayed
// black from its start on both.
extern "C" void mp1_facts_boot(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
    commands = 0;
    commanded = 0;
    commanded_loading = false;
    facts = 0;
    frame_now = 0;
    facts_from = 0;
    for (int32_t i = 0; i < POOL; i++) {
        real_of[i] = -1;
        sound_of[i] = 0;
        start_of[i] = 0;
        started[i] = NEVER;
    }
    for (uint32_t& count : starts) {
        count = 0;
    }
    for (FixedPlayer& player : fixed_players) {
        player = FixedPlayer{};
    }
    library_call = false;
    mp1_forget_lists();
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
    int32_t players = player_count(rdram);
    for (int32_t f = 0; f < FIXED; f++) {
        int32_t r = FIRST_FIXED + f;
        if (r < players && MEM_W(0x0C, player_entry(rdram, r)) != 0) {
            out |= fixed_plays(f);
        }
    }
    for (int32_t i = 0; i < POOL; i++) {
        int32_t r = real_player(rdram, pool_number(i));
        if (r >= 0 && starts[r] == start_of[i]) {  // a stand-in for its player's latest start
            out |= stand_in_plays(i);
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
    for (int32_t f = 0; f < FIXED; f++) {
        if (!fixed_in_use(f)) {
            fixed_players[f].priority = -1;  // ended: a sound the library starts there next has another priority
        }
    }
}
