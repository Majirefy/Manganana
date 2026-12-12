# RG DS Plus device validation

No physical RG DS Plus was attached to this workspace; these are the exact
steps to finish hardware validation.

## 1. Panel orientation

```sh
./manganana --banana --panel-test --screenshot /tmp/panel.bmp
```

Open `/tmp/panel.bmp` on the device or copy it back from the device. Verify:

- physical left panel shows `LEFT / DISPLAY ONLY`
- physical right panel shows `RIGHT / TOUCH ONLY`
- the crosshair is upright, not mirrored
- target output is 1024×1536 (two stacked 1024×768 panels)

If left/right are swapped, change the source/destination rects in
`TargetPresenter::present()`. If the image is mirrored, change the rotation
angle/sign together with `TargetPresenter::touchToPage()`.

## 2. Touch mapping

Expected mapping for native `(x,y)` on the right panel (`x >= 1024`):

```text
page_x = y
page_y = 1024 - (x - 1024)
```

Test points:

| native | page-local |
|---|---|
| `512,384` | `384,512` |
| `700,200` | `200,324` |
| `512,700` | `700,512` |
| top panel | ignored |

Confirm the crosshair lands on the page-local point, and that a left-panel tap
never navigates or opens a row.

## 3. Reader/GPU

- set “折页” in Settings, turn a page
- confirm the curl is not clipped at the gutter and keeps 60fps
- if `SDL_RenderGeometry` fails on the GLES target, fall back to the default
  slide transition
- verify page texture upload/decode does not stall the UI thread

## 4. Performance / memory

Record:

```text
idle RSS
Home live fetch RSS
Reader 20-page chapter RSS
chapter load time
page-turn frame time (P50/P95)
cache sizes after 3 chapters
prefetch hit/miss
```

## 5. Package

`make package` currently creates `dist/manganana-dev.tar.gz` from the host
build. A real device package still needs the BananaOS cross toolchain and target
SDL2/ttf/curl/webp/openssl libraries.
