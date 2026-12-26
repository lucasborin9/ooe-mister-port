#!/bin/sh
# Order of Ecclesia on NitroSDK-PC's host on the MiSTer, drawn by the GPU.
#   sh /media/fat/ooe-native/run_ooe.sh [seconds, default 180]
#   sh /media/fat/ooe-native/run_ooe.sh log      starts the game as MiSTer's menu does, as long as you like, and keeps this session's log, buttons and
#                                                 save in logs/ (KEEP_LOGS=1 in settings.txt: every session's)
#   sh /media/fat/ooe-native/run_ooe.sh measure  plays by itself (~3 min) and notes where the time goes from frame 2700 on:
#                                                 the prologue's voices and the first rooms (PROFILE_FROM=<frame> to choose). It starts
#                                                 without a save and never touches yours; leave the controller alone
#   sh /media/fat/ooe-native/run_ooe.sh tour     thirteen places chosen for what they draw, four of them bosses and two rooms by the date, a minute each
#                                                 (~16 min), and a summary at the end; leave the controller alone
#   ... tour quick (three places, 30 s each, twice: ~4 min), tour full (every place, ~22 min), tour soak <area>:<sector>:<room>
#                                                 (one room for 20 min, to look for hangs)
#   sh /media/fat/ooe-native/run_ooe.sh play     you play the tour's fixed places, a minute each (13 min). It
#                                                 measures as the tour does and keeps your buttons in played/: from then on the
#                                                 tour plays those places as you did (TOUR_SCRIPTED=1: its own presses again).
#   ... play water warp ...                       only these places, in place of their earlier recordings
#   sh /media/fat/ooe-native/run_ooe.sh shop [minutes, default 5]  you play from Wygol, by Jacob's shop, with it open and
#                                                 99,999 gold. On a copy of your save: whatever you do or save there is thrown away
#   sh /media/fat/ooe-native/run_ooe.sh modes    plays the shop, the opening film, a load, the bonus modes, French and the online menus by itself
#                                                 (modes/, ~26 min) and says of each whether it got where it does on the PC;
#                                                 leave the controller and MiSTer's menu alone. Your save isn't used
#   ... modes film albus ...                      only these (and the shop first when they need its save)
#   sh /media/fat/ooe-native/run_ooe.sh replay ooe-<time> [from] [to]  plays a run of yours (here or in logs/) again from its .inputs and
#                                                 .sav up to frame <to> (default 15000, ~5 min; 60 frames a second) and
#                                                 notes where the time goes from frame <from> on (default 6500); same rules
# Needs your own ROM (USA) in this folder as "Castlevania - Order of Ecclesia (USA) (En,Fr).nds". It is read, never changed; your
# save is the .sav file next to it.
# The game's screen is shown at 2x (every DS pixel the same size), the other one small in the corner: L3 hides it, R3
# swaps the two, R2 held shows the other screen until let go, L2 held is the touch screen (right stick the cursor, R2
# touches: only Albus's warp needs it). Select, L and R stay the game's. The right
# stick pushed right or left shows the next border or the one before (the PNGs in borders/ here, and none), up or down
# fills the screen or goes back to 2x; the last one chosen stays for the next start.
# DOS_SCREENS=pip|stacked|side|top|bottom picks the layout, DOS_SCALE=fill fills the screen (2.5x, uneven pixels) and
# DOS_SCALE=border starts with the first border (borders/ here, 640 x 480 each, or DOS_BORDER=<file or folder>), PND_240P=1
# gives a 15 kHz CRT 240 lines without interlace. DOS_GPU=0 draws on the CPU.
# settings.txt here (settings.sh says what it may hold) is read as play.sh reads it; what is set when this script
# starts goes first. For playing, MiSTer's menu has the game's shortcut (ooe_setup.sh): this script is for tests.
# Your buttons are written next to the log (.inputs), with the save as it was at the start (.sav): the same run can
# then be played again on the PC to find a fault
# Every frame's times go to a .frames file, for tools/frame_times.py. PND_FRAMES_AHEAD and PND_CORE_AHEAD (1 here) are
# the frames that wait between the game, the driver and the GPU: 0 and 1 answer the controller sooner but show a late
# frame at once; set empty, the driver changes them by itself, which shows as a jolt
# Don't set PND_WAKE_KB: the driver of SDK 0.5.83 then hangs when a frame's GL calls fill a 4 KB batch exactly
HERE="$(cd "$(dirname "$0")" && pwd)"
SECS="${1:-180}"
ROM="$HERE/Castlevania - Order of Ecclesia (USA) (En,Fr).nds"
[ -f "$ROM" ] || { echo "Put your ROM here first: $ROM"; exit 1; }

