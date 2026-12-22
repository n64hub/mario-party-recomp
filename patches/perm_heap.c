#include "patches.h"

// More room behind the game's permanent heap (D_800D6030, src/engine/memory.c: 0x80140000 to 0x802E0000), for an
// allocation that finds no free block there big enough: it comes from a heap of the same kind here, in the recomp's
// extra RAM, rather than failing.
//
// The game checks no allocation's result. When HuMemDirectMalloc returned NULL, its callers wrote their headers and
// data from address 0 on: the 16 bytes func_800236A4 writes before a block landed at 0x10010 for a 0x10000 one, a
// fault on Windows and Linux both (an access violation, SIGSEGV). That happened as a party ended:
// the ending (func_800FB648, overlay 0x41) kills 266 of the party's blocks, which the game frees only a few frames
// later (func_80023888 and func_800237BC, src/engine/mallocblock.c, as the gfx process runs), and then, in the same
// turn, without yielding to the gfx process, creates seven 64 KiB models (MBModelCreate(0x25)). The first of them
// asked for 0x10030 bytes while the largest free block was 0xFD10, 0x320 too few: the heap held enough, but in the
// blocks still waiting to be freed. After a party long enough to leave the heap that fragmented, the end cutscene
// crashed every time.
//
// A block from here is a HeapNode as the game's are, in a ring of its own: HuMemMemoryFree, which needs no heap,
// merges it only with its neighbours in that ring, and Realloc (func_8003B6E4) shrinks it in place or moves it to the
// permanent heap. The heap is set up on its first use, so a game that never fills the permanent heap never touches it.
//
// It is 1 MB at 0x80400000, in the RDRAM past what MP1, a 4 MB game, uses (its last frame buffer ends there), not in
// the patches' memory: its blocks are game state, and there online play's checker compares them between PCs and a
// repair mends them with the rest of the game's memory (its free blocks are noise as the game's heaps' are,
// src/game/netplay.cpp's heap_nodes). In Mario Party Trinity that RDRAM is MP1's own, as each game's slot is.
//
// Online (patches/netplay.c sets prc_zero_dead_stack for a match) the bytes of a new block where an earlier scene's
// drawing lists were are set to 0 before the game has it, on every PC alike (src/game/netplay.cpp's mp1_new_block
// says why, and why only those).

#define OVERFLOW_HEAP ((void*)0x80400000)
#define OVERFLOW_BYTES 0x100000

extern HeapNode* D_800D6030;
// patches/process.c (the engine's): 1 for a match.
extern u32 prc_zero_dead_stack;
void mp1_new_block(void* data, u32 size);

// Set as the heap is set up: online play's state, as the heap is.
NETPLAY_STATE static HeapNode* overflow_heap;

RECOMP_PATCH void* HuMemDirectMalloc(s32 size) {
    void* p = HuMemMemoryAlloc(D_800D6030, size);

    // @recomp The permanent heap has no free block that big: the overflow heap's, not NULL.
    if (p == NULL) {
        if (overflow_heap == NULL) {
            overflow_heap = HuMemHeapInit(OVERFLOW_HEAP, OVERFLOW_BYTES);
        }
        p = HuMemMemoryAlloc(overflow_heap, size);
    }

    // @recomp Online, the old drawing lists' bytes in it are 0 (above).
    if (prc_zero_dead_stack && p != NULL) {
        mp1_new_block(p, ((HeapNode*)p - 1)->size - sizeof(HeapNode));
    }

    return p;
}
