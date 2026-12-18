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
// Online (patches/netplay.c sets prc_zero_dead_stack for a match) a new block is set to 0 before the game has it, on
// every PC alike. A block holds what its last owner left until the new one writes it, and some of that differs by PC
// without changing play: a scene's drawing lists (func_8002B4C0's, D_800F3720), where the sprites' rectangles follow
// each PC's own window, outlive the scene in the blocks the next one allocates over them. While free they are noise
// (src/game/netplay.cpp's free_blocks); in use, the desync checker compares them, and two PCs with windows of
// different shapes parted at the next scene on a test of three, until a repair copied them over (3.5 KB).

#define OVERFLOW_BYTES 0x100000

extern HeapNode* D_800D6030;
// patches/process.c (the engine's): 1 for a match.
extern u32 prc_zero_dead_stack;

static u8 overflow_bytes[OVERFLOW_BYTES] __attribute__((aligned(16)));
static HeapNode* overflow_heap;

RECOMP_PATCH void* HuMemDirectMalloc(s32 size) {
    void* p = HuMemMemoryAlloc(D_800D6030, size);

    // @recomp The permanent heap has no free block that big: the overflow heap's, not NULL.
    if (p == NULL) {
        if (overflow_heap == NULL) {
            overflow_heap = HuMemHeapInit(overflow_bytes, OVERFLOW_BYTES);
        }
        p = HuMemMemoryAlloc(overflow_heap, size);
    }

    // @recomp Online, the new block starts at 0 (above).
    if (prc_zero_dead_stack && p != NULL) {
        bzero(p, ((HeapNode*)p - 1)->size - sizeof(HeapNode));
    }

    return p;
}