. "$HERE/settings.sh"

# log: the game as MiSTer's menu starts it, this once with its files kept in logs/ (play.sh)
if [ "$SECS" = log ]; then
  MGL="/media/fat/_Other/CV Order of Ecclesia.mgl"
  [ -f "$MGL" ] || { echo "Run ooe_setup from MiSTer's Scripts menu first"; exit 1; }
  OTHER="$(cat /tmp/ooe-native.lock/pid 2>/dev/null)"
  if [ -n "$OTHER" ] && grep -qE "run_ooe|play.sh" "/proc/$OTHER/cmdline" 2>/dev/null; then
    echo "The game is running: leave it first (load another core or the menu)"; exit 1
  fi
  "$HERE/launcher.sh"; sleep 1 # does nothing if it already waits for the core
  touch /tmp/ooe-log-next
  ( echo "load_core $MGL" > /dev/MiSTer_cmd ) & CMD=$!
  sleep 1; kill $CMD 2>/dev/null
  echo "Order of Ecclesia is starting. Play as long as you like; this session's files go to $HERE/logs"
  exit 0
fi

# One run at a time: two would share the GPU and the sound, and the first to end would load the menu over the other
LOCK=/tmp/ooe-native.lock
if ! mkdir "$LOCK" 2>/dev/null; then
  OTHER="$(cat "$LOCK/pid" 2>/dev/null)"
  if [ -n "$OTHER" ] && grep -q run_ooe "/proc/$OTHER/cmdline" 2>/dev/null; then
    echo "It is already running. Wait for it to end, or stop it with: kill $OTHER"
    exit 1
  fi
  mkdir -p "$LOCK"
fi
echo $$ > "$LOCK/pid"

# The log is written in memory (the SD card is slow) and copied here after every part
NAME="ooe-$(date +%Y%m%d-%H%M%S).log"
WORK="/tmp/ooe-native-$$"
mkdir -p "$WORK"
LOG="$WORK/$NAME"
GAME=

mister_cmd() {
  # MiSTer's main program reads the commands; without it the write would block
  ( echo "$1" > /dev/MiSTer_cmd ) & CMD=$!
  sleep 1; kill $CMD 2>/dev/null
}

finish() {
  trap - EXIT INT TERM HUP
  if [ -n "$GAME" ]; then
    kill "$GAME" 2>/dev/null
    wait "$GAME" 2>/dev/null
  fi
  echo "Back to MiSTer's menu ..." | tee -a "$LOG"
  mister_cmd "load_core /media/fat/menu.rbf"
  [ -f "$WORK/inputs" ] && cp "$WORK/inputs" "$HERE/${NAME%.log}.inputs"
  [ -f "$WORK/frames" ] && cp "$WORK/frames" "$HERE/${NAME%.log}.frames"
  [ -f "$WORK/driver" ] && cp "$WORK/driver" "$HERE/${NAME%.log}.driver"
  cp "$LOG" "$HERE/$NAME" && rm -rf "$WORK"
  rm -rf "$LOCK"
  echo "Send back: $HERE/$NAME"
}
trap finish EXIT
trap 'exit 1' INT TERM HUP

echo "Loading the Pinedra SDK core ..." | tee -a "$LOG"
mister_cmd "load_core $HERE/core/PinedraSDK.rbf"
sleep 8

grep -iE "^ *(\[|vsync_adjust|video_mode|direct_video|vga_scaler|vrr_mode)" /media/fat/MiSTer.ini >> "$LOG" 2>/dev/null
echo "version $(cat "$HERE/VERSION" 2>/dev/null)" >> "$LOG"

