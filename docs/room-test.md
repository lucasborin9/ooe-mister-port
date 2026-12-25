# The room test

On PoR the most useful test was dropping the player into chosen rooms, playing scripted buttons for a minute each and
measuring. It found the one slow room in 700, showed which fixes worked, and caught hangs. This is that method with its
mistakes fixed and its criteria widened. Addresses are in `ooe-facts.md`.

## 1. The test room itself (module, off unless `OOE_TEST_ROOM` is set)
`OOE_TEST_ROOM=area:sector:room[:x:y[:file-1]]` boots straight into the room (all its fields, event flags among them, are
above `TEST_STATE` in `ooe_boot.c`). A test room must be **honest**: it has to
do the work real play does. So the module also:
- **starts from an empty save file.** In a finished save every boss is dead and its room is empty (PoR lost a whole
  tour to this). It also clears the boss death flags;
- **gives a fixed character:** a set level, full HP, MP and hearts, and glyphs that throw many sprites. The test room
  loads the save without putting HP in place, so PoR's character had 0 HP and died at once;
- **keeps HP, MP and hearts at their maximum every vblank.** A Game Over screen runs at 60 fps and flatters the average;
- **writes a line a second to the log:** room, game state, player position, enemies alive, boss HP. If the state isn't
  "in game", or the boss never loses HP or attacks, the result doesn't count;
- **can force the bonus modes** (`OOE_UNLOCK=1`) and the character (Shanoa or Albus).

Some fights start only when the player walks in. For those, start next to the door and walk in, or use the Boss Rush copy
of the room (area 19).

## 2. Scan every room on the PC
Choose rooms by numbers, not by memory of the game. PoR's 702 rooms took about 7 minutes.
- **From the ROM's data:** size in screens, enemies, entities, translucent layers, save and warp points, bosses.
- **From 2 seconds of running each room** (frames 150–269, on the fixed clock, so the counts are the MiSTer's): sprite
  quads, 3D polygons, 3D commands, texture uploads and their size, palette changes, display registers written during the
  frame (raster effects), affine backgrounds, blending, fog, sound channels in use, streaming, thread switches, the game
  thread's time.
- Keep the table (numbers only) as `tools/ooe_rooms.txt`. Any room that crashes, hangs, stays black or logs an
  unimplemented call is a bug found for free.

## 3. Criteria for the tour
Take the top room of each measure. If one room wins two, take the runner-up for the second. Skip a criterion the scan
shows the game never uses (PoR never used fog or affine backgrounds) and say so.

**Rooms**
| # | Criterion | Why |
|---|---|---|
| R1 | Biggest room: most screens on the map at once, scrolled end to end | layers, streaming of tiles |
| R2 | Most sprites or enemies at once | the sprite drawer, the largest single cost in PoR |
| R3 | Most 3D geometry beyond sprites | PoR's slowest room: a 3D castle behind a stairway |
| R4 | Transparency, fog, light | blending and overdraw on the GPU |
| R5 | Scaling, rotation, affine or stretched sprites | |
| R6 | Most texture uploads or palette changes a frame | what slowed DoS |
| R7 | Raster effects: registers changed mid-frame (water, heat, wavy backgrounds) | each split costs a pass. Try the water areas: Kalidus Channel, Somnus Reef |
| R8 | A voiced or streamed-sound scene | PoR's worst case by far: 33 fps |
| R9 | Most sound channels at once | the mixer was 8–11 % of a frame |
| R10 | A save or warp room | PoR's heaviest rooms by polygons, because of the statue's light |
| R11 | Room changes: walk through 5 or more doors in a row, across an overlay load | hitches that a single room never shows |
| R12 | A quiet, small room | the baseline: what the port costs with nothing going on |

**Bosses** (five, each covering something different)
| # | Criterion | First candidates; the scan decides |
|---|---|---|
| B1 | Most sprites or parts | Maneater, Dracula |
| B2 | Biggest body, or one built of many moving parts | Eligor |
| B3 | A tall or scrolling arena | Brachyura |
| B4 | Screen-filling effects or transparency | Blackmore, Rusalka (water) |
| B5 | The final boss, with its voice and phases | Dracula |

**Not rooms, but measured once each:** the title and its attract movie, the pause menu and its map, the world map, the shop, a
dialogue in Wygol, an ending or credits scene if it can be reached, each bonus mode's first room.

**Player load:** two scripts, not one. *Walk*: left, right, jump, attack. *Storm*: both glyphs without pause, the glyph
union as often as it goes, a summon if there is one. Storm is the worst case. Use it for R2, R3 and every boss.

## 4. Four sizes of run (`run_ooe.sh`)
| Run | What | Time | When |
|---|---|---|---|
| `tour quick` | the 3 slowest places so far, 30 s each, twice | ~4 min | after each speed change |
| `tour` | 10 places: the most telling rooms and bosses | ~12 min | before calling something fixed |
| `tour full` | every criterion above | ~25 min | before a release |
| `tour soak ROOM` | one room, 20 min | ~21 min | after any change to threads, clocks or interrupts |

- `TOUR_ROOMS="..."` picks others. Add **two rooms chosen at random by the date** to each `tour`, so the port isn't tuned
  only to known rooms. The rest stay fixed, so builds can be compared.
- It works on a copy of the user's save, never the save itself.
- A place that hangs is stopped after 10 s without a frame, logged, and the tour goes on.
- Each place leaves its frame times and its profile. The log starts with the version and every setting that isn't the default.

## 5. Reading it
Leave out the first 300 frames. For each place the summary gives: fps average, lowest 5 seconds, the game thread's
median and 99th percentile, late frames by cause (game, drawing, screen), sound gaps.

| | Pass | Look into it |
|---|---|---|
| fps average | ≥ 59.8 | below |
| lowest 5 s | ≥ 59.0 | below |
| game thread, median | ≤ 14 ms (of 16.7) | above: no room for a busier moment |
| game thread, 99 % | ≤ 16.7 ms | above |
| sound gaps | 0 | any |
| hangs, crashes, unimplemented calls, guard messages | 0 | any |
| still in game, boss fighting | all the time | the result doesn't count |

- PoR ended at 59.9–60.0 fps in all ten places, its worst room at 13.4 ms median and 59.4 in its lowest 5 s.
- Compare with the last run of the **same rooms and script**. A walk that strays into a lighter part of the room looks
  like a gain: compare the heavy stretches.
- Is it the port or the game? The port can't show the DS's own slowdown. The user can check on the 3DS: have the port
  make a save in the nearest save room (the game writes it itself, no bytes edited).
- Speed isn't correctness: for each tour place, compare one screenshot with melonDS or the 3DS once.

## 6. On the PC, before the user is asked to run anything
`tools/check/gate.sh NEW OLD` (picture and sound identical), `timing.sh` (no worse), and `soak.sh` for anything with threads.
