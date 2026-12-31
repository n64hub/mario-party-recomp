// Ghost Guess (overlay 0x0A) lays each Boo's shadow out from the Boo towards the cave's wall, and stretches it by the
// way the Boo faces: 1.25 times as long while that is from 100 to 260 degrees, 1.1 times otherwise
// (func_800FA764_GhostGuess). So the shadow of every Boo going round the ring grew or shrank by a seventh from one game
// frame to the next as it passed 100 and 260 degrees, which is at the ring's far sides. The cave's walls go on at both
// sides in a picture wider than 4:3 (patches/widescreen.c, ghost_guess_corners), and the shadow on them was seen to
// jump there, mario-party-trinity-recomp#1001.
//
// Here the length goes from one to the other over the 40 degrees around each of the two angles, slowly at both ends:
// the shadows are as long as the game has them outside those, and halfway at the angle itself.

#include <cmath>

namespace {
    constexpr double NEAR_LENGTH = 1.1;
    constexpr double FAR_LENGTH = 1.25;
    // 100 to 260 degrees is up to 80 degrees off 180.
    constexpr double FAR_HALF = 80.0;
    constexpr double EASE_HALF = 20.0;
}

// The factor func_800FA764_GhostGuess stretches a shadow by, for a Boo that faces this many degrees.
extern "C" double mp_ghost_guess_shadow_length(float facing) {
    double off = std::fabs(std::remainder(static_cast<double>(facing) - 180.0, 360.0));
    if (!(off < FAR_HALF + EASE_HALF)) {
        return NEAR_LENGTH;
    }
    if (off <= FAR_HALF - EASE_HALF) {
        return FAR_LENGTH;
    }
    double t = (FAR_HALF + EASE_HALF - off) / (2.0 * EASE_HALF);
    return NEAR_LENGTH + (FAR_LENGTH - NEAR_LENGTH) * t * t * (3.0 - 2.0 * t);
}