# What every program has used of the CPU so far, in 1/100 s: <pid>:<name> <ticks>
ticks() {
  cat /proc/[0-9]*/stat 2>/dev/null | awk '{ pid = $1; name = $0; sub(/^[^(]*\(/, "", name); sub(/\) [^)]*$/, "", name); gsub(/ /, "_", name)
    rest = $0; sub(/^.*\) /, "", rest); split(rest, f, " "); print pid ":" name, f[12] + f[13] }'
}

cd "$HERE"
# The host keeps its settings and console file under XDG folders; /root/.local is read-only on the MiSTer
mkdir -p "$HERE/config" "$HERE/state"
run() {
  TITLE="$1"; T="$2"; shift 2
  FROM=$(wc -l < "$LOG")
  echo "== $TITLE, $T s" | tee -a "$LOG"
  env LD_LIBRARY_PATH="$HERE/lib" XDG_CONFIG_HOME="$HERE/config" XDG_STATE_HOME="$HERE/state" DOS_MISTER_PINEDRA=1 \
    NITROSDK_PC_INTERPOLATE=off \
    PND_FRAMES_AHEAD="${PND_FRAMES_AHEAD-1}" PND_CORE_AHEAD="${PND_CORE_AHEAD-1}" DOS_FRAME_LOG="$WORK/frames" \
    PND_HUD="${PND_HUD:-1}" DOS_SCREENS="${DOS_SCREENS:-pip}" \
    "$@" \
    timeout -s USR1 -k 5 "$T" ${PROFILE:+env "LD_PRELOAD=$PROFILE"} "$HERE/nitrosdk-pc" "$HERE/ooe_module.so" "$ROM" >> "$LOG" 2>&1 &
  GAME=$!
  wait $GAME
  echo "exit code $?" >> "$LOG"
  GAME=
  cp "$LOG" "$HERE/$NAME"
  tail -n +$((FROM + 1)) "$LOG" | grep -E "^\[dos-speed|exit code|Crashed|no new frame" | tail -n ${LINES_SHOWN:-4}
}

