# Order of Ecclesia: decomp notes

Findings from mapping the ROM (USA, YR9E rev 0, SHA-1 `f9ebf006…fd7b`). The figures come from the user's own ROM. No
ROM data is kept here.

## Map (dsd 0.12.1, `tools/decomp/setup_decomp.sh`, 2026-12-24)
| | OoE | PoR | DoS |
|---|---|---|---|
| ARM9 binary | at 0x02000000, entry 0x02000800, uncompressed | 1,008,064 bytes | 788,288 bytes |
| Module params (build_info) | 0x02000BA0 | 0x02000B5C | 0x02000B00 |
| BSS | 0x020F6B40 – 0x021DD280 | 0x020F61C0 – 0x021CDF60 | 0x020C0740 – 0x0219E3E0 |
| ITCM / DTCM | 29,292 / 4,192 bytes, **DTCM at 0x027E0000** | 25,600 / 5,600, 0x027C0000 | 25,536 / 128, 0x027C0000 |
| Overlays | 86, none compressed; ov000 at 0x021DD280 | 119 | 39 |
| Functions | 10,518: main 3,820, ITCM 281, overlays 6,417 | 11,883 | 5,759 |

`delink` and `lcf` pass. dsd's workspace is `~/ooe-mister/decomp` in WSL (on the Windows drive it takes a minute, there
10 s); only its `config` is copied here.

## SDK versions
- **NitroSDK 4.1, Release Plus 3**: the header word is `0x04017533` (major 4, minor 1, relstep 30003). PoR is 3.1, DoS
  2.0. NitroSDK-PC's layer and ntrtwl's sources are 4.2, so OoE is the closest of the three games to the layer.
- **Strings in main:** `[SDK+NINTENDO:DWC2.2.30000.070824.2002_DWC_2_2]`, `[SDK+NINTENDO:WiFi2.1.30003.0709200229]`,
  `[SDK+UBIQUITOUS:CPS]`, `[SDK+UBIQUITOUS:SSL]`, `[SDK+NINTENDO:BACKUP]`, `[SDK+Actimagine:VX]`. One movie, `mv/vamp.vx`.

## Naming (`tools/decomp/name_ooe.sh`, step 3)
440 library functions named, everything a hand-read or a compared match; dsd's `delink` and `lcf` still pass.

| Source | Names | How |
|---|---|---|
| Read by hand (`libnames_manual_ooe.txt`, evidence beside each) | 176 | registers, constants, callers, WM_APIIDs |
| PoR | 198 | 144 exact, 6 near, 46 by calls from matched code, 2 by order |
| DoS | 15 | 1 exact, 2 near, 12 by calls |
| pokediamond (SDK 3.2) | 51 | 19 exact, 32 from its assembly |

