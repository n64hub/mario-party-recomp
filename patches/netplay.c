// Online play: the game's half of the engine's netplay (lib/mario-party-engine/src/netplay/engine_native.h says how a
// game hooks in; src/game/netplay.cpp is this game's C++ half: the noise list, the dynamic noise, the settings).
//
// Once a game frame the main loop (func_8003B330) calls func_80013E84, which folds the controller readings that came
// in since the last frame into what the game reads. Here it hands this PC's readings to the engine (mp_netplay_flush),
// which agrees on them with the other PCs and gives back every PC's by game port. The game then folds those, exactly
// two readings a frame, so every PC sees the same controllers on the same frame. With netplay off the engine gives
// nothing back and func_80013E84 is the game's.
//
// The controller thread puts one reading of the four ports into the ring D_800D1170 (8 entries of 4 OSContPads, 0x18
// bytes each) every screen refresh (func_80013974, while fewer than 8 wait). func_80013B00 takes the oldest waiting
// one: the entry at D_800D12B2, which it then moves on, and it returns how many were waiting before it took one (0:
// none, nothing taken). It sets the buttons (ContBtn), the presses (ContBtnTrg), the auto-repeat presses (D_800F338C,
// with its timers D_800D12B6), the sticks (ContStkX/Y, D_800F2CE2/D_800F33CC) and whether a controller is in
// (D_800D12BA). func_80013E84 calls it until none are waiting and folds them: presses and auto-repeat OR'd, the
// sticks added up into D_800F2CE2/D_800F33CC, each reading's stick in an 8-reading history (D_800F0A40, D_800F5258) and
// the count in D_800F5440. (The decomp's C for both is NON_MATCHING; this follows the recompiled game's code.)
//
// After MP3's (patches/netplay.c, from drwienerful's online play for that game, GPL-3.0). emmabyte's online play for
// this game (#260) found the pad flush as the place to hook, and the ring and its counts.
//
// The frame's facts (src/game/frame_facts.cpp) go to the engine with the readings, and every PC's come back with them.

#include "patches.h"

// The engine's native (engine_native.h) and this game's (src/game/netplay.cpp), syms.ld.
u32 mp_netplay_flush(u32* io);
void mp1_netplay_frame(u32 overlay);
// src/game/frame_facts.cpp's: this PC's facts (what the game reads from the sound thread), and the frame's to read.
// mp1_facts_boot sets what the program keeps for them to its start.
void mp1_facts_boot(void);
u32 mp1_facts_here(void);
void mp1_facts_agreed(u32 facts);
// patches/match_party.c
void match_party_frame(void);
// patches/process.c (the engine's): a process about to sleep zeroes its stack below its stack pointer.
extern u32 prc_zero_dead_stack;

// The ring (include/engine/pad.h has it as 8 pad_unk, whose 0x16 bytes aren't the entries' 0x18) and its counts.
extern u8 D_800D1170[];
extern s16 D_800D12B0;  // readings waiting
extern s16 D_800D12B2;  // the next one to take
extern OSMesgQueue D_800D12D0;  // the ring's lock
extern s16 D_800F3778;  // controllers found at boot (func_80013770)
extern u16 ContBtnTrg[4];
extern u16 D_800F338C[4];
extern s8 ContStkX[4];
extern s8 ContStkY[4];
extern s16 D_800F2CE2[4];
extern s16 D_800F33CC[4];
extern s8 D_800F0A40[4 * 8];
extern s8 D_800F5258[4 * 8];
extern s16 D_800F5440;
extern s32 D_800F09F4;  // the overlay omOvlGotoEx last went to
extern s16 func_80013B00(void);

#define PORTS 4
#define RING 8
#define ENTRY_SIZE 0x18
#define PAD(entry, port) ((OSContPad*)(D_800D1170 + (entry) * ENTRY_SIZE + (port) * 6))
// Readings a frame online: the game's usual two (a game frame is two screen refreshes).
#define READS 2
// mp_netplay_flush's io: the facts, then READS readings for each port, then each port's error byte.
#define IO_FACTS 0
#define IO_READ(p, r) (1 + (p) * READS + (r))
#define IO_ERR(p) (1 + PORTS * READS + (p))
#define IO_WORDS (1 + PORTS * READS + PORTS)
// A port's error with no controller in it.
#define NO_CONTROLLER 8

// This PC's latest reading of each port and its error, used again on a frame no reading came in.
static u32 last_read[PORTS];
static u32 last_err[PORTS] = {NO_CONTROLLER, NO_CONTROLLER, NO_CONTROLLER, NO_CONTROLLER};

// A reading as one word: buttons << 16 | stick x << 8 | stick y.
static u32 pack(const OSContPad* pad) {
    return ((u32)pad->button << 16) | ((u32)(u8)pad->stick_x << 8) | (u8)pad->stick_y;
}

