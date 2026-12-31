# Mario Party: Recompiled

> **Made with AI.** Almost all of the code, documentation and tests in this repo were written by AI agents
> (Claude), directed and play-tested by a person. None of it is offered to the upstream projects it builds on, which
> don't take AI-written code.

A native PC port of the N64 *Mario Party* (USA), made by static recompilation
([N64Recomp](https://github.com/N64Recomp/N64Recomp) + [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) +
[RT64](https://github.com/rt64/rt64), with [RecompFrontend](https://github.com/N64Recomp/RecompFrontend)'s launcher
and menus): the game's own MIPS code translated to C and run natively, with RT64 drawing it. The symbols come from the
[mariopartyrd/marioparty](https://github.com/mariopartyrd/marioparty) decompilation. It is not an emulator.

The repo holds no ROM, no asset from the game and no data extracted from it: you supply your own ROM, and nothing in
git or CI is made from one except the symbol names and addresses in `syms/`.

**Status:** plays its boards and minigames in widescreen (RT64's Aspect Ratio Expand, with each board's view and
background taken to the window's edges and the players' panels to its corners), interpolated to the display's rate. The game's process scheduler, which
switches between dozens of small processes with its own setjmp and longjmp, runs each process on a thread of its own,
one at a time, on the desktop and in a browser alike ([docs/processes.md](docs/processes.md)), from the code the
Mario Party recomps share ([mario-party-engine](https://github.com/n64hub/mario-party-engine)). The game also plays
in a browser, built from your ROM as a web page with a prebuilt shader list ([docs/web.md](docs/web.md)).

## The ROM

*Mario Party* (USA), as a big-endian `.z64` of 32 MiB with SHA-1 `1159bd56730094bfc71be30113e1cfc8bacf34f3`. Other
regions are not supported.

## Getting it

Releases for Windows (a zip: unzip it and run `MarioPartyRecompiled.exe` from that folder) and Linux on x86-64 (a
`.tar.gz`: extract it and run `MarioPartyRecompiled` in that folder) are on the
[Releases page](https://github.com/n64hub/mario-party-recomp/releases), without the ROM: pick yours with Load ROM.
The Linux build needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12 or later), a Vulkan driver, and GTK 3 and FreeType,
which desktop distributions have; it brings its own SDL2. Or build it as below.

## Building

You need that ROM at `roms/marioparty.us.z64`. On Windows: LLVM's clang-cl, CMake 3.31 and Ninja, and a clang with a
MIPS backend plus ld.lld for `patches/`. On Linux: `clang lld libsdl2-dev libgtk-3-dev libfreetype-dev`, CMake 3.31
and Ninja.

From the repo's root in a bash shell:

```sh
git -c core.longpaths=true submodule update --init --recursive   # paths past Windows' 260 characters
bash tools/recompile.sh -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl   # the game's code as C
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl \
      -DPATCHES_C_COMPILER=<MIPS clang> -DPATCHES_LD=<ld.lld>
ninja -C build MarioPartyRecompiled
```

With [ccache](https://ccache.dev) on `PATH` every compile goes through it, so a new build dir or another checkout
of the same code compiles only what changed since the last build on that computer (CMakeLists.txt says how).

`tools/recompile.sh` builds N64Recomp from the submodule the first time, then translates the game. Run
`build/MarioPartyRecompiled.exe` from the repo's root, pick the ROM with Load ROM, then Start Game.

The symbols in `syms/` are made from the decomp's own build of the game (`tools/build_decomp.sh`, which needs the ROM
and Docker, then `tools/gen_syms.sh`). They only change when `lib/marioparty` moves.

A release is built by `tools/release.sh`: `windows` (Git Bash) and `linux` (Linux with Docker) build and pack its two
archives into `out/` from the same commit of `main`, `boot windows` and `boot linux` boot each from a new folder, as a
player first runs it, and `publish` publishes them as the GitHub release `v<version_string>` (`src/main/main.cpp`)
with `releases/v<version>.md` as its notes, `--prerelease` marking it a prerelease (the script's header says more).

The save is checked by machine on the Linux build, with N64Recomp-browser's `tools/remote_frame_dump.sh <build>
MarioPartyRecompiled marioparty.n64.us.1.0 <rom> tools/save_plan.txt <out> --saves tools/load_plan.txt`:
`tools/save_plan.txt` sets the sound to Mono in the Option House, which the game saves as the house is left, then the
program is restarted in the same folder with `saves/` and its file behind symlinks, and `tools/load_plan.txt` finds
the setting read back at boot, the file untouched on the way into the village, and Stereo saved again through the links.

## Controls

A gamepad, or the keyboard. The defaults, each of which can be changed in the menu (Esc, or Back on a pad), on Controls:

| N64           | Gamepad (Xbox names)               | Keyboard     |
|---------------|------------------------------------|--------------|
| Control Stick | Left stick                         | W A S D      |
| A             | A                                  | Space        |
| B             | B                                  | Left Shift   |
| Z             | Left trigger                       | Q            |
| L             | Left bumper                        | E            |
| R             | Right trigger                      | R            |
| Start         | Start                              | Enter        |
| C Up          | Right stick up, or its click       | Up arrow     |
| C Down        | Right stick down                   | Down arrow   |
| C Left        | Right stick left, or Y             | Left arrow   |
| C Right       | Right stick right, or X            | Right arrow  |
| D-pad         | D-pad                              | I J K L      |
| Fast-Forward  | Right bumper                       | Tab          |
| Rewind        | Left stick, pressed                | Backspace    |
| Save State    | none                               | F5           |
| Load State    | none                               | F7           |

Fast-Forward, no button of the N64's, plays the game three times as fast for as long as it is held, its music and sounds
at their normal speed: for the computer players' turns, or an event seen many times. Any player can hold it. It does
nothing in online play. Three options on the General tab change it: Fast-Forward Speed, 2x to 5x, Fast-Forward Volume,
how loud it is meanwhile (0% is silent), and Fast-Forward Button, whose Toggle turns it on at one press and off at the
next.

Rewind, Save State and Load State work once Rewind and Save States is turned on (General tab; off by default, and it
takes effect the next time the game starts). Hold Rewind to go back through the last minutes. Save State keeps one
moment, which Load State returns to until the game closes. The game's save file goes back with them. Online play has
none of this, nor has the browser version.

A settings file saved before Fast-Forward came keeps its bindings, where B is the pad's X and C Right its B: Reset to
defaults, on Controls, changes them to these.

The minigames that spin the stick take WASD pressed round in turn (W, A, S, D, about ten keys a second): that turned
Pedal Power's pedal about 2.2 times a second, near the 70 turns in 30 seconds it asks for. A gamepad's stick is easier.

Up to four people play four players, each with a pad of their own or the keyboard: each pad plays a player of its own
with no setup, in the order the pads were plugged in, and the keyboard plays player 1 beside the first pad. To choose
who plays which, open the menu (Esc), and on Controls press Assign players, then a button on each player's pad (or a
key) in the players' order, and Confirm; after, the keyboard stays player 1's unless a player was given it. As on a
console, a player without a pad is the computer's, and who else the computer plays is the game's own setting.

## Online play (experimental)

Two to four people play together over the internet, each on their own computer. It is new and has been played by few
people so far: when something goes wrong in it, please open an
[issue](https://github.com/n64hub/mario-party-recomp/issues).

- Choose **Online Play** on the start menu or, in Mushroom Village, **Play Online** in the Warp Pipe's list.
- One player hosts with a room code and sends it to the others, who join with it. The match starts from the room when
  everyone is ready. Most home routers need no setup. Two strict ones may not reach each other: the game then says so,
  and the host can forward a port on theirs and be joined by address.
- Everyone needs the same version of the game and the same mods; the room says what differs. Windows and Linux players
  can play together. Settings may differ. The few that change the game itself (Board Movement, Map Scrolling,
  Character Models, Message Box Text and 2D Backgrounds) are the host's for everyone while the match lasts, and your
  own again after it. Window, graphics, frame rate and sound are each player's own.
- A press takes effect once it has reached everyone, so the delay grows with the distance between you. The game keeps
  it as short as the connection allows. A wired connection helps.
- Everyone plays on a copy of the host's save. No one's own save changes.
- The players' computers connect straight to each other, so the others in your room can see your internet address: your
  home's (IPv4) and, where your provider has it, your computer's own (IPv6). Play with people you trust, and give the
  code only to them.

## Options

The menu (Esc) holds the settings, and its General tab ends with two for the boards, the same in each of the Mario
Party recomps. Each is Original by default, which plays as the console does:

- **Board Movement**, Fast: the players walk from space to space in half the time, as Mario Party 3's own Fast walking
  speed does, whatever the walking speed in a game's pause menu says.
- **Map Scrolling**, Fast: the view moves twice as fast when you look around a board's map.

After them comes **Character Models**, High Detail by default: each character is drawn with their high detail model
in every scene, where most minigames and some screens draw a lighter one (all but Grab Bag, which needs the lighter
one). Original draws the one each scene picks. A change takes effect from the next minigame or screen.

Then **Message Box Text**, Original by default, which draws a message box's text tilted with the box as it swings open
and shut, as on the console. Hide During Animation shows the text once the box is fully open and hides it as the box
starts to close.

Its Graphics tab ends with **Texture Filtering**, Nearest by default: every texture drawn sharp, its pixels square,
3D models' too. Original draws each as the console does: most sprites and backgrounds sharp, but some of them, and
most 3D models, smoothed.

## Mods

The desktop build loads N64Recomp mods (`.nrm`) made for it (`game_id = "marioparty"`): in the launcher, before Start
Game, open Mods and press Install Mods, or drop the file onto the window, or put it in the `mods` folder
(`%LOCALAPPDATA%\MarioPartyRecompiled\mods` on Windows, `~/.config/MarioPartyRecompiled/mods` on Linux;
started by RecompLauncher or Quiver Launcher, `recompdata/mods` in the game's own folder), and turn it on
in the Mods list. The page in a browser loads no mods. How to make one, and what a mod can change: [mario-party-engine's
docs/mods.md](https://github.com/n64hub/mario-party-engine/blob/main/docs/mods.md).

## Thanks

Thanks to [clintosfan](https://github.com/clintosfan) for testing it and reporting what they found, from minigames and
boards cut off at 4:3 in a wide window to seams across textures and characters that jittered between the game's frames.

Online play is built from [drwienerful](https://github.com/drwienerful)'s netplay for Mario Party 3.
[emmabyte](https://github.com/emmabyte) proposed online play for Mario Party, built its first version and wrote parts
of the engine it runs on.

## License

GPL-3.0 (`LICENSE`), as the recompilations it follows. The decomp in `lib/marioparty` is its own project.
