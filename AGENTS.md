# AGENTS.md — Manganana engineering notes

This file is the working guide for future changes. Read it before touching the
dual-panel presenter, `AppState`, a source adapter, or the Store package.

## 1. Product invariants

- **BananaOS / Anbernic RG DS Plus and RG DS.** RG DS Plus has two 1024×768
  panels, RG DS two 640×480 panels; the logical canvas stays 1536×1024 (two
  768×1024 pages). Read the panel mode from DRM/KMS and scale the output (RG DS
  640×480 is a 5/8 downscale); map touch raw ABS ranges into logical 1024×768.
- **Right page is the only touch surface.** Left page must never be hit-tested.
  Touch coordinates are mapped into the right page coordinate space.
- **RTL spread.** Right screen shows the earlier page, left the later page.
  Progress, page labels and seek use `max(left_page, right_page)`.
- **Real data only.** Never add fake trending lists, generated statistics,
  auto-selected search results or placeholder “successful” readers.
- **No dead controls.** If a setting cannot work on the target, remove it or
  implement it; do not leave a button that does nothing. Auto-sleep was removed
  for this reason.
- **Store launch.** The app must be started from Store/Ports so `banana-ui`
  releases DRM master. `launch.sh` restores panel power, `cd`s into the app and
  runs `--banana-egl` (fallback `--banana-drm`) with `SDL_VIDEODRIVER=dummy`;
  the bare binary is the single-screen desktop path and leaves the bottom panel
  black on the handheld.

## 2. Build and test

Host (macOS/Linux):

```sh
make -j4
./manganana
./manganana --version
./tests/smoke.sh
```

Target:

```sh
TARGET_LIBS=$PWD/target-libs \
WEBP_A=/path/to/libwebp-aarch64.a \
OPENSSL_CFLAGS=-I/path/to/openssl/include \
./scripts/build-target.sh
```

Important:

- `src/` is included as `-Isrc`; **never add `-I.`**. On macOS, libc++'s
  `<version>` can resolve to the root `VERSION` file and fail with
  `expected unqualified-id`.
- The target has no `libwebp.so`; static-link `libwebp.a` (currently 1.5.0).
- Target headers for DRM/GBM/EGL/GLES are vendored in `third_party/{drm,egl}`.
- After changing `src/app/state.hpp` (adding/removing/reordering fields) do a
  **clean rebuild of every object**, host and target. Mixing an old `main.o`
  with a new `app.o` changes `sizeof(AppState)` and corrupts state.
- Version header `build/generated/manganana_version.hpp` is generated from
  `VERSION`; never hard-code a version in UI.

## 3. Versioning and release

`VERSION` is the single source of truth: `MAJOR.MINOR.PATCH`, currently
`1.0.1`.

```sh
./scripts/version-bump.sh patch   # 1.0.2
./scripts/gen-version.sh
./manganana --version             # Manganana 1.0.1
```

Release:

```sh
MANGANANA_BIN=/path/to/manganana-aarch64 ./store/package.sh
./store/validate.sh dist/Manganana-<version>-aarch64.zip
git tag v<version>
```

The tag asset **must** be `Manganana-<version>-aarch64.zip`. The Store catalog
uses `Majirefy/Manganana`, tag prefix `v`, that asset pattern, package root
`Manganana/`, and `bin/manganana` as `check`.

The Store zip excludes `assets/pages/` and `assets/covers/` (third-party manga
samples used only for host screenshots/tests).

## 4. Source adapter contract

`Source` implementations live in `src/data/*_source.cpp` and follow
`src/data/source.hpp`:

```cpp
void loadHot(int page, std::vector<Comic>& out, std::string* err);
void loadTab(int tab, int page, std::vector<Comic>& out, std::string* err);
void search(const std::string& query, int page,
            std::vector<Comic>& out, std::string* err);
void loadDetail(const Comic& comic, ComicDetail& out, std::string* err);
void loadChapter(const std::string& comic_key, const std::string& chapter_key,
                 ChapterContent& out, std::string* err);
```

Rules:

