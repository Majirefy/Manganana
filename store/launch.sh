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

# Manganana is a dual-panel app: only --banana-egl / --banana-drm drive both
# DSI panels and read the pad/touch digitizer from evdev. The bare binary is
# the desktop SDL-window path (one panel, keyboard/mouse only), which looks
# frozen on the handheld and leaves the bottom panel black. Keep SDL's video
# backend away from DRM so the EGL/GLES presenter can take master.
export SDL_VIDEODRIVER=dummy
mkdir -p cache config

LOG="$SELF_DIR/manganana.log"
"$SELF_DIR/bin/manganana" --banana-egl "$@" >> "$LOG" 2>&1
rc=$?
if [ "$rc" -ne 0 ]; then
  echo "launch: --banana-egl exited $rc, trying --banana-drm fallback" >> "$LOG"
  "$SELF_DIR/bin/manganana" --banana-drm "$@" >> "$LOG" 2>&1
  rc=$?
fi
exit $rc
