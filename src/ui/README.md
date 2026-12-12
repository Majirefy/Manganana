# `src/ui` — design system (C++)

`design.hpp` is the C++ counterpart of `docs/ui-system.md`. It contains only
tokens, layout helpers and component intents; drawing lives in the SDL2/GLES
renderer.

## Rules

- Page code passes `Rect` + content, never colors/borders/shadows.
- `right_aligned(rect)` is an invariant for Segmented/Slider/Stepper.
- `button_label_area(button)` is the only area a composite button's label may
  be centered in.
- `card_in_margins(rect)` is asserted in debug builds.
- `static_assert`s catch column/margin drift at compile time.

## Current

- `canvas.hpp/.cpp`: SDL2 GPU renderer, Zpix text and image texture caches.
- `components.hpp/.cpp`: cards, buttons, segmented, slider, stepper, source chip,
  key hints and footer line.
- `screens.hpp/.cpp`: Home / Detail / Search / Settings / Reader.

## Still to add

1. Debug layout audit that records every card/control rect and fails on
   right-edge/center/margin violations.
2. Search panel slide animation (see `docs/runtime-architecture.md`).
3. Page-turn GPU fold pass.
4. Keep tokens in sync with `docs/ui-system.md`; change both together.
