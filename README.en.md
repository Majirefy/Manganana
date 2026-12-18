# Manganana

[中文](README.md) · **English**

> A dual-screen pixel manga reader for **BananaOS / Anbernic RG DS Plus / RG DS**.
> Native C++17 + SDL2 + GLES2. The right screen is the touch UI; the left screen previews the
> spread. Right page first, left page second, following Japanese manga RTL order.

![Home](docs/screenshots/home.png)

| Two-page reading | Cross-source search |
| --- | --- |
| ![Reader](docs/screenshots/reader.png) | ![Search](docs/screenshots/search.png) |

## Features

- **Dual-screen spreads**: the left panel previews the spread; the right panel shows the current
  page and handles every touch. Logical canvas 1536×1024, two 768×1024 pages, rotated onto two
  1024×768 panels on RG DS Plus or scaled 5/8 onto the 640×480 RG DS panels. Panel
  resolution is read from DRM/KMS; raw digitizer coordinates are mapped into the logical
  1024×768 space.
- **RTL reading**: the right screen is the earlier page and the left screen the later page.
  Progress, page labels and seeking use the rightmost visible page.
- **Library home**: continue reading, a real hot list (6 titles per page, previous/next), an
  updates/library tab, recent history, reading statistics, cache usage and source switching.
- **Search**: four sources, pinyin/Chinese/English input, uppercase and `123` keyboards, paged IME
  candidates, search history and lazy-loaded scrolling results (24 per page). Results are never
  selected automatically.
- **Details**: synopsis, chapter list, ascending/descending order, continue reading, favourites,
  download this chapter/full title.
- **Reader**: slide/cover/zoom page animation, auto-hiding HUD, per-panel page numbers, draggable
  progress seek, chapter selector, page thumbnails, automatic chapter transitions and first/last
  chapter boundary prompts.
- **Zoom and pan**: pinch zoom on the right screen, `L3` to toggle zoom, stick pan. The position is
  kept when released instead of snapping back.
- **Bookmarks**: current chapter bookmark list with jump/delete.
- **Prefetch and offline**: next-chapter prefetch, offline chapter download queue, download
  chapter/full title, pause/resume/retry, delete chapters and clear cache.
- **Settings**: theme, page animation, scaling mode, brightness, prefetch depth, source, cache
  management. Auto-sleep did nothing on the handheld and was removed in 1.0.0.
- **Real data only**: home, search, details, reader pages and statistics come from real sources or
  local records; there are no random placeholder titles or invented numbers.

## Installation

### BananaOS Store

The release page provides `Manganana-<version>-aarch64.zip`, laid out for the BananaOS Store:

```text
Manganana.sh
Manganana/
  bin/manganana
  launch.sh
  VERSION
  assets/
  config/
  cache/
```

Merge `store/catalog-entry.json` into the BananaOS Store catalog; the Store then installs and
updates from the `v<version>` tag and asset name. **Launch from Store (or Ports)**: `banana-ui` must
release DRM master first. Running the binary directly over SSH usually cannot take the display.

### Manual Ports

```sh
unzip Manganana-1.0.1-aarch64.zip -d /storage/roms/ports/
```

Then start `Manganana.sh` from the Ports menu. The launcher `cd`s into the app directory, restores
panel power, creates `cache/` and `config/`, and starts the dual-panel path with
`SDL_VIDEODRIVER=dummy` (`--banana-egl`, falling back to `--banana-drm`). It writes `manganana.log`.
Do not run bare `bin/manganana` by hand: that enters the single-window desktop path, which freezes
on the home screen and leaves the bottom panel black on the RG DS Plus.

## Controls

On the handheld (RG DS Plus):

| Input | Action |
| --- | --- |
| A | Confirm / open |
| B | Back; on Home, press again to exit |
| Y | Home: open search. Reader: toggle HUD |
| X | Home: open source menu |
| L / R | Home: switch Hot / Updates / Library |
| Start | Settings |
| D-pad / stick | List navigation; reader page turn/pan |
| L3 (stick click) | Toggle reader zoom |
| Right-screen touch | All buttons, lists, page-turn hot zones, HUD, pinch zoom |

Keyboard (development/screenshots):

| Key | Action |
| --- | --- |
| `1`–`5` | Home / Details / Search / Settings / Reader |
| `H` `D` `Y` `S` `R` | Same screens |
| `←` `→` | Reader previous/next page |
| `Tab` / `Y` | Reader HUD |
| `Z` | Reader zoom |
| `Esc` | Back; on Home, exit |
| `Ctrl+Q` | Force quit |

Only the right screen (`x >= 768`) is hit-tested; the left screen never responds to touch.

## Sources