- **Used by the port:** 150 functions are patched to the layer, 110 in main and ITCM, 40 in overlay 39. The gaps against
  PoR's list were closed one at a time. `tools/ooe_module/privcheck.py` finds no reachable CP15 instruction, BIOS call or
  swp left unpatched (only crt0's three semihosting calls, which the module replaces).
- **Matches under 5 instructions are not taken**: several were wrong (0x02006A68 is OS_GetConsoleType, not
  OS_ReadMessage). Those functions are named by hand.
- **WM is in overlay 39** (0x022B73A0), at the same address as boss overlays. Its patches go in when that overlay is
  loaded. All 26 command functions were proved by the WM_APIID each sends. WMStatus is 0x7D0 bytes.
- **Library order in main:** SDK 0x02000DDC – 0x02024900, the game to 0x0208D700, then NNS, touch, WiFi and DWC.

### Ports reached from a base in another register
The literal redirect misses these (`portscan.py`): 0x02003214 (VRAMCNT_E), 0x020033C0 (VRAMCNT_A), 0x020277E0
(SWAP_BUFFERS). `RedirectBases` in `ooe_boot.c` moves their base after checking the word it replaces.

### PoR's patched game functions: all missing
OoE's engine was built by a newer Metrowerks compiler, so nothing matches as text, and the similarity search
(`findlike.py`) finds nothing alike either.

| PoR's patch | In OoE |
|---|---|
| Voice streaming loop and pass | missing |
| Loader's VCOUNT spin | missing; no game function reads VCOUNT, so it probably isn't there |
| Sprite quad drawer | missing; candidates write the 3D colour port: 0x02025A24, 0x02025E34, 0x02026754 |
| Strip drawer | missing; largest candidate 0x02029A64 (673 instructions) |
| Touch sampler, emblem loader | missing |

To be found by profile if the speed asks for it. PoR's game-code patches are out of the module.

## First boot on the PC (step 4)
The title, movie, menus, a new game, the first room, the pause menu and saving work, on the fixed clock; boot, logos and
movie also on the real one. Faults, in the order found:

1. **"Data loading failed" at the start:** 0x0200F3EC had been named CARD_GetBackupTotalSize. It gives the chip's *type*
   (the game compares its low byte with 1, 2, 3). The chip is a 64 Kbit EEPROM (type 0xD01, 8 KB). The layer now has
   CARD_GetCurrentBackupType.
2. **Black for good on the real clock:** OS_Init ends in a spin until VCOUNT is exactly 0 (0x02006FE4). The host stops a
   spin only every 5 ms and kept missing that line. It is now a real wait (`ooe_wait_vcount0`). The fixed clock never
   showed it: **try both clocks** (`REAL=1` for `swrun.sh`).
3. **The movie stood still:** when its sound buffer is full, the decoder (overlay 23, 0x02224204) spins until a sound alarm
   has counted a block. Its branch now waits for an interrupt (`ooe_movie_wait`).
4. **The movie stopped after 30 frames, a fault of the shared SDK layer:** `pc_arm7_tick`, run by the idle thread, sent a
   word that let interrupts in; that woke the main thread and switched to it, with the tick's "in progress" flag still
   set. The main thread waited for a sound alarm, which only a tick sends. Interrupts now stay masked in the tick. DoS and
   PoR have the same fault, hidden because their main thread always sleeps soon.

`tools/decomp/spinscan.py` lists every loop that only reads memory. The others are DMA waits (the host finishes the
transfer at once, but a flag cleared by its interrupt can wait 5 ms: step 7), list searches, or wireless and sleep waits that interrupts end.

- **Save files:** three, of 0x690 bytes at 0x1E8 + n * 0x690. The file in use is the byte at 0x021007D4.
- **Test room** (`OOE_TEST_ROOM`): file 0 is a new game's data from the game's own setup (0x020AC3E4), so every boss is alive.
- **Rooms:** 497 in 46 sectors (`tools/ooe_rooms.py`). The sector lists are in overlay 19, most room headers in overlay 22.

## Touch (step 6)
**Shanoa's game never needs the touch screen.** Everything that reads it goes through one block at 0x02101124 (held, just
touched, x, y), filled each frame by 0x020282E0 (called from `main`). Its readers:

| Function | What | Needed? |
|---|---|---|
| ov020 0x02201E28, 0x022040AC | title menus, name entry | no: played through with the pad (START goes to OK) |
| 0x02045370, 0x02045A58, 0x02044810, ov022 0x0223BDD8 | pause and world map, map markers | the pad's buttons are read beside it (not each tried) |
| 0x0208259C, 0x020829DC | two of Shanoa's summons (they use the EXP of Fidelis Alate and Noctua): held touch picks their target | no: without a touch they find a target themselves |
| ov019 0x0221CFF0, 0x0221CE7C | a pointer that follows the stylus and draws the village cats: the catnip of Arma Felix | no, a toy |
| 0x020475B8 (only when the character is 4) | **Albus's warp** to the touched place | yes, in Albus mode: PoR's touch mode (L2, right stick, R2) |
| 0x020372D8 | a room picker on the map (B lists the areas, a touch warps); seems a debug screen | not reached in play |

Found by reading the code. In play only the title and name entry were tried.

## Room test and scan (step 7)
- **The test room has to install what the title screen does.** A room started from the game's own new-file setup had no
  button map (0x0210068C, seven halfwords), so nothing but walking worked: no jump, no attack. The module now writes the
  title screen's defaults and the two option bytes after it. The glyph slots are emptied while the room loads, so they are
  written each vblank once in game. Maximum HP is held at 999: Death and Rusalka take over 128 at once.
