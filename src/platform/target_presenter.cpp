#include "platform/target_presenter.hpp"

#include <cstdio>

namespace manganana::platform {

TargetPresenter::TargetPresenter(SDL_Renderer* renderer, TargetLayout layout)
    : renderer_(renderer), layout_(layout) {
  target_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_TARGET, 1536, 1024);
  if (!target_) {
    std::fprintf(stderr, "TargetPresenter: SDL_CreateTexture failed: %s\n",
                 SDL_GetError());
    return;
  }
  SDL_SetTextureScaleMode(target_, SDL_ScaleModeNearest);
}

TargetPresenter::~TargetPresenter() {
  if (target_) SDL_DestroyTexture(target_);
}

void TargetPresenter::beginLogical() {
  SDL_SetRenderTarget(renderer_, target_);
  SDL_RenderSetClipRect(renderer_, nullptr);
}

void TargetPresenter::present() {
  SDL_SetRenderTarget(renderer_, nullptr);
  SDL_RenderSetClipRect(renderer_, nullptr);
  SDL_SetRenderDrawColor(renderer_, 21, 19, 28, 255);
  SDL_RenderClear(renderer_);

  const SDL_Rect left_src{0, 0, 768, 1024};
  const SDL_Rect right_src{768, 0, 768, 1024};

  // dstrect describes the page BEFORE rotation. A 768x1024 rect centered on
  // each 1024x768 panel rotates to exactly 1024x768 without cropping. Using a
  // 1024x768 dstrect here would scale first and then rotate, clipping the page.
  if (layout_ == TargetLayout::Stacked) {
    // Two 1024x768 panels stacked: top = left/display page, bottom = right/touch.
    const SDL_Rect top_dst{512 - 384, 384 - 512, 768, 1024};
    const SDL_Rect bottom_dst{512 - 384, 1152 - 512, 768, 1024};
    SDL_RenderCopyEx(renderer_, target_, &left_src, &top_dst, 90.0, nullptr,
                     SDL_FLIP_NONE);
    SDL_RenderCopyEx(renderer_, target_, &right_src, &bottom_dst, 90.0, nullptr,
                     SDL_FLIP_NONE);
  } else {
    const SDL_Rect left_dst{512 - 384, 384 - 512, 768, 1024};
    const SDL_Rect right_dst{1536 - 384, 384 - 512, 768, 1024};
    SDL_RenderCopyEx(renderer_, target_, &left_src, &left_dst, 90.0, nullptr,
                     SDL_FLIP_NONE);
    SDL_RenderCopyEx(renderer_, target_, &right_src, &right_dst, 90.0, nullptr,
                     SDL_FLIP_NONE);
  }
}

bool TargetPresenter::touchToPage(int native_x, int native_y, float& page_x,
                                  float& page_y, TargetLayout layout) {
  int px = 0, py = 0;
  if (layout == TargetLayout::Stacked) {
    // The touch digitizer reports 0..1023 x 0..767 for the bottom panel.
    // Some SDL/patched backends report window coordinates with y+768; accept
    // both shapes.
    px = native_x;
    py = native_y >= 768 ? native_y - 768 : native_y;
    if (px < 0 || px >= 1024 || py < 0 || py >= 768) return false;
  } else {
    if (native_x < 1024) return false;
    px = native_x - 1024;
    py = native_y;
  }
  page_x = static_cast<float>(py);
  page_y = static_cast<float>(1024 - px);
  return page_x >= 0.0f && page_x < 768.0f && page_y >= 0.0f && page_y < 1024.0f;
}

}  // namespace manganana::platform
