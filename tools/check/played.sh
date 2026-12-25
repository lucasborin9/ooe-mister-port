#!/usr/bin/env bash
# played.sh [NAME ...]: plays the user's recordings (played/, from run_ooe.sh play on the MiSTer) on the PC, unpaced, and says
# whether Shanoa stays on the recorded path: x,y and room each second. GIVE_UP=2 stops waits as the MiSTer does.
# With SUMS=<tag> the pictures and the sound are kept as gate.sh does (/tmp/gate-played), BASE=<tag> compares with those.
# (the last frame, 3660, is left out: a run may end before it is summed)
. "$(dirname "$0")/lib.sh"
P="${PLAYED:-$CHECK/../../played}"; D=/tmp/played; G=/tmp/gate-played; bad=0
[ $# -gt 0 ] || set -- $(cd "$P" && ls *.inputs 2>/dev/null | sed 's/\.inputs$//')
[ $# -gt 0 ] || { echo "no recordings in played/"; exit 1; }
docker exec "$CONTAINER" mkdir -p $D $G
one() {
  for x in inputs sav; do docker cp "$P/$1.$x" "$CONTAINER:$D/$1.$x" >/dev/null 2>&1; done
  host_run "$D/run-$1" 3660 400 "$D/$1.sav" "@$D/$1.inputs" $SOFT NITROSDK_PC_SPIN_GIVE_UP="${GIVE_UP:-500}" DOS_NSP_FAKE_DISPLAY=gpu \
    DOS_GPU_SUM="$G/${SUMS:-last}-$1.sum" NITROSDK_PC_AUDIO_DUMP="$G/${SUMS:-last}-$1.raw" "$ROOM_VAR=$(cat "$P/$1.room")"
}
while [ $# -gt 0 ]; do   # six at a time
  NOW=("${@:1:6}"); shift ${#NOW[@]}
  for n in "${NOW[@]}"; do one "$n" & done; wait
  for n in "${NOW[@]}"; do
    docker exec "$CONTAINER" cat "$D/run-$n/run.txt" | sed -n 's/^ooe-room: \([0-9]* [0-9:]*\) .* at \([-0-9,]*\) .*/\1 \2/p' > "/tmp/played-$n.path"
    WHERE=$(awk 'NR == FNR { a[NR] = $0; next } !at && $0 != a[FNR] { at = FNR } END { print at ? "off the path from second " at : FNR ? "on the path" : "NO OUTPUT" }' "$P/$n.path" "/tmp/played-$n.path")
    echo "$n: status $(docker exec "$CONTAINER" cat "$D/run-$n/status"), $WHERE"
    if [ -n "${BASE:-}" ]; then
      for x in sum raw; do docker exec "$CONTAINER" bash -c 'a=$1 b=$2; [ "$3" = raw ] && exec cmp -s "$a" "$b"; cmp -s <(head -n 3659 "$a") <(head -n 3659 "$b")' _ "$G/$BASE-$n.$x" "$G/${SUMS:-last}-$n.$x" $x && echo "  $x same as $BASE" || { echo "  $x DIFFERS from $BASE"; bad=1; }; done
    fi
  done
done
exit $bad
