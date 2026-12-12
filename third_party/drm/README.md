# DRM/GBM headers

Minimal libdrm and Mesa GBM headers used only to compile the BananaOS target.
They are not linked as vendored libraries; the device provides `libdrm.so` and
`libgbm.so`.

- `drm.h`, `drm_fourcc.h`, `drm_mode.h`, `xf86drmMode.h`: libdrm, MIT.
- `gbm.h`: Mesa, MIT.

Upstream: https://gitlab.freedesktop.org/mesa/drm and
https://gitlab.freedesktop.org/mesa/mesa
