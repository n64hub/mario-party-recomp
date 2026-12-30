// Character Models, an option on the General tab (lib/mario-party-engine's src/character_models.cpp words it): High
// Detail, the default, draws each character with the high detail model in every scene, and Original with the model a
// scene picks, as on the console.
//
// Each of the six characters has two models, files of their own in the character's directory of the game's file
// system (Mario 1, Luigi 2, Peach 6, Yoshi 3, Wario 4, Donkey Kong 5: main's table at 0x800C31EC, a halfword a
// character): 0x9E, the high detail one, and 0x9F, the light one, with about half the face's data. A board, its
// events, the opening, Memory Match, Shell Game, Ghost Guess, Crazy Cutter, Bash 'n' Cash, Ground Pound, Crane Game,
// Slot Car Derby, Limbo Dance, the Bob-omb passed round in Bowser's dungeon (overlay 0x2A) and Paddle Battle load the
// high one; the other minigames (main's model table at 0x800C4350, a row of 0x10 a character, its file at 0x0, beside
// the high one's at 0x800C44C0; Skateboard Scamper and Desert Dash load both), the character select, the instructions
// screen before a minigame, the Mini-Game Stadium's start and results, the board's intro, the ending and its bonuses
// the light one. Every read of a file goes through DataRead(file), so us.toml's hook at its start asks
// mp1_character_model_file for the file to read in its place: a character's 0x9F is its 0x9E. The two share the
// character's skeleton and motions, so either plays them. Four high models fit where the game planned four light
// ones: played through every minigame with them, the heap's largest free block stayed at 134 KB or more (Key-pa-Way).
//
// All but the face. func_80021B14(model, chr, flags) sets up a model's face, its expressions (the eyes): flag 0x80
// for the high model, whose face is the texture named in main's table at 0x800C31F8 (ma_l_3_DEF, luigi_lod_DEF,
// pe_lod1a_DEF, c003_400b_DEF, wario_kao2_DEF, donky_kao_3_DEF) and whose expressions are file 0xA0 (func_80021C50),
// or 0 for the light one, whose face is the same table's next six names (ma_l_3a_DEF, luigi_kao_DEF, pe_lod1c_DEF,
// c003t000._DEF, wario_kao_DEF, donky4_DEF) and whose expressions are 0xA1. The high model has no texture of the
// light one's name, so where the model is swapped, us.toml's hook at its start sets the flag, and the face is the high
// model's with its own expressions. The game passes no other flag.
//
// But Grab Bag: with high models its instructions screen and the minigame crash in the draw of a camera's queue
// (func_800247FC, at func_800A0B90 reading a matrix through a pointer that is not one), with the heap far from full,
// so the minigame leans on something of the light model's own. Its two scenes keep the light model.
//
// A scene's models are swapped or not as a whole, from when the game goes to it (omOvlGotoEx, which every change of
// scene goes through), since a model and its face must agree: an option changed in a scene takes effect at the next.

#include "recomp.h"
#include "../../lib/mario-party-engine/src/character_models.h"

namespace {
    // A character's directory in the file system, a halfword by chr.
    constexpr gpr DIRECTORIES = (gpr)(int32_t)0x800C31EC;
    constexpr int CHARACTERS = 6;
    constexpr uint32_t HIGH = 0x9E;
    constexpr uint32_t LIGHT = 0x9F;
    // func_80021B14's flag for the high model.
    constexpr gpr HIGH_FACE = 0x80;
    // The scene playing (an overlay), and the minigame about to be played, which the instructions screen explains.
    constexpr gpr OVERLAY = (gpr)(int32_t)0x800F09F4;
    constexpr gpr MINIGAME = (gpr)(int32_t)0x800ED5DE;
    constexpr uint32_t INSTRUCTIONS = 0x6F;
    constexpr uint32_t GRAB_BAG = 0x1C;

    // Whether the scene's models are swapped, from when the game went to it.
    bool swapping = false;

    // Whether the models of the scene playing are swapped: not in Grab Bag nor on its instructions screen.
    bool swapped(uint8_t* rdram) {
        // A match plays by the host's option, from its first file on.
        if (mp_character_models::match_began()) {
            swapping = mp_character_models::high();
        }
        if (!swapping) {
            return false;
        }
        uint32_t overlay = (uint32_t)MEM_W(0, OVERLAY);
        return overlay != GRAB_BAG && !(overlay == INSTRUCTIONS && MEM_HU(0, MINIGAME) == GRAB_BAG);
    }
}

// The game goes to another scene: its models are swapped or not by the option now.
extern "C" void mp1_character_models_scene() {
    swapping = mp_character_models::high();
}

// The file id (dir << 16 | file) DataRead reads in place of the one asked for.
extern "C" uint32_t mp1_character_model_file(uint8_t* rdram, uint32_t file) {
    if ((file & 0xFFFF) != LIGHT || !swapped(rdram)) {
        return file;
    }
    uint32_t dir = file >> 16;
    for (int c = 0; c < CHARACTERS; c++) {
        if (MEM_HU(c * 2, DIRECTORIES) == dir) {
            return dir << 16 | HIGH;
        }
    }
    return file;
}

// func_80021B14's flags in place of the ones asked for: a swapped model's face is the high one's.
extern "C" gpr mp1_character_face_flags(uint8_t* rdram, gpr flags) {
    return swapped(rdram) ? (flags | HIGH_FACE) : flags;
}