| Source | Implementation | Notes |
| --- | --- | --- |
| Copy Manga (Copy) | JSON API, domain failover, rate limiting, cover cache | Search/details/chapters/reading work |
| Manhuagui (MHG) | HTML list/search/details; LZString + packer chapter unpacking | Depends on domain/network; failed to resolve on some networks |
| Guazi Manga (GZM) | HTML list/search/details; JSON-LD chapter data | Covers/pages may be WebP |
| Duokan Manga (DOK) | HTML list/search/details; AES-128-CBC params, base64 CDN, WebP | Needs the `duokanmh` Referer |

All four implement **paged search** and chapter reading, but upstream APIs change, block IPs and
move domains. Manganana ships no manga content and is only a client; when a source fails the UI
shows an error instead of pretending otherwise.

## Build

### Host (macOS / Linux)

```sh
brew install sdl2 sdl2_ttf curl webp openssl@3   # macOS
make -j4
./manganana
```

Dependencies: SDL2, SDL2_ttf, libcurl, libwebp, OpenSSL 3 and Zig (cross-build only). `stb_image.h`
and `nlohmann/json` are vendored; the Zpix font lives in `assets/fonts/`.

Headless rendering/screenshots:

```sh
./manganana --screenshot /tmp/home.bmp
./manganana --screen reader --screenshot /tmp/reader.bmp
./manganana --screen search --search results --screenshot /tmp/search.bmp
./manganana --banana --screenshot /tmp/banana.bmp   # 1024×1536 dual-panel simulation
./manganana --version
```

### aarch64 / BananaOS

The handheld has no system libwebp, so the target build must link an aarch64 `libwebp.a` statically.
SDL2/SDL2_ttf/curl/OpenSSL/EGL/GLES/GBM/DRM come from the device. DRM/GBM and Khronos EGL/GLES
headers are vendored. Build with:

```sh
TARGET_LIBS=$PWD/target-libs \
WEBP_A=/path/to/libwebp-aarch64.a \
OPENSSL_CFLAGS=-I/path/to/openssl/include \
./scripts/build-target.sh
# -> build/manganana-rg-ds-plus
```

`target-libs/` needs the target's `libSDL2.so`, `libSDL2_ttf.so`, `libcurl.so`, `libcrypto.so`,
`libEGL.so`, `libGLESv2.so`, `libgbm.so` and `libdrm.so` for linking; the device's `/usr/lib` copies
work. The default Zig target is `aarch64-linux-gnu.2.41`; override it with `TARGET=`.

### Versioning

`VERSION` is the single source of truth, in `MAJOR.MINOR.PATCH` form:

```sh
cat VERSION                 # 1.0.1
./scripts/version-bump.sh patch   # 1.0.2, and regenerate the header
./scripts/gen-version.sh          # regenerate build/generated/manganana_version.hpp
./manganana --version             # Manganana 1.0.1
```

The Settings screen, the global footer in `src/ui/screens.cpp`, and `src/main.cpp --version` all
read the generated header; never hard-code a version.

### Store packaging

```sh
MANGANANA_BIN=/path/to/manganana-aarch64 ./store/package.sh
./store/validate.sh dist/Manganana-1.0.1-aarch64.zip
```

`store/package.sh` writes `dist/Manganana-<version>-aarch64.zip` and excludes the local-only
third-party manga samples (`assets/pages`, `assets/covers`). To release: tag `v<version>`, upload
the zip with the matching name, and merge `store/catalog-entry.json`.

## Tests

```sh
make -j4
./tests/smoke.sh

./manganana --gpu-check
./manganana --copy-smoke
./manganana --mhg-smoke
./manganana --gzm-smoke
./manganana --dok-smoke
./manganana --prefetch-smoke
./manganana --live                    # Copy hot list
./manganana --source 2 --live         # GZM hot list
./manganana --service-search 星       # async search worker
```

`tests/smoke.sh` covers home/search/details/settings/reader screenshots, left/right touch
isolation, page turns, HUD, cache clearing and panel calibration. Handheld validation notes live in
[`docs/device-validation-report.md`](docs/device-validation-report.md).

## Layout

```text
src/main.cpp              SDL/EGL main loop, touch/keys, async snapshots
src/app/                  AppState, actions, persistence, reading progress
src/ui/                   Canvas, components, five screens, reader HUD
src/data/                 Four sources, SourceService worker, cache, pinyin IME
src/platform/             DRM/EGL dual-panel presenters, backlight, haptics, status
src/net/http.cpp          libcurl wrapper, timeouts, cache
assets/                   Zpix, pinyin dictionary, icons, local samples
store/                    BananaOS Store catalog/launcher/package/validate
scripts/                  Version generation, bump, aarch64 build
docs/                     Architecture, touch, data layer, handheld reports
```

The runtime is a **dual-panel 1536×1024 logical canvas**: all UI coordinates use the left page at
`(0,0)` and the right page at `(768,0)`. The target presenter rotates each page onto a 1024×768
panel and maps only the lower-screen touch back to the right page. See
[`docs/runtime-architecture.md`](docs/runtime-architecture.md),
[`docs/touch-model.md`](docs/touch-model.md) and [`docs/ui-system.md`](docs/ui-system.md).

