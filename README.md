# Order of Ecclesia for MiSTer (native ARM)

A work-in-progress port of *Castlevania: Order of Ecclesia* (USA) to the MiSTer DE10-Nano. The game's own ARM code runs
natively on the MiSTer's Cortex-A9 inside a host that stands in for the DS's hardware and system code (NitroSDK-PC),
and the Pinedra GPU core draws both screens. It runs at 60 fps. It is built the same way as
[Dawn of Sorrow](https://github.com/lucasborin9/dos-mister-port) and
[Portrait of Ruin](https://github.com/lucasborin9/por-mister-port) for MiSTer, and all three can be installed side by
side.

You need your own USA ROM dump (game code `YR9E`). No game data is included, and nothing extracted from the ROM is
ever committed.

**Status (2026-12-26, 0.9.0):** playable, but nobody has played it from start to finish on a MiSTer yet. Thirteen places
chosen for being heavy, four of them bosses, average 60 fps there. What's left for 1.0 is a full play-through and
fixing what players find.

## Installing and playing

1. Download `ooe-mister-port-<version>.zip` from the
   [releases](https://github.com/lucasborin9/ooe-mister-port/releases) and unzip it at the top of the MiSTer's SD
   card (`/media/fat`): it holds `ooe-native/` and `Scripts/ooe_setup.sh`. To build it yourself instead, see
   "Building" below.
2. Put your ROM in `/media/fat/ooe-native/` or `/media/fat/games/NDS/`, under any name.
3. In MiSTer's menu, open **Scripts** and run **ooe_setup**. It asks nothing. It:
   - finds your ROM, checks that it's the USA release (by its SHA-1), and copies it into `ooe-native` under the name
     the game uses;
   - puts **CV Order of Ecclesia** in the menu, under *Other*, and starts the launcher that plays it (now and at every
     boot).
4. Start **Other > CV Order of Ecclesia**. The first time, map the controller for it (A to R3). To use the right stick,
   also map **Stick 2** in the MiSTer main menu's *Define joystick buttons*: the core's own mapping screen doesn't
   ask for sticks. Load another core from the OSD to quit; your save is the `.sav` file next to the ROM.

On the first start the game asks for its language, English or French.

The display is chosen while playing (see Controls) and remembered. The few other settings are in `settings.txt`
(see Settings). Running **ooe_setup** again does no harm; `ooe_setup.sh --off` (over ssh) takes the game out of the
menu and the launcher out of the boot.

A game started from the menu leaves no files but your save. To report a problem, record a session: start the game with
`sh /media/fat/ooe-native/run_ooe.sh log` over ssh, or put `KEEP_LOGS=1` in `settings.txt` to record every session. Each
recorded session leaves its log, its buttons (`.inputs`) and the save as it was at the start (`.sav`) in
`ooe-native/logs/` (the last ten). Those three files let the run be replayed on a PC, so they make a complete bug report.

## Controls

The DS buttons are where you mapped them. The extra buttons a DS doesn't have control the screens:

| Button | Does |
| --- | --- |
| L3 | Shows or hides the small screen |
| R3 | Swaps which screen is big |
| R2 held | Shows the other screen in the big screen's place until you let go |
| L2 held | Touch: shows the touch screen big, the right stick moves a cursor and R2 touches |
| Right stick right / left | Next or previous border, then no border (integer 2×) |
| Right stick up / down | Full screen, or back to integer as it was, with its border |

Select, L and R belong to the game only. The last display style you chose is remembered for the next start
(`config/dos-border.txt`; delete it to go back to `settings.txt`, see Settings).

## What's new compared to the DS

- **Two screens on one:** picture-in-picture or stacked/side layouts, with screen swap and peek on buttons the DS
  doesn't have.
- **Display styles:** integer 2×, full screen, and integer with a border, switched in play with the right stick.
- **No touch screen needed:** Shanoa's game never asks for it. Only Albus's warp does, and L2 with the right stick
  stands in for the stylus.
- **Online and wireless menus** don't freeze: with nobody to connect to, they end with the game's own message or let
  you go back.

## Fixes and improvements made along the way

- **Speed:** the heaviest rooms went from 47–53 to 60 fps. The game's sprite and 3D-background drawing goes to the GPU
  by a shorter path, and waits inside the game's code no longer use up the CPU.
- **Fades** at doors and in the pause menu are drawn by the GPU. Drawn on the CPU, they stuttered.
- **The opening film's sound** crackled; it no longer does.
- **Thin lines between tiles** showed in the picture, most of all when it fills the screen.
- **Buttons stuck from the start:** a button held while the game started could stay down for the whole run.
- **New rooms:** their textures are prepared faster, which shortened the hitch at doors.
- Test modes that load any room, a tour that measures the frame rate, and one that plays the bonus modes and online
  menus by itself (see Testing).

## Known issues

- The game hasn't been played through on a MiSTer yet. Its first areas, the shop and the test rooms have been.
- Albus, Boss Rush, practice, hard and sound mode, and the game in French, ran on a MiSTer in automatic tests of about
  one or two minutes each, at 60 fps. Nobody has played them there yet.
- The Nintendo Wi-Fi Connection *setup* screens stutter (down to about 48 fps) with short gaps in the sound.
- Wireless and online play have nobody to connect to.
- A single late frame can still happen, for instance in warp rooms.

## Settings

Lines of `NAME=value` in `/media/fat/ooe-native/settings.txt` apply at every start; without the file, the defaults
below apply. For `run_ooe.sh` a value can also be set before the command, for example
`DOS_SCALE=border sh /media/fat/ooe-native/run_ooe.sh 1200`; it wins over the file. `DOS_SCALE` is only the first
start's display: after that, the one chosen with the right stick is used. The names start with `DOS_` because the
display code is shared with the Dawn of Sorrow port.

| Setting | Values |
| --- | --- |
| `DOS_SCREENS` | `pip` (default: the game's screen big, the other small in a corner), `stacked`, `side`, `top`, `bottom` |
| `DOS_PIP_CORNER` | the small screen's corner: `tr` (default), `tl`, `br`, `bl` |
| `DOS_PIP_MAIN` | which screen starts big: `bottom` (default) or `top` |
| `DOS_PIP_SIZE` | the small screen's width in percent (full screen only) |
| `DOS_SCALE` | `int` (default: 2×, every pixel the same size), `fill` (the whole picture, 2.5×), `border` (2× with the first border) |
| `DOS_BORDER` | a border PNG or a folder of them (default `borders/`) |
| `PND_240P=1` | 240 lines without interlace, for a 15 kHz CRT (tried on one, works well) |
| `KEEP_LOGS=1` | every session started from the menu leaves its files in `logs/` (default: none) |

For "full screen" stretched to a 16:9 TV, use the core's OSD: Video → Aspect ratio → Full screen.

**Borders:** every PNG in `borders/` is a border, taken in name order (up to 8). Each is 640 × 480, with a
transparent window at x 64–575, y 48–431 where the game shows. Five come with the package: handheld-style frames in
black, blue, lime, red and white.

## Testing over ssh

`run_ooe.sh` loads the core itself and plays without the menu. None of the tests below touch your save.

| Command | What it does |
| --- | --- |
| `sh /media/fat/ooe-native/run_ooe.sh [seconds]` | Plays your own save (default 180 seconds). |
| `run_ooe.sh log` | Starts the game as the menu does, with no time limit, and keeps this session's files in `logs/`. |
| `run_ooe.sh measure` | Plays by itself from a new game into the first rooms (about 3 minutes) and measures where the time goes. |
| `run_ooe.sh tour` | Plays thirteen places, a minute each (about 16 minutes), and lists the frame rate of each. `tour soak <area>:<sector>:<room>` stays 20 minutes in one. |
| `run_ooe.sh play` | You play the tour's places, a minute each; from then on the tour replays your buttons. |
| `run_ooe.sh modes [name ...]` | Plays the shop, the opening film, the bonus modes, French and the online menus by itself (about 26 minutes), and checks that each got where it does on a PC. |
| `run_ooe.sh shop [minutes]` | You play in Wygol with the shop open and 99,999 gold. |
| `run_ooe.sh replay ooe-<time> [from] [to]` | Plays one of your runs again (next to the script or in `logs/`) from its `.inputs` and `.sav`. |

Leave the controller and MiSTer's menu alone during `measure`, `tour`, `modes` and `replay`. These runs write their log,
and the frame times and buttons where they apply, as `ooe-<time>.*` next to the script.

## Building

In WSL with Docker: `bash scripts/docker/package_ooe_native.sh` builds `dist/ooe-native` and `dist/Scripts/ooe_setup.sh`,
and `bash tools/make_release.sh` zips them. The build container comes from `scripts/docker/setup_build_container.sh`, and
the sources are expected in `~/ooe-mister/src`:

- `nitrosdk-pc`: NitroSDK-PC at commit `2b9e51f`, with `patches/nitrosdk-pc-ooe.patch` applied;
- `ntrtwl-NitroSDK`: ntrtwl's NitroSDK decompilation at `1302d79`;
- `pinedra`: the Pinedra SDK 0.5.83 release, in `sdk/pinedra-sdk-0.5.83`;
- `SDL3-src`: SDL 3, built into `armhf-prefix` by `scripts/docker/build_sdl3_armhf.sh`.

To copy a build to the MiSTer:
```
scp -r dist/ooe-native root@<mister-ip>:/media/fat/
scp dist/Scripts/ooe_setup.sh root@<mister-ip>:/media/fat/Scripts/
```

## Repository

- `docs/`: the plan (`native-port-plan.md`), the working notes (`decomp-notes.md`), the game's addresses and rooms
  (`ooe-facts.md`) and the test method (`room-test.md`).
- `port/`: our native code: the Pinedra 2D and 3D renderers (`gl2d`, `gl3d`), the MiSTer presenter, sound and input
  (`mister`), the host-side hooks (`nsp_mister`) and the game module (`ooe_module`).
- `patches/`: our patch to NitroSDK-PC.
- `mister/native/`: the setup script, the start scripts (`play.sh` from the menu, `run_ooe.sh` for tests) and the
  borders.
- `decomp/config/`: the dsd decompilation config (addresses and names only).
- `scripts/`, `tools/`: WSL/Docker build scripts, packaging, profiling and test tools.

## Credits

- NitroSDK-PC by Alex Drum; Pinedra GPU by catallo; ds-decomp (dsd) by AetiasHax.
- ntrtwl's NitroSDK and NitroSystem decompilations, used for headers and as the naming reference.
- DSVEdit by LagoLunatic, for the game's room data and memory locations.
- SDL 3.
- MiSTer native approach based on kimchiman52/3s-mister-arm and gibletto's Pinedra ports.

*Castlevania* and *Order of Ecclesia* are Konami's. This is an unofficial fan project, not connected with Konami or
Nintendo.
