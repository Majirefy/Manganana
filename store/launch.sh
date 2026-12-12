#!/bin/sh
# BananaOS Store launcher for Manganana.
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$SELF_DIR" || exit 1

# Some firmware releases park the panels in a low-power state before handing
# the display to a Store app. Restore panel power the same way Ports do.
BL=$(cat /run/banana/panel-off 2>/dev/null)
if [ -n "$BL" ] && [ -w "$BL/bl_power" ]; then
  echo 0 > "$BL/bl_power" 2>/dev/null
  rm -f /run/banana/panel-off
fi

mkdir -p cache config
exec "$SELF_DIR/bin/manganana" "$@" >> "$SELF_DIR/manganana.log" 2>&1
