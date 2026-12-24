#!/usr/bin/env bash
# scan.sh OUT [ROOMS_FILE] [FROM] [TO]: runs each room of a list for 330 frames on the PC and writes a table of numbers
# (docs/room-test.md, section 2). ROOMS_FILE: ooe_rooms.py's list, whose first fields are area:sector:room and WxH.
# JOBS rooms run at once (12); 497 rooms take 5 minutes. REPORT_ONLY=1 makes the table again from the last scan's files.
# The counts are those of frames 150-269 on the fixed clock, so they are the MiSTer's; ms is qemu's game thread, to
# rank with only. A room is entered at its middle, which may be inside a wall: the game then moves the player, or not.
. "$(dirname "$0")/lib.sh"
out=${1:?file}; list=${2:-$HOME/ooe-mister/work/rooms.txt}; from=${3:-1}; to=${4:-100000}
D=/tmp/scan
one() { # ROOM WxH
  local presses="60:Y" f
  for f in 90 130 170 210 250 290; do presses+=",$f:X*4,$((f + 12)):Y*4,$((f + 24)):B*10"; done
  host_run "$D/${1//:/-}" 330 60 "$SAVE" "$presses" $SOFT DOS_NSP_FAKE_DISPLAY=gpu DOS_GPU_THREAD=0 \
    DOS_FRAME_LOG="$D/${1//:/-}/frames" "$ROOM_VAR=$1:$((${2%x*} * 128)):$((${2#*x} * 96)):0:0:$STORM"
}
rooms() { sed -n "${from},${to}p" "$list" | grep -E '^[0-9]+:[0-9]+:[0-9]+ '; }
if [ -z "${REPORT_ONLY:-}" ]; then
  while read -r room size _; do
    one "$room" "$size" < /dev/null &
    while (($(jobs -rp | wc -l) >= ${JOBS:-12})); do wait -n; done
  done < <(rooms)
  wait
fi
rooms | docker exec -i "$CONTAINER" bash -c '
  echo "# room size enemies entities | a frame: polygons, their most, 3D draws, texture uploads, k texels, tiles | most bands of registers, screens drawn in software, sound channels | alive, blend, fog, affine, boss flag, state, qemu ms | what went wrong"
  while read -r room size enemies entities _; do
    d='$D'/${room//:/-}
    a=$(awk -F, "\$1 >= 150 && \$1 < 270 && NF == 19 { if (!n++) s = \$19; c += \$3; p += \$10; if (\$10 > pm) pm = \$10; w += \$11; u += \$12
        t += \$13; ti += \$16; if (\$18 > b) b = \$18; so = \$19 - s }
      END { if (!n) n = 1; printf \"%d %d %d %.1f %.1f %.1f | %d %d\", p / n, pm, w / n, u / n, t / n, ti / n, b, so; printf \" %.1f\", c / n > \"/tmp/scan.ms\" }" "$d/frames")
    r=$(awk "/^ooe-room: 4 /{ e = \$13; s = \$5; f = \$11; h = \$9 } /^ooe-scan/{ b = \$4; g = \$6; x = \$8; ch = \$10 }
      END { printf \"%s | %s %s %s %s %s %s\", ch, e, b, g, x, f, s }" "$d/run.txt")
    bad=$(grep -a -i -E "nimplemented|crash|SIG[A-Z]|fatal|out of memory|wrote past|no new frame" "$d/run.txt" | head -1 | cut -c1-90)
    e=$(cat "$d/status"); [ "$e" = 0 ] || bad="exit $e $bad"
    echo "$room $size $enemies $entities | $a $r$(cat /tmp/scan.ms) | $bad"
  done' > "$out"
grep -vc '^#' "$out"
