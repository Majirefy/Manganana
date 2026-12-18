#pragma once

#include <cstdint>

namespace manganana::platform {

// Minimal dual-panel DRM/KMS presenter for RG DS Plus (1024x768 panels) and
// RG DS (640x480 panels). It accepts the rotated logical canvas (1024x1536 on
// RG DS Plus, i.e. 2 x logical 1024x768) and flips two dumb buffers, scaling
// each logical half to the detected panel mode when the mode is smaller.
// This is the bring-up path; an EGL/GBM texture presenter can replace present().
class DrmStackPresenter {
 public:
  DrmStackPresenter();
  ~DrmStackPresenter();
  DrmStackPresenter(const DrmStackPresenter&) = delete;
  DrmStackPresenter& operator=(const DrmStackPresenter&) = delete;

  bool init();
  bool ok() const { return fd_ >= 0; }
  bool present(const void* pixels, int pitch, int w, int h);
  [[nodiscard]] int fd() const { return fd_; }
  // Detected physical panel mode (read from DRM/KMS; 0 before init()).
  [[nodiscard]] int panelWidth() const { return static_cast<int>(top_.w); }
  [[nodiscard]] int panelHeight() const { return static_cast<int>(top_.h); }

 private:
  struct Panel {
    uint32_t conn = 0, crtc = 0, w = 0, h = 0;
    struct Buf { uint32_t handle = 0, fb = 0, pitch = 0; uint64_t size = 0; uint8_t* map = nullptr; } buf[2];
    int front = 0;
    bool first = true;
  };
  bool findPanels();
  bool makeBuffers(Panel& p);
  bool flip(Panel& p, uint32_t fb, bool wait);
  bool waitFlip();
  void freePanel(Panel& p);

  int fd_ = -1;
  Panel top_{}, bottom_{};
};

}  // namespace manganana::platform
