#!/usr/bin/env bash
# Decompilation workspace setup, "bring your own ROM" style.
# Everything taken from the ROM is generated locally and never committed:
#   ~/ooe-mister/decomp/extracted/  ROM contents (dsd rom extract)        -> .gitignore
#   ~/ooe-mister/decomp/build/      delinked objects, linker scripts       -> .gitignore
#   decomp/config/     dsd project config (addresses, names)  -> committed
# Run inside WSL: bash tools/decomp/setup_decomp.sh [path/to/rom.nds]
set -euo pipefail

PORT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="${OOE_SRC:-$HOME/ooe-mister/src}"
ROM="${1:-$SRC/Roms/Castlevania - Order of Ecclesia (USA) (En,Fr).nds}"
ROM_SHA1="f9ebf006a489b8c9391e8d1fd05ec6b9cef6fd7b"   # Order of Ecclesia (USA), YR9E
# The workspace is on WSL's own disk (dsd takes a minute on the Windows drive, seconds here); only its config is copied
# into the repository
W="${OOE_DECOMP:-$HOME/ooe-mister/decomp}"

# Pinned ds-decomp (the version DoS used, Linux build).
DSD="${DSD:-$SRC/tools/dsd}"
DSD_URL="https://github.com/AetiasHax/ds-decomp/releases/download/v0.12.1/dsd-linux-x86_64"
DSD_SHA256="256edde804dd8e5d7bc4c0e4187f85244ee4cd1f42bb427502e01fda6af43ceb"

[[ -f "$ROM" ]] || { echo "ROM not found: $ROM (supply your own dump)" >&2; exit 1; }
echo "$ROM_SHA1  $ROM" | sha1sum -c --quiet - || { echo "Wrong ROM: need Order of Ecclesia (USA), SHA-1 $ROM_SHA1" >&2; exit 1; }

if [[ ! -x "$DSD" ]]; then
  mkdir -p "$(dirname "$DSD")"
  curl -sSL -o "$DSD.tmp" "$DSD_URL"
  echo "$DSD_SHA256  $DSD.tmp" | sha256sum -c --quiet - && mv "$DSD.tmp" "$DSD" && chmod +x "$DSD"
fi
echo "$DSD_SHA256  $DSD" | sha256sum -c --quiet -

mkdir -p "$W"
[[ -d "$W/config" || ! -d "$PORT/decomp/config" ]] || cp -r "$PORT/decomp/config" "$W/config"
if [[ ! -f "$W/extracted/config.yaml" ]]; then
  echo "[decomp] extracting ROM"
  "$DSD" rom extract --rom "$ROM" --output-path "$W/extracted" > "$W/extract.log" 2>&1
fi
if [[ ! -f "$W/config/arm9/config.yaml" ]]; then
  echo "[decomp] initialising dsd project in decomp/config"
  "$DSD" init --rom-config "$W/extracted/config.yaml" --output-path "$W/config" \
      --build-path "$W/build" > "$W/init.log" 2>&1 || true
fi
echo "[decomp] delinking and generating linker scripts"
(cd "$W/config" && "$DSD" delink -c arm9/config.yaml > "$W/delink.log" 2>&1 \
                && "$DSD" lcf -c arm9/config.yaml > "$W/lcf.log" 2>&1)
echo "[decomp] modules: $(grep -c -E '^\s+(- id:|name: main)' "$W/config/arm9/config.yaml" || true)," \
     "objects: $(find "$W/build" -name '*.o' | wc -l)," \
     "functions: $(cat "$W"/config/arm9/symbols.txt "$W"/config/arm9/*/symbols.txt "$W"/config/arm9/overlays/*/symbols.txt 2>/dev/null | grep -c 'kind:function')"
mkdir -p "$PORT/decomp/config"
rsync -a --checksum "$W/config/" "$PORT/decomp/config/"
