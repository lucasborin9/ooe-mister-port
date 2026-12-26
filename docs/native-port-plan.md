# Order of Ecclesia native port: plan

Written 2026-12-24, after the first session: from the ROM to a package for the MiSTer. The evidence is in
`docs/decomp-notes.md`, the test method in `docs/room-test.md`. The port this one follows is PoR's (v0.9.0).

## Where it stands
| | |
|---|---|
| ROM map | 10,518 functions: main 3,820, ITCM 281, 86 overlays |
| SDK | NitroSDK 4.1 RP3, the closest of the three games to the layer's 4.2 (PoR 3.1, DoS 2.0) |
| Names | about 440 library functions; 112 entries patched to the layer in main and ITCM, 40 in overlay 39; none stubbed |
| PC (qemu) | title, film, new game, prologue, first room, pause menu, saving and loading; 494 of 497 rooms start and run, no crash or missing call |
| Speed (PC) | the heaviest rooms take the game's thread 9-10 ms at the median. PoR's worst took 10.9 there and 13.4 on the MiSTer |
| Package | setup, `play.sh`, `measure` and `tour quick` run to the end on a mock SD card, the driver emulated. Only the warp room dips there (58.2 in its lowest 5 s) |
| Touch | not needed in Shanoa's game; Albus's warp needs it |
| MiSTer | 60.0 fps in all thirteen tour places, the film, shop and bonus modes; first areas played by the user (2026-12-26) |

## What carried over from PoR
- The host, its MiSTer backend and the GPU renderers, unchanged but for two more columns in the frame log.
- The module's design: the ROM's own code, library entries patched to the layer, stand-ins for the BIOS and CP15, the 3D ports'
  redirection. The host-side speed work: the lighting, thread switches, clock, clipping, and the mixer on the second core.
- The tools: dsd, the naming scripts, the package, setup and launcher, `tools/check`.

## What is different
- **The engine is not PoR's build.** A newer compiler made it: none of PoR's patched game functions (streaming loop, loader wait,
  sprite and strip drawers) was found, so the port has no speed patch in the game's own code. By the PC's numbers it may not need one.
- **3D water.** 25 of the 36 rooms with over 800 polygons are in Kalidus Channel and Somnus Reef. The library's display-list
  wait there cost 11 ms a frame until it was patched.
- **No fog, affine background or mid-frame register change** was seen in any room.
- **A fault of the shared SDK layer,** found here and fixed in OoE's copy only: a thread switch inside `pc_arm7_tick` left it marked
  as running, and sound alarms stopped. DoS and PoR have it too, hidden so far.
- **The film** has the same maker's format (Actimagine VX) but its own wait, patched.

## Milestones to 1.0
"PC" is the armhf host under qemu, "MiSTer" the user's DE10-Nano.

| # | Milestone | Done when |
|---|---|---|
| M1 | Title and menus on the PC | **done** |
| M2 | First room and saving on the PC | **done**: a save made in a save room survives a restart |
| M3 | **On the MiSTer** | the setup finds the ROM, the menu starts the game, picture and sound are right on HDMI, a controller works, a save survives a restart. `run_ooe.sh measure` ends by itself with the voices free of sound gaps |
| M4 | **60 fps** | `tour full`: every place at 59.8 fps or more, its lowest 5 s at 59.0 or more, the game's thread at 14 ms or less at the median, no sound gaps, hangs or guard messages |
| M5 | **The film, the shop and the online menus** | the film at full speed on the MiSTer; the wireless and WFC menus come back with an error and never wait for good (PC first, then MiSTer) |
| M6 | **Bonus modes** | Albus (with the touch warp), Boss Rush, hard mode and the sound mode each start and play from the title's menu, with `OOE_UNLOCK=1` on the PC, then on the MiSTer |
| M7 | **15 kHz CRT** | the user plays a session with `PND_240P=1`: stable picture, no borders cut, 60 fps. Half done: the user plays on a 15 kHz CRT with the default 480 lines (2026-12-26); `PND_240P=1` not tried |
| M8 | **The whole game** | the user finishes it on their own save; every fault reported is fixed and replayed from its `.inputs` |
| R | **Release** | **0.9.0 on 2026-12-26.** 0.9.0 once M3 to M5 pass, 1.0.0 after M8. Release checks: no personal detail, no ROM byte, setup and `--off` on a mock SD card |

## Biggest risks
1. **The A9 is not qemu.** The speed above ranks rooms and promises nothing. If a place is slow, its profile comes back with the tour; with no
   counterpart in PoR, a game function would have to be found from that profile. *Watch:* the water rooms, warp rooms, Rusalka.
2. **Waits that only show on hardware or late in the game.** Two waits (OS_Init's, the display list's) and the film's cost time in this session, and
   only running found them. *Watch:* `Game code at ... waited` lines in the logs, frames at 5 ms steps.
3. **Speed in rooms not yet played.** The three rooms that missed 60 fps hold it since 0ba60cd (played tour, 2026-12-25: 60.0 fps in all eleven
   places). A tour that replays them holds it too (d2662c5). `tour full` has not run since.
4. **Structures of SDK 4.1 against 4.2.** WMStatus (0x7D0 bytes) was checked; OSThread, alarms and FS archives work in every run so far but were
   not all compared field by field. DoS's bugs came mostly from here.
5. **The online code** (DWC, WiFi, WM in overlay 39) comes back from every menu on the PC (docs/decomp-notes.md). Not yet on the MiSTer.
6. **Story states.** The room scan starts from a new game's data. Events and Dracula's normal start were not seen.

## Not tested
On the PC: the three area 19 rooms that need the bonus modes, and those modes beyond their first minute.
On the MiSTer: the game past its first areas, and `PND_240P=1`. (Shop, saving, film, bonus modes, French, online menus and a 20 min soak passed on 2026-12-26; nobody watched the modes.) (The fades: `measure` of 02418d5 went from 773 late frames to 11 and from 311 sound gaps to 2; the
start and the monastery played fluidly.)
