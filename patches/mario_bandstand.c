#include "patches.h"

// Mario Bandstand (overlay 0x26) keeps its place in the song when the game loses a moment.
//
// The song's tracks carry cues, numbered from 1 up, a beat or so apart. func_800FB4D8_MarioBandstand reads each
// player's cue 30 times a second into the player's struct (0x800FD598, 0x38 bytes each) and compares it with the one
// that starts the player's next phrase, then with the one that ends it, and keeps each new cue of the phrase as a note
// to answer. It takes a cue only while it is the current one. The music plays on while the game waits (for a picture
// that takes long, a display or a driver starting again), so a wait longer than a beat could pass one of them:
// - the cue that ends a phrase (cue 4, a few seconds after the curtain opens: a second or two is enough): the phrase then
//   never ended, and each cue after it was kept as one more note. The player's list and the notes' group both hold 16,
//   so later ones wrote over what is behind them, and the game crashed.
// - the cue that starts one: the phrase then never started, and the note a press was for, the cue less the last phrase's
//   end, counted up to the end of the song. func_800FBF68_MarioBandstand scales the pressed note with no check, so note
//   18 wrote over the group's own memory, and the game crashed as it freed the group.
//
// So the cues a wait passed are given to the game after it, one each reading, and it catches up within a few frames as
// if it had seen them. A note past the group's 16 is never scaled.

#define BANDSTAND_PLAYERS ((u8*)0x800FD598)
#define BANDSTAND_PLAYER_SIZE 0x38
#define PLAYER_CUE 0x2A
// The notes scaled next, and the two before them on their way back to their size: each its number from 1, or 0.
#define PLAYER_NOTES_SCALED 0x30
#define NOTE_SPRITES 16
// A track that has had no cue yet reads 0, 64 or 127; the longest song's last cue is under 40.
#define CUE_END 0x40

// The cue to go on with for a player whose track is at cue now.
s32 bandstand_next_cue(u8* player, s32 cue) {
    s32 last = *(s16*) (player + PLAYER_CUE);

    if (cue <= 0 || cue >= CUE_END) {
        return cue;
    }
    if (last < 0 || last >= CUE_END) {
        last = 0;
    }
    return (cue > last + 1) ? last + 1 : cue;
}

void bandstand_notes_in_group(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        s16* scaled = (s16*) (BANDSTAND_PLAYERS + i * BANDSTAND_PLAYER_SIZE + PLAYER_NOTES_SCALED);

        for (j = 0; j < 3; j++) {
            if (scaled[j] < 0 || scaled[j] > NOTE_SPRITES) {
                scaled[j] = 0;
            }
        }
    }
}