# One line in $WORK/summary for the run whose log starts after line AT: from frame 300 on, the average, the lowest 5 seconds, the late
# frames by cause (as tools/frame_times.py), the game thread's median and 99 %, the sound's gaps after the first
# 5 s, and what stopped the run or makes it not count (BAD)
report() { # WHAT ROOM SCRIPT
  BAD=$(tail -n +$((AT + 1)) "$LOG" | awk -v room="$2" '/no new frame/ { print "HUNG" } /Crashed/ { print "CRASHED" } /nimplemented/ { print "UNIMPLEMENTED" }
    /^exit code/ && $3 != 0 { print "exit " $3 } /^ooe-room/ && room != "-" && $5 != 8 { print "NOT-IN-GAME" }' | sort -u | tr '\n' ' ')
  if [ -s "$WORK/frames" ]; then
    awk -F, 'NR > 1 && $1 >= 300 { print $3 }' "$WORK/frames" | sort -n > "$WORK/cpu"
    CPU=$(awk '{ v[NR] = $1 } END { if (NR) printf "%5.1f %5.1f", v[int(NR / 2) + 1], v[int(NR * 99 / 100) + 1] }' "$WORK/cpu")
    TIMES=$(awk -F, 'NR > 1 && $1 >= 300 && NF > 6 { if (n++) { d = $2 - p; if (d > 25) { if ($3 > 16.7) g++; else if ($5 > 14) w++; else o++ } } else s = $2
        p = $2; t[n] = $2; if (n > 300) { f = 300000 / (t[n] - t[n - 300]); if (!lo || f < lo) lo = f } }
      END { if (n > 1) printf "%5.1f %5.1f late %d/%d/%d", (n - 1) * 1000 / (p - s), lo, g, w, o }' "$WORK/frames")
    GAPS=$(tail -n +$((AT + 1)) "$LOG" | awk '/sound gaps/ { sub(/.*sound gaps /, ""); v = $1 + 0; if (!n++) a = v; b = v } END { print b - a }')
    printf '%-17s %-9s %-5s fps %s, game ms %s, gaps %s %s%s\n' "$1" "$(echo "$2" | cut -d: -f1-3)" "$3" "$TIMES" "$CPU" "$GAPS" "$BAD" "$ASIDE" >> "$WORK/summary"
  else
    printf '%-17s %-9s %-5s NO FRAMES %s\n' "$1" "$2" "$3" "$BAD" >> "$WORK/summary"
  fi
}

if [ "$SECS" = measure ]; then
  # The same presses as the tests on the PC (tools/check/port.env, STORY): the language, the film for a few seconds, a new
  # game on file 1 named "0", the voiced talk in the prologue, then the first rooms, walking, jumping and attacking. The DS's
  # clock waits for the work, so they land on the same frames every time. The save goes next to the ROM's name, so the
  # ROM gets one in $WORK: the run starts without a save, and yours stays as it is
  { uname -a; ls -la "$HERE"; env | grep -E "^(DOS|PND|NITROSDK|OOE)_"; } >> "$LOG" 2>&1
  ln -s "$ROM" "$WORK/measure.nds"
  ROM="$WORK/measure.nds"
  PRESSES="60:A*6,700:START,1200:START,1400:START*6,1700:A,1800:A,1900:A,2000:A,2100:A,2200:START,2300:START,2420:START"
  F=2700; while [ $F -le 6300 ]; do PRESSES="$PRESSES,$F:A"; F=$((F + 60)); done
  PRESSES="$PRESSES,6400:START"
  F=6700; while [ $F -lt 9000 ]; do PRESSES="$PRESSES,$F:RIGHT*300,$((F + 310)):LEFT*140"; F=$((F + 460)); done
  F=6720; while [ $F -lt 9000 ]; do PRESSES="$PRESSES,$F:B*12,$((F + 20)):Y*4"; F=$((F + 45)); done
  PROFILE="$HERE/lib/libpcprof.so"
  LINES_SHOWN=50 run "the prologue and the first rooms, fixed clock" 300 NITROSDK_PC_FIXED_TIME=12:00 NITROSDK_PC_EXIT_FRAME=9000 \
    XDG_CONFIG_HOME="$WORK" XDG_STATE_HOME="$WORK" NITROSDK_PC_AUTOPRESS="$PRESSES" \
    DOS_PROFILE_FROM="${PROFILE_FROM:-2700}" PCPROF_OUT="$WORK/profile"
  [ -f "$WORK/profile" ] && cp "$WORK/profile" "$HERE/${NAME%.log}.profile"
elif [ "$SECS" = tour ] || [ "$SECS" = play ]; then
  # Places in the game by the module's test room (OOE_TEST_ROOM, port/ooe_module/ooe_boot.c), chosen by a scan of every
  # room on the PC (docs/decomp-notes.md, tools/ooe_rooms.txt). Each starts from a new game's data (every boss alive)
  # with a level 30 Shanoa who can't die, and two glyphs that draw much. A place is <name>,<script>,<area>:<sector>:
  # <room>[:<x>:<y>]; the script is storm (both glyphs without pause), walk, right (through the doors) or still.
  # TOUR_ROOMS="..." picks others, a plain <area>:<sector>:<room>[:<x>:<y>] is a storm
  # Five doors in a row, the most enemies (Ruvas Forest, 15 screens wide), many in little space, the most 3D, the most textures of a common
  # room, Kalidus Channel's water (slow until its DMA wait was fixed), a warp room; then Maneater, Eligor, Rusalka and Dracula
  TOUR="doors,right,0:0:5 wide,storm,4:0:4 enemies,storm,17:0:10 3d,storm,6:0:15 textures,storm,5:0:2 water,storm,6:0:2 warp,walk,8:2:4
    maneater,storm,17:0:7:128:160 eligor,storm,0:8:14:128:160 rusalka,storm,7:1:2:256:160 dracula,storm,0:11:0:100:160:0:16"
  # A big room, the most things alive, a quiet room; then Arthroverta (the most textures), Blackmore, Death,
  # Brachyura (in Boss Rush mode, where he comes by himself)
  FULL="big,storm,10:0:17 crowd,storm,0:10:2 quiet,still,0:10:7 statue,storm,7:0:21 arthrov,storm,18:0:19:128:160
    blackmore,storm,0:2:12:128:160 death,storm,0:6:20:128:160 brachyura,storm,9:0:5:128:2650:0:16"
  # The slowest three so far. By the PC only, until the first tour on the MiSTer says which they are
  QUICK="3d,storm,6:0:15 warp,walk,8:2:4 rusalka,storm,7:1:2:256:160"

  PLAYED="$HERE/played" # a place's buttons as the user pressed them, where Shanoa was each second, and the save of that run
  KIND="${2:-tour}" FRAMES=3660
  [ "$SECS" = play ] && KIND=play
  case "$KIND" in
    play)
      PLACES=
      for PLACE in $TOUR; do
        [ $# -lt 2 ] && PLACES="$PLACES $PLACE"
        for WANT in "$@"; do [ "$WANT" = "${PLACE%%,*}" ] && PLACES="$PLACES $PLACE"; done
      done
      [ -n "$PLACES" ] || { echo "play [doors wide enemies 3d textures water warp maneater eligor rusalka dracula]"; exit 1; }
      mkdir -p "$PLAYED" ;;
    quick) PLACES="$QUICK $QUICK"; FRAMES=1860 ;;
    full)  PLACES="$TOUR $FULL" ;;
    soak)  PLACES="soak,storm,${3:?which room: tour soak <area>:<sector>:<room>}"; FRAMES=72000 ;;
    tour)  # two more by the date, so the port isn't tuned to known rooms only
      DAY=$(( $(date +%s) / 86400 )); N=$(wc -l < "$HERE/rooms.txt")
      A=$(sed -n "$(( (DAY * 211) % N + 1 ))p" "$HERE/rooms.txt"); B=$(sed -n "$(( (DAY * 211 + N / 2) % N + 1 ))p" "$HERE/rooms.txt")
      PLACES="$TOUR random-a,walk,$A random-b,walk,$B" ;;
    *) echo "tour [quick|full|soak <room>]"; exit 1 ;;
  esac
  [ -n "$TOUR_ROOMS" ] && PLACES="$TOUR_ROOMS"
  # The save beside the test rooms' ROM: only its settings count (the language). Yours is copied, never written
  SAVE="${ROM%.nds}.sav"
  if [ ! -f "$SAVE" ]; then # none yet: the language chosen on a first start leaves one, in $WORK only
    ln -s "$ROM" "$WORK/first.nds"; GAMEROM="$ROM" ROM="$WORK/first.nds"
    LINES_SHOWN=1 run "a save for the tour" 60 NITROSDK_PC_FIXED_TIME=12:00 NITROSDK_PC_EXIT_FRAME=500 XDG_CONFIG_HOME="$WORK" \
      XDG_STATE_HOME="$WORK" NITROSDK_PC_AUTOPRESS="60:A*6"
    ROM="$GAMEROM" SAVE="$WORK/first.sav"
    [ -f "$SAVE" ] || { echo "No save was made: start the game once first" | tee -a "$LOG"; exit 1; }
  fi
  { uname -a; ls -la "$HERE"; env | grep -E "^(DOS|PND|NITROSDK|OOE)_"; } >> "$LOG" 2>&1
  ln -s "$ROM" "$WORK/tour.nds"
  ROM="$WORK/tour.nds"
  presses() { # SCRIPT FRAMES
    P= F=60 EACH=20; [ "$2" -gt 4000 ] && EACH=60 # a soak's list has to fit in one variable
    case "$1" in
      walk|storm) while [ $F -le "$2" ]; do P="$P,$F:RIGHT*110,$((F + 120)):LEFT*110"; F=$((F + 240)); done ;;
      right) while [ $F -le "$2" ]; do P="$P,$F:RIGHT*200"; F=$((F + 210)); done ;;
    esac
    [ "$1" = still ] || { F=70; while [ $F -le "$2" ]; do P="$P,$F:B*12"; F=$((F + 45)); done; }
    case "$1" in
      walk|right) F=65; while [ $F -le "$2" ]; do P="$P,$F:Y"; F=$((F + EACH)); done ;;
      storm) F=65; while [ $F -le "$2" ]; do P="$P,$F:X*4,$((F + 10)):Y*4"; F=$((F + EACH)); done ;;
    esac
    echo "${P#,}"
  }
  # Each place's frame times and a profile of its run from frame 300 go next to the log, numbered
  PROFILE="$HERE/lib/libpcprof.so"
  [ "$KIND" = play ] && { echo "Take the controller. A place lasts a minute and the next one comes by itself: walk, fight, jump, go through doors"; sleep 5; }
  I=0
  : > "$WORK/summary"
  for PLACE in $PLACES; do
    case "$PLACE" in
      *,*,*) WHAT="${PLACE%%,*}"; REST="${PLACE#*,}"; SCRIPT="${REST%%,*}"; ROOM="${REST#*,}" ;;
      *) WHAT=room SCRIPT=storm ROOM="$PLACE" ;;
    esac
    # Filled up: the middle of the first screen, a new game's data, Shanoa, the two glyphs that draw the most
    case "$ROOM" in
      *:*:*:*:*:*:*) SPEC="$ROOM:43:28" ;;
      *:*:*:*:*) SPEC="$ROOM:0:0:43:28" ;;
      *) SPEC="$ROOM:128:96:0:0:43:28" ;;
    esac
    I=$((I + 1))
    cp "$SAVE" "$WORK/tour.sav"
    rm -f "$WORK/profile" "$WORK/frames" "$WORK/inputs" "$WORK/path"
    # The buttons: the user's now, the user's from played/ (only for the same room), or the script's
    REC="$PLAYED/$WHAT" SCRIPTED=1
    if [ "$KIND" = play ]; then
      SCRIPT=play SCRIPTED= BUTTONS="NITROSDK_PC_INPUT_LOG=$WORK/inputs"
    elif [ -z "$TOUR_SCRIPTED" ] && [ "$KIND" != soak ] && [ -s "$REC.inputs" ] && [ "$(cat "$REC.room" 2>/dev/null)" = "$SPEC" ]; then
      SCRIPT=yours SCRIPTED= BUTTONS="NITROSDK_PC_AUTOPRESS=@$REC.inputs"
      cp "$REC.sav" "$WORK/tour.sav"
    fi
    [ -n "$SCRIPTED" ] && BUTTONS="NITROSDK_PC_AUTOPRESS=$(presses "$SCRIPT" $FRAMES)"
    AT=$(wc -l < "$LOG")
    ticks > "$WORK/ticks"
    LINES_SHOWN=2 run "tour $I: $WHAT, room $ROOM, $SCRIPT" $((FRAMES / 50 + 30)) NITROSDK_PC_FIXED_TIME=12:00 NITROSDK_PC_EXIT_FRAME=$FRAMES \
      XDG_CONFIG_HOME="$WORK" XDG_STATE_HOME="$WORK" "$BUTTONS" OOE_TEST_ROOM="$SPEC" \
      DOS_FRAME_LOG="$WORK/frames" DOS_PROFILE_FROM=300 PCPROF_OUT="$WORK/profile"
    # Where Shanoa was each second: kept with a recording, and compared when it is played again
    tail -n +$((AT + 1)) "$LOG" | sed -n 's/^ooe-room: \([0-9]* [0-9:]*\) .* at \([-0-9,]*\) .*/\1 \2/p' > "$WORK/path"
    ASIDE=
    if [ "$SCRIPT" = play ] && [ -s "$WORK/inputs" ] && [ "$(wc -l < "$WORK/path")" -ge 55 ]; then
      cp "$WORK/inputs" "$REC.inputs"; cp "$WORK/path" "$REC.path"; cp "$SAVE" "$REC.sav"; echo "$SPEC" > "$REC.room"
      cat "$HERE/VERSION" > "$REC.version" 2>/dev/null
    elif [ "$SCRIPT" = play ]; then
      ASIDE="NOT-KEPT (no buttons, or cut short)"
    elif [ "$SCRIPT" = yours ]; then
      ASIDE=$(awk 'NR == FNR { a[NR] = $0; next } !at && $0 != a[FNR] { at = FNR } END { print at ? "off your path from second " at : "on your path" }' "$REC.path" "$WORK/path")
    fi
    # What else ran meanwhile: something takes the game's core for 10 to 20 ms about once a second
    ticks | awk 'NR == FNR { a[$1] = $2; next } $2 - a[$1] > 0 { print $2 - a[$1], $1 }' "$WORK/ticks" - | sort -rn | head -n 8 |
      awk '{ s = s " " $2 "=" $1 } END { print "other programs, 1/100 s:" s }' >> "$LOG"
    report "$WHAT" "$ROOM" "$SCRIPT"
    [ -f "$WORK/frames" ] && mv "$WORK/frames" "$HERE/${NAME%.log}-$I.frames"
    [ -f "$WORK/profile" ] && mv "$WORK/profile" "$HERE/${NAME%.log}-$I.profile"
  done
  { echo "== tour: fps average and lowest 5 s, late frames by cause (game/drawing/screen), game thread's median and 99 %, sound gaps"
    cat "$WORK/summary"; } | tee -a "$LOG"
  [ "$KIND" = play ] && echo "Your buttons are in $PLAYED: the next tour plays them"