- **Glyphs for the storm:** 43 (0x2B, the most draws) and 28 (0x1C, the most polygons) of 32 arm glyphs tried in 4:0:3.
- **The scan** (`tools/check/scan.sh`, 5 min; numbers in `tools/ooe_rooms.txt`): 497 rooms, 330 frames each. 494 play. The
  other three (19:0:0, 19:5:0, 19:5:1) stop with OS_Terminate: they belong to the bonus modes and need the state that their
  menus set up. No crash, hang or unimplemented call.

| Measure (frames 150-269) | Average | Top |
|---|---|---|
| Polygons a frame | 527 | 1083 in 7:0:21, 1060 in 6:0:15; 36 rooms over 800: 11 with a warp or save point, the other 25 all in areas 6 and 7 (Kalidus Channel, 3D water) |
| Texture uploads | 1.3 | 4.0 (65 k texels) in 18:0:19, Arthroverta; 2.9-3.1 in warp rooms |
| Enemies | | 24 in 4:0:4 (15 screens wide), 19 in 17:0:10 |
| Things alive | | 58 in 0:10:2 |
| Sound channels, most at once | 12 | 15 |
| Fog, affine backgrounds, registers changed mid-frame, screens drawn in software | none | seen in no room, so the tour has no place for R5 and R7 |

- **The one slow place:** Kalidus Channel (6:0:1 to 6:0:3) took the game's thread 20.6 ms on the PC, 48 fps. 60 % was
  NNS_G3dGeWaitSendDL, which spins until the interrupt at the end of a display list's DMA. The host gave it that interrupt
  only when its 5 ms timer stopped the spin. The module now takes the interrupt at once (`ooe_g3d_wait_send_dl`): 9.8 ms,
  60 fps. PC only, on Pinedra's emulated driver.
- **Bosses** that fight in the test room: Blackmore, Wallman, Death, Eligor, Rusalka, Giant Skeleton, Jiang Shi, Goliath, Albus,
  Gravedorcus, Maneater and Arthroverta set the boss flag; of these Eligor, Rusalka, Death and Maneater were watched. Dracula and
  Brachyura come only in Boss Rush mode (character 16). Barlowe is in 2:0:6 and
  needs event flag 26: `OOE_TEST_ROOM=2:0:6:60:150:0:0:43:28::1:2:25:26`.
- **Doors:** from 0:0:5, holding right goes through nine squares of the map in 25 s.
- **Gate:** with several runs at once the host's 5 ms limit stopped code that only computed, and the sound differed between
  runs. The checks use NITROSDK_PC_SPIN_GIVE_UP=500.
- **Soak:** 6:0:2, 17:0:7 and 5:0:2 ran a minute each in 11 runs at 60 fps with no hang, paced on the fixed clock as the
  MiSTer's scripts run. **On the real clock a busy PC stops for good** at a room's opening fade: that picture is drawn in
  software (110 ms under qemu), six frames fall behind, the next one starts, and the game's code never runs. The fixed
  clock can't do that, so nothing ships with the real one.
- **Fades, solved after the first MiSTer run:** the game's fade (0x0202732C) sets the master brightness, then BLDCNT's fade for the
  sprites and right after it for the backdrop alone, which stays. The GPU path took that for a fade of some layers and gave the screen
  to the software renderer: on the MiSTer 754 of the 773 late frames of `measure`, 40 ms each, and the sound gaps with them. Now the
  clear colour takes the backdrop's fade (`BackdropFade`, `port/gl2d`). Recorded frames through `gpuframe` (`DOS_HASH=1`): 1040 screens
  of play unchanged, only the former software ones differ, by rounding. On the PC's emulated driver the opening went from 244 late
  frames to 3. Fades of single layers still go to software; `DOS_GPU_WHY=1` logs the registers of such screens (none seen). Without a
  second target, semi-transparent sprites are now drawn opaque, as on the DS. The gate's picture sum also holds texture places, so it
  differs from older builds in play too: new baseline.
- **First tour on the MiSTer (62b27fa):** nine places of twelve at 59.5 fps or more. Too slow by the game's own thread: warp 8:2:4 (47 fps,
  19.3 ms), water 6:0:2 (53 fps, 17.5 ms), 3d 6:0:15 (53 fps, 16.8 ms).
