# Changelog

All notable changes to Manganana are documented here. Versions follow
[Semantic Versioning](https://semver.org/).

## [1.0.2] - 2026-12-18

### Added

- RG DS (dual 640×480 panels) support alongside RG DS Plus (dual 1024×768).
  The UI keeps its 1024×768 logical panel layout; both presenters read the real
  panel mode from DRM/KMS and scale automatically (EGL/GBM through the panel
  viewport, software DRM fallback through a 5/8 nearest-neighbour downscale).
  Touch input maps the digitizer's raw ABS range into logical 1024×768 instead
  of assuming 0..1023 / 0..767, and startup logs the detected panel mode and
  touch range (`display: panel WxH ... logical 1024x768`).

## [1.0.1] - 2026-12-15

### Fixed

- Store/Ports launcher now starts the dual-panel presenter
  (`--banana-egl`, falling back to `--banana-drm`) with
  `SDL_VIDEODRIVER=dummy` instead of the bare binary. Launching the bare binary
  entered the desktop SDL-window path, which froze on the RG DS Plus and left
  the bottom panel black.

### Documentation

- Added the bilingual README: Chinese is the default and the English edition is
  available at `README.en.md`.
- Added the `manganana-dev` onboarding skill with build, memory-budget and
  release notes.
- Documented the launcher contract (`--banana-egl` with
  `SDL_VIDEODRIVER=dummy`, fallback to `--banana-drm`) in both README editions,
  `AGENTS.md` and `store/README.md`.

## [1.0.0] - 2026-12-12

First Store-ready release for BananaOS / Anbernic RG DS Plus.

### Added

- Native dual-panel reader: left preview page, right interactive page, RTL spread.
- Home with continue reading, source picker, hot/update/shelf tabs, explicit
  previous/next paging (6 cards per page), recent history, reading statistics and
  cache usage.
- Four real source adapters: Copy, MHG, GZM and DOK, with paged search, detail,
  chapter lists and page readers.
- Search with pinyin/Chinese/English IME, uppercase and `123` layouts, paged
  candidates, search history, lazy 24-result pages and no auto-selection.
- Reader HUD, page seek, chapter selector, page thumbnails, bookmarks, zoom/pan,
  slide/cover/zoom animations, auto chapter transitions and boundary prompts.
- Next-chapter prefetch and offline chapter downloads with queue pause/resume,
  retry, delete and clear-cache management.
- Settings for theme, page animation, fit mode, brightness, prefetch depth,
  source and cache; brightness writes both panel backlights.
- Store packaging: `store/package.sh`, `store/validate.sh`, catalog entry,
  launcher with panel-power restore, 32×32 icon and 320×240 screenshots.
- Version single source: root `VERSION`, generated C++ header, `--version`,
  Settings About row, footer, tag and zip naming.

### Changed

- Home cards compressed and given explicit bottom `上一页` / `下一页` navigation
  instead of relying on the `更多` control.
- Search result lists are paged and lazily appended; source switching is guarded
  against stale worker responses.
- Reader progress uses the rightmost visible page (RTL), not the left page.
- Haptics use direct `EVIOCSFF` probing and `rumble_enable`.

### Removed

- Auto-sleep: the kernel/firmware ignored the app's suspend request, so the
  control and timer were removed rather than leaving a dead setting.

### Known limitations

- Source availability depends on upstream domains/anti-bot rules; MHG can be
  unreachable on some networks.
- The fold animation is a 2D mesh approximation, not a simulated paper sheet.
- No LTR reading mode, cross-source aggregation or manual library import.
- Aarch64 packages need a static libwebp; the device does not ship libwebp.so.
