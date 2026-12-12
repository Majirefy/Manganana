# Manganana development status

Last updated: 2026-12-11

## Running

- Host C++17/SDL2: `make && ./manganana`
- GPU probe: `./manganana --gpu-check` → Metal on the macOS dev host
- Host target sim: `./manganana --target` → 2048×768 side-by-side
- Device path: `./manganana --banana-egl` → native GLES Canvas + EGL/GBM dual panels
- Device fallback: `./manganana --banana-drm` → software Canvas + DRM dumb buffers
- Panel calibration image: `./manganana --panel-test --screenshot /tmp/panel.bmp`
- Smoke: `./tests/smoke.sh`

## Done

- Zpix pixel UI, ink-trimmed text, GPU texture cache
- Right-page-only touch; left page is display-only
- Immersive Reader: HUD hidden by default, center tap or Tab/Y toggles,
  auto-hide 3.2s; left/right strips turn pages
- Home / Detail / Search / Settings / Reader
- Four live source adapters: CopyManga, MHG, GZM, DOK
- Four working readers: Copy, MHG, GZM, DOK
- Copy: JSON API, 5-domain failover, throttle, cached GET
- MHG: HTML list/search/detail, LZString + packer chapter unpack, Referer
- GZM: HTML list/search/detail, JSON-LD chapters, JPG/WebP decoder
- DOK: HTML list/search/detail, AES-128-CBC chapter params, base64 CDN path,
  duokanmh Referer, WebP pages
- Search loading/results/empty, default first result, live result → detail
- Long chapter lists paginate 9 rows/page; clickable prev/next
- Reader up to 20 pages/chapter, 4 parallel downloads, page cache
- Cross-chapter prefetch of the next chapter after opening a chapter
- Cache caps/eviction: pages 256MB, covers 64MB, HTTP 64MB
- Settings/favorites persist in `config/state.json`
- GPU reader transition: slide default; “折页” 32×12 gutter curl + backface
- Target presenter + `--panel-test` calibration artifact
- BananaOS launcher/package skeleton (`packaging/bananaos`, `make package`)

## Known gaps

- Physical RG DS Plus validation completed for panel order, touch mapping,
  Reader HUD and page turn; see `device-validation-report.md`.
- `make package` produces a host dev tar, not a cross-compiled BananaOS image
- The curl is a 2D mesh/backface approximation, not a physically simulated
  rounded sheet
- Fold mid-frame and GLES frame timings are not measured yet
- Cache prefetch runs in a detached worker; it has no UI progress/failure state
- Source list pagination (beyond chapters) is still limited
- No eviction test at the configured size caps under real library volume

## Next

1. Run `--panel-test` on RG DS Plus; fix panel order/mirror and touch mapping.
2. Cross-compile for BananaOS (done for aarch64); keep webp/openssl static.
3. Measure memory (1GB), page decode time, cache eviction, prefetch hit rate.
4. Build the installer/launcher entry expected by BananaOS.
5. Validate/refine the 2D mesh backface curl on target GLES; keep slide fallback.