- Search must be **page-aware**; results are lazy-loaded 24 at a time.
- Set a useful Chinese error string; the UI shows it instead of a spinner.
- Send UA/Referer/cookies required by the site; use `src/net/http` with timeouts
  and the HTTP cache. Never retry forever.
- Copy uses JSON and domain failover; MHG uses HTML + LZString + packer; GZM uses
  HTML + JSON-LD and WebP; DOK uses AES-128-CBC params, base64 CDN paths,
  `duokanmh` Referer and WebP.
- `SourceService` is asynchronous. Snapshots carry source/request context; the
  app must ignore stale responses when the source or query changed.
- Reader page extraction is capped at 20 pages by `SourceService`; keep the
  request/cache guards in `loadChapter`/`prefetchChapter`.

## 5. Architecture map

| Area | Files |
| --- | --- |
| SDL/EGL main loop, touch/keyboard, async snapshots | `src/main.cpp` |
| App state, actions, persistence, reader progress | `src/app/app.cpp`, `src/app/state.hpp`, `src/app/persistence.cpp` |
| UI screens and HUD | `src/ui/screens.cpp` |
| Canvas/texture/cache components | `src/ui/canvas.cpp`, `src/ui/gles_canvas.cpp`, `src/ui/components.cpp` |
| Sources, worker, pinyin, cache | `src/data/` |
| DRM/EGL presenters, backlight, haptics | `src/platform/` |
| Store/package/version | `store/`, `scripts/`, `VERSION` |

Logical layout: `x=0..767` left preview, `x=768..1535` right touch UI. All
screen code uses these coordinates; only the platform presenter knows about
physical rotation.

## 6. Pitfalls that have already bitten us

1. **DRM master / black screen** — direct SSH launch can create a GL context but
   leave the panels stale. Launch via Store/Ports. `launch.sh` also restores
   `/run/banana/panel-off` → `bl_power`.
2. **Rotated touch/D-pad** — the device is rotated 90°; physical up maps to
   logical left, etc. Do the transform in one place (`main.cpp`) and keep UI
   coordinates unrotated.
3. **Stale ABS coordinates** — SDL finger events can arrive before the newest
   `ABS_X/ABS_Y`. Wait for fresh coordinates before establishing touch start;
   use a drag threshold so list scrolling does not open a comic.
4. **Search scroll vs tap** — use pixel scroll + inertia, not per-row press
   activation. A tap should only fire after the list settles.
5. **Auto-selected results** — scrolling must not select/open. The user explicitly
   rejected auto-selection.
6. **RTL progress** — using the left-page fraction makes the last page show
   incomplete. Use the rightmost visible page.
7. **Chapter transitions** — request the next chapter first; only navigate on
   success. Show a boundary prompt at first/last chapter instead of looping.
8. **Haptics** — RK3568's `EVIOCGBIT(EV_FF)` can report no bits while
   `EVIOCSFF` works. Enable `rumble_enable`, upload `FF_RUMBLE`, stop after
   ~40 ms.
9. **Relative assets** — `assets/`, `cache/`, `config/` are relative to cwd.
   Always launch from the app directory.
10. **Version duplication** — the footer, Settings row and `--version` must all
    use `MANGANANA_VERSION`/`MANGANANA_VERSION_TAG`; no `v0.1` literals.
11. **Package media** — Store icon must be 32×32 PNG, screenshots 320×240 PNG;
    tile media is `assets/icon-256.png` (256×256). Validate before tagging.
12. **Zpix licensing** — Zpix is a commercial font, not OFL. Do not describe it
    as MIT/OFL. If redistribution rights are not available, replace the font
    before publishing a public release.

## 7. Known limitations / next work

- Source sites change domains/anti-bot behavior; MHG can be unreachable on some
  networks. A source may fail while the app remains usable.
- Fold animation is a 2D mesh approximation; no paper simulation.
- No LTR mode, cross-source aggregation, manual library import or OPDS.
- Target build needs externally supplied target libs and static libwebp; they are
  release inputs, not committed.
- `assets/pages`/`assets/covers` are local-only sample art; don't commit or
  package them.
