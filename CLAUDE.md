# Order of Ecclesia for MiSTer (native ARM): notes for Claude

This repo will port *Castlevania: Order of Ecclesia* (OoE) to the MiSTer DE10-Nano the way *Dawn of Sorrow* (DoS) and
*Portrait of Ruin* (PoR) were. The game's own ARM code runs unchanged on the MiSTer's Cortex-A9 inside NitroSDK-PC's
host, which stands in for the DS hardware and system code, and Pinedra's GPU core draws both screens. The target is
60 fps on HDMI and on a 15 kHz CRT.

- **PoR is the starting point:** `../PoR Mister Port` (GitHub lucasborin9/por-mister-port, v0.9.0). It has everything
  DoS had, plus a newer SDK, the speed work and the room tests. Its `docs/decomp-notes.md` holds the evidence for what
  is said here.
- **DoS:** `../DoS Mister Port` (GitHub lucasborin9/dos-mister-port, v1.0.0). Look there for its ice-block and touch
  patch code and for the release steps.
- **Read next:** `docs/ooe-facts.md` (addresses and rooms already known), `docs/room-test.md` (the test method and
  its criteria).

What is marked "check" below is expected, not verified.

## Rules
- **Bring your own ROM.** Never commit or publish the ROM or anything extracted from it: binaries, assets, generated
  code, savestates, saves, frame recordings, SDK or compiler binaries. `decomp/config` (addresses and names) is the
  only decomp output that is committed.
- **Commit each step's work before starting the next**, without asking. Push only when the user asks, and each request
  covers only that push. Before every commit, check that git status shows no ROM-derived files.
- **Decompile only if really needed.** The game's code ships as it is in the ROM. Faults are fixed in the host, the SDK
  layer, the module's patches and the names. A game function is rewritten in the module only for a measured speed need.
- **Measure before betting:** estimate a change's ms a frame on the A9 before building it. Report steady frame times,
  the start left out.
- After the first playable build, **fix what the user finds in play**; no rounds of polish on their own.
- Look at anything before deleting or overwriting it.
- Don't fetch the Metrowerks compiler. Never set `PND_WAKE_KB` (the driver hangs).
- Don't use or contribute to nitro-decomp/nitro: it forbids AI-written contributions.
- Keep the user's personal details (email, network address, local paths) out of the repo and out of anything sent to
  outside services. Use `<mister-ip>` and `<project>` in committed files. The real values are in `CLAUDE.local.md`
  (git-ignored).

## Working with the user
- Claude writes the code; the user tests on the DE10-Nano. The user also has a 3DS and can check on real hardware
  whether the original slows down or looks the same: ask when that would settle something.
- **A user test is the scarce resource.** Bundle changes, do everything the PC can prove first, and say what the run
  will decide.
- Give exact PowerShell `scp`/`ssh` commands, run from the project folder. Fetches take no destination
  (`scp "root@<mister-ip>:/media/fat/<folder>/<file>" .`). Never end a quoted Windows path with a backslash. List only
  the files that changed, and always include `VERSION`: a log with an old version misleads.
- Say how long a run takes and whether to leave the controller alone.
- Fetched logs land in the project folder. Once a run has been read, move its files to `logs-history/` (git-ignored; nothing is
  deleted) and look there to compare with older runs.
- Keep reports concise: the result, numbers in a table, what is open, the next command. Say what was only tested on
  the PC.
- Don't stop to ask what a sensible default answers; say what was chosen.

## Environment
- Windows 11. The Bash tool is msys2 bash with no python or unzip. For Linux work write a script to a file and run
  `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash /mnt/c/.../script.sh`. Inline quoting through wsl.exe loses `$vars`.
- WSL: 16 CPUs, 9 GB. Run independent checks at once, but never beside a timing run.
- Builds run in a Docker container (Debian bullseye, clang-20, qemu-arm). WSL stops it when idle: every script starts
  with `docker start <container>`. Its `/tmp` survives that, WSL's own may not.
- **Work scripts worth keeping go in the repo** (`tools/`), not in a session's scratchpad, which gets cleared.
- `gh` is not installed. For GitHub's API use `C:/Windows/System32/curl.exe` (Git Bash's curl may fail TLS) with the
  token from `git credential fill`, passed by `-K -`. Never print the token, never use `-k`.