## Development pitfalls

These are the problems that actually cost the most debugging time. The full list is in
[`AGENTS.md`](AGENTS.md).

1. **DRM master**: BananaOS's `banana-ui` owns DRM master. Launching over SSH may create a GL
   context while the panels never update; launch from Store/Ports, or make the UI release master
   first.
2. **Panel orientation/touch mapping**: the logical page is 768×1024, the panel is 1024×768, and the
   whole handheld is rotated 90°. Touch X/Y must be transformed by “right-page origin + rotation”;
   the D-pad is rotated too, or directions swap.
3. **Stale touch coordinates**: SDL finger events can arrive before the newest ABS coordinates;
   using old coordinates on press hits the wrong target. Wait for fresh `ABS_X/ABS_Y` before
   establishing touch start, and use a drag threshold to tell taps from scrolls.
4. **`-I.` and `VERSION`**: macOS is case-insensitive, so libc++'s `<version>` resolves to the root
   `VERSION` file and fails with `expected unqualified-id`. Never add `-I.`; put the generated
   version header in `build/generated/` and use `-Ibuild/generated`.
5. **`AppState` layout changes need a clean rebuild**: with incremental builds, `main.o` and
   `app.o` can disagree about `sizeof(AppState)`, causing corrupted state or crashes. After editing
   `state.hpp`, `make clean && make`; rebuild every target object too.
6. **No libwebp on the target**: `libwebp.so` is unavailable on the device, so link `libwebp.a`
   statically; `-lwebp` alone fails at startup. The device also lacks DRM/GBM/EGL/GLES headers;
   they are vendored here.
7. **Sources are not stable APIs**: Copy moves domains and rate-limits; MHG changes domains and uses
   LZString/packer; GZM serves WebP covers/pages; DOK needs AES parameters and a Referer. Every
   request needs timeouts, error UI, UA/Referer, and must never spin forever.
8. **Search paging/lazy loading**: each source returns a different page size. Pass `page` to the
   adapter and keep request/source guards in the worker. Never select on press; otherwise dragging
   opens a comic by accident.
9. **Haptics**: on RK3568, `EVIOCGBIT(EV_FF)` returns 0 even though `EVIOCSFF` works. Set
   `rumble_enable=1` and upload `FF_RUMBLE`, or there is no feedback at all.
10. **RTL progress**: don't compute progress from the left page, or the last page is always short.
    Use the rightmost page, `max(left_page, right_page)`.
11. **Chapter transitions**: request the next chapter first and navigate only on success; on failure
    stay in the current chapter and show the error. Show explicit first/last boundary prompts; never
    loop silently.
12. **Relative paths**: `assets/`, `cache/` and `config/` are relative to cwd. The Store launcher must
    `cd` into the app directory, or fonts/dictionaries fail to load.
13. **One version source**: don't hard-code `0.1.0` in the UI. Footer, Settings, `--version`, Store
    zip and tag all come from `VERSION`/the generated header.
14. **Panel power**: some firmware leaves the panels in low-power mode before handing over to a Store
    app. `launch.sh` must restore `bl_power` from `/run/banana/panel-off`, or the screen stays black.
15. **Auto-sleep does nothing**: the kernel/firmware rejects the app's `/sys/power/state` writes, so
    it was removed. Don't bring it back as a “power saving” feature without verifying it on the
    handheld.
16. **Launch flags**: starting the bare `bin/manganana` selects the desktop single-window SDL path
    (one screen, keyboard/mouse only), which looks frozen on the home screen with a black bottom
    panel on the RG DS Plus. `launch.sh` must run `--banana-egl` with `SDL_VIDEODRIVER=dummy`
    (falling back to `--banana-drm`) to drive both panels and the evdev pad/touch input.

## Documentation

- [Architecture](docs/runtime-architecture.md)
- [UI system](docs/ui-system.md)
- [Touch model](docs/touch-model.md)
- [Data layer](docs/data-layer.md)
- [Source capabilities](docs/source-capabilities.md)
- [Handheld validation](docs/device-validation-report.md)
- [Page-turn performance](docs/page-turn-performance.md)
- [Icon](docs/icon.md)
- [Store packaging](store/README.md)

## License and notices

The code is released under **MIT**; see [`LICENSE`](LICENSE). Fonts, the pinyin dictionary and
third-party components (stb/json/curl/etc.) are covered by
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

Manganana is an unofficial client and is not affiliated with any manga site. Source content,
covers and manga pages remain the property of their authors/sites. `assets/pages` and
`assets/covers` are local-only samples for development screenshots/tests; they are **not committed
to the public repository and are not included in the Store package**. Check your local laws and
each site's terms. The software is provided “as is”, without warranty.

---

[中文 README](README.md)
