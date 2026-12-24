#!/bin/bash
# ooe_setup.sh - Order of Ecclesia's setup, for MiSTer's Scripts menu (/media/fat/Scripts/ooe_setup.sh).
#
# It finds your ROM and checks it, puts "CV Order of Ecclesia" in MiSTer's menu (_Other) and starts the launcher that
# plays it, now and at every boot. It asks nothing: the display is chosen in play (the right stick, remembered), and
# settings.txt in the game's folder holds the rest (settings.sh lists them), 240 lines for a 15 kHz CRT among them.
# Running it again does no harm.
#   ooe_setup.sh --off    takes the game out of the menu and the launcher out of the boot (the game's folder stays)
# Based on the Pinedra SDK's standalone setup.sh (docs/08-shipping.md, "A standalone port").
PORT_DIR=/media/fat/ooe-native
CORE=ooe-native/core/PinedraSDK
MENU_DIR=/media/fat/_Other
SHORTCUT="CV Order of Ecclesia"
DAEMON="$PORT_DIR/launcher.sh"
ROM_NAME="Castlevania - Order of Ecclesia (USA) (En,Fr).nds"
ROM_SHA1=f9ebf006a489b8c9391e8d1fd05ec6b9cef6fd7b
ROM_SIZE=67108864
STARTUP=${STARTUP:-/media/fat/linux/user-startup.sh}
TAG="[pinedra-port $PORT_DIR]"

has_line() { grep -qF "$TAG" "$STARTUP" 2> /dev/null; }

if [ "${1:-}" = --off ]; then
    [ -x "$DAEMON" ] && "$DAEMON" --stop > /dev/null
    if has_line; then grep -vF -e "$TAG" "$STARTUP" > "$STARTUP.new" && mv "$STARTUP.new" "$STARTUP"; fi
    rm -f "$MENU_DIR/$SHORTCUT.mgl"
    rmdir "$MENU_DIR" 2> /dev/null
    echo "Done: Order of Ecclesia is out of the menu and its launcher no longer starts at boot."
    exit 0
fi

echo "Order of Ecclesia for MiSTer: setup"
echo
[ -f "$PORT_DIR/nitrosdk-pc" ] && [ -f "/media/fat/$CORE.rbf" ] || {
    echo "The game's folder isn't complete: copy ooe-native to /media/fat/ first."
    exit 1
}

# The ROM: in the folder under its name, else the first .nds with the right checksum in the folder or games/NDS,
# copied in under the name the game looks for. Yours stays where it is.
rom_ok() { [ "$(stat -L -c %s "$1" 2> /dev/null)" = "$ROM_SIZE" ] && [ "$(sha1sum "$1" | cut -c1-40)" = "$ROM_SHA1" ]; }
if [ -f "$PORT_DIR/$ROM_NAME" ]; then
    if rom_ok "$PORT_DIR/$ROM_NAME"; then
        echo "ROM: checked."
    else
        echo "ROM: $PORT_DIR/$ROM_NAME isn't the USA release this port was made for (or is damaged)."
        echo "     It may not work. The right one has SHA-1 $ROM_SHA1."
    fi
else
    echo "Looking for your ROM ..."
    FOUND=
    while IFS= read -r -d '' F; do
        if rom_ok "$F"; then FOUND=$F; break; fi
    done < <(find "$PORT_DIR" /media/fat/games/NDS /media/fat/games/nds -maxdepth 3 -iname '*.nds' -print0 2> /dev/null)
    if [ -z "$FOUND" ]; then
        echo "No Order of Ecclesia (USA) ROM found. Put yours in $PORT_DIR or /media/fat/games/NDS and run this again."
        exit 1
    fi
    cp "$FOUND" "$PORT_DIR/$ROM_NAME" && echo "ROM: found and checked, $FOUND copied in."
fi

# The menu and the launcher, as the SDK's setup does it
chmod +x "$DAEMON" "$PORT_DIR/play.sh" "$PORT_DIR/run_ooe.sh" "$PORT_DIR/nitrosdk-pc" 2> /dev/null
if ! has_line; then
    mkdir -p "$(dirname "$STARTUP")"
    [ -f "$STARTUP" ] || printf '#!/bin/sh\n' > "$STARTUP"
    [ -n "$(tail -c 1 "$STARTUP")" ] && echo >> "$STARTUP"
    printf '%s\n%s\n' "# $TAG: starts Order of Ecclesia on the Pinedra core (ooe_setup.sh added this)" \
        "[ -x \"$DAEMON\" ] && $DAEMON # $TAG" >> "$STARTUP"
fi
mkdir -p "$MENU_DIR"
printf '<mistergamedescription>\n  <rbf>%s</rbf>\n  <setname>%s</setname>\n</mistergamedescription>\n' \
    "$CORE" "$SHORTCUT" > "$MENU_DIR/$SHORTCUT.mgl"
"$DAEMON"
echo "Done: start the game from MiSTer's menu, $(basename "$MENU_DIR" | sed 's/^_//') > $SHORTCUT."
echo "Map the controller there the first time (A to R3), and Stick 2 in the main menu for the right stick."
echo "On a new game's emblem screen, START goes on without drawing. Touch: hold L2, move with the right stick, R2 touches."
