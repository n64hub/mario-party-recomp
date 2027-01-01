# CLAUDE.md

A static recompilation of the N64 *Mario Party* (USA) with N64Recomp, N64ModernRuntime, RecompFrontend and RT64, from
the mariopartyrd/marioparty symbols. Almost all of it is written by AI agents, so this file is what the next one
needs: the rules, where things are, and the facts about the game the code can't say on its own.

## What lives where

This repo is the game: its recompilation, the patches over it, the desktop build and its web page.

- `syms/`: the symbols N64Recomp reads, generated (never edited by hand) by `tools/build_decomp.sh` then
  `tools/gen_syms.sh` (`lib/mario-party-engine/tools/gen_syms.py` says how).
- `us.toml`: N64Recomp's configuration; `tools/recompile.sh` writes `RecompiledFuncs/` with it, and the audio
  microcode with `aspMain.us.toml`.
- `patches/` and `patches.toml`: MIPS C against `lib/marioparty`'s headers, recompiled into PatchesLib. Its
  `ui_funcs.h`, `patch_helpers.h` and `recompui_event_structs.h` are RecompFrontend's, which includes the first from
  the game's `patches/`.
- `src/`: RecompFrontend's main (`src/main/main.cpp`, with the GameEntry), the natives the patches call
  (`src/game/recomp_api.cpp`; the process scheduler's are `lib/mario-party-engine`'s), the libultra functions the
  runtime lacks (`src/game/libultra.cpp`) and the settings.
- `lib/`: `marioparty` (the decomp, for the symbols and the patches' headers), `mario-party-engine` (the code the
  Mario Party recomps share, below), upstream `rt64`, `N64ModernRuntime` and
  `RecompFrontend` at the commits N64Recomp-browser's web forks are built on, and `N64Recomp-browser` at a release
  tag. The web support every recomp's page shares is developed and documented there; `tools/build_n64recomp.sh` and
  `CMakeLists.txt` apply its `patches/` to the other three.
- `docs/processes.md`: what is this game's in the engine's process scheduler, whose code and how it runs on threads
  are `lib/mario-party-engine`'s. `docs/web.md`: the web page.
- `docs/minigames.md`: every minigame, how it fills a wide window, how far it has been played and a search for its
  issues. Keep it true: a change to what a minigame draws at the window's sides (`patches/widescreen.c`, its camera, its
  backdrop, a hook in `us.toml`) is played in a 32:9 window from the plan `tools/wide_plan.mjs` prints, and its row
  corrected from those frames in the same commit. `tools/ci/check_repo.py` holds the rows to `patches/widescreen.c`'s
  lists, but can't see a picture that ends early. The work that first plays a minigame moves its Played up.
- Comments beside the code, for how and why: each file's header. Read the header of the file you change and update
  it in the same commit.

## Rules

- No ROMs, ROM-derived assets or extracted game data in git, CI or PRs (`tools/ci/check_repo.py` checks). Nothing from
  the decomp's build is committed but `syms/`. The icon (`icons/icon.svg`, the launcher's thumbnail and the program's
  icon by `tools/icon.py`) is drawn for the project from plain shapes: no logo, character or picture from the game.
  The picture behind the launcher's menu (`icons/launcher_background.jpg`) was made for the project by a player, with
  nothing from the game in it.
- The decomp is built only where the ROM is, never in CI.
- The desktop releases are built where the ROM is too, by `tools/release.sh` (its header says how), and published to
  GitHub Releases with their notes in `releases/`. A fix for an issue a player filed ships in the next release,
  Windows and Linux both, which the work that fixed it sees out and names in its answer.
- The scope is the game as it plays, plus what a web page needs (RT64 interpolation to the display's rate, resolution
  Auto), plus modern enhancements: each an option with an Original value that plays as the console does, none
  changing how the game plays. USA only.
- This recomp keeps to Mario Party 1 as it was made. A feature that adds content (characters, items, boards, modes) goes
  into Mario Party Trinity (n64hub/mario-party-trinity-recomp), which builds on this one. What a player installs
  themselves, such as a mod, works here too.
