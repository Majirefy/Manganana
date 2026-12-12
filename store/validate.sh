#!/bin/sh
# Validate a Manganana Store zip without the rocknixds-store binary.
set -eu
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ZIP=${1:-}
[ -n "$ZIP" ] && [ -f "$ZIP" ] || { echo "usage: $0 <Manganana-x.y.z-aarch64.zip>" >&2; exit 2; }
python3 - "$ZIP" "$SELF_DIR/catalog-entry.json" "$SELF_DIR/../VERSION" <<'PY'
import json, os, struct, sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
names = set(z.namelist())
app = json.load(open(sys.argv[2]))
root = app["package"]["root"]
must = [
    f"{root}/launch.sh", f"{root}/bin/manganana", f"{root}/VERSION",
    f"{root}/assets/fonts/zpix.ttf", f"{root}/assets/pinyin.dat",
    f"{root}/assets/icon-256.png",
]
missing = [n for n in must if n not in names]
if missing:
    raise SystemExit("missing: " + ", ".join(missing))
if any(n.startswith(f"{root}/cache/") and not n.endswith("/") for n in names):
    raise SystemExit("cache contains files")
ver = z.read(f"{root}/VERSION").decode().strip()
want = open(sys.argv[3]).read().strip()
if ver != want:
    raise SystemExit(f"VERSION mismatch: {ver} != {want}")
info = z.getinfo(f"{root}/bin/manganana")
if not (info.external_attr >> 16) & 0o111:
    raise SystemExit("bin/manganana is not executable")
def png_size_bytes(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    return struct.unpack(">II", data[16:24])
def png_size(path):
    return png_size_bytes(z.read(path))
if png_size(f"{root}/assets/icon-256.png") != (256, 256):
    raise SystemExit("assets/icon-256.png must be 256x256")
media_base = os.path.dirname(sys.argv[2])
for shot in app.get("screenshots", []):
    path = os.path.join(media_base, shot)
    if not os.path.exists(path):
        raise SystemExit(f"missing catalog media: {path}")
    with open(path, "rb") as f:
        if png_size_bytes(f.read()) != (320, 240):
            raise SystemExit(f"catalog screenshot must be 320x240: {path}")
icon = os.path.join(media_base, app["icon"])
if not os.path.exists(icon):
    raise SystemExit(f"missing catalog icon: {icon}")
with open(icon, "rb") as f:
    if png_size_bytes(f.read()) != (32, 32):
        raise SystemExit(f"catalog icon must be 32x32: {icon}")
print(f"ok: {sys.argv[1]} ({ver}), {len(names)} entries, {info.file_size} byte binary")
PY
