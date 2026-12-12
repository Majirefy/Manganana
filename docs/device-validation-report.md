# RG DS Plus device validation report

Date: 2026-12-12 (Asia/Shanghai)

## Device

```text
Linux banana 7.2.7-banana #1 SMP PREEMPT aarch64
BananaOS 0.7.0
glibc 2.41
RAM 981 MiB
```

Two DSI panels:

```text
card0-DSI-1 connected 1024x768
card0-DSI-2 connected 1024x768
```

Touch digitizer:

```text
Goodix Capacitive TouchScreen (/dev/input/event1)
ABS_MT_POSITION_X 0..1023
ABS_MT_POSITION_Y 0..767
```

## Build/deploy

- Zig 0.17.1, `aarch64-linux-gnu.2.41`
- Dynamic links against device SDL2 / SDL2_ttf / curl / OpenSSL / FreeType / zlib
- Target layout: **stacked** 1024×1536 (top = display, bottom = touch)
- Ports entry: `/data/roms/ports/Manganana.sh`
- App path: `/data/manganana-test`
- SSH key installed through SMB `/data/banana/ssh/authorized_keys`

## Results

- `--gpu-check` on device: `renderer=opengles2 flags=0xe`
- Physical top/bottom direction: confirmed correct by user
- Reader HUD hidden by default: confirmed
- Center touch (`512,384` raw → page `384,512`): HUD appears
- Right-edge touch (`512,700` raw → page `700,512`): next spread
- Fold mode (`--animation 2`) completes and advances the spread
- Remote logical screenshot trigger works over SSH
- Idle memory observed: ~143 MiB used / 981 MiB
- GZM WebP covers render on device
- Portable tar: `dist/manganana-banana-aarch64.tar.gz` (9.7 MB)

Artifacts:

- `mockups/device-reader-hidden.png`
- `mockups/device-reader-hud.png`
- `mockups/device-reader-next.png`
- `mockups/device-banana-panel.png`

## Current target limitation

The device image has **no system libwebp**. The validation binary bundles a
static libwebp 1.6.0 build for aarch64; GZM WebP covers were verified on
device. A portable aarch64 tar is built by
`packaging/bananaos/package-target.sh`.

## Not measured yet

- Fold mid-frame visual on the physical panels
- CPU/frame-time distribution
- Long-session memory / cache eviction under load
- DOK live-home screenshot on device (source request returned fallback fixture)
- Physical screenshot/photo comparison for rotation (user confirmed direction)
