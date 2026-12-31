// Online play: this game's part of the engine's netplay (lib/mario-party-engine/src/netplay/engine_native.h), filled in
// before the first frame (marioparty::init_netplay). patches/netplay.c is the patch half: func_80013E84, the pad
// flush, hands the engine this PC's controllers and plays every PC's.
//
// - The noise list: the game memory two PCs in step may hold differently without the game differing (the screen
//   buffers, the sound, the threads' stacks and queues), each range with why. The desync checker leaves it out.
// - The dynamic noise, worked out each frame from game memory: the drawing lists and the heaps' free blocks.
// - The settings a match plays the host's of, on every PC, to stay in step: Board Movement, Map Scrolling and Character Models change what
//   the game does, not only what it shows, Message Box Text writes the boxes' sprite attributes in game memory, and 2D
//   Backgrounds moves Tipsy Tourney's paste line there (patches/widescreen.c's tipsy_line_carried).
//   What reads them asks the engine's src/match_settings.h.
// - The native patches/netplay.c calls once a frame, and the overlay log for tests.
//
// Desktop builds only (online play has no web build); the web build has the natives as stubs that say "off".
//
// The ranges and the dynamic noise are emmabyte's findings from her online play for this game (#260: its
// src/netplay/mario_party.cpp, found by diffing a recording's memory against its replay), with her reasons.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "recomp.h"
#include "marioparty.h"

namespace mp_display_list {
float play_aspect();  // the engine's src/aspect_ratio.cpp: the match's shape, out of one the window's
}

#ifndef __EMSCRIPTEN__

#include "engine_native.h"

