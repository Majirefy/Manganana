#pragma once

#include <SDL.h>
#include <SDL_ttf.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "ui/design.hpp"

namespace manganana::ui {

enum class HAlign { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

class Canvas {
 public:
  Canvas(SDL_Renderer* renderer, std::string asset_root);
  virtual ~Canvas();

  Canvas(const Canvas&) = delete;
  Canvas& operator=(const Canvas&) = delete;

  virtual void beginFrame(Color bg);
  void setOrigin(int ox) { origin_x_ = ox; }
  void setOriginY(int oy) { origin_y_ = oy; }
  [[nodiscard]] int originX() const { return origin_x_; }
  [[nodiscard]] int originY() const { return origin_y_; }

  virtual void clear(Color c);
  virtual void fill(Rect r, Color c);
  virtual void stroke(Rect r, Color c, int width = 2);
  virtual void rect(Rect r, Color fill, Color stroke_color, int width = 2);
  virtual void line(int x1, int y1, int x2, int y2, Color c, int width = 1);
  virtual void card(Rect r, Color fill, bool selected = false, Color top_strip = {},
            bool has_top_strip = false);
  virtual void image(const std::string& path, Rect r, bool cover = true);
  virtual bool imageSize(const std::string& path, int& w, int& h);
  // GPU mesh approximation of a page folding toward the spine. The page is
  // compressed horizontally in 32 textured strips; the caller composites the
  // revealed page underneath.
  virtual void imageFold(const std::string& path, Rect r, float t, bool expand = false);
  // Full page rotation around the gutter with a bowed mesh and backface.
  // `front` covers t<0.5, `back` covers t>0.5; r is the right-page rect
  // (x is the gutter, width is page width).
  virtual void imageCurl(const std::string& front, const std::string& back, Rect r, float t);
  virtual void imageCurlLeft(const std::string& front, const std::string& back, Rect r,
                     float t);

  virtual void text(const std::string& s, int x, int y, int size, Color c,
            HAlign h = HAlign::Left, VAlign v = VAlign::Top);
  [[nodiscard]] int textWidth(const std::string& s, int size);
  [[nodiscard]] int textHeight(const std::string& s, int size);

  virtual void pushClip(Rect r);
  virtual void popClip();

  [[nodiscard]] SDL_Renderer* raw() const { return renderer_; }

 protected:
  Canvas(std::string asset_root, bool gl_backend);
  TTF_Font* font(int size);
  SDL_Texture* textTexture(const std::string& s, int size, Color c);
  SDL_Texture* imageTexture(const std::string& path, int& w, int& h);
  void fillAbs(SDL_Rect r, Color c);
  [[nodiscard]] SDL_Rect abs(Rect r) const;

  SDL_Renderer* renderer_ = nullptr;
  bool software_ = false;
  std::string asset_root_;
  int origin_x_ = 0;
  int origin_y_ = 0;
  std::vector<SDL_Rect> clip_stack_;

  struct Img {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
  };
  std::unordered_map<int, TTF_Font*> fonts_;
  std::unordered_map<std::string, SDL_Texture*> text_cache_;
  std::unordered_map<std::string, Img> images_;
};

}  // namespace manganana::ui