- **What the game's thread did there besides 3D** (counts a frame on the fixed clock, so they hold for the MiSTer; ms are estimates from
  the MiSTer's profiles, not measured):
  - *Divisions and roots.* Some 3,400 to 3,800 register accesses a frame in the warp room and the water, 1,450 in 6:0:15, came from FX_Div,
    FX_DivFx64c, FX_Sqrt and VEC_Mag reaching the DS's divider, each one a trip to the host that brought clock, LCD, timers, DMA and VRAM
    up to date. They are the module's C now (`port/ooe_module/ooe_speed.c`), to the bit as the divider gives them (6 million values
    compared) and with the DS's clock moved on as before. The operands must still be left in the divider's registers: without that the
    picture of 6:0:2 changes. Which code counts on them was not looked for.
  - *Quads.* The background's 16 x 16 tile (0x020346E8, 309 a frame in 6:0:2, 483 in 8:2:4, 848 in 6:0:15) and the sprite's part
    (0x02029808, 110 to 160) stored 18 and 22 words one by one to the 3D ports. They hand whole commands over now.
  - Together, before and after: full updates of the DS's clock and LCD a frame 4,802 → 304 (6:0:2), 5,138 → 308 (8:2:4), 2,809 → 299 (6:0:15);
    trips through a port's stub 13,737 → 3,127, 19,943 → 5,245, 24,182 → 4,010. The game thread's median on the emulated driver, both
    builds side by side: 7.9 → 5.0 ms, 9.2 → 5.5, 8.7 → 5.6. qemu makes just such calls dear, so expect less than that share on the A9.
  - `OOE_NATIVE=0` leaves the divisions to the game's code. Both speed branches had a C version of the two quads; the one in
    `gx_ports.c` (`TakeQuad`, `DOS_GX_FAST` bit 8) was kept.
  - *Updates between two events* (`pc_lcd_update`): nothing but the clock moves until the next line, HBlank, timer or VCOUNT step, so the
    update only adds its 30 ns. `NITROSDK_PC_QUIET_UPDATES=0` turns it off. The game leaves GXSTAT's FIFO interrupt chosen for good, so that
    can't be a reason for the full update: a first version made it one and never took the short way.
  - *Smaller:* DC_FlushRange clears the instruction cache only for overlays (25 system calls a frame went for data), `pc_fiber_switch` no longer
    looks through 64 fibers for finished ones on each of its 523 switches a frame, and the host's spin watch, which wakes 1000 times a
    second, runs on the second core (`DOS_WATCH_CORE=0` puts it back).
- **The game reads its own stack before writing it:** overlay 22 draws a strip (call at 0x0226BEB8 to 0x02052270) whose first two texture
  coordinates it never sets. They are what earlier calls left on the stack, so any change to a function called before changes that
  picture: in 6:0:15 from frame 605 on the gate says DIFFERS for the tile's quad. With the two set to zero in both builds the
  pictures are the same in all 1,969 frames. Take a new baseline for 6:0:15.
- **A late frame about every 64 in the tour** isn't the test room's log line, which comes each 1.0 s: these come each 1.07 s of real time, in
  `measure` too, where the time to spare hides them. Something outside the game takes the first core for 10 to 20 ms; what, is not
  known. The game's thread now runs at nice -10 (`DOS_GAME_NICE=0` as before). Whether that is enough only the MiSTer can say.

## The package (step 8)
- `launcher.txt` still named PoR's shortcut, so the menu entry would have started nothing. Found by reading it, not by a test:
  the container can't check what MiSTer's main program does with the shortcut.
- **False hangs under the profiler:** the watchdog counted ten `sleep(1)` as 10 s, but the profiler's signal ends a sleep early. During one
  slow software picture it ended healthy runs: 11 of 36 starts under qemu, and `measure` at frame 6402. It now goes by the clock:
  0 of 60, and real stops are still caught. PoR's and DoS's `nsp_mister.c` have the same code.
- **Tested on a mock SD card in the container** (the package's own scripts, the ARM programs under qemu, Pinedra's driver
  emulated): the setup finds, checks and copies the ROM and can run twice, `play.sh`, `measure`, `tour quick`.

