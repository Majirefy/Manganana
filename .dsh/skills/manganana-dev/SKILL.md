---
name: manganana-dev
description: Use when developing, debugging, packaging, or releasing Manganana on BananaOS / Anbernic RG DS Plus; covers the dual-panel reader, source adapters, AppState rebuild rules, cache budgets, and Store packaging.
---

# Manganana development playbook

Manganana is a native dual-panel manga reader for BananaOS on the Anbernic RG DS
Plus. This skill is the fast path for changing it. Read `AGENTS.md` and
`README.md` first; they remain the detailed reference.

## Non-negotiables

- **Target only BananaOS / RG DS Plus.** Two physical 1024×768 panels form one
  logical 1536×1024 canvas: left page `x=0..767`, right page `x=768..1535`.
- **Only the right page is touchable.** Never hit-test the left page. Map touch
  into right-page coordinates in one place (`src/main.cpp`).
- **RTL spread.** The right screen shows the earlier page, the left screen the
  later page. Reading progress and page labels use
  `max(left_page, right_page)`; using the left page makes the last page look
  incomplete.
- **Real data only.** No fake trending lists, generated statistics,
  auto-selected search results, or placeholder “successful” readers.
- **No dead controls.** If the target cannot support a setting, implement it or
  remove it. Auto-sleep was removed for this reason.
- **Launch through Store/Ports.** `banana-ui` holds DRM master. A direct SSH run
  can create a GL context while both panels stay stale. `launch.sh` also
  restores panel power and `cd`s into the app.

## Build and test

Host:

```sh
make -j4
./manganana --version
./tests/smoke.sh
```

Target (release inputs are supplied, not committed):

```sh
TARGET_LIBS=$PWD/target-libs \
WEBP_A=/path/to/libwebp-aarch64.a \
OPENSSL_CFLAGS=-I/path/to/openssl/include \
./scripts/build-target.sh
```

Hard build rules:

- `src/` is included as `-Isrc`; **never add `-I.`**. On macOS, libc++'s
  `<version>` can resolve to the root `VERSION` file and fail with
  `expected unqualified-id`.
- The target has no `libwebp.so`; link `libwebp.a` statically (currently 1.5.0).
- DRM/GBM/EGL/GLES headers are vendored under `third_party/{drm,egl}`.
- After adding, removing, or reordering fields in `src/app/state.hpp`, **clean
  rebuild every object, host and target**. Mixing an old `main.o` with a new
  `app.o` changes `sizeof(AppState)` and corrupts state at runtime.
- `build/generated/manganana_version.hpp` is generated from `VERSION`; never
  hard-code a version in UI.

## Where things live

| Area | Files |
| --- | --- |
| SDL/EGL loop, touch/keyboard, async snapshots | `src/main.cpp` |
| App state, actions, persistence, reader progress | `src/app/app.cpp`, `src/app/state.hpp`, `src/app/persistence.cpp` |
| Screens and HUD | `src/ui/screens.cpp` |
| Canvas, textures, cache | `src/ui/canvas.cpp`, `src/ui/gles_canvas.cpp`, `src/ui/components.cpp` |
| Sources, worker, pinyin, HTTP cache | `src/data/` |
| DRM/EGL presenters, backlight, haptics | `src/platform/` |
| Store, packaging, version | `store/`, `scripts/`, `VERSION` |

## Source adapters

Implement `src/data/source.hpp`; adapters live in `src/data/*_source.cpp`:

```cpp
void loadHot(int page, std::vector<Comic>& out, std::string* err);
void loadTab(int tab, int page, std::vector<Comic>& out, std::string* err);
void search(const std::string& query, int page,
            std::vector<Comic>& out, std::string* err);
void loadDetail(const Comic& comic, ComicDetail& out, std::string* err);
void loadChapter(const std::string& comic_key, const std::string& chapter_key,
                 ChapterContent& out, std::string* err);
```

- Search must be page-aware; results are lazy-loaded 24 at a time.
- Return a useful Chinese error string; the UI shows it instead of a spinner.
- Send the UA/Referer/cookies the site requires; use `src/net/http` with
  timeouts and its cache. Never retry forever.
- Copy = JSON + domain failover. MHG = HTML + LZString + packer. GZM = HTML +
  JSON-LD + WebP. DOK = AES-128-CBC params, base64 CDN paths, `duokanmh`
  Referer, WebP.
