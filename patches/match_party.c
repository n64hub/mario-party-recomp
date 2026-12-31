// Online play: a match that a player returns to goes on from the start of its party's latest turn (the engine's
// docs/netplay.md, A player's return). Every PC's game boots again; here the party is handed to the engine at the
// start of each turn, and a boot in such a match goes straight to its board with it.
//
// The party is what the game writes to its save for one (func_8005B3B0: GwCommon, GwPlayer and GwSystem as they are),
// and is taken up as the mode select takes up a saved one. It is not in the save itself: what the players chose about
// saving stays as it was.

#include "patches.h"

// The engine's natives (engine_native.h), syms.ld.
void mp_netplay_turn_saved(const void* party, u32 size);
u32 mp_netplay_go_on(void* party, u32 size);

extern s16 omovlhisidx;
extern s32 D_800F09F4;  // the overlay the game is in or on its way to

#define CONTINUED 0x41  // the board flag of a party taken up from a save
#define CONTINUE 0      // the flag that asks the board's start for it

#define OVL_BOARD_START 0x35
#define OVL_LOGOS 0x66
#define OVL_LOGOS_FIRST 0x67
#define OVL_MODE_SELECT 0x69
#define OVL_PRESS_START 0x81

typedef struct {
    GWCOMMON common;
    GW_PLAYER players[4];
    GW_SYSTEM system;
} Party;

// The same on every PC: a party is with the engine.
NETPLAY_STATE static u32 party_kept;

// Every game frame (patches/netplay.c): a match back in the menus has no party to go on with.
void match_party_frame(void) {
    if (party_kept && (D_800F09F4 == OVL_MODE_SELECT || D_800F09F4 == OVL_PRESS_START || D_800F09F4 == OVL_LOGOS)) {
        mp_netplay_turn_saved(NULL, 0);
        party_kept = 0;
    }
}

// @recomp The board clears this flag once a turn, before its first player moves and after the game's own save
// (func_8005727C), and the board's start does for a new party. It is still set on the turn a party was taken up in:
// the engine has that one already when the party came from it, not when it came from a save.
RECOMP_PATCH void ClearBoardFeatureFlag(s32 flag) {
    if (flag == CONTINUED && D_800F09F4 != OVL_BOARD_START && (_CheckFlag(CONTINUED) == 0 || !party_kept)) {
        Party party;

        bzero(&party, sizeof party);
        party.common = GwCommon;
        bcopy(GwPlayer, party.players, sizeof party.players);
        party.system = GwSystem;
        mp_netplay_turn_saved(&party, sizeof party);
        party_kept = 1;
    }
    GwCommon.flag[flag / 8] &= ~(1 << flag % 8);
}

extern s32 LeoDriveExistBool;
extern s32 D_800F6F70_LogosSequenceCopy;
extern u8 D_800ECDE8[];
s32 func_800827C0(void);
s32 LeoDriveExist(s32, s32, void*, s32);
void func_800F6778_LogosSequenceCopy(void);

// @recomp The first logos, at boot: a match that goes on goes to its board, as the mode select does with a saved party
// (func_800F731C_GameModeOverworld), and leaves the mode select to come back to.
RECOMP_PATCH void func_800F6AD4_LogosSequenceCopy(void) {
    Party party;
    s32 done = 1;

    omInitObjMan(0xA, 0xA);
    if (mp_netplay_go_on(&party, sizeof party) != 0) {
        GwCommon = party.common;
        bcopy(party.players, GwPlayer, sizeof party.players);
        GwSystem = party.system;
        SetBoardFeatureFlag(CONTINUE);
        party_kept = 1;

        omovlhis[0].overlayID = OVL_PRESS_START;
        omovlhis[0].event = 0;
        omovlhis[0].stat = 0x91;
        omovlhis[1].overlayID = OVL_MODE_SELECT;
        omovlhis[1].event = 0;
        omovlhis[1].stat = 0x91;
        omovlhisidx = 1;
        omOvlCallEx(OVL_BOARD_START, 0, 0x92);
        return;
    }
    LeoDriveExistBool = func_800827C0() == 1;
    if (LeoDriveExistBool != 0) {
        D_800F6F70_LogosSequenceCopy = LeoDriveExist(0x95, 0x96, D_800ECDE8, 8);
        if (D_800F6F70_LogosSequenceCopy != 0) {
            LeoDriveExistBool = 0;
        } else if (osGetMemSize() < 0x800000) {
            omAddPrcObj(func_800F6778_LogosSequenceCopy, 0x5000, 0, 0);
            D_800F6F70_LogosSequenceCopy = 0x2C;
            done = 0;
        }
    }
    if (done) {
        omOvlGotoEx(OVL_LOGOS, 0, 0x91);
    }
}
