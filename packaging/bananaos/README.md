# BananaOS packaging notes

This directory is the target-side launcher skeleton. It does **not** claim a
verified RG DS Plus package yet.

## Runtime layout

```text
manganana/
  manganana
  run.sh
  assets/
    fonts/zpix.ttf
    covers/
    pages/
    icon/
  lib/                # optional cross-compiled SDL2/ttf/curl/webp/openssl
  config/             # created at first run (settings/favorites)
  cache/              # HTTP/cover/page cache
```

## Target dependencies

- SDL2 (GLES/DRM backend, Banana SDL build)
- SDL2_ttf
- libcurl (TLS)
- libwebp
- OpenSSL libcrypto (DOK AES)
- Zpix font in `assets/fonts/zpix.ttf`

## Launch

```sh
cd /mnt/manganana
./run.sh
```

## Calibration

On the device, capture the rotated panel test:

```sh
./manganana --screenshot /tmp/panel.bmp --panel-test
```

It draws `LEFT / DISPLAY ONLY` and `RIGHT / TOUCH ONLY` after the target
presenter's +90° rotation. Confirm the physical left/right panels match; if
they are mirrored or swapped, adjust `TargetPresenter::present()` /
`touchToPage()` and re-run.

## Still required

- Cross-compile flags and actual Banana SDL backend
- Verify panel order/orientation on RG DS Plus
- Verify touch mapping against real digitizer
- Measure memory (1 GB target) and frame time
- Build an installer/launcher entry expected by BananaOS
