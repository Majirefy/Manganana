#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
[ -x dist/manganana-aarch64 ] || { echo "build dist/manganana-aarch64 first" >&2; exit 1; }
rm -rf dist/manganana-banana-aarch64
mkdir -p dist/manganana-banana-aarch64
cp dist/manganana-aarch64 dist/manganana-banana-aarch64/manganana
cp packaging/bananaos/run-port.sh dist/manganana-banana-aarch64/run.sh
cp -R assets dist/manganana-banana-aarch64/assets
tar -C dist -czf dist/manganana-banana-aarch64.tar.gz manganana-banana-aarch64
ls -lh dist/manganana-banana-aarch64.tar.gz
