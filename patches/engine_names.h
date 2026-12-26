#ifndef ENGINE_NAMES_H
#define ENGINE_NAMES_H

// Mario Party's names for what lib/mario-party-engine's patches use (its README lists them).

#include "engine/process.h"
#include "engine/pad.h"

void HuUnlinkPrc(Process** root, Process* process);
void HuPrcEnd(void);

#define PRC_SYS_INIT HuPrcInit
#define PRC_CHILD_WAIT HuPrcChildWatch
#define PRC_END HuPrcEnd
#define PRC_UNLINK HuUnlinkPrc
#define PRC_HEAP_FREE HuMemDirectFree
#define PRC_TOP processtop
#define PRC_CURRENT processcur
#define PRC_COUNT processcnt

// The controllers' setup and what it uses (include/engine/pad.h; the setup itself is asm in the decomp, and src/62140.c
// declares RequestSIFunction).
s32 RequestSIFunction(unkMesg* siMessg, HuSiFunc func, void* arg, s32 type);

#define PAD_INIT func_800138DC
#define PAD_INIT_SI func_80013770
#define PAD_REQUEST RequestSIFunction
#define PAD_REQUEST_T unkMesg
#define PAD_AUTO_READ func_80014174
#define PAD_AUTO_READING D_800D12CC
#define PAD_STICK_LIMIT func_80013AEC
#define PAD_LOCK D_800D12D0
#define PAD_LOCK_MESG D_800D12E8
#define PAD_CONTROLLERS D_800F3778

// The message boxes (src/engine/window.c's TextWindow, its asm) for patches/window_text.c's: 14 slots, a box's slot
// free at -1 in +0x36 (its sprite group, +0x44, left there when it ends), the array there while the window system is
// (D_800C5DF1, cleared as it frees the array). Its text is layers 1 to 10 of the group (unk_C0[1] to [9] and the 8-bit
// one, unk_E8). A sprite is D_800EE330[group]'s member at +0xC, its attributes at +0x48 (+0x20 their copy that the draw
// reads), its height scale at +0x18; func_80067480 and func_800674BC show and hide one (patches/window_text.c's).
extern TextWindow* D_800ED4B0;
extern u8* D_800EE330[];
extern u8 D_800C5DF1;

#define WINDOW_TEXT_SPRITE(g, m) (*(u8**)(D_800EE330[g] + 0xC + (m) * 4))
#define WINDOW_TEXT_WINDOWS 14
#define WINDOW_TEXT_READY (D_800C5DF1 != 0 && D_800ED4B0 != NULL)
#define WINDOW_TEXT_LIVE(i) (*(s16*)D_800ED4B0[i].unk_36 != -1)
#define WINDOW_TEXT_GROUP(i) (D_800ED4B0[i].unk_44)
#define WINDOW_TEXT_FIRST 1
#define WINDOW_TEXT_LAST 10
#define WINDOW_TEXT_ATTR(g, m) (*(s32*)(WINDOW_TEXT_SPRITE(g, m) + 0x48))
#define WINDOW_TEXT_HEIGHT(g, m) (*(f32*)(WINDOW_TEXT_SPRITE(g, m) + 0x18))
#define WINDOW_TEXT_SHOW(g, m) func_80067480(g, m, 0x8000)
#define WINDOW_TEXT_HIDE(g, m) func_800674BC(g, m, 0x8000)

// The sound's end at a scene change, for patches/sound_end.c: the game's sound thread, the queue its tasks are answered
// on, its synthesizer (libaudio's ALGlobals) and what closes it, and what puts the sound on and off the scheduler's
// list for retraces, with the scheduler at 0x7C in the sound's setup.
extern OSThread D_800D0B30;
extern OSMesgQueue D_800D0D18;
extern u8 D_800D0D50[];
void alClose(void* synth);
void func_8001365C(void* scheduler, s32 off);

#define SOUND_END func_800130A4
#define SOUND_THREAD D_800D0B30
#define SOUND_DONE D_800D0D18
#define SOUND_SYNTH D_800D0D50
#define SOUND_SYNTH_CLOSE alClose
#define SOUND_RETRACES func_8001365C
#define SOUND_SCHEDULER 0x7C

#endif
