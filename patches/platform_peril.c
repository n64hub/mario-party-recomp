#include "patches.h"

// Platform Peril's camera (overlay 0x18). The game puts it 100 units behind the player in front, in the frame function
// of whichever player is further than anyone has been (func_800F979C_PlatformPeril), so it moves by exactly what that
// player moved. They run about 17 units a game frame, but the jump onto the first checkered platform, which the game
// makes for them, goes 9 a frame for its last six frames and then stands still for one, as play starts: the whole
// picture slowed to half and stopped, then went on at full speed, a hitch on the console too. Each later landing slowed
// it a little, and as the camera goes over to the winner it jumped 25 units back.
//
// us.toml's hooks give the camera a speed of its own from that first jump on. platform_peril_leader is asked as the game
// is about to place the camera after a player, and leaves it where it is. platform_peril_camera, once a game frame at the
// end of the minigame's state machine (func_800F6790_PlatformPeril), moves it on at its speed, and takes a part of the
// distance to where the game would have it off both its place and its speed. So a player's short stop is an easing of the
// picture, a longer one brings the camera to rest where the game has it, and at an even run it is right there too. Once
// a player has won, where the game would have it is where the winner's camera (func_800FCBD4_PlatformPeril) puts it.
//
// Only a piece of the scenery, put back once it is behind the camera (func_800F815C_PlatformPeril), reads the camera's
// place: the players, the platforms and who wins don't, so the minigame plays as it did.
#define PERIL_STATE (*(s32*)0x800FE2F8)
#define PERIL_STATE_FRAME (*(s32*)0x800FCD90)
#define PERIL_LEADER_Z (*(f32*)0x800FCDA0)
#define PERIL_CAMERA_Z (*(f32*)0x800F652C)

// The states: the run up and the first jump, which the players make by themselves, in the air by frame 32 of it and slower
// from frame 41, and the camera's move to the winner, which starts on the frame after its first.
#define PERIL_RUN_UP 2
#define PERIL_FIRST_JUMP 34
#define PERIL_WINNER 6

// How far behind the player in front the game has the camera.
#define PERIL_BEHIND 100.0f

// The part of the distance that comes off the camera's place each game frame: small as the first jump lands, where the
// player in front loses the most, and more from there, by the rise a game frame, for a camera that keeps closer in play
// and closer still at the end, where it is near the winner.
#define PERIL_PART_FIRST 0.05f
#define PERIL_PART_RISE 0.0012f
#define PERIL_PART_PLAY 0.12f
#define PERIL_PART_RISE_WINNER 0.01f
#define PERIL_PART_WINNER 0.2f

static s32 peril_following;
static f32 peril_place;
static f32 peril_speed;
static f32 peril_target;
static f32 peril_part;

f32 platform_peril_leader(f32 z) {
    return peril_following ? PERIL_CAMERA_Z : z;
}

void platform_peril_camera(void) {
    s32 state = PERIL_STATE;
    f32 off;

    if (!peril_following || state < PERIL_RUN_UP) {
        // The speed of the game's own run up, which the camera goes on at. Down the path is towards smaller z.
        peril_speed = peril_place - PERIL_CAMERA_Z;
        peril_place = PERIL_CAMERA_Z;
        peril_part = PERIL_PART_FIRST;
        peril_following = FALSE;
    }
    if (state < PERIL_RUN_UP || (state == PERIL_RUN_UP && PERIL_STATE_FRAME < PERIL_FIRST_JUMP)) {
        return;
    }
    peril_following = TRUE;

    // This runs before the players do, so the player in front is still where the last game frame left them, as the camera
    // is, and the distance between the two is the last frame's.
    if (state < PERIL_WINNER || (state == PERIL_WINNER && PERIL_STATE_FRAME == 0)) {
        peril_target = PERIL_LEADER_Z + PERIL_BEHIND;
    } else if (PERIL_CAMERA_Z != peril_place) {
        peril_target = PERIL_CAMERA_Z;
    }
    off = peril_place - peril_target;
    // This part of the speed settles as fast as it can without swinging.
    peril_speed += peril_part * peril_part / (2.0f - peril_part) * off;
    peril_place -= peril_speed + peril_part * off;
    PERIL_CAMERA_Z = peril_place;

    if (state < PERIL_WINNER) {
        peril_part = MIN(peril_part + PERIL_PART_RISE, PERIL_PART_PLAY);
    } else {
        peril_part = MIN(peril_part + PERIL_PART_RISE_WINNER, PERIL_PART_WINNER);
    }
}
