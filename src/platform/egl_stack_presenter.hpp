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
 private:
  struct Impl;
  Impl* impl_ = nullptr;
};
}