- Commits use the repo-local identity lucasborin9 with the GitHub noreply email (copy it from PoR's `git config`).

## Sources (WSL)
- `~/dos-mister/src` holds the shared ones: `ntrtwl-NitroSDK` (SDK 4.2, `1302d79`), `ntrtwl-NitroSystem` (`d636fb5`),
  `pokediamond` (SDK 3.2), **`pokeheartgold`** (a later SDK; check its version, it may be OoE's best naming reference),
  `pinedra` (SDK 0.5.83), `pnd-emu` (Pinedra's driver with an emulated device), `SDL3-src`, `armhf-prefix`.
  `~/dos-mister/libref` is the naming reference built from the public sources.
- `~/por-mister/src`: PoR's `nitrosdk-pc` (upstream `2b9e51f` plus `patches/nitrosdk-pc-por.patch`), `tools/dsd`
  (ds-decomp v0.12.1).
- **OoE's own:** `~/ooe-mister/src`, with its own NitroSDK-PC checkout and links to the shared sources, as PoR's has.
  The user puts the ROM in `~/ooe-mister/src/Roms/` as `Castlevania - Order of Ecclesia (USA) (En,Fr).nds`. Game code `YR9E`,
  revision 0, 67,108,864 bytes, SHA-1 `f9ebf006a489b8c9391e8d1fd05ec6b9cef6fd7b` (checked 2026-12-24).
- The PoR container can be committed as an image and used as the new container's base (`..._BUILD_IMAGE`): no toolchain
  install.
- **DSVEdit** (github.com/LagoLunatic/DSVEdit): OoE's constants, RAM map, overlay list, room test and unlock patches.

## Starting from PoR
Take PoR's tracked files at v0.9.0 (`git archive`), without `decomp/config`, `docs`, `README.md`, `CLAUDE.md` and
`.gitignore` (this folder has its own). Rename `por`/`POR`/`PoR` to `ooe`/`OOE`/`OoE` in names and contents. Keep the `DOS_*` names of the
shared display code: settings files and docs use them. Then replace what belongs to PoR:

| Where | What is PoR's |
|---|---|
| `port/*_module/*_boot.c` | game code, module params, CRT0 and NitroMain addresses, overlay count; every `#define` with a 0x02... address (emblem, loader, stream pass, sprite quad, strip drawer, test room, HP, unlock) |
| `tools/*_module/extra_patches.txt`, `keep_native.txt`, `build_module.sh` | addresses, SDK version, structure sizes (WMStatus) |
| `tools/decomp/*` | ROM name and SHA-1, library start addresses, the manual names. `dosmatch.py` takes any named game as the pattern: use **PoR and DoS** |
| `tools/*_rooms.py`, `*_room_stats.py` | area list address, overlay table, boss ids (OoE's are in `docs/ooe-facts.md`) |
| `tools/nsp_prof.py` | `MAIN_END` |
| `mister/native/*` | ROM name, SHA-1, size, folder, menu name, button sequences |

Leave every game-code patch off until its function has been found in OoE and its first words checked. A patch must
check the words it replaces and, if they differ, log it and change nothing.

## The order that works
1. dsd map. 2. SDK version (header word at the module params, `[SDK+...]` strings). 3. Names from PoR and DoS, then from
the public decompilations in link order. 4. First boot on the PC, faults one at a time. 5. Title, new game, first room.
6. MiSTer package. 7. Room tests and speed. 8. Online menus, movie, bonus modes. 9. Play-through, release.
PoR went from nothing to a MiSTer package in one day, and to 60 fps and v0.9.0 the next.

## Faults to expect at first boot, and their causes
Each cost time once. Look for these first.
- **A wrong name that gets patched breaks things quietly.** Only patch names whose code was compared. Three of
  `libalign`'s names were wrong in PoR.
- **SIGILL early:** a CP15 instruction. The SDK's protection-region and cache functions need the module's stand-ins.
- **Black screens, no overlay loaded:** the game's own card DMA runs, because CARDi_ReadRom isn't patched.
- **Crash at a tiny address in a new thread:** OS_CreateThread writes r0 and lr into the context by itself.
- **Main thread asleep in CARDi_LockResource:** lock and unlock must both be the layer's or both the game's.
- **"Save data is corrupted" on the first start** is the game's normal message with no save.
- **A stall with VCOUNT stuck:** game code spinning on a register. The host interrupts it (`preempt.c`,
  `NITROSDK_PC_SPIN_GIVE_UP`), but a spin seen each frame deserves a module patch that waits properly.
- **Structure sizes:** the layer follows SDK 4.2. Anything it copies into the game's memory (WMStatus, OSThread, alarms,
  FS archives) must have the size of the game's SDK. DoS's bugs came mostly from here.
- **Garbled text or tiles:** VRAM must show at all its mirror addresses.
- **An online menu that waits for good:** a wireless request sent to an ARM7 that never answers. `wm_nitro.c` has PoR's
  set; every WM_ call the game makes needs an answer.

## Speed: what paid, what didn't
All the host-side gains are in PoR's NitroSDK-PC patch and `port/`, so OoE starts with them. The module-side ones have
to be found again in OoE's code: match PoR's functions first, the engine is probably the same (check).

| Change | Gain on the MiSTer |
|---|---|
| Voice streaming thread: wait a scanline after each pass instead of looping (module) | dialogue 33 → 60 fps |
| VCOUNT spin in the loader replaced by a real wait (module) | removes ~5 ms stops, several a frame |
| 3D NORMAL lighting worked out only when a vertex uses it (host) | play 52–58 → 57.5–59.8 fps |
| Thread switches without a system call (host), sprite quad drawer in the module | game thread 16.1 → 14.5 ms |
| Strip drawer (3D backgrounds) in the module, 3D parameters gathered in place | 16.5 → 15.2 ms |
| Sound mixer on the second core, which never makes the game wait | 15.5 → 13.4 ms |
| Clock read from the A9's global timer; clipping only by the planes crossed; idle wireless tick skipped | ~1 ms in all (estimated) |
| 3D commands on the second core | **hung, and slower** (51 fps against 55.8): the game had to wait for answers. Off by default |
| Whole 3D commands handed over in one call | ~0.1 ms, though qemu promised 4 |

How to work on speed:
- **Profile on the A9.** `run_*.sh tour` brings a profile per room; `tools/nsp_prof.py` names it, given the unstripped
  binaries of that very build and the MiSTer's `libc.so.6` (git-ignored; PoR's folder has it). Keep each packaged
  build's unstripped binaries by version.
- **qemu misleads:** calls through pointers and faults look dear, system calls cheap. Rank with it, never promise with it.
- **Look at the late frames, not only the average:** `tools/frame_times.py` says whether the game's thread, the drawing
  or the screen made each one late.
- **Suspects, in the order they turned up:** a thread that spins or never sleeps; per-access costs of hardware ports
  (clock reads, GX ports, register stubs); work done and thrown away; system calls; the 3D path; the mixer; copies.
  Count events a frame (dispatches, port writes, switches): on the fixed clock the PC's counts are the MiSTer's.
- **Moving work to core 1** pays only if the game's thread never waits for it. Hand over copies, let the game's thread
  work out by itself what it reads back, and log any wait over 100 ms.
- **Textures:** DoS's drops came from palette switches re-uploading textures. The cache now keeps four versions of each.
- **Test tools cost time too:** the button list parsed at each poll was 3 % of a frame.
- **Prove each change** with `tools/check/gate.sh`: picture and sound byte-identical to the build before.
- For threads, clocks and interrupts also run `tools/check/soak.sh`, and give the change an environment switch so the
  user can turn it off without a new build.

## Tools
- `tools/check/` (new, tested on PoR): `gate.sh` (output identical? ~40 s), `timing.sh` (a room's frame times on the
  PC), `soak.sh` (hangs, on the real clock), `border_check.py`. `port.env` holds the game's settings.
- From PoR: `swrun.sh` (screenshots, software renderer), `emur.sh` (Pinedra's driver, emulated; its screenshots are
  black), `frame_times.py`, `nsp_prof.py`, `name_*.sh`, `package_*_native.sh`, `make_release.sh`.
- Host settings: `NITROSDK_PC_AUTOPRESS` (`FRAME:BUTTON[*HELD]`, `TOUCH@X/Y`), `NITROSDK_PC_EXIT_FRAME`,
  `NITROSDK_PC_FIXED_TIME`, `NITROSDK_PC_RAM_DUMP` (compare dumps before and after an action to find a variable),
  `NITROSDK_PC_SCREENSHOTS` with `NITROSDK_PC_DRAW_SHOTS_ONLY=1`, `NITROSDK_PC_AUDIO_DUMP`.

## Releasing
PoR's README, `NOTICE.md`, `make_release.sh` and release text are the templates. Before the first push:
- search every commit and the zip for the email, the network address and local paths;
- check that no tracked file is a ROM, save, log, `libc` or SDK binary, and compare the built binaries with the ROM's
  bytes (the only match should be NitroSDK-PC's two sound tables);
- unpack the zip on a mock SD card in the container, run the setup, boot it, run the setup's `--off`;
- say in the README what was never tested on a MiSTer.
Unless the user says otherwise: 0.9.0 until the user has played it through, then 1.0.0.
