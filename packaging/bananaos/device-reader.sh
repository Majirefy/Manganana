#!/bin/sh
# RG DS Plus test launcher. Install as /data/roms/ports/Manganana.sh.
# run-port may switch one panel off; restore both before taking the display.
for b in /sys/class/backlight/*; do
  [ -w "$b/bl_power" ] && echo 0 > "$b/bl_power" 2>/dev/null
done
rm -f /run/banana/panel-off 2>/dev/null
cd /data/manganana-test || exit 1
export SDL_VIDEODRIVER=dummy
export SDL_BANANA_PANELS=stack
exec ./manganana --banana --reader-demo --animation 2 --slow-anim >> /data/manganana-test/run.log 2>&1