namespace {

using netplay::NoiseRange;
using netplay::Range;

constexpr uint32_t KSEG0 = 0x80000000u;
constexpr uint32_t RDRAM_END = 0x80800000u;

// A range by its addresses (end excluded), when (-1 always) and why.
NoiseRange noise(uint32_t start, uint32_t end, int when, const char* reason) {
    NoiseRange r;
    r.range.start = start - KSEG0;
    r.range.end = end - KSEG0;
    r.when = when;
    r.reason = reason;
    return r;
}

std::vector<NoiseRange> noise_list() {
    return {
        // Threads: an OSThread holds the runtime's own pointers and its links say which thread waits on what
        // (timing); the system threads' stacks are scratch that real-time code leaves differently.
        noise(0x800cd650, 0x800cd9b0, -1, "gInitThread and gMainThread: OSThreads, which hold the runtime's pointers"),
        noise(0x800d1d20, 0x800d5ed0, -1, "swapChainThread and swapChainStack (src/engine/graphics.c)"),
        noise(0x800d6ba8, 0x800d6d58, -1,
              "the OSThread of the board picture's thread 0x65 (src/48D90.c): the runtime's pointers, its links"),
        noise(0x800d7560, 0x800d7710, -1, "the OSThread of the board picture's thread 0x64 (src/48D90.c)"),
        noise(0x800e23e8, 0x800e3720, -1, "the VI's queue, the scheduler's three threads with their stacks and queues"),
        noise(0x800e3720, 0x800e40d0, -1, "the SI manager's thread and its stack (src/engine/siman.c)"),
        noise(0x800f0a64, 0x800f2a70, -1, "a system thread's stack"),
        // Message queues fill and empty with the screen's refresh, not with the game.
        noise(0x800d5ed0, 0x800d5fe8, -1, "swapChainTask, gSwapChainMesgQueue, gMesgQueue and their messages"),
        noise(0x800ed398, 0x800ed3e0, -1, "the swap chain's task data and queues"),
        noise(0x800ed538, 0x800ed550, -1, "a message queue the refresh fills"),
        noise(0x800f3370, 0x800f3388, -1, "a message queue the refresh fills"),
        noise(0x800d6af0, 0x800d6af4, -1,
              "D_800D6AF0's waiting thread: whether the board picture's read thread (0x65) is blocked on it yet, its "
              "own timing (patches/background.c has the game wait for every tile, so what it reads is the same)"),
        noise(0x800d7f20, 0x800d7f24, -1,
              "D_800D7F20's waiting thread: whether the board picture's decompress thread (0x64) is blocked on it yet"),
        noise(0x800ee960, 0x800ee978, -1,
              "D_800EE960, the SI manager's queue of SI events: where its ring stands moves with each PC's controller "
              "reads, in real time"),
        noise(0x800ece20, 0x800ed0a0, -1,
              "gMesgRingBuffer and ringBufferIndex, the drawing lists' messages to the swap chain, which only it reads"),
        // The controller thread fills the ring with this PC's controllers every refresh; online, func_80013E84 takes
        // them out and puts every PC's in, and the game sees only those (patches/netplay.c).
        noise(0x800d1170, 0x800d1230, -1, "D_800D1170, the controller ring: 8 readings of 4 ports"),
        noise(0x800d1230, 0x800d12b0, -1, "D_800D1230, the controller thread's SI requests, one per ring entry"),
        noise(0x800d12b0, 0x800d12b6, -1,
              "the ring's count and its read and write places D_800D12B0/B2/B4, which the controller thread moves"),
        noise(0x800d12d0, 0x800d12ec, -1, "D_800D12D0 and its message, the ring's lock"),
        // Rumble: the SI manager's thread counts the rumble timers down at each refresh; only the motors read them.
        noise(0x800e42e0, 0x800e4310, -1, "the Rumble Paks' state (src/6D4E0.c), counted down in real time"),
        // Sound runs on the sound clock.
        noise(0x800cd9c0, 0x800ceb00, -1,
              "the sound driver's data (src/B980.c): its queue from the game, the players and their state"),
        noise(0x800ceb00, 0x800d10e8, -1, "the sound driver's thread: its stack, OSThread, queues and task ring"),
        noise(0x800ecb2c, 0x800ecb30, -1, "D_800ECB2C, a flag of the sound driver's"),
        noise(0x800c18f4, 0x800c18f8, -1,
              "D_800C18F4, the stamp func_8000E448 gives each voice it takes: the sound thread's player "
              "(func_800130E8) takes voices too, and only the voices, in the audio heap, read the stamp"),
        noise(0x802e0000, 0x80360000, -1, "the audio heap (func_8000B00C's): voices and mix commands"),
        // Screen swapping: how far the graphics card is, which only the drawing code reads.
        noise(0x800c42b0, 0x800c42b4, -1, "D_800C42B0, the main loop's count of frames queued to draw"),
        noise(0x800ecb1c, 0x800ecb20, -1, "currFrameBuffer"),
        noise(0x800ed0c4, 0x800ed0c8, -1, "D_800ED0C4, frames the swap chain has shown"),
        noise(0x800f3758, 0x800f375c, -1, "D_800F3758, frames shown (read only by the main loop and an unused game)"),
        noise(0x800f3838, 0x800f3840, -1,
              "nextFrameBuffer, and D_800F383C, the VI count (the logic's readers count game frames: "
              "patches/determinism.c)"),
        noise(0x800f37dc, 0x800f37e0, -1,
              "D_800F37DC, where the frame's drawing list has got to: further in a window wider than 4:3, only drawn"),
        noise(0x800e4120, 0x800e4124, -1,
              "D_800E4120, a slot in the frame's drawing list the sprites' pass keeps (func_8006677C) and only "
              "writes into the list (func_80066B3C): further in a window wider than 4:3"),
        noise(0x800ee314, 0x800ee318, -1,
              "D_800EE314, the rows of a sprite's texture the sprite drawer (func_80068410) loads at a time, worked "
              "out for each sprite it draws before it is read: a frame leaves the last drawn sprite's, and a window "
              "wider than 4:3 draws sprites past 4:3's sides that a 4:3 window drops"),
        // The drawer's other words for the sprite in hand. func_80068410 and the three functions only it reaches
        // (func_80069394, func_8006B014, func_8006B464) are all that read them, to write the drawing list. Two PCs, one
        // window 1720x720 and one 1280x720: D_800C5B50, D_800F2A74 and D_800F3B84 differed for one frame.
        noise(0x800c5b50, 0x800c5b54, -1, "D_800C5B50, the sprite drawer's own: the last drawn sprite's"),
        noise(0x800ed0f8, 0x800ed0fc, -1, "D_800ED0F8, the sprite drawer's own: the last drawn sprite's"),
        noise(0x800f2a74, 0x800f2a78, -1, "D_800F2A74, the sprite drawer's own: the last drawn sprite's"),
        noise(0x800f3b84, 0x800f3b88, -1, "D_800F3B84, the sprite drawer's own: the last drawn sprite's"),
        noise(0x800f5444, 0x800f544c, -1, "D_800F5444 and D_800F5448, the sprite drawer's own: the last drawn sprite's"),
        noise(0x800f5454, 0x800f5458, -1, "D_800F5454, the sprite drawer's own: the last drawn sprite's"),
        noise(0x800f54b4, 0x800f54b8, -1, "D_800F54B4, the sprite drawer's own: the last drawn sprite's"),
        // The performance meter: clock readings nothing reads back.
        noise(0x800d89d0, 0x800d8cf8, -1, "the performance meter's times (osGetTime), queue and list (src/61B70.c)"),
    };
}

// Game memory as the game sees it (RDRAM's words are the host's byte order, so a halfword or byte is the word's).
struct Mem {
    const uint8_t* rdram;
    bool in(uint32_t addr, uint32_t size) const { return addr >= KSEG0 && addr < RDRAM_END && RDRAM_END - addr >= size; }
    uint32_t w(uint32_t addr) const {
        uint32_t v;
        std::memcpy(&v, rdram + (addr - KSEG0), 4);
        return v;
    }
    uint16_t h(uint32_t addr) const {
        uint16_t v;
        std::memcpy(&v, rdram + ((addr ^ 2) - KSEG0), 2);
        return v;
    }
    uint8_t b(uint32_t addr) const { return rdram[(addr ^ 3) - KSEG0]; }
};

void add(std::vector<Range>& dynamic, uint32_t addr, uint32_t size) {
    uint32_t start = (addr - KSEG0) & ~3u;
    uint32_t end = ((addr - KSEG0) + size + 3) & ~3u;
    if (addr < KSEG0 || addr >= RDRAM_END || end > RDRAM_END - KSEG0 || end <= start) {
        return;
    }
    dynamic.push_back(Range{start, end});
}

// The drawing lists the logic writes each frame (func_8002B4C0's, src/2C0C0.c: D_800F37DA lists of D_800F50BA
// commands, their addresses at D_800F3720), which the game only draws and never reads back. The widescreen patches
// fill them by the window's shape, and a wipe (func_80073560) draws the frame before from the screen buffer the swap
// chain last chose (currFrameBuffer), chosen in real time, and puts its address in the list.
void drawing_lists(const Mem& m, std::vector<Range>& dynamic) {
    uint32_t count = m.b(0x800F37DA);
    uint32_t size = 8u * m.h(0x800F50BA);
    for (uint32_t i = 0; i < count && i < 8 && size != 0; i++) {
        uint32_t list = m.w(0x800F3720 + 4 * i);
        if (m.in(list, size)) {
            add(dynamic, list, size);
        }
    }
}

// The heaps' blocks (HuMemDirectMalloc's at D_800D6030, MallocTemp's at D_800D6040, and patches/perm_heap.c's overflow
// heap at 0x80400000 once it is set up: a ring of 0x10-byte headers, the size with the header at 0, 0xA5 at 4, in use
// at 5, two bytes nothing writes at 6, the next at 0xC), each header's address to f, in each ring's order, until a ring
// closes or what is there is not a header (the overflow heap's place before it is set up: 0s).
template <typename F>
void heap_nodes(const Mem& m, F f) {
    for (uint32_t first : {m.w(0x800D6030u), m.w(0x800D6040u), 0x80400000u}) {
        uint32_t node = first;
        for (uint32_t steps = 0; steps < 65536 && m.in(node, 0x10); steps++) {
            uint32_t size = m.w(node);
            if (m.b(node + 4) != 0xA5 || size < 0x10 || !m.in(node, size)) {
                break;  // not a block's header: this heap's walk ends
            }
            f(node, size);
            node = m.w(node + 0xC);
            if (node == first) {
                break;
            }
        }
    }
}

// The heaps' free blocks: leftovers of what was there, some of it written as real time passed (a process's dead stack,
// below where it slept). A new owner writes a block before use; anything read unwritten would show once the block is
// in use again, where it is compared.
void free_blocks(const Mem& m, std::vector<Range>& dynamic) {
    heap_nodes(m, [&](uint32_t node, uint32_t size) {
        if (m.b(node + 5) == 0 && size > 0x10) {
            add(dynamic, node + 0x10, size - 0x10);
        }
    });
}

// The overlay log, for tests (np_test.py's runs, whose copies have MPNET_LOG): each change of the overlay playing
// (D_800F09F4, the one omOvlGotoEx last went to), as "<frame> <overlay>" lines in MPNET_LOG/overlays.txt, so a run's
// report can say what the match went through.
void log_overlay(uint32_t overlay) {
    static FILE* file = nullptr;
    static bool opened = false;
    static uint32_t last = ~0u;
    netplay::Session* s = mp_netplay::session();
    if (s == nullptr) {
        return;
    }
    if (!opened) {
        opened = true;
        const char* dir = std::getenv("MPNET_LOG");
        if (dir != nullptr && *dir != '\0') {
            file = std::fopen((std::string(dir) + "/overlays.txt").c_str(), "w");
        }
    }
    if (file == nullptr || overlay == last) {
        return;
    }
    last = overlay;
    std::fprintf(file, "%u 0x%02x\n", s->frame_number(), overlay);
    std::fflush(file);
}

}  // namespace