- The code the Mario Party recomps share is `lib/mario-party-engine` (n64hub/mario-party-engine): the process
  scheduler's patches and natives and `gen_syms.py`, written once against this game's names in
  `patches/engine_names.h`. A change to it is a commit there that each game's submodule moves onto, and code this game
  would copy from another Mario Party recomp goes there instead.
- Write for a stranger, in the present tense: nothing about a contributor's machine, servers, paths or accounts, and
  nothing about where anyone keeps ROMs.
- GPL-3.0, as the recompilations it follows.

## How it fits together

- **The code.** `main` is stored raw in the ROM after the boot code, and the runtime maps what lies in ROM 0x1000
  plus 1 MB at start. Every other code section is one of the 131 overlays (a minigame, a board, a menu), most of them
  at VRAM 0x800F65E0, which the game loads through `OvlLoad` (src/engine/ovlman.c) by its index in `overlay_table`;
  `patches/overlays.c` patches it to tell the runtime.
- **The process scheduler.** Most of the game runs as the engine's processes, which switch with its own setjmp and
  longjmp; here each runs on a thread of its own, one at a time (`docs/processes.md`). The game has no other setjmp
  or longjmp, and `src/game/libultra.cpp`'s setjmp aborts.
- **The game's threads.** The main thread (id 3) runs the scheduler once a frame; graphics (0x10), the controllers
  (0x14) and audio (0x64, 0x65) have threads of their own.
- **No 64DD.** The logos overlay asks whether one is attached by reading the drive's registers directly;
  `patches/leo.c` answers no, as a console without one does. `us.toml` stubs the 64DD's boot of a disk game, and
  `src/game/libultra.cpp` has the 64DD's and the Controller Pak's libultra functions N64Recomp leaves out, which only
  that hardware reaches.