- `SourceService` is asynchronous. Snapshots carry source/request context; the
  app must ignore stale responses when the source or query changed.
- Reader extraction is capped at 20 pages by `SourceService`; keep the
  request/cache guards in `loadChapter`/`prefetchChapter`.

## Failure patterns

| Symptom | Cause / fix |
| --- | --- |
| Panels black or stale after launch | Launched outside Store/Ports. `banana-ui` still owns DRM master; use `launch.sh`. |
| Touch opens the wrong card, or a scroll becomes a tap | Rotated device; transform coordinates once in `main.cpp`, keep UI unrotated. Distinguish scroll from tap with a drag threshold. |
| First tap lands on a stale position | SDL finger event arrived before fresh `ABS_X/ABS_Y`. Wait for fresh coordinates before starting a touch. |
| Search list scrolls and opens a result | Per-row press activation. Use pixel scroll + inertia; fire a tap only after the list settles. |
| Wrong reading progress / last page never completes | Used the left page. Use the rightmost visible page for RTL progress, labels, and seek. |
| Chapter transition jumps before data exists | Request the next chapter first; navigate only on success. Show a boundary prompt at first/last chapter instead of looping. |
| Rumble never starts | RK3568 may report no `EVIOCGBIT(EV_FF)` bits while `EVIOCSFF` works. Enable `rumble_enable`, upload `FF_RUMBLE`, stop after ~40 ms. |
| Assets missing after install | `assets/`, `cache/`, `config/` are relative to cwd. Always launch from the app directory. |
| Version text disagrees across UI | Footer, Settings row and `--version` must all use `MANGANANA_VERSION` / `MANGANANA_VERSION_TAG`; no `v0.1` literals. |
| `expected unqualified-id` on macOS | `-I.` made libc++ include the root `VERSION` file. Remove `-I.`. |
| Random corruption after a state change | Stale objects from before `state.hpp` changed. Clean rebuild. |
| OOM or multi-hundred-MB RSS after broad feeds | Unbounded feed/search/cover caches. Keep the budgets below. |

## Memory budgets (recent fix)

A broad feed or search can discover thousands of unique comics and covers; the
device has 1 GB RAM. Current guards in `src/app/app.cpp` and
`src/ui/canvas.cpp`:

- `kMaxHomeComics = 2000`, `kMaxSearchResults = 1500`.
- Reaching a cap must also stop paging (`more = false`, `search_has_more =
  false`), not merely truncate the vector.
- A failed append page stops that feed instead of retrying the same page every
  frame on a flaky network.
- `Canvas::imageTexture` keeps an LRU of 40 images / 48 MiB decoded bytes; a hit
  must move the path to the front.
- `text_cache_` is cleared once it exceeds 512 entries; dynamic strings must not
  grow forever.

Do not remove these caps without measuring RSS on device. If a cap is raised,
re-test a large feed and a 900+ result search.

## Release

`VERSION` is the single source of truth (`MAJOR.MINOR.PATCH`). Bump and
regenerate:

```sh
./scripts/version-bump.sh patch
./scripts/gen-version.sh
./manganana --version
```

Package and validate:

```sh
MANGANANA_BIN=/path/to/manganana-aarch64 ./store/package.sh
./store/validate.sh dist/Manganana-<version>-aarch64.zip
git tag v<version>
```

- Tag asset must be exactly `Manganana-<version>-aarch64.zip`.
- Store catalog expects `Majirefy/Manganana`, tag prefix `v`, package root
  `Manganana/`, and `bin/manganana` as `check`.
- The Store zip excludes `assets/pages/` and `assets/covers/` (local-only sample
  art).
- Store icon: 32×32 PNG. Screenshots: 320×240 PNG. Tile media:
  `assets/icon-256.png` at 256×256.
- **Zpix is a commercial font, not OFL/MIT.** If redistribution rights are not
  available, replace it before publishing.
- Do not push, tag, or publish a release unless the user explicitly asks.

## Known limits

- Source sites change domains and anti-bot behavior; MHG may be unreachable on
  some networks. One failing source must not make the app unusable.
- Fold animation is a 2D mesh approximation, not paper simulation.
- No LTR mode, cross-source aggregation, manual library import, or OPDS.
- Target builds need externally supplied target libs and static libwebp.
- `target-libs/`, `build/`, `build-target/`, `dist/`, `assets/pages/`,
  `assets/covers/` are not release artifacts and must not be committed.
