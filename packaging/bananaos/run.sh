#!/bin/sh
# Manganana launcher for BananaOS-style rootfs.
# Expected layout:
#   /mnt/manganana/manganana
#   /mnt/manganana/assets/
#   /mnt/manganana/lib/   (optional target libs)
set -eu
cd "$(dirname "$0")"
if [ -d lib ]; then
  LD_LIBRARY_PATH="$PWD/lib:${LD_LIBRARY_PATH:-}"
  export LD_LIBRARY_PATH
fi
exec ./manganana "$@"
