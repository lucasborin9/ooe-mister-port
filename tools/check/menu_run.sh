#!/usr/bin/env bash
# menu_run.sh OUT.png [NAME...]: plays the recorded button runs of menus.txt (menus/NAME.inputs, made with drive.py) again:
# the online menus, bonus modes, shop, French, Barlowe. Each runs twice, by itself: with the software renderer, whose last
# pictures go on OUT.png in the order printed, and the MiSTer's way (the GPU path, its drawing stubbed), which tells the
# screens that the CPU would draw. Look at the picture: a run that ends proves little. JOBS (4) at once. Run it in WSL.
# Saves, in the container's $SAVES: new.sav (a game saved early in slot 1), wygol.sav (saved in the village) and shop.sav (the
# same with an item on display in Jacob's shop, which the "shop" run makes from any save). They hold game data: not in the repo.
# SPIN: NITROSDK_PC_SPIN_GIVE_UP, empty for the MiSTer's own value.
. "$(dirname "$0")/lib.sh"
HOST=${HOST_BIN:-$HOST} MODULE=${MODULE_SO:-$MODULE} SAVES=${SAVES:-/src/w-features/saves} D=${WORK:-/tmp/menus}
out=${1:?picture}; shift
tools=$(dirname "$CHECK"); list=$CHECK/menus.txt
names=("$@"); [ $# = 0 ] && mapfile -t names < <(grep -v '^#' "$list" | cut -d'|' -f1 | tr -d ' ')
docker exec "$CONTAINER" mkdir -p "$D/inputs"
for n in "${names[@]}"; do docker cp -q "$CHECK/menus/$n.inputs" "$CONTAINER:$D/inputs/"; done
docker cp -q "$tools/wsl/shots.py" "$CONTAINER:$D/"
one() {
  local n=$1 save frames set
  IFS='|' read -r _ save frames set _ < <(grep "^$n " "$list")
  save=${save// /} frames=${frames// /} set=${set// /}
  [ "$save" = - ] && save= || save=$SAVES/$save.sav
  [ "$set" = - ] && set=DOS_NONE=1
  local soft="LD_LIBRARY_PATH=/src/armhf-prefix/lib NITROSDK_PC_HEADLESS=1 NITROSDK_PC_UNPACED=1 NITROSDK_PC_FIXED_TIME=12:00 ${SPIN:+NITROSDK_PC_SPIN_GIVE_UP=$SPIN}"
  host_run "$D/$n-soft" "$frames" 300 "$save" "@$D/inputs/$n.inputs" $soft "$set" NITROSDK_PC_SCREENSHOTS="$D/$n-shots" \
    NITROSDK_PC_SCREENSHOT_EVERY=20 NITROSDK_PC_SCREENSHOT_SIZE=ds NITROSDK_PC_DRAW_SHOTS_ONLY=1
  host_run "$D/$n-gpu" "$frames" 300 "$save" "@$D/inputs/$n.inputs" $soft "$set" DOS_NSP_FAKE_DISPLAY=gpu DOS_GPU_WHY=1 \
    DOS_GPU_THREAD=0 DOS_FRAME_LOG="$D/$n-gpu/frames"
}
for n in "${names[@]}"; do
  docker exec "$CONTAINER" sh -c "rm -rf $D/$n-shots; mkdir -p $D/$n-shots"
  one "$n" </dev/null &
  while (($(jobs -rp | wc -l) >= ${JOBS:-4})); do wait -n; done
done
wait
docker exec "$CONTAINER" bash -c '
  D=$1; shift; pics=()
  for n; do
    p=$(ls $D/$n-shots/*.bmp | tail -1); pics+=("$p")
    # the last field of the frame log counts the screens drawn in software
    echo "$n: ended $(cat $D/$n-soft/status)/$(cat $D/$n-gpu/status), last picture $(basename "$p" .bmp), CPU screens $(tail -1 $D/$n-gpu/frames | sed "s/.*,//")"
    grep -a -h -i -E "nimplemented|crash|fatal|out of memory|no new frame|software|drawn on the CPU|waited|isn.t as expected" $D/$n-soft/run.txt $D/$n-gpu/run.txt | cut -c1-230 | sort | uniq -c | head -${N:-12}
  done
  python3 $D/shots.py $D/sheet.png 5 1 "${pics[@]}"' _ "$D" "${names[@]}"
docker cp -q "$CONTAINER:$D/sheet.png" "$out"
