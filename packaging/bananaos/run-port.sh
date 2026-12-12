#!/bin/sh
# Portable Ports entry for the aarch64 BananaOS build.
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
for b in /sys/class/backlight/*; do
  [ -w "$b/bl_power" ] && echo 0 > "$b/bl_power" 2>/dev/null
done
rm -f /run/banana/panel-off 2>/dev/null
cd "$SELF" || exit 1
export SDL_VIDEODRIVER=dummy
export SDL_BANANA_PANELS=stack
exec ./manganana --banana >> "$SELF/run.log" 2>&1
