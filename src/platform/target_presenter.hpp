#pragma once

#include <SDL.h>

#include "ui/canvas.hpp"

namespace manganana::platform {

// Presents the logical 1536x1024 two-page canvas into the target 2048x768
// framebuffer by rotating each 768x1024 page into its 1024x768 panel.
enum class TargetLayout { SideBySide, Stacked };

class TargetPresenter {
 public:
  explicit TargetPresenter(SDL_Renderer* renderer,
                           TargetLayout layout = TargetLayout::SideBySide);
  ~TargetPresenter();

  TargetPresenter(const TargetPresenter&) = delete;
  TargetPresenter& operator=(const TargetPresenter&) = delete;

  [[nodiscard]] bool ok() const { return target_ != nullptr; }
  void beginLogical();
  void present();

  // Native touch (2048x768) -> right page local (768x1024). Returns false for
  // the left/non-touch panel.
  static bool touchToPage(int native_x, int native_y, float& page_x, float& page_y,
                          TargetLayout layout = TargetLayout::SideBySide);

 private:
  SDL_Renderer* renderer_ = nullptr;
  SDL_Texture* target_ = nullptr;
  TargetLayout layout_ = TargetLayout::SideBySide;
};

}  // namespace manganana::platform