- **Online in the menus.** Where online play is on, the Warp Pipe's list in Mushroom Village has a Play Online line
  (`us.toml`'s hooks in `func_800F731C`), which opens online play's screen over the village
  (`patches/online_pages.c`). The screen is the engine's (`src/netplay/online_screen.h`), the same in every Mario Party;
  its sounds are this game's. Elsewhere the list is the game's.
- **Microcodes.** Graphics go to RT64. Audio: aspMain, recompiled by RSPRecomp from `aspMain.us.toml` (its header
  says how its layout was found; it is Bomberman 64's microcode, byte for byte).
- **Saves.** EEPROM, 4 Kbit. `main.cpp` declares `SaveType::Eep4k`; the runtime keeps it in `saves/`.
-  **Drawing.** RT64 interpolates the game's 30 frames a second to the display's rate (a board's camera pans by an even
  step at every present). The game's display lists have no tags of their own: `us.toml`'s hooks in the model walk and
  the draw of its queues tag each 3D model's parts with an ID of their own, through lib/mario-party-engine's
  `src/model_ids.cpp`, and RT64 pairs whatever else the game draws by itself, a texrect the game moves (the glove that
  points at a choice in Mushroom Village's houses) too, with RT64_INTERPOLATE_RECT_SCROLLS on here as with Emscripten.
  The game draws a frame in several RSP tasks, one a camera (`func_8002D614`), some of them empty, which RT64
  interpolates as one game frame with RT64_GAME_FRAME_WORKLOADS, on with Emscripten and in `CMakeLists.txt` on the
  desktop too. Where a camera cuts to another shot, told by its view's jump (the engine's `mp_model_camera`, called in
  `func_8001D658`), neither its models nor its projection is interpolated, and a board's map cuts with it (`cut_with_3d`
  in `patches/background.c`). It draws a picture wider than 4:3 with Aspect Ratio Expand: `patches/widescreen.c` takes a camera's view
  to the window's edges and `patches/background.c` a board's background, through lib/mario-party-engine's
  `camera_view.c` and `board_back.c` (their headers say how), and `us.toml`'s hooks in the sprite manager the board's
  HUD, the players' panels, to its left and right edges (and Grab Bag's, Crane Game's and Bash 'n' Cash's corner HUD,
  each player's name and coins, from hooks at the end of the function that makes it), and a picture as wide as the
  screen (or half as wide and as tall, a pause menu page's half) stretched over the window, of a menu page's
  pictures only its tint, all of one colour, its text and other sprites cut to where its tint is stretched to (one
  crossing 4:3's edges reaching past them inside its tint, so a page sliding across the window, Current Standings to
  Item List in Mushroom Village, isn't cut off at 4:3's edges), so none of a page the pause menu parks off the screen
  or slides in is drawn past its tint in the window's sides,
  wherever the game puts it (kept to 4:3 in a scene kept at 4:3), through lib/mario-party-engine's
  `src/hud.cpp`, and its hooks in the wipe module draw a wipe's colour (an iris's black, a fade) to them too, through
  its `src/wipe.cpp`; on a minigame's instructions screen `patches/instructions.c` carries its strips of cloud on past
  4:3 with a copy of each on either side and `src/game/instructions.cpp` hides the players and props waiting left of
  4:3 while its cloud grows out of black and grows the cloud on to cover a wider picture, and in Piranha's Pursuit `patches/widescreen.c` widens the ground, one mesh
  only a little wider than 4:3's view, and copies its trees and bushes a ring's width to each side of the 3000 the game
  keeps them in, and shows its obstacles (vines, logs, boulders) out to the wider picture's edges, past the 1300 from
  the scroll the game hides them beyond. RT64 carries a model's matrices and a tile's scroll on between the game's frames, but not texture
  coordinates the game writes into vertices: that ground's texture, slid that way, stood still between them, so it is
  moved instead, in three pieces placed where the slid texture stood (`widescreen_piranhas_ground_placed`). Its 2D jungle backdrop, two pictures the game places at whole pixels, is given back to it floored and in an order that keeps the one on screen where it was when the game puts x back by 320, and the engine's `recomp_hud_sprite_nudge` shifts both pictures' texels (not their rectangles, which the renderer puts on whole pixels) by the quarter pixels below x and marks the one that jumped as new, so it glides between frames and isn't slid across the window, while `recomp_hud_sprite_trail` draws the one that jumped once more where it would have gone, so the left edge stays covered between frames; x is taken as put back already from -319 and the whole pixel kept at most -1, the quarters (up to 8) making up the rest, since the game draws neither a picture placed wholly off the screen nor its trail (`widescreen_piranhas_backdrop`). In Mushroom Mixup it hides a Blooper and the player it drags off past the picture's edge rather than the game's x 1000, 4:3's (`widescreen_blooper_gone`), the player let go at 1000 as the game does, so the mushrooms and the round keep their timing. In Bumper Balls the Bloopers that fetch a player who fell in start from and swim back to x 1200 or 1360 times how much wider than 4:3 the window is, past the picture's side rather than inside a wide one, where they sat for the rest of the minigame (`widescreen_bumper_blooper_x`). In Bombs Away the Blooper that fetches the players in the sea comes in from x 800 and drags them out to 1000 times how much wider than 4:3 the window is, swimming as much faster (`widescreen_bombs_blooper_times`), rather than appearing and vanishing inside a wide window. In Limbo Dance it copies each prop of the scenery ring the game moves on at a ring's half-width (1050) past the camera, so each prop has two places a ring's width (2100) apart, one either side of the camera's middle (the course's x plus 130), and the game's form and its copy each keep the one they stand at, so only the one past the ring's far end goes on; a form that goes on by more than 500 in a frame, the ferns in front (which have no copy) included, is turned 180 degrees for that frame so the renderer draws it in place rather than sliding it across the picture, and the Toads' copies play the drumming (`widescreen_limbo_scenery`); a torch's sprites are copied into 9 more entries of its sprite pool, kept hidden when unused so the game never takes them, put at its torch's two places as the draw starts (`widescreen_limbo_sprites_placed`), and its sprites' display list is copied with each sprite's matrix in a group of its own, by its place in the pool, drawn in place in the frame it goes on (`widescreen_limbo_sprites_drawn`); and its course (the dirt track and its grass, a little wider than 16:9) gets a copy at each end, placed each frame at the course plus or minus its width and sharing its vertices, so the slid texture carries on (`limbo_ground_placed`). In Paddle Battle `patches/paddle_battle.c` fades the shafts of sunlight out at
  their sides and ends, whose quads showed hard edges (and makes the joins of the river's sections exact, ground and water, as the sky showed through their gaps in a thin bright line). In Musical Mushroom it lays a copy of the floor beside each of its sides and corners, the floor with its sand ring keeping its size, the copies to its left and right lying as it does and the rest turned half round, so its shade, which goes from dark at the back to light in front, meets a copy's at every edge. In Hot Bob-omb, Bash 'n' Cash and Grab Bag it lays a wider copy of the stone tower under it (`widescreen_tower`), its floor and walls going on past the tower's near walls' ends, and carries the tower's two side walls on toward the camera from their near ends (`tower_walls_carried_on`, moving their near corners and texture coordinates as the minigame is set up in a window wider than 4:3, as the copy is; at 4:3 the long walls drew a dark line down a diagonal), since a wide window showed the floor going on past those ends to the picture's lower corners, the room open there. In Grab Bag `patches/grab_bag.c` opens the tower's wall behind Bowser's door and draws a passage back from it, in the wall's own bricks and the room's floor (`grab_bag_doorway`, at every window shape): the game hung one flat picture of a passage on the whole wall, and the players came up out of it. In Whack-a-Plant it gives the room's side walls, which ended in a slanted cut in each of a wide picture's corners, more wall up and on past the camera, in their own two textures and darker as it goes up, and the floor and the back wall more past its edges, fading to black, for the swing of the camera at the start, which looks out of the room (`whack_walls_carried_on`, drawn from the end of the room's own list; the walls' own corners stay, as the room is lit by their colours). In Memory Match, Pipe Maze, Bombs Away, Shy Guy Says and Desert Dash it carries the stage on past a wide window's sides in copies of its model made as the game loads it (`stage_copies`, us.toml's hooks on func_800174C0 and LoadFormFile): a wider copy behind and under the stage, or, where props on it would stretch (Memory Match's field, Pipe Maze's wall) or it moves in waves (Bombs Away's and Shy Guy Says' sea), the model again either side of itself at its size. Bombs Away's sea also keeps a wider copy under it, for its deeper blue (trinity#1003); its waves rise through the game's, so it is drawn before every other part of a model (`FORM_DRAWN_FIRST`, us.toml's hook in func_8002D2CC) and colours the background alone, not a second water line across the Blooper (trinity#1004). Pipe Maze's thin side pipes, in three bands up its wall, which stopped 26 short of the wall's edges and so broke off where a copy met the wall, are carried on to them as the wall loads (`pipe_maze_corners`). In Cast Aways `patches/cast_aways.c` draws the sky a twelfth taller, so it reaches the screen's top: the game put it 10 lines down, over its clear colour, a band a TV's overscan hid. In Bumper Balls, Hammer Drop and Bumper Ball Maze `patches/water_edge.c` makes the sea, a grid of quads the overlay builds and waves itself (6 x 6, and 7 x 7 in the maze), reach four times as far past its outer quads on every side, their texture coordinates with them (each frame for the layer the game rewrites), so its edge and the clear colour behind it (dark blue, black) no longer show along the screen's top, nor past the maze's sea at a wide window's sides. Its coins, bags and chests appear and vanish past the window's edges, not 4:3's (`cast_aways_item_spawned`, `cast_aways_item_gone_right` and `_left`, us.toml's hooks), each row keeping its cap. Past 4:3's left edge its back row is drawn nearer the camera along its line of sight, its place and size on the screen kept (`cast_aways_item_drawn`, a hook in omMain after it sets the model), so it passes in front of the near-left island's shore there rather than into its sand. In Platform Peril `patches/widescreen.c` hides a fallen platform once the game parks it, still drawn, at (-5000, -5000, -5000), just past 4:3's bottom left (`widescreen_platform_parked`; only its models parked with it, as one of its slots names the sky). There `patches/platform_peril.c` gives the camera a speed of its own from the first jump on (`platform_peril_camera` and `platform_peril_leader`, us.toml's hooks), easing toward where the game puts it: the game moves it by exactly what the player in front moved, so the picture slowed and stopped as the first jump landed. In Coin Block Blitz and Bash 'n' Cash `src/game/huge_forms.cpp` hides a form scaled past 20 times, a shadow the game scales by its caster's height and hands that height itself above 200 (300-453 times under a hit ? block, 300-636 times under what a hit on the Bowser Suit throws up), which darkened the whole floor (in Coin Block Blitz once RT64's decal test took the console's depth tolerance, `RT64_RDP_DECAL_TOLERANCE`, for the blocks' own shadows). In Coin Block Blitz `patches/near_plane.c` moves the camera's near plane from 2500 to 500 as the overlay sets its projection (its far plane and field of view kept), since a ? block falling into the field's back half from high up passed nearer the camera than 2500 and was drawn cut along the plane, a slant through the cube with its inside showing. There `patches/widescreen.c` also carries the stone walls and the lower ground on past 4:3's sides (`widescreen_coin_block_stage`, moving their quads' outer corners and texture coordinates as the stage is made), since a wide window showed black below the left wall's near end and past the back wall's right end. In Coin Block Bash, on the same stage from a file of its own (0x270000, its VTX1 scaled by 0.88175 and moved by its root node), it does the same from Bash's stage setup (`widescreen_coin_block_bash_stage`), finding each quad by its four corners among the model's vertices and fitting the texture coordinates from the quad's own, and `patches/near_plane.c` holds Bash's near plane at 80 (the game keeps it 1000 to 2000 in front of the field as its camera eases in), since at 21:9 and 32:9 the carried-on left wall was cut along it, black past the cut. In Ghost Guess, Key-pa-Way and Running of the Bulb it moves the cave's and the halls' own corners the same way (`ghost_guess_corners`, `key_pa_way_corners`, `running_of_the_bulb_corners`), since a wide window showed black past the cave's rock wall and beside the hall's walls, and Running of the Bulb's wider copy of its hall showed its floor over the left wall's top, a smear past the cliff and a floor flickering against the hall's own: the cave's rock wall up and on toward the camera along both sides of the floor, with the floor under it, as the cave is loaded (`widescreen_form_loaded`, which also sets its wall's tiles to repeat rather than clamp, `stage_tiles_wrapped`), and the hall's walls up and on toward the camera each frame (`widescreen_stage_copies_placed`), as the game writes the hall's corners again after it is loaded; Running of the Bulb's floor, left wall and right cliff on toward the camera, the wall's near top up and the cliff's near foot down, as it is loaded and each frame. In Mushroom Village it moves the ground's outer corners the same way as the ground is loaded (`mushroom_village_corners`: the lawn to the right and toward the camera, the hedge, the hillside), since a window wider than 16:9 showed the clear colour, a flat cyan, past the lawn's end; a corner two triangles share goes on along their edge, so neither tilts inside the picture. In Balloon Burst it widens the room itself each frame, by as much as the picture is wider than 4:3 (`balloon_burst_room_widened`): every corner at its sides (x -974 and 974) moves out, the side walls, the floor, the back wall and the step with them, their texture coordinates going on at each quad's own rate (the back wall's tile set to repeat in s rather than clamp, as it is loaded), so the side walls stand at the picture's sides as at 4:3; a wider copy behind the room left its own walls boxed inside the copy's, and its back wall and window, 15 behind the room's, showed through in a flickering patch of sky as the winner's camera closed in. In Tug o' War `src/game/tug_o_war_sun.cpp` unpairs the sun's rows from the last frame's while they change size (toggling the palette of its I4 tile, as the engine's `unpair_rescaled` does), since RT64 paired a row that changed height with its neighbour's and the sky showed through the gap as a line across the sun during the intro's pull-back. In Bobsled Run a hook in `us.toml` draws all six of the course's sections in both views the whole race (`func_800FCB44` drew one in a view only while its sled was within that section's stretch of the course, so walls and the cave came in all at once ahead of the sleds). In Skateboard Scamper `patches/widescreen.c` makes the lava, one 1500-wide square the game keeps under the course at x -600 as it scrolls, larger in x and z by three times what the picture is wider than 4:3 by (twice its size at 16:9), with its texture coordinates as much further apart so its pattern keeps its size (`widescreen_skate_lava`; black showed past its corners), and shows the goal from as many times further than the game's 3000 (`widescreen_skate_goal_reach`). A hook in `us.toml` starts its lava's waves and glow (`func_800F7758`) during the intro's fade-in from white as well: the game starts them only once the fade is over, so the lava kept its model's bright yellow through the fade and turned orange at once. In Crazy Cutter `patches/crazy_cutter.c` lays each player's quarter out to the window's side (its header says how): its ground picture, the tiles under it, the figure's place, the score and the point it cuts at move out by half of what the window is wider than 4:3, strips of the picture's plain ground (a load of the round's picture of their own, its side columns packed together) fill out to the window's sides and across the middle, and the props' display list draws the line of barriers twice more, its length either side, so it reaches the window's sides and shakes and blinks with it (`crazy_cutter_layout`, `_ground`, `_cut`, `_shake` and `_props`, us.toml's hooks). On a board, the game hides a character or prop 50 units past 4:3's sides (func_8003DE60); `patches/widescreen.c` moves that out to the window's sides (`widescreen_board_shown`, hooked between the projection and the test). A sprite the game places on a 3D point in a widened half or quarter of a split screen (func_80066DF4 projects the point onto the piece's 4:3 viewport) is moved to where the widened piece draws that point (`widescreen_sprite_projected`, a hook after the sprite's X is written, with the engine's `camera_view_split_x`), since Desert Dash's stick bubbles stood toward the window's middle from their team. Before a minigame, its instructions screen stages the players who run in at 50 past 4:3's left edge and runs some back out to it; `patches/instructions.c` moves that to 50 past the window's (`instructions_offstage_x`, us.toml's hooks at each of the overlay's -50s), so none waits, appears or vanishes inside the picture. The board's camera stops where the wider picture reaches the map's edge (`patches/background.c`, with
  the engine's `src/aspect_ratio.cpp`). A map no wider than 320 (the First Map's opening shot, 5x5 tiles) keeps black at
  its sides, the game having nothing beside it to draw (but for the 320x240 picture behind Mini-Game Island's screens
  before and after a minigame, and Chance Time's space behind its 3D stage, which are zoomed until they reach the window's
  sides: `patches/background.c`'s `background_zoomed_to_sides`, and every board overlay's, 0x36 on, while Settings →
  Graphics → 2D Backgrounds is on Zoom to Fill, the default: `recomp_zoom_2d_backgrounds`; the board ending's stage, five opaque sprites over its map, is zoomed with it, `background_zoom_group` from `patches/party_ending.c`, which also flies the player fired from Bowser's cannon out past the window's side; and the 3D of Eternal Star's opening alone of the boards', by the camera's viewport with the numbers over the players' heads, `scene_on_map` in `patches/widescreen.c`), and its 3D and the HUD keep inside 4:3 with it
  (`board_back.c`), as they do in a scene not yet widened (`patches/widescreen.c`'s `overlays_4x3`, work not done yet,
  never a design, and gone while no scene is held), in Tipsy Tourney (`overlays_backdrop_4x3`, its HUD at 4:3 and its
  clouds zoomed out behind its views, its paste line carried out to the window's sides, `tipsy_line_carried`), and in a picture of the screen's size kept at 4:3 (the boot logos
  and the title, `overlays_picture_4x3`, their edges carried out to the window's sides). Deep Sea Divers is zoomed whole
  while 2D Backgrounds is on Zoom to Fill, as Mario Party 2's held minigames are
  (`zoomed_scenes`: its picture by the engine's `recomp_hud_scene_zoom` about `recomp_hud_scene_centre`'s line, its
  3D by the camera's viewport in `func_8001D658`), and Treasure Divers keeps 4:3's whole height, its sand, rocks, coral
  and weeds going on past 4:3 in mirrored copies (`divers_floor_copied`) and its far fish coming from past the window's
  sides (`widescreen_divers_fish_x`); past that size (16:9, and 4:3) the picture's outer halves go on mirrored past its sides
  (the engine's `recomp_hud_scene_pattern` and `_sides`) behind the 3D water's tinted box, its edge columns carried out
  with them (`stage_edges`), up to 4:1 (in Deep Sea Divers `patches/deep_sea_divers.c` gives the picture's two edge
  columns, paler than the rest, their neighbours' colours, and ties each diver's line to its back while it is drawn),
  and Buried Treasure's dirt goes on mirrored past 4:3's sides, as it
  was before the digging (`buried_dirt_sides`) but for the tunnels the players come in by there, which go on to the
  window's edges in the colours of the tunnels' own picture, held at 4:3 under the dirt
  (`widescreen_buried_tunnels`). Crane Game's 3D, with no picture behind it, is zoomed the same way past
  its back wall's ends at 1.6, up to 2.0 (`CRANE_GAME_ZOOMED`); at 4:3 it stays a short scene's 1.6. The title
  carries its picture's white edges out to them (the engine's `recomp_hud_picture_sides`, through its fades too), and
  Tipsy Tourney's clouds, a 320x240 picture its own code draws in strips, are zoomed out to them behind its views
  (us.toml's hooks on `func_800F8500_TipsyTourney`, the engine's `mp_hud_zoomed_picture_start` and `_end`), with the 2D
  Backgrounds setting; the engine's `camera_view.c` takes each view's scissor out to the window's side it is on then, each in a pass of its own, and a wipe covers the window. A minigame whose 3D ends short of a wide window's edges (Mario
  Bandstand's stage, Crane Game's cabinet) is drawn no wider than where it ends, `patches/widescreen.c`'s second list, with
  black bars only past that. The end credits' starfield, a grid of one repeating picture 320 across only, is drawn twice
  more, 320 to each side, out to a 32:9 window's edges (`widescreen_credits_stars_drawn`), since nothing else clears the
  window's sides there and the characters and names smeared across them. Its names and headings slide in from and out
  to past the window's sides, not 4:3's, in as many frames as the game's, none drawn in a side for a frame as it is
  made, and its characters riding stars start and are taken away past them too, in their 120 frames
  (`widescreen_credits_slide`, `_offscreen` and `_rider`); a window parked out there is drawn fresh where it lands,
  not slid across the picture by the interpolation (`widescreen_lone_sprite`, which marks Treasure
  Divers' splashes and the results screen's rows too). On a Bowser Space, Bowser's board of
  events, which the game keeps just past 4:3's right edge while he talks, starts as much further right as a wide window
  reaches past it, so it slides in from past the window's edge (`widescreen_bowser_roulette_park_offscreen`, the slide
  ending where the game's does).
- **The survey.** `patches/survey.c`, `src/game/survey.cpp` and `tools/survey.js` let a plan send the game to any
  overlay (a board, a minigame, a menu) the way the game goes there, for the shader list and the plays
  (`docs/web.md`). Overlay indices are the decomp's (`lib/marioparty/src/overlays`).
- **Input.** RecompFrontend's default bindings. Keyboard: WASD the stick, Space A, Left Shift B, Q Z, R R, E L,
  Enter Start, the arrows the C buttons.
