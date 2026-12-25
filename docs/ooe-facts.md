# Order of Ecclesia: what is known before starting

From DSVEdit (github.com/LagoLunatic/DSVEdit, commit `d252b04`): `constants/ooe_constants.rb`, `docs/OoE RAM Map.txt`,
`docs/lists/OoE Overlays.txt`, `asm/ooe_room_test.asm`, `asm/ooe_unlock_everything.asm`. USA version. None of it has
been checked against the ROM or a running game here yet.

## Memory
| What | Where |
|---|---|
| Area list | 0x020ECDDC |
| Enemy DNA list (0x24 bytes each) | 0x020B6364 |
| Game object | 0x020FFC58 |
| Global game flags | 0x020FFC8C |
| Pointer to the current room / to the next one | 0x020FFC9C / 0x020FFCA0 |
| Pointer to the player | 0x020FFD20 |
| Buttons held / just pressed | 0x020FFE9C / 0x020FFE9E |
| Data that goes to the save file | 0x02100144–0x021007D3 (0x690 bytes) |
| Level | 0x021002B0 |
| HP, max HP, MP, max MP, hearts, max hearts (halfwords) | 0x021002B4–0x021002BF |
| Glyphs: Y arm, X arm, back, union | 0x021002C0, C2, C4, C6 |
| Event flags | 0x02100388, 0x0210038C, 0x02100390 (32 each). 26 starts the fight with Barlowe (2:0:6), 42 is Jacob rescued: the shop is open |
| Gold | 0x02100310 |
| Boss death flags | 0x021003E4 |
| Player's place: X, Y | 0x021006C0, 0x021006C4 |
| Player's place: area, sector, room | 0x021006CC, 0x021006CD, 0x021006CE |

Functions: LoadSave 0x0202C610, LoadOverlay 0x02032DD8, SetGameState 0x0202D7A0 (8 = in game), ChangeTopScreen 0x020657F8.

## Test room (DSVEdit's way)
In overlay 20 the intro logos' code at 0x022132F8 is replaced: it writes 1 to 0x021007D5 (loading a save), calls
LoadSave(file, 0x02100144), SetGameState(8, 0x10, 1), then writes area, sector, room, X and Y to the player's place.
It also changes the top screen for Wygol (area 1): the byte at 0x0210078D is 8 there and 5 elsewhere, set by
ChangeTopScreen(value, 0x10, 1). PoR's `por_boot.c` does the same for PoR from a setting (`POR_TEST_ROOM`).

## Unlocks (DSVEdit's patch, overlay 20: each becomes `mov r0, 1`)
Albus mode 0x02205F1C, hard mode 0x02205F30, hard mode at level 255 0x02205F44, Boss Rush 0x0220DD04, sound mode 0x0220DD14.

## Overlays
| Overlays | What | Load address |
|---|---|---|
| 0, 1 | English and French text | 0x021DD280 |
| 2–18 | palettes? | 0x021FFDA0 |
| 19 | areas, map, shop, enemy and object code | 0x021FFFC0 |
| 20 | title and menus (it holds the logos and the unlock checks) | 0x021FFFC0 |
| 21–23 | game code | 0x02223E00 |
| 24–38 | enemy code, the bosses' | 0x022B73A0 |
| 39 | wireless mode | 0x022B73A0 |
| 40–85 | rooms, one a sector (75 also has Dracula's palette) | 0x022C1FE0 |

Overlays of sectors, by area: 0 Dracula's Castle 65, 66, 68, 69, 70, 71, 72, 73, 76, 77, 74, 75, 67 (sectors 0–12);
1 Wygol Village 40, 41; 2 Ecclesia 42; 3 Training Hall 43; 4 Ruvas Forest 44; 5 Argila Swamp 45; 6 Kalidus Channel 46, 47;
7 Somnus Reef 48, 49; 8 Minera Prison Island 50, 51, 52; 9 Lighthouse 53; 10 Tymeo Mountains 54, 55; 11 Tristis Pass
56, 57; 12 Large Cavern 58; 13 Giant's Dwelling 59; 14 Mystery Manor 60; 15 Misty Forest Road 61; 16 Oblivion Ridge
62, 63; 17 Skeleton Cave 64; 18 Monastery 78, 79; 19 Epilogue, Boss Rush and Practice 80–85.

## Bosses (entity type 1)
| Id | Boss | Death flag | Overlay |
|---|---|---|---|
| 0x6B | Giant Skeleton (var A = 1; 0 is a common enemy) | 0x02 | |
| 0x6C | Arthroverta | 0x01 | 24 |
| 0x6D | Brachyura | 0x03 | 30 |
| 0x6E | Maneater | 0x04 | 26 |
| 0x6F | Rusalka | 0x05 | 27 |
| 0x70 | Goliath | 0x06 | 32 |
| 0x71 | Gravedorcus | 0x07 | 33 |
| 0x72 | Albus | 0x08 | 36 |
| 0x73 | Barlowe | 0x09 | 37 |
| 0x74 | Wallman | 0x0A | 28 |
| 0x75 | Blackmore | 0x0B | 35 |
| 0x76 | Eligor | 0x0C | 31 |
| 0x77 | Death | 0x0D | 25 |
| 0x78 | Dracula | 0x0F | 34 |

0x67 Jiang Shi also counts as a boss (overlay 29) and can't be killed for good.
Special objects (type 2): 0x34 warp point, 0x46 save point, 0x4B boss door, 0x11 Boss Rush portal, 0x55 area name.

## Touch
Shanoa's game isn't known to need it (check the code that reads the touch panel, as PoR's notes did). Albus mode has a
warp made by tapping the touch screen (StrategyWiki, "Modes"). PoR's touch mode (hold L2, right stick, R2) covers that; a
friendlier button for it is worth a look.