elif [ "$SECS" = shop ]; then
  # Event flags 42 (Jacob rescued, so that the shop is open), 7 and 8; any flag brings the gold (OOE_TEST_ROOM, ooe_boot.c)
  MINUTES="${2:-5}"
  case "$MINUTES" in *[!0-9]*|"") echo "shop [minutes]"; exit 1 ;; esac
  SAVE="${ROM%.nds}.sav"
  ln -s "$ROM" "$WORK/shop.nds"
  ROM="$WORK/shop.nds"
  [ -f "$SAVE" ] && cp "$SAVE" "$WORK/shop.sav" && cp "$SAVE" "$HERE/${NAME%.log}.sav"
  echo "Take the controller: $MINUTES minutes in Wygol, then it ends by itself"
  run "Jacob's shop" $((MINUTES * 60 + 60)) NITROSDK_PC_FIXED_TIME=12:00 NITROSDK_PC_EXIT_FRAME=$((MINUTES * 3600)) \
    XDG_CONFIG_HOME="$WORK" XDG_STATE_HOME="$WORK" NITROSDK_PC_INPUT_LOG="$WORK/inputs" \
    OOE_TEST_ROOM="1:1:0:640:320:0:0:43:28::42:7:8"
elif [ "$SECS" = modes ]; then
  # Each run is a recording made on the PC, on the fixed clock, so its buttons land on the same frames here. It got to the right
  # place if the game loaded the same overlays in the same order. The saves are made here: "any" by choosing the language,
  # "made" by the shop's run, which saves at the statue
  LIST="$HERE/modes/modes.txt"
  [ -f "$LIST" ] || { echo "The folder modes/ is missing: copy it over too"; exit 1; }
  shift
  PLACES= NEEDS=
  for NAMED in $(grep -v '^#' "$LIST" | cut -d'|' -f1); do
    [ $# = 0 ] && PLACES="$PLACES $NAMED"
    for WANT in "$@"; do
      [ "$WANT" = "$NAMED" ] && { PLACES="$PLACES $NAMED"; grep -q "^$NAMED|[0-9]*|made|" "$LIST" && NEEDS=1; }
    done
  done
  [ -n "$PLACES" ] || { echo "modes [$(grep -v '^#' "$LIST" | cut -d'|' -f1 | tr '\n' ' ')]"; exit 1; }
  case " $PLACES " in *" shop "*) ;; *) [ -n "$NEEDS" ] && PLACES="shop $PLACES" ;; esac
  { uname -a; ls -la "$HERE"; env | grep -E "^(DOS|PND|NITROSDK|OOE)_"; } >> "$LOG" 2>&1
  GAMEROM="$ROM"
  ln -s "$GAMEROM" "$WORK/first.nds"
  ROM="$WORK/first.nds"
  LINES_SHOWN=1 run "a save for the tests" 60 NITROSDK_PC_FIXED_TIME=12:00 NITROSDK_PC_EXIT_FRAME=500 XDG_CONFIG_HOME="$WORK" \
    XDG_STATE_HOME="$WORK" NITROSDK_PC_AUTOPRESS="60:A*6"
  [ -f "$WORK/first.sav" ] || { echo "No save was made" | tee -a "$LOG"; exit 1; }
  ln -s "$GAMEROM" "$WORK/mode.nds"
  ROM="$WORK/mode.nds"
  I=0 GOOD=0
  : > "$WORK/summary"
  for WHAT in $PLACES; do
    I=$((I + 1))
    LINE="$(grep "^$WHAT|" "$LIST")"
    FRAMES="$(echo "$LINE" | cut -d'|' -f2)" KIND="$(echo "$LINE" | cut -d'|' -f3)" SETTING="$(echo "$LINE" | cut -d'|' -f4)"
    [ "$SETTING" = - ] && SETTING=OOE_NONE=1
    rm -f "$WORK/frames" "$WORK/mode.sav"
    case "$KIND" in
      any) cp "$WORK/first.sav" "$WORK/mode.sav" ;;
      made) [ -f "$WORK/made.sav" ] && cp "$WORK/made.sav" "$WORK/mode.sav" ;;
    esac
    AT=$(wc -l < "$LOG")
    LINES_SHOWN=1 run "modes $I: $WHAT" $((FRAMES / 30 + 60)) NITROSDK_PC_FIXED_TIME=12:00 NITROSDK_PC_EXIT_FRAME=$FRAMES \
      XDG_CONFIG_HOME="$WORK" XDG_STATE_HOME="$WORK" "$SETTING" NITROSDK_PC_AUTOPRESS="@$HERE/modes/$WHAT.inputs"
    [ "$WHAT" = shop ] && [ -f "$WORK/mode.sav" ] && cp "$WORK/mode.sav" "$WORK/made.sav"
    WENT="$(tail -n +$((AT + 1)) "$LOG" | sed -n 's/^ooe: overlay \([0-9]*\) loaded.*/\1/p' | tr '\n' ' ')"
    ASIDE="as on the PC"
    [ "${WENT% }" = "$(echo "$LINE" | cut -d'|' -f5)" ] || ASIDE="NOT AS ON THE PC (overlays $WENT)"
    report "$WHAT" - "$KIND"
    if [ -z "$BAD" ] && [ "$ASIDE" = "as on the PC" ] && [ -s "$WORK/frames" ]; then GOOD=$((GOOD + 1)); fi
    [ -f "$WORK/frames" ] && mv "$WORK/frames" "$HERE/${NAME%.log}-$I.frames"
  done
  { echo "== modes: $GOOD of $I got through as on the PC. fps average and lowest 5 s, late frames by cause (game/drawing/screen), game thread's median and 99 %, sound gaps"
    cat "$WORK/summary"; } | tee -a "$LOG"
