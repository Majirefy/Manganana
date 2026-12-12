#include "ui/canvas.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include <algorithm>
#include <stdexcept>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#ifndef MANGANANA_NO_WEBP
#include <webp/decode.h>
#endif

namespace manganana::ui {
namespace {
std::string colorKey(const std::string& s, int size, Color c) {
  return std::to_string(size) + "|" + std::to_string(c.r) + "," +
         std::to_string(c.g) + "," + std::to_string(c.b) + "|" + s;
}

// SDL_ttf textures include the full advance/line box. Trim transparent
// padding so HAlign::Center / VAlign::Middle center the actual ink, not the
// font's advance width. This matters for tiny key caps.
SDL_Surface* trimTextSurface(SDL_Surface* src) {
  if (!src) return nullptr;
  if (SDL_LockSurface(src) != 0) return src;
  const auto* fmt = src->format;
  int minx = src->w, miny = src->h, maxx = -1, maxy = -1;
  for (int y = 0; y < src->h; ++y) {
    const auto* row = static_cast<const Uint8*>(src->pixels) + y * src->pitch;
    for (int x = 0; x < src->w; ++x) {
      Uint8 r = 0, g = 0, b = 0, a = 0;
      const Uint32 px = *reinterpret_cast<const Uint32*>(
          row + x * fmt->BytesPerPixel);
      SDL_GetRGBA(px, fmt, &r, &g, &b, &a);
      if (a == 0) continue;
      minx = std::min(minx, x);
      maxx = std::max(maxx, x);
      miny = std::min(miny, y);
      maxy = std::max(maxy, y);
    }
  }
  SDL_UnlockSurface(src);
  if (maxx < minx || maxy < miny) return src;
  SDL_Surface* out = SDL_CreateRGBSurfaceWithFormat(
      0, maxx - minx + 1, maxy - miny + 1, 32, src->format->format);
  if (!out) return src;
  SDL_Rect sr{minx, miny, maxx - minx + 1, maxy - miny + 1};
  SDL_BlitSurface(src, &sr, out, nullptr);
  SDL_FreeSurface(src);
  return out;
}
}  // namespace

Canvas::Canvas(std::string asset_root, bool)
    : asset_root_(std::move(asset_root)) {}

Canvas::Canvas(SDL_Renderer* renderer, std::string asset_root)
    : renderer_(renderer), asset_root_(std::move(asset_root)) {
  if (!renderer_) throw std::runtime_error("Canvas: null renderer");
  SDL_RendererInfo info{};
  if (SDL_GetRendererInfo(renderer_, &info) == 0)
    software_ = (info.flags & SDL_RENDERER_SOFTWARE) != 0;
  SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
}

Canvas::~Canvas() {
  for (auto& [_, f] : fonts_) TTF_CloseFont(f);
  for (auto& [_, t] : text_cache_) SDL_DestroyTexture(t);
  for (auto& [_, im] : images_) SDL_DestroyTexture(im.tex);
}

TTF_Font* Canvas::font(int size) {
  auto it = fonts_.find(size);
  if (it != fonts_.end()) return it->second;
  const std::string path = asset_root_ + "/fonts/zpix.ttf";
  TTF_Font* f = TTF_OpenFont(path.c_str(), size);
  if (!f) throw std::runtime_error("TTF_OpenFont failed: " + path + " " + TTF_GetError());
  TTF_SetFontHinting(f, TTF_HINTING_NONE);
  TTF_SetFontKerning(f, 0);
  fonts_[size] = f;
  return f;
}

SDL_Rect Canvas::abs(Rect r) const {
  return SDL_Rect{origin_x_ + r.x, origin_y_ + r.y, r.w, r.h};
}

void Canvas::beginFrame(Color bg) {
  origin_x_ = 0;
  origin_y_ = 0;
  clip_stack_.clear();
  SDL_RenderSetClipRect(renderer_, nullptr);
  clear(bg);
}

void Canvas::clear(Color c) {
  SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
  SDL_RenderClear(renderer_);
}

void Canvas::fillAbs(SDL_Rect r, Color c) {
  SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
  SDL_RenderFillRect(renderer_, &r);
}

void Canvas::fill(Rect r, Color c) { fillAbs(abs(r), c); }

void Canvas::stroke(Rect r, Color c, int width) {
  SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
  for (int i = 0; i < width; ++i) {
    SDL_Rect rr{origin_x_ + r.x + i, origin_y_ + r.y + i, r.w - i * 2, r.h - i * 2};
    if (rr.w <= 0 || rr.h <= 0) break;
    SDL_RenderDrawRect(renderer_, &rr);
  }
}

void Canvas::rect(Rect r, Color fill_color, Color stroke_color, int width) {
  fill(r, fill_color);
  stroke(r, stroke_color, width);
}

void Canvas::line(int x1, int y1, int x2, int y2, Color c, int width) {
  SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
  for (int i = 0; i < width; ++i) {
    SDL_RenderDrawLine(renderer_, origin_x_ + x1, origin_y_ + y1 + i,
                       origin_x_ + x2, origin_y_ + y2 + i);
  }
}

void Canvas::card(Rect r, Color fill_color, bool selected, Color top_strip,
                  bool has_top_strip) {
  const int sh = kCardShadow;
  fill(Rect{r.x + sh, r.y + sh, r.w, r.h}, kInk);
  rect(r, fill_color, selected ? kCoral : kInk, selected ? kSelectedBorder : kCardBorder);
  if (has_top_strip) fill(Rect{r.x, r.y, r.w, kCardTopStrip}, top_strip);
}

void Canvas::image(const std::string& path, Rect r, bool cover) {
  int iw = 0, ih = 0;
  SDL_Texture* tex = imageTexture(path, iw, ih);
  if (!tex) {
    fill(r, Color{230, 232, 240});
    stroke(r, kInk, 2);
    return;
  }
  SDL_Rect dst = abs(r);
  SDL_Rect src{0, 0, iw, ih};
  if (cover && iw > 0 && ih > 0) {
    const double da = static_cast<double>(r.w) / r.h;
    const double sa = static_cast<double>(iw) / ih;
    if (sa > da) {
      src.w = static_cast<int>(ih * da);
      src.x = (iw - src.w) / 2;
    } else {
      src.h = static_cast<int>(iw / da);
      src.y = (ih - src.h) / 2;
    }
  }
  SDL_RenderCopy(renderer_, tex, &src, &dst);
}

bool Canvas::imageSize(const std::string& path, int& w, int& h) {
  SDL_Texture* tex = imageTexture(path, w, h);
  return tex != nullptr && w > 0 && h > 0;
}

void Canvas::imageFold(const std::string& path, Rect r, float t, bool expand) {
  if (t <= 0.001f) {
    if (!expand) image(path, r);
    return;
  }
  if (t >= 0.999f) {
    if (expand) image(path, r);
    return;
  }
  int iw = 0, ih = 0;
  SDL_Texture* tex = imageTexture(path, iw, ih);
  if (!tex || iw <= 0 || ih <= 0) return;
  const int kStrips = software_ ? 10 : 28;
  const int kRows = software_ ? 4 : 10;
  constexpr float kPi = 3.14159265358979323846f;
  const float ease = t;
  const float span = static_cast<float>(r.w) * (expand ? ease : (1.0f - 0.92f * ease));
  const float origin_x = expand ? (r.x + r.w - span) : r.x;
  const SDL_Rect base = abs(r);
  std::vector<SDL_Vertex> verts;
  std::vector<int> idx;
  verts.reserve((kStrips + 1) * (kRows + 1));
  idx.reserve(kStrips * kRows * 6);
  for (int row = 0; row <= kRows; ++row) {
    const float v = static_cast<float>(row) / kRows;
    for (int col = 0; col <= kStrips; ++col) {
      const float u = static_cast<float>(col) / kStrips;
      const float bow = std::sin(kPi * v) * std::sin(kPi * u) * 9.0f * ease *
                        (expand ? -1.0f : 1.0f);
      const float x = static_cast<float>(base.x) + (origin_x + span * u) - r.x + bow;
      const float y = static_cast<float>(base.y) + r.h * v;
      const float edge = expand ? u : (1.0f - u);
      const Uint8 shade = static_cast<Uint8>(255.0f - 38.0f * ease * (1.0f - edge));
      const SDL_Color vc{shade, shade, shade, 255};
      verts.push_back(SDL_Vertex{{x, y}, vc, {u, v}});
    }
  }
  for (int row = 0; row < kRows; ++row) {
    for (int col = 0; col < kStrips; ++col) {
      const int a = row * (kStrips + 1) + col;
      const int b = a + 1;
      const int c = a + (kStrips + 1);
      const int d = c + 1;
      idx.insert(idx.end(), {a, b, c, c, b, d});
    }
  }
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(renderer_, tex, verts.data(), static_cast<int>(verts.size()),
                     idx.data(), static_cast<int>(idx.size()));
  const int edge = expand ? static_cast<int>(base.x + r.w - span)
                          : static_cast<int>(base.x + span);
  fill(Rect{std::max(base.x, edge - 3), base.y, 3, r.h},
       Color{0, 0, 0, static_cast<Uint8>(90 * ease)});
}

void Canvas::imageCurl(const std::string& front, const std::string& back, Rect r,
                       float t) {
  if (t <= 0.001f) { image(front, r); return; }
  if (t >= 0.999f) { image(back, Rect{r.x - r.w, r.y, r.w, r.h}); return; }
  const bool is_back = t > 0.5f;
  int iw = 0, ih = 0;
  SDL_Texture* tex = imageTexture(is_back ? back : front, iw, ih);
  if (!tex || iw <= 0 || ih <= 0) return;
  const int kU = software_ ? 12 : 32;
  const int kV = software_ ? 6 : 12;
  constexpr float kPi = 3.14159265358979323846f;
  const float theta = t * kPi;
  const float cs = std::cos(theta);
  const float sn = std::sin(theta);
  std::vector<SDL_Vertex> verts;
  std::vector<int> idx;
  verts.reserve((kU + 1) * (kV + 1));
  idx.reserve(kU * kV * 6);
  for (int vi = 0; vi <= kV; ++vi) {
    const float v = static_cast<float>(vi) / kV;
    for (int ui = 0; ui <= kU; ++ui) {
      const float u = static_cast<float>(ui) / kU;
      const float bend = std::sin(kPi * u) * sn * 24.0f;
      const float x = static_cast<float>(r.x) + r.w * u * cs + bend;
      const float scale = 1.0f - 0.05f * sn * std::sin(kPi * u);
      const float y = static_cast<float>(r.y) + r.h * (0.5f + (v - 0.5f) * scale);
      const float tex_u = is_back ? 1.0f - u : u;
      const float shade = is_back ? 205.0f : (255.0f - 35.0f * t);
      SDL_Color c{static_cast<Uint8>(shade), static_cast<Uint8>(shade),
                  static_cast<Uint8>(shade), 255};
      verts.push_back(SDL_Vertex{{x, y}, c, {tex_u, v}});
    }
  }
  for (int vi = 0; vi < kV; ++vi) {
    for (int ui = 0; ui < kU; ++ui) {
      const int a = vi * (kU + 1) + ui;
      const int b = a + 1;
      const int c = a + (kU + 1);
      const int d = c + 1;
      idx.insert(idx.end(), {a, b, c, c, b, d});
    }
  }
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(renderer_, tex, verts.data(), static_cast<int>(verts.size()),
                     idx.data(), static_cast<int>(idx.size()));
  // Fold edge shadow.
  const int edge_x = static_cast<int>(static_cast<float>(r.x) + r.w * cs);
  fill(Rect{edge_x - 3, r.y, 6, r.h},
       Color{0, 0, 0, static_cast<Uint8>(80 + 60 * sn)});
}


void Canvas::imageCurlLeft(const std::string& front, const std::string& back, Rect r,
                           float t) {
  if (t <= 0.001f) { image(front, r); return; }
  if (t >= 0.999f) { return; }
  const bool is_back = t > 0.5f;
  int iw = 0, ih = 0;
  SDL_Texture* tex = imageTexture(is_back ? back : front, iw, ih);
  if (!tex || iw <= 0 || ih <= 0) return;
  const int kU = software_ ? 12 : 32;
  const int kV = software_ ? 6 : 12;
  constexpr float kPi = 3.14159265358979323846f;
  const float theta = t * kPi;
  const float cs = std::cos(theta);
  const float sn = std::sin(theta);
  std::vector<SDL_Vertex> verts;
  std::vector<int> idx;
  verts.reserve((kU + 1) * (kV + 1));
  idx.reserve(kU * kV * 6);
  for (int vi = 0; vi <= kV; ++vi) {
    const float v = static_cast<float>(vi) / kV;
    for (int ui = 0; ui <= kU; ++ui) {
      const float u = static_cast<float>(ui) / kU;
      const float bend = std::sin(kPi * u) * sn * 24.0f;
      const float x = static_cast<float>(r.x) + r.w * (1.0f - u * cs) - bend;
      const float scale = 1.0f - 0.05f * sn * std::sin(kPi * u);
      const float y = static_cast<float>(r.y) + r.h * (0.5f + (v - 0.5f) * scale);
      const float tex_u = is_back ? u : 1.0f - u;
      const float shade = is_back ? 205.0f : (255.0f - 35.0f * t);
      SDL_Color c{static_cast<Uint8>(shade), static_cast<Uint8>(shade),
                  static_cast<Uint8>(shade), 255};
      verts.push_back(SDL_Vertex{{x, y}, c, {tex_u, v}});
    }
  }
  for (int vi = 0; vi < kV; ++vi) {
    for (int ui = 0; ui < kU; ++ui) {
      const int a = vi * (kU + 1) + ui;
      const int b = a + 1;
      const int c = a + (kU + 1);
      const int d = c + 1;
      idx.insert(idx.end(), {a, b, c, c, b, d});
    }
  }
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(renderer_, tex, verts.data(), static_cast<int>(verts.size()),
                     idx.data(), static_cast<int>(idx.size()));
  const int edge_x = static_cast<int>(static_cast<float>(r.x) + r.w * (1.0f - cs));
  fill(Rect{edge_x - 3, r.y, 6, r.h},
       Color{0, 0, 0, static_cast<Uint8>(80 + 60 * sn)});
}

SDL_Texture* Canvas::imageTexture(const std::string& path, int& w, int& h) {
  auto it = images_.find(path);
  if (it != images_.end()) {
    w = it->second.w;
    h = it->second.h;
    return it->second.tex;
  }
  int n = 0;
  unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 4);
  bool webp = false;
#ifndef MANGANANA_NO_WEBP
  if (!data) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return nullptr;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::vector<unsigned char> bytes(static_cast<size_t>(std::max(0L, size)));
    if (!bytes.empty()) std::fread(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    if (!WebPGetInfo(bytes.data(), bytes.size(), &w, &h)) return nullptr;
    data = WebPDecodeRGBA(bytes.data(), bytes.size(), &w, &h);
    if (!data) return nullptr;
    webp = true;
  }
#endif
  if (!data) return nullptr;
  SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
      data, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
  if (!surf) {
#ifndef MANGANANA_NO_WEBP
    if (webp) WebPFree(data); else stbi_image_free(data);
#else
    stbi_image_free(data);
#endif
    return nullptr;
  }
  SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
  SDL_FreeSurface(surf);
#ifndef MANGANANA_NO_WEBP
  if (webp) WebPFree(data); else stbi_image_free(data);
#else
  stbi_image_free(data);
#endif
  if (tex) SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);
  images_[path] = Img{tex, w, h};
  return tex;
}