void marioparty::init_netplay() {
    mp_netplay::Hooks& h = mp_netplay::hooks();
    h.noise = noise_list();
    h.dynamic_noise = [](const uint8_t* rdram, std::vector<Range>& dynamic, uint32_t& noise_mask) {
        Mem m{rdram};
        noise_mask = 0;
        drawing_lists(m, dynamic);
        free_blocks(m, dynamic);
    };
    // The patches' statics that are game state (NETPLAY_STATE: determinism.c's VI count, the game's clock, and
    // perm_heap.c's overflow heap's start), at 0x80801000: patches.ld's NETPLAY_STATE_SIZE.
    h.patch_state = 0x7000;
    h.options = []() {
        std::vector<mp_netplay::Option> out;
        for (const char* key : {"board_movement", "map_scrolling", "character_detail", "window_text", "zoom_2d_backgrounds"}) {
            out.push_back(mp_netplay::setting_option(key));
        }
        return out;
    };
}

extern "C" void mp1_note_lists(uint8_t* rdram);

// The two bytes at 6 in each heap block's header, set to 0. The game writes a header's size, 0xA5, in use and links
// (HuMemMemoryAlloc and Realloc, src/59E80.c, where they split a block) and never these, nor reads them: a header put
// where an earlier scene's drawing lists were keeps two bytes of them, drawn for each PC's own window shape. In use,
// that header is compared, and a test of four with a 4:3 window among wider ones parted there as a board began
// (0x801A7344 and 0x801A8A74), until the repairs gave up. Set to 0 before every flush, they are the same on every PC.
static void heap_header_gaps(uint8_t* rdram) {
    Mem m{rdram};
    heap_nodes(m, [&](uint32_t node, uint32_t) {
        // The word at 4 is kept in the host's order, so the game's bytes 6 and 7 are its low half, first here.
        std::memset(rdram + ((node + 4) - KSEG0), 0, 2);
    });
}