elif [ "$SECS" = replay ]; then
  RUN="$HERE/$(basename "${2:-none}")"
  RUN="${RUN%.inputs}"
  # A run started from MiSTer's menu (play.sh) is in logs/
  [ -f "$RUN.inputs" ] || RUN="$HERE/logs/$(basename "$RUN")"
  [ -f "$RUN.inputs" ] || { echo "No such run: $(basename "$RUN").inputs, here or in logs/"; exit 1; }
  CLOCK="$(sed -n 's/^clock //p' "$RUN.log" | head -n 1)"
  echo "replay of $RUN, clock $CLOCK" >> "$LOG"
  ln -s "$ROM" "$WORK/measure.nds"
  ROM="$WORK/measure.nds"
  [ -f "$RUN.sav" ] && cp "$RUN.sav" "$WORK/measure.sav"
  FROM="${3:-6500}" TO="${4:-15000}"
  PROFILE="$HERE/lib/libpcprof.so"
  LINES_SHOWN=60 run "replay, fixed clock" $((TO / 50 + 120)) NITROSDK_PC_FIXED_TIME="$CLOCK" NITROSDK_PC_EXIT_FRAME="$TO" \
    XDG_CONFIG_HOME="$WORK" XDG_STATE_HOME="$WORK" NITROSDK_PC_AUTOPRESS="@$RUN.inputs" \
    PND_FRAMELOG="$WORK/driver" DOS_PROFILE_FROM="$FROM" PCPROF_OUT="$WORK/profile"
  [ -f "$WORK/profile" ] && cp "$WORK/profile" "$HERE/${NAME%.log}.profile"
else
  # The DS's clock waits for the work. With the real clock a frame falls due every 16.7 ms whether or not the last one
  # is done, and while frames take longer than that the game's own code hardly gets to run: a black screen
  CLOCK="$(date +%H:%M)"
  echo "clock $CLOCK" >> "$LOG"
  SAVE="${ROM%.nds}.sav"
  [ -f "$SAVE" ] && cp "$SAVE" "$HERE/${NAME%.log}.sav"
  run "Order of Ecclesia" "$SECS" NITROSDK_PC_FIXED_TIME="$CLOCK" NITROSDK_PC_INPUT_LOG="$WORK/inputs"
fi