## Online menus, bonus modes, shop, French (PC, `tools/check/menu_run.sh`)
Twenty recorded button runs (`tools/check/menus/`, listed in `menus.txt`, made with `drive.py`) go through all of them. On the PC
every entry opens and comes back, and the modes play. The network is `port/nsp_mister/net_stub.c`, always offline.
- **Two faults in the Wi-Fi setup utility** (overlay 21), both in the layer's `wm_nitro.c`, which came from PoR and DoS:
  after "no access point" the utility ends the wireless and loops until WM_GetAllowedChannel gives 0x8000 (0x0227B144), the SDK's
  answer when WM is not started; the layer always gave the channels, so it waited for good on a white screen. And a search's answer
  still came after WM_End, into a callback whose memory was freed: a crash. The layer now knows whether WM is started, and
  WM_End drops the answers still pending.
- **The shop on the MiSTer** (`run_ooe.sh shop`, `fe09d4b`, 4.6 min, 2026-12-26): the user found every function working; 60 fps but for MiSTer's menu
  being opened, no sound gap after it.
- **By itself on the MiSTer:** `run_ooe.sh modes` plays all of these and the opening film (`tools/check/modes.txt`), making the saves it needs.
  A run passes if the game loads the same overlays in the same order as on the PC, ends by itself and logs no fault. That shows the way through
  the menus, not the picture or the sound. On mock SD cards all 21 pass and a wrong recording fails (`tools/check/mock_run.sh`).
- **On the MiSTer** (`aee3a79`, 2026-12-26, nobody watching): 21 of 21 as on the PC, no fault logged. Shop, load, bonus modes, French, Barlowe and
  the online modes 59.8 to 60.0 fps. Only the Wi-Fi setup utility (drawn on the CPU) dips: 57.4 to 59.6 on average, 47.8 in its lowest 5 s, up to 49
  sound gaps. Left so: a settings menu that can't lead anywhere here.
- **Soak** (`tour soak 6:0:15`, same build): 20 min in the heaviest 3D room, 71,700 frames, none late, no sound gap.
- **The game's own ways, not faults:** a Wi-Fi race or shop that finds no access point (error 50099) starts the game again from its
  logos; AOSS searches until B, which can take up to 8 s to act; wireless searches last until B.
- **Drawn on the CPU:** only the Wi-Fi setup utility, "fade of some layers" (BLDCNT brightens some layers to white, not the
  backdrop): 8 to 20 frames at each change of page, and all the time that the "searching" or "testing" window is open.

