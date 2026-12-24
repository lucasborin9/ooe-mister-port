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

To be found by profile if the speed asks for it. All game-code patches stay off (`OOE_GAME_PATCHES 0`).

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

`tools/decomp/spinscan.py` lists every loop that only reads memory. The others are DMA waits (the host finishes those at
once), list searches, or wireless and sleep waits that interrupts end.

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
