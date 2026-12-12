#!/bin/sh
# Cross-compile Manganana for BananaOS (aarch64) with Zig.
#
# Required environment:
#   TARGET_LIBS  directory containing SDL2/SDL2_ttf/curl/crypto/EGL/GLESv2/
#                gbm/drm link-time libraries for the target (e.g. target-libs)
#   WEBP_A       static libwebp.a built for aarch64
# Optional:
#   TARGET       Zig target triple (default aarch64-linux-gnu.2.41)
#   SDL_CFLAGS   target SDL2 headers (default `sdl2-config --cflags`)
#   OPENSSL_CFLAGS, WEBP_INCLUDE
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TARGET=${TARGET:-aarch64-linux-gnu.2.41}
OBJ="$ROOT/build/target-objects"
BIN="$ROOT/build/manganana-rg-ds-plus"
TARGET_LIBS=${TARGET_LIBS:-"$ROOT/target-libs"}
WEBP_A=${WEBP_A:-"$ROOT/third_party/webp/libwebp-aarch64.a"}
[ -d "$TARGET_LIBS" ] || { echo "missing TARGET_LIBS: $TARGET_LIBS" >&2; exit 1; }
[ -f "$WEBP_A" ] || { echo "missing WEBP_A: $WEBP_A (aarch64 static libwebp)" >&2; exit 1; }
SDL_CFLAGS=${SDL_CFLAGS:-$(sdl2-config --cflags)}
OPENSSL_CFLAGS=${OPENSSL_CFLAGS:-}
WEBP_INCLUDE=${WEBP_INCLUDE:-}
if [ -z "$WEBP_INCLUDE" ] && [ -d /opt/homebrew/include ]; then
  WEBP_INCLUDE=-I/opt/homebrew/include
fi
if [ -z "$OPENSSL_CFLAGS" ] && [ -d /opt/homebrew/opt/openssl@3/include ]; then
  OPENSSL_CFLAGS=-I/opt/homebrew/opt/openssl@3/include
fi
"$ROOT/scripts/gen-version.sh"
rm -rf "$OBJ"; mkdir -p "$OBJ"
i=0
for src in "$ROOT"/src/*.cpp "$ROOT"/src/*/*.cpp; do
  i=$((i + 1))
  obj="$OBJ/$(basename "$src" .cpp).o"
  echo "[$i] ${src#$ROOT/}"
  # shellcheck disable=SC2086
  zig c++ -target "$TARGET" -std=c++17 -O2 -g -s \
    -I"$ROOT/src" -I"$ROOT/build/generated" -I"$ROOT/third_party/stb" \
    -I"$ROOT/third_party" -I"$ROOT/third_party/json" -I"$ROOT/third_party/curl" \
    -I"$ROOT/third_party/drm" -I"$ROOT/third_party/egl" $SDL_CFLAGS $OPENSSL_CFLAGS $WEBP_INCLUDE \
    -D_THREAD_SAFE -c "$src" -o "$obj"
done
# shellcheck disable=SC2086
zig c++ -target "$TARGET" -O2 -s -o "$BIN" "$OBJ"/*.o "$WEBP_A" \
  -L"$TARGET_LIBS" -lSDL2 -lSDL2_ttf -lcurl -lcrypto -lEGL -lGLESv2 \
  -lgbm -ldrm -lm -ldl -pthread
file "$BIN"