## The 3D commands' way in (speed, 2026-12-25; proven on the PC, not yet timed on the MiSTer)
- **Counts a frame** (frames 600-1200, storm): 19,290 commands in 6:0:15, 12,839 in 8:2:4, 9,165 in 6:0:2; nearly all are single stores to the
  ports, each through a general stub. Two functions make most of them: `func_020346e8` (a 16 by 16 tile of a 3D background, 18 stores,
  830 calls in 6:0:15) and `func_02029808` (a sprite's part, 22 stores, 140 calls). They are PoR's strip drawer and sprite quad.
- **What changed:** both functions are one host call each (`TakeQuad` in `gx_ports.c`, only if the sum of their code is the known one); other
  plain stores have a short stub that saves only what a call may change, where the flags aren't needed after it; the frequent commands
  have functions of their own instead of `Execute`; a polygon inside the view is projected with NEON; BEGIN_VTXS no longer has a NORMAL lit
  that a COLOR then replaces. `DOS_GX_FAST` switches them (sum of 1, 2, 4, 8; 0 for none).
- **The game reads what it never wrote:** the strip drawer `func_02052270` sends its first two texture coordinates from its caller's stack,
  unset. They hold what the host left there, so **the gate's picture in 6:0:15 differs between any two builds** whose code differs
  in stack use. Shown by painting the stack: the paint came out as the coordinates. The checks set
  `DOS_GX_UNSET_ZERO=1`, which makes the two 0 (`Unset` in `gx_ports.c`). With it the merged build equals 02418d5 in 6:0:15 and 8:2:4,
  picture and sound, 2,399 frames each.
- **The profile's large unnamed libc symbol** (0x17766) is `__libc_do_syscall`, where a sleep returns. Most fits the spin watch
  (`preempt.c`), which wakes each millisecond on the profiler's own tick: its share is far more than its cost. `OnSignal`'s first
  instruction is overcounted the same way.

## The first played tour (0ba60cd, 2026-12-25, MiSTer)
| Place | fps, tour of 62b27fa | fps, played | lowest 5 s | game thread, before → now (median) |
|---|---|---|---|---|
| warp 8:2:4 | 47 | 60.0 | 59.9 | 19.3 → 9.3 ms |
| water 6:0:2 | 53 | 60.0 | 60.0 | 17.5 → 8.9 ms |
| 3d 6:0:15 | 53 | 60.0 | 59.9 | 16.8 → 9.3 ms |

All eleven places: 60.0 fps, lowest 5 s 59.8 or more, no sound gaps; the summary counts 2 late frames (35 and 25 ms), both at doors.
The late frame about every 64 frames is gone (the game's thread at nice -10). Buttons differ from the scripted tour's, so this is not a
like-for-like comparison.
- **A button stuck for a whole run** (RIGHT in water, B in warp): SDL opened the real pad beside ours and read once what was held on it.
  MiSTer's main program keeps that pad to itself, so its release never came. `InputOpen` (mister_present.c) now has SDL ignore every
  pad but ours. In ordinary play too, a button held while the game started stayed down. PoR's and DoS's native packages have the same code.
- **The late frames at doors:** a new screen's textures all come in one frame (29 of 128 x 128 at the worst: 33 ms of drawing, 20 of it CPU).
  `Decode` (gpu3d_gl.c) worked out format and slot for each texel; now one loop per format, 5 to 10 times faster under qemu, same
  texels. Textures without partial alpha are kept as RGBA5551, which is exact (`DOS_GL_TEX16=0`: all in 32 bits). Not yet timed on the MiSTer.
- **At a test place's start** (frames 22 to 25) 41 to 110 ms frames: the test room's own jump, its load and every texture at once.

## The first replayed tour (d2662c5, 2026-12-25, MiSTer)
- **All ten recordings stayed on the user's path** to the end, and all twelve places held 60.0 fps, lowest 5 s 59.7 or more, game thread
  6.8 to 9.2 ms at the median, no sound gaps. The user says the controls are right; SDL opens only our pad.
- **A screen's textures at once take about 40 % less:** 66 of them 107 → 57 ms, 45: 77 → 42, 15 in play: 19 → 11. The door that was late
  had 29 (33 ms); by this it should fit, but the tour did not have the door walk. It has now (`doors`, first place).
- **What is left:** single late frames (23 to 33 ms, the same frames in both runs) after a door or the pause menu, where some 1,000 tiles
  change at once: in water 1633, 1717, 1720, in warp 592, 3334, 3335. One each time, left alone.

## The film's crackle (user's report, 2026-12-25; fixed on the PC, to be heard on the MiSTer)
- **The film's sound:** two rings of 130 blocks of 128 samples (48 kHz), an SND alarm each block (2.67 ms) whose handler (0x0222454C) only
  counts it as played. The decoder (0x02224168) writes on while written - played is under 130, so right behind the channel.
- **The fault:** the layer reads a channel's samples a driver's period (5.2 ms) at a time, but its alarms went by the clock. A block counted as
  played was often not read yet, and the decoder wrote over it: a jump at each period. Two alarms due in one period also came as one, so on
  a slow tick the count fell behind. An alarm whose handler counts (`pc_snd_alarm_counts`, ooe_boot.c) now goes by what the mixer has
  read, a block behind, and leaves none out (`RunAlarms`, snd.c).
- **Not DoS's fault:** there the handler fills the block that starts, and the cure was alarms two periods early (`AlarmLead`). That is for SDKs
  before 3 only and off here; it would do harm in the film.
- **Measured** with `tools/check/sound_jumps.py` on a dump of 5,000 frames from the start (`60:A*6,700:START,1200:START`): 6,326 jumps before,
  204 after, none at a fixed distance; the same 204 with the driver's tick held to every 11 ms.
- **Checked:** five rooms, all recordings and the story after the film are the same as before; in the story only the map's blinking
  position dot is at another point of its blink, since the film ends a frame later.

## Thin lines between tiles (2026-12-25, from DoS's GitHub issue 1; fixed; the user sees none on the MiSTer)
- **The causes** are in DoS's `docs/native-port-plan.md`: mirrored tiles a quarter of a texel back, corners a little off the pixel, and
  Pinedra's two samples a pixel with the texture at its middle. Mostly at 2.5x (fill), a few at 2x.
- **The fix:** `FitAxis`, `FitQuad` (gpu3d_gl.c) and `Side`, `Sides` (gpu2d_gl.c) put quads that aren't turned or in perspective on whole
  window pixels, the texture a tenth of a texel inside.
- **OoE cuts a sprite into pieces, some scaled and some not:** with only the unscaled ones moved, a gap a pixel high opened between them.
  So scaled quads and those without a texture have their sides moved by the same rule.
- **Nine recordings, 1,165 frames, Mesa, pixels in lines before and after:** 2.5x 302,748 -> 1,728; 2x 1,239 -> 653. Pinedra's model, the worst
  frame of five recordings: no line left. At 1x the match with the software picture is the same to 0.001 %.
- **Left:** a row between the text box and its gold frame in one frame of its opening (the frame is a stretched OBJ), and a few pixels in the 3D
  models.
- **Cost:** room 6:0:15, 891 polygons, 3D drawing 2.3 -> 3.8 ms a frame under qemu, which makes such sums dear; 5.9 before the sides
  came from a table and equal numbers were compared by their bits. On the MiSTer (cab7180, 8,000 frames)
  the 3D drawing took 1.35 ms a frame on average, 2.9 at most, and play held 60 fps.
- Sound as before in the gate's rooms and the story.
- **On the MiSTer** (cab7180, first session, 2.2 min): 60 fps in play at 2.5x, the 3D's drawing 1.7 to 2.9 ms a frame.
- **Cost on the MiSTer** (tour of `572d44c` against `d2662c5`, the same recorded play, 2x): a typical frame's drawing takes 0.2 to 0.9 ms longer
  in all twelve places (heaviest 3D room 4.0 → 4.9 ms, slowest 1 % 8.3 → 9.9). 60.0 fps everywhere, as before. At 2.5x (`DOS_SCALE=fill`,
  `tour quick`) the same: 60.0, drawing 3.7 to 4.9 ms, slowest 1 % up to 10.4. No run at 2.5x from before the change.
- The door walk in the same tour: the worst door (29 textures in a frame) 33 → 19 ms, no late frame. The warp room keeps its 3 late frames.

## The film's stalls and the SD card (2026-12-25; fixed on the PC, to be measured on the MiSTer)
- **Seen in the sessions' logs:** in the film, three or four frames that take about half a second together, with 3 sound gaps, at another moment each
  time (51 to 58 fps in that 5 s). In the measure run a film frame took 116 ms with 63 ms of CPU: the rest was waiting.
- **Likely cause:** the host reads the ROM from the SD card as the game asks, and a card can hold a read back for some 100 ms. Not proven: no
  log times the reads.
- **Now** the whole ROM is read once at the start on a thread of low priority (`ReadAhead`, host/rom.c), so the system has it in memory
  before the film. The log says when: "The ROM was read ahead". `NITROSDK_PC_ROM_AHEAD=0`: not.
- **Perhaps not the card at all (2026-12-26):** opening MiSTer's menu in the shop run gave the same shape: 4 frames of 0.2 s, 51.0 fps in that
  5 s, 4 sound gaps, the time spent waiting for the screen (swap 205 ms), not for the game. The film's stalls may have been that menu too. The logs of
  those sessions have no frame times, so it stays open. Before looking further, ask whether a menu was opened.
- **The user opened MiSTer's menu during the film** (said 2026-12-26, to turn the volume down), which explains such a stall. `run_ooe.sh modes film` measures the
  film with nobody touching anything.
- **Settled (2026-12-26):** the film by itself on the MiSTer, 5,000 frames: 60.0 fps, none late, no sound gap. The stalls were most likely MiSTer's menu.
