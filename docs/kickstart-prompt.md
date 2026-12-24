Read CLAUDE.md first, then docs/ooe-facts.md and docs/room-test.md: they have the rules, my preferences, the
environment, what we learned porting Dawn of Sorrow and Portrait of Ruin (../DoS Mister Port, ../PoR Mister Port), and
what is already known about this game. We're porting Castlevania: Order of Ecclesia (USA) to MiSTer the same way,
starting from Portrait of Ruin's v0.9.0.

My ROM is in WSL at ~/ooe-mister/src/Roms/ (USA release). Check its game code, SHA-1 and size and write them into
CLAUDE.md. Never copy the ROM or anything from it into this repo.

The goal of this session is a package I can test on the MiSTer. Do these in order, and commit after each one:

1. Setup: git init, commit what is here, then bring in PoR's files as CLAUDE.md describes and rename them. Give
   ~/ooe-mister/src its own NitroSDK-PC checkout with PoR's patch, link the shared sources, and create the container
   ooe-mister-build from PoR's image. Every patch of the game's own code starts switched off.
2. Map the game with dsd; commit only decomp/config. Find the NitroSDK version and the other libraries.
3. Name the library functions from PoR and DoS, then from the public decompilations closest to its SDK. Find PoR's
   patched game functions too (streaming loop, loader wait, sprite and strip drawers). Report exact, near and missing.
4. First boot on the PC. Fix faults one at a time, checking CLAUDE.md's list of known causes first, until the title
   screen, a new game and the first playable room work, and a save survives a restart.
5. Stop here for a go/no-go in a few lines. If it's a go, continue without waiting for me.
6. Touch: find everything that reads the touch screen, and whether Shanoa's game needs it anywhere.
7. Room test: build the test room and the scan as docs/room-test.md describes, run every room on the PC, and choose the
   tour's rooms and bosses from the numbers. Fill in tools/check/port.env and record the first gate baselines.
8. Package it for the MiSTer: setup script, launcher, run_ooe.sh with measure and tour, my borders from PoR.
9. Write docs/native-port-plan.md: what carried over, what differs, milestones to 1.0 with a test for each, the biggest
   risks.

Then give me a short report: the numbers from steps 2, 3 and 7, what works on the PC, what is untested, and the exact
commands to copy it over and run the first measure and tour. Don't push and don't create a GitHub repo. Ask me only if
you're truly blocked; otherwise use sensible defaults and say what you chose.
