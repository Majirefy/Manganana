#pragma once
#include <cstdint>
namespace manganana::platform {
// Dual DSI EGL/GBM presenter. Uploads a 1024x1536 stacked RGBA canvas and
// draws its top/bottom halves on the two panels through GLES.
class EglStackPresenter {
 public:
  EglStackPresenter();
  ~EglStackPresenter();
  bool init();
  bool present(const void* rgba, int w, int h);
  bool makeCurrent();
  bool presentTexture(unsigned int tex, int w, int h);
  // Detected physical panel mode (DSI-2 top panel; 0 before init()).
  [[nodiscard]] int panelWidth() const;
  [[nodiscard]] int panelHeight() const;
 private:
  struct Impl;
  Impl* impl_ = nullptr;
};
}