int Canvas::textWidth(const std::string& s, int size) {
  int w = 0, h = 0;
  TTF_SizeUTF8(font(size), s.c_str(), &w, &h);
  return w;
}

int Canvas::textHeight(const std::string& s, int size) {
  int w = 0, h = 0;
  TTF_SizeUTF8(font(size), s.c_str(), &w, &h);
  return h;
}

SDL_Texture* Canvas::textTexture(const std::string& s, int size, Color c) {
  const std::string key = colorKey(s, size, c);
  auto it = text_cache_.find(key);
  if (it != text_cache_.end()) return it->second;
  SDL_Color sc{c.r, c.g, c.b, c.a};
  SDL_Surface* surf = TTF_RenderUTF8_Blended(font(size), s.c_str(), sc);
  if (!surf) return nullptr;
  surf = trimTextSurface(surf);
  SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
  SDL_FreeSurface(surf);
  if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  text_cache_[key] = tex;
  return tex;
}

void Canvas::text(const std::string& s, int x, int y, int size, Color c,
                  HAlign h, VAlign v) {
  if (s.empty()) return;
  SDL_Texture* tex = textTexture(s, size, c);
  if (!tex) return;
  int tw_ = 0, th_ = 0;
  SDL_QueryTexture(tex, nullptr, nullptr, &tw_, &th_);
  int px = x;
  if (h == HAlign::Center) px = x - tw_ / 2;
  if (h == HAlign::Right) px = x - tw_;
  int py = y;
  if (v == VAlign::Middle) py = y - th_ / 2;
  if (v == VAlign::Bottom) py = y - th_;
  SDL_Rect dst{origin_x_ + px, origin_y_ + py, tw_, th_};
  SDL_RenderCopy(renderer_, tex, nullptr, &dst);
}

void Canvas::pushClip(Rect r) {
  SDL_Rect rr = abs(r);
  clip_stack_.push_back(rr);
  SDL_RenderSetClipRect(renderer_, &rr);
}

void Canvas::popClip() {
  if (!clip_stack_.empty()) clip_stack_.pop_back();
  if (clip_stack_.empty()) {
    SDL_RenderSetClipRect(renderer_, nullptr);
  } else {
    SDL_RenderSetClipRect(renderer_, &clip_stack_.back());
  }
}

}  // namespace manganana::ui
