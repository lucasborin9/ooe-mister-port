#!/usr/bin/env bash
# mock_run.sh ID ARGS...: mister/native/run_ooe.sh ARGS on a mock SD card (/tmp/mockm/ID), the host of port.env under qemu with its
# drawing stubbed: does the script itself work, and does it leave the save alone? Several IDs may run at once. In the container:
#   docker exec ooe-mister-build bash /port/tools/check/mock_run.sh a modes film albus     (TOUR_ROOMS=... for a tour)
id=$1; shift; M=/tmp/mockm/$id; rm -rf $M; mkdir -p $M/lib $M/core $M/modes
sed "s#/tmp/ooe-native.lock#/tmp/ooe-native.lock.$id#; s/^sleep 8/sleep 0/" /port/mister/native/run_ooe.sh > $M/run_ooe.sh; cp /port/mister/native/settings.sh $M; echo t > $M/VERSION
cp /port/tools/check/modes.txt $M/modes/; cp /port/tools/check/menus/*.inputs $M/modes/; echo "0:0:5" > $M/rooms.txt
. /port/tools/check/port.env; R="$M/Castlevania - Order of Ecclesia (USA) (En,Fr)"; ln -s "$ROM" "$R.nds"; [ -n "$MOCK_SAVE" ] && cp "$MOCK_SAVE" "$R.sav" || echo mine > "$R.sav"; export MOCK_HOST="$HOST" MOCK_MODULE="$MODULE"
cat > $M/nitrosdk-pc <<'W'
#!/bin/bash
unset DOS_MISTER_PINEDRA LD_PRELOAD DOS_PROFILE_FROM PCPROF_OUT
export LD_LIBRARY_PATH=/src/armhf-prefix/lib NITROSDK_PC_HEADLESS=1 NITROSDK_PC_UNPACED=1 SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy DOS_NSP_FAKE_DISPLAY=gpu DOS_GPU_THREAD=0
exec qemu-arm -cpu cortex-a9 -L /usr/arm-linux-gnueabihf "$MOCK_HOST" "$MOCK_MODULE" "$2"
W
chmod +x $M/nitrosdk-pc; s=$(sha1sum < "$R.sav")
sh $M/run_ooe.sh "$@" > $M/out.txt 2>&1; echo "##### $id exit $?, save untouched: $([ "$s" = "$(sha1sum < "$R.sav")" ] && echo yes || echo NO)"; sed -n '/^== modes:\|^== tour: fps/,$p' $M/out.txt | cut -c1-200; [ -s $M/out.txt ] || echo EMPTY
