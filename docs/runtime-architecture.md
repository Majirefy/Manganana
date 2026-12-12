# Runtime architecture (development slice)

## Why two logical pages

The design system is authored on **768×1024** pages (the same coordinates as the
mockups). The host build composes two pages side by side:

```text
logical frame: 1536×1024
left page:     0..768
right page:    768..1536  ← only this page gets hit tests
```

This keeps all tokens, text sizes, card rects and footer lines portable.

## Target presenter

On RG DS Plus each physical panel is **1024×768**. `TargetPresenter` now does:

1. Render the two 768×1024 pages into two render targets/textures.
2. Rotate each page 90° into its 1024×768 panel.
3. Keep the right panel as the only touch surface (`x >= 1024` in the
   framebuffer), mapping touch coordinates back into the right page's logical
   coordinates.
4. Present through the Banana SDL2 GLES backend (`SDL_BANANA_PANELS=side`) when
   running on device; use the zero-copy path documented in
   `page-turn-performance.md`.

The host can exercise the target path with `--target`. The raw framebuffer is
2048×768 side-by-side in the host simulation; the device uses `--banana`
1024×1536 stacked panels (top = left/display, bottom = right/touch). Touch
mapping is`page_x = panel_y`, `page_y = 1024 - panel_x`.

## GPU path

- Interactive: `SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC`.
- macOS dev: Metal (verified with `./manganana --gpu-check`).
- Target: Banana SDL2 GLES2/GLES3 zero-copy panels.
- Text and cover/page images are cached as textures; `stb_image` decodes only
  once on load. No CPU frame composition.
- Nearest-neighbour texture scaling; no smoothing.
- Static screens use `SDL_WaitEventTimeout`; the loop only redraws on input or
  while an animation is active. This matters for battery/heat on a 1GB device.

## Animations

Current:

- 167ms GPU fade-in on navigation.
- Touch ripple on the right page (expanding cyan square outline).
- Search input → results: lower region slides vertically over 180ms with
  cubic ease-out. The scope/hot/field row does not move. Results slide down
  from the top; keyboard/candidates slide down out.
- Search results → input: reverse; keyboard/candidates slide up from the bottom.
- ~240ms GPU two-page slide with seam shadow on reader spread changes.
- The “折页” setting uses a 32×12 SDL_RenderGeometry mesh: the old right page
  rotates around the gutter, the new left page is the backface, with curved
  edges, shading and a dark fold shadow.
- Idle redraw disabled.

Next:

- Reader page turn: GPU slide + seam shadow today; true mesh/fold remains the
  target budget in `page-turn-performance.md`.
- Card press: 2px press offset + short shadow compression.
- On-device confirmation of BananaOS panel order/rotation.

## Input

- Pointer events are converted to the 1536×1024 logical frame.
- `x < 768` is discarded before hit testing.
- Hit boxes are stored in right-page-local coordinates.
- Left page screens never register a hit box.

## Build

```sh
make
./manganana              # GPU window
./manganana --gpu-check  # renderer name/flags
./tests/smoke.sh         # headless pixel screenshots
```

Screenshot mode is the only software renderer path; it exists for verification,
not for the product runtime.
