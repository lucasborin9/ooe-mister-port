#!/usr/bin/env bash
# Name Order of Ecclesia's library functions in decomp/config (docs/decomp-notes.md, "Naming"). Run in WSL after
# setup_decomp.sh, on the config dsd made (it starts from commit 41a237b's). ROM-derived work files stay in $W.
#   dosmatch.py  OoE against PoR's and DoS's named functions, by blanked instructions
#   libalign.py  against pokediamond in link order, for the SDK (before the game) and NitroSystem (after it)
#   apply_ooe.py libnames_manual_ooe.txt, then those two, into the config
set -euo pipefail
T="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; PORT="$(cd "$T/../.." && pwd)"; BASE=41a237b
SRC="${OOE_SRC:-$HOME/ooe-mister/src}"; W="${OOE_WORK:-$HOME/ooe-mister/work}"; D="${OOE_DECOMP:-$HOME/ooe-mister/decomp}"
LIBREF="${LIBREF:-$HOME/dos-mister/libref}"; DSD="${DSD:-$SRC/tools/dsd}"; mkdir -p "$W"
rm -rf "$D/config"; git -C "$PORT" archive "$BASE" decomp/config | tar x -C "$D" --strip-components=1
(cd "$D/config" && "$DSD" dis -c arm9/config.yaml -a "$W/ooe-asm" -u > "$W/ooe-dis.log" 2>&1)
match() { # NAME short glue: the other game's config and extracted ARM9, copied off the Windows drive once
  local d="$W/$2-decomp"
  if [ ! -d "$W/$2-asm" ]; then mkdir -p "$d/extracted/files"
    (cd "$PORT/../$1 Mister Port/decomp" && tar cf - --exclude=extracted/files config extracted) | tar xf - -C "$d"
    (cd "$d/config" && "$DSD" dis -c arm9/config.yaml -a "$W/$2-asm" -u > "$W/$2-dis.log" 2>&1); fi
  python3 -I "$T/dosmatch.py" "$W/ooe-asm" "$W/$2-asm" --config "$D/config/arm9" --dos-config "$d/config/arm9" \
    --glue "$3" --out "$W/$2-names.txt" --pairs "$W/$2-pairs.txt" > "$W/$2-match.txt"; }
if [ -z "${APPLY_ONLY:-}" ]; then   # APPLY_ONLY=1: only the names again, after libnames_manual_ooe.txt changed
match PoR por "$HOME/por-mister/src/pormod-work/glue.txt" & match DoS dos "$HOME/dos-mister/src/dosmod-work/glue.txt" & wait
align() { # A|B from to
  awk -v a="$2" -v b="$3" '$7 == "ok" && $1 >= a && $1 < b && $2 !~ /^(sub|func)_/ && !s[$2]++ && !t[$1]++ {print $1, $2}' \
    "$W/por-names.txt" "$W/dos-names.txt" > "$W/seeds-$1.txt"
  LIB_RANGES="main:$2-$3" python3 -I "$T/libalign.py" "$W/ooe-asm" "$SRC/pokediamond" "$LIBREF" --config "$D/config/arm9" \
    --manual "$W/seeds-$1.txt" --out "$W/align-$1.txt" > "$W/align-$1.log"; }
align A 0x02000ddc 0x02024900 & align B 0x0208d700 0x0209e000 & wait
fi
python3 -I "$T/apply_ooe.py" "$D/config/arm9" "$W" "$W/ooe-asm"
(cd "$D/config" && "$DSD" delink -c arm9/config.yaml > ../delink.log 2>&1 && "$DSD" lcf -c arm9/config.yaml > ../lcf.log 2>&1)
rsync -a --checksum "$D/config/" "$PORT/decomp/config/"; echo "[names] delink and lcf pass"