// void mp1_netplay_frame(u32 overlay): once a frame from patches/netplay.c's func_80013E84, just before the flush,
// with the overlay playing: the overlay to the log, the drawing lists' places (below), and in a match the heap
// headers' unwritten bytes set to 0 (above).
extern "C" void mp1_netplay_frame(uint8_t* rdram, recomp_context* ctx) {
    log_overlay(uint32_t(ctx->r4));
    mp1_note_lists(rdram);
    if (mp_netplay::session() != nullptr) {
        heap_header_gaps(rdram);
    }
}

// How many frames back the facts mp_netplay_flush just gave were taken (the engine's mp_netplay::facts_age, the same on
// every PC; 0 out of a match), for src/game/frame_facts.cpp: what the game started since then the facts don't know of.
extern "C" uint32_t mp1_facts_age() {
    return mp_netplay::facts_age();
}

#else  // __EMSCRIPTEN__: no online play.

// The engine's (src/netplay/engine_native.h, not in the web build), which its src/fast_forward.cpp asks: never a match.
namespace mp_netplay {
bool match_on_now() {
    return false;
}
}  // namespace mp_netplay

// src/match_settings.h, whose own is the netplay's: no match, so the player's own.
uint32_t mp_match_setting(const std::string&, uint32_t own) {
    return own;
}

uint32_t mp_match_number() {
    return 0;
}

extern "C" uint32_t mp1_facts_age() {
    return 0;
}

void marioparty::init_netplay() {}