// This PC's waiting readings in io, left in the ring (offline the game takes them as ever): its last READS (the last
// one again, or last frame's, when fewer came in), with the buttons of any older ones OR'd into the first, so a quick
// press isn't lost. Gives how many there were, for take_local_readings. The controller thread only adds readings
// while fewer than RING wait, so those stay where they are until taken.
static s32 look_at_local_readings(u32* io) {
    u32 got[RING][PORTS];
    s32 n, k, p, start;

    osRecvMesg(&D_800D12D0, NULL, OS_MESG_BLOCK);
    n = D_800D12B0;
    if (n > RING) {
        n = RING;
    }
    for (k = 0; k < n; k++) {
        s32 entry = (D_800D12B2 + k) & (RING - 1);
        for (p = 0; p < PORTS; p++) {
            got[k][p] = pack(PAD(entry, p));
            if (k == n - 1) {
                last_err[p] = PAD(entry, p)->errno;
            }
        }
    }
    osSendMesg(&D_800D12D0, NULL, OS_MESG_BLOCK);

    start = n - READS;
    for (p = 0; p < PORTS; p++) {
        for (k = 0; k < READS; k++) {
            if (start + k >= 0) {
                last_read[p] = got[start + k][p];
            }
            io[IO_READ(p, k)] = last_read[p];
        }
        for (k = 0; k < start; k++) {
            io[IO_READ(p, 0)] |= got[k][p] & 0xFFFF0000u;
        }
        io[IO_ERR(p)] = last_err[p];
    }
    return n;
}

// Online: takes the `taken` readings look_at_local_readings gave out of the ring, and puts the agreed readings in
// front of whatever came in since, so the next READS func_80013B00 calls take them. (The write place, D_800D12B4,
// stays the read place plus the count throughout.)
static void take_local_readings(s32 taken, const u32* io) {
    s32 k, p, slot;

    osRecvMesg(&D_800D12D0, NULL, OS_MESG_BLOCK);
    D_800D12B2 = (D_800D12B2 + taken) & (RING - 1);
    D_800D12B0 -= taken;
    if (D_800D12B0 > RING - READS) {
        // Too many came in while waiting for the other PCs: the oldest go (they are only this PC's).
        s32 drop = D_800D12B0 - (RING - READS);
        D_800D12B2 = (D_800D12B2 + drop) & (RING - 1);
        D_800D12B0 -= drop;
    }
    slot = (D_800D12B2 - READS) & (RING - 1);
    D_800D12B2 = slot;
    D_800D12B0 += READS;
    for (k = 0; k < READS; k++) {
        s32 entry = (slot + k) & (RING - 1);
        for (p = 0; p < PORTS; p++) {
            OSContPad* pad = PAD(entry, p);
            u32 r = io[IO_READ(p, k)];
            pad->button = (u16)(r >> 16);
            pad->stick_x = (s8)(r >> 8);
            pad->stick_y = (s8)r;
            pad->errno = (u8)io[IO_ERR(p)];
        }
    }
    osSendMesg(&D_800D12D0, NULL, OS_MESG_BLOCK);
}

// Online: the match's count of controllers, the ports a player plays (the agreed errors), counted as func_80013770
// counts the ports at boot. The game keeps the boot's count in D_800F3778, which the party's setup offers a player
// for each of: PCs that booted with different counts would differ from the first frame. Set every agreed frame, so it
// follows the match (a player who leaves, a seat taken).
static s16 match_controllers(const u32* io) {
    s16 count = 0;
    s32 p;

    for (p = 0; p < PORTS; p++) {
        if ((io[IO_ERR(p)] & NO_CONTROLLER) == 0) {
            count++;
        }
    }
    return count;
}

// Whether this boot has had a frame: the patches' memory is loaded again each time the game starts over, as a match has
// it, and the program's own variables (src/game/frame_facts.cpp's) are not.
NETPLAY_STATE static u32 booted;

// @recomp This PC's readings to the engine, and every PC's back, online; then the game's folding of them.
RECOMP_PATCH s16 func_80013E84(void) {
    u32 io[IO_WORDS];
    u16 pressed[PORTS], repeat[PORTS];
    s32 most = RING + 1;
    s32 taken;
    s16 n = 0;
    s32 p;

    if (!booted) {
        booted = 1;
        mp1_facts_boot();
    }
    taken = look_at_local_readings(io);
    io[IO_FACTS] = mp1_facts_here();
    mp1_netplay_frame((u32)D_800F09F4);
    if (mp_netplay_flush(io) != 0) {
        prc_zero_dead_stack = 1;
        take_local_readings(taken, io);
        D_800F3778 = match_controllers(io);
        most = READS;
    }
    // Online every PC's facts, joined; offline this PC's.
    mp1_facts_agreed(io[IO_FACTS]);
    match_party_frame();

    // The game's from here, but online it stops after READS readings (newer ones wait in the ring for the next frame,
    // where they are this PC's).
    if (func_80013B00() > 0) {
        for (p = 0; p < PORTS; p++) {
            pressed[p] = ContBtnTrg[p];
            repeat[p] = D_800F338C[p];
            D_800F2CE2[p] = ContStkX[p];
            D_800F33CC[p] = ContStkY[p];
            D_800F0A40[p * 8 + n] = ContStkX[p];
            D_800F5258[p * 8 + n] = ContStkY[p];
        }
        n++;
        while (n < most && func_80013B00() != 0) {
            for (p = 0; p < PORTS; p++) {
                pressed[p] |= ContBtnTrg[p];
                repeat[p] |= D_800F338C[p];
                D_800F2CE2[p] += ContStkX[p];
                D_800F33CC[p] += ContStkY[p];
                D_800F0A40[p * 8 + n] = ContStkX[p];
                D_800F5258[p * 8 + n] = ContStkY[p];
            }
            n++;
        }
        for (p = 0; p < PORTS; p++) {
            ContBtnTrg[p] = pressed[p];
            D_800F338C[p] = repeat[p];
        }
    }
    D_800F5440 = n;
    return n;
}
