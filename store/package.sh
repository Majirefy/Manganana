#!/bin/sh
# Build the self-contained BananaOS Store / Ports zip.
set -eu
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
APP_DIR=$(CDPATH= cd -- "$SELF_DIR/.." && pwd)
VERSION=$(tr -d '[:space:]' < "$APP_DIR/VERSION")
BIN="${MANGANANA_BIN:-$APP_DIR/build/manganana-rg-ds-plus}"
ASSETS="${MANGANANA_ASSETS:-$APP_DIR/assets}"
OUT="${MANGANANA_OUT:-$APP_DIR/dist}"
STAGE="$OUT/pkg"
APP="$STAGE/Manganana"

[ -x "$BIN" ] || { echo "missing aarch64 binary: $BIN (set MANGANANA_BIN)" >&2; exit 1; }
[ -d "$ASSETS" ] || { echo "missing assets: $ASSETS" >&2; exit 1; }
[ -f "$ASSETS/fonts/zpix.ttf" ] || { echo "missing assets/fonts/zpix.ttf" >&2; exit 1; }
[ -f "$ASSETS/pinyin.dat" ] || { echo "missing assets/pinyin.dat" >&2; exit 1; }

rm -rf "$STAGE"
mkdir -p "$APP/bin" "$APP/assets" "$APP/cache" "$APP/config" "$APP/data"
cp "$BIN" "$APP/bin/manganana"
chmod +x "$APP/bin/manganana"
cp -a "$ASSETS/." "$APP/assets/"
# The repository keeps sample manga pages for host screenshots/tests, but the
# Store package must not redistribute third-party artwork.
rm -rf "$APP/assets/pages" "$APP/assets/covers"
cp "$SELF_DIR/launch.sh" "$APP/launch.sh"
cp "$SELF_DIR/Manganana.sh" "$STAGE/Manganana.sh"
cp "$APP_DIR/VERSION" "$APP/VERSION"
chmod +x "$APP/launch.sh" "$STAGE/Manganana.sh"
mkdir -p "$OUT"
ZIP="$OUT/Manganana-$VERSION-aarch64.zip"
rm -f "$ZIP"
(cd "$STAGE" && zip -qr "$ZIP" Manganana.sh Manganana)
echo "$ZIP"
