#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
make -s
out="${TMPDIR:-/tmp}/manganana-smoke"
mkdir -p "$out"
for s in home detail search settings reader; do
  ./manganana --screenshot "$out/$s.bmp" --screen "$s"
  test -s "$out/$s.bmp"
done
./manganana --screenshot "$out/results.bmp" --screen search --search results
./manganana --screenshot "$out/empty.bmp" --screen search --search empty
./manganana --screenshot "$out/click-detail.bmp" --click 900,300
./manganana --screenshot "$out/reader-hud.bmp" --screen reader --click 1152,512 --settle 0.01
if cmp -s "$out/reader.bmp" "$out/reader-hud.bmp"; then echo "reader HUD toggle did nothing" >&2; exit 1; fi
./manganana --screenshot "$out/click-left.bmp" --click 100,300
cmp "$out/home.bmp" "$out/click-left.bmp"
./manganana --screenshot "$out/target.bmp" --target
test -s "$out/target.bmp"
./manganana --screenshot "$out/click-search.bmp" --click 1450,51
./manganana --screenshot "$out/click-settings.bmp" --click 1480,51
if cmp -s "$out/home.bmp" "$out/click-search.bmp"; then echo "search toolbar did not navigate" >&2; exit 1; fi
if cmp -s "$out/home.bmp" "$out/click-settings.bmp"; then echo "settings toolbar did not navigate" >&2; exit 1; fi
echo "smoke screenshots written to $out"