extern "C" void mp_netplay_flush(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

// A player's return (the engine's src/netplay/engine_native.cpp), for patches/match_party.c: no match, so no party to go
// on with.
extern "C" void mp_netplay_turn_saved(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
}

extern "C" void mp_netplay_go_on(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp1_netplay_frame(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
}

// The engine's native (src/netplay/engine_native.cpp, not in the web build): the window's shape, with no match.
extern "C" void mp_play_aspect_ratio(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->f0.fl = mp_display_list::play_aspect();
}

// online play's screen (the engine's src/netplay/room_natives.cpp), which the game's menus open: never on
extern "C" void mp_online_on(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp_online_show(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp_online_showing(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp_online_sound(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

#endif

// The drawing lists' places, and a new block's bytes there set to 0 online.
//
// A scene's drawing lists (func_8002B4C0's, D_800F3720: D_800F37DA lists of D_800F50BA commands) hold the sprites'
// rectangles as each PC's own window shape puts them, and outlive the scene: their blocks are freed as it ends, by the
// graphics system's close (func_80023974), its freeing a few frames on (func_800237BC), or the heap started over
// (MakePermHeap), and the next scene's blocks are allocated over them. While free they are noise (above, free_blocks);
// a new owner that leaves some of it unwritten keeps it in use, where the desync checker compares it, and two PCs with
// windows of different shapes parted there on a test of three as a board began, until a repair copied it over. So the
// lists' places are noted each frame (mp1_netplay_frame), and online patches/perm_heap.c's HuMemDirectMalloc has those
// bytes of a new block set to 0, on every PC alike. Only those: set to 0 whole, a new block hung the Adventure Mode
// setup (overlay 0x6A) before Toad's first words, the game reading what an earlier owner left in a block it then had.
namespace {
    // The places, as [start, end) addresses: what no block has had since. The game's thread alone uses them.
    std::vector<std::pair<uint32_t, uint32_t>> stale_lists;
    constexpr size_t STALE_MAX = 256;
}

// The game starts over (mp1_facts_boot), its memory all 0: no list has been anywhere yet. The places of before would have
// a match that starts over in this program clear bytes of new blocks that a program just opened leaves alone.
extern "C" void mp1_forget_lists() {
    stale_lists.clear();
}

// Once a frame (mp1_netplay_frame): the lists' places, each noted once. A list still in use is inside its block, where
// no new block goes; once the block is freed, a new one over it has those bytes set to 0.
// (Read as drawing_lists reads: MEM_W(4 * i, (int32_t)addr) adds as unsigned, and so reads 4 GB past RDRAM.)
extern "C" void mp1_note_lists(uint8_t* rdram) {
    uint32_t count = rdram[(0x800F37DAu ^ 3) - 0x80000000u];
    uint16_t commands;
    std::memcpy(&commands, rdram + ((0x800F50BAu ^ 2) - 0x80000000u), 2);
    uint32_t size = 8u * commands;
    for (uint32_t i = 0; i < count && i < 8 && size != 0; i++) {
        uint32_t list;
        std::memcpy(&list, rdram + (0x800F3720u + 4 * i - 0x80000000u), 4);
        std::pair<uint32_t, uint32_t> place{list, list + size};
        if (list >= 0x80000000u && list < 0x80800000u && 0x80800000u - list >= size &&
            std::find(stale_lists.begin(), stale_lists.end(), place) == stale_lists.end()) {
            stale_lists.push_back(place);
        }
    }
    if (stale_lists.size() > STALE_MAX) {
        stale_lists.erase(stale_lists.begin(), stale_lists.end() - STALE_MAX);
    }
}

// void mp1_new_block(void* data, u32 size): from patches/perm_heap.c's HuMemDirectMalloc online, for a new block's
// data: the bytes of it where an earlier scene's drawing lists were, set to 0; those places are the block's now.
extern "C" void mp1_new_block(uint8_t* rdram, recomp_context* ctx) {
    uint32_t start = (uint32_t)ctx->r4;
    uint32_t end = start + (uint32_t)ctx->r5;
    if (end <= start) {
        return;
    }
    std::vector<std::pair<uint32_t, uint32_t>> left;
    for (auto [s, e] : stale_lists) {
        uint32_t a = std::max(s, start), b = std::min(e, end);
        if (a >= b) {
            left.emplace_back(s, e);
            continue;
        }
        // Whole words (the lists' commands are 8 bytes, a block's data 16-byte aligned): RDRAM is kept word-swapped.
        uint32_t wa = (a + 3) & ~3u, wb = b & ~3u;
        if (wb > wa) {
            std::memset(rdram + (wa - 0x80000000u), 0, wb - wa);
        }
        if (s < a) {
            left.emplace_back(s, a);
        }
        if (b < e) {
            left.emplace_back(b, e);
        }
    }
    stale_lists.swap(left);
}
