#pragma once
#include <string>
#include "ui/canvas.hpp"
namespace manganana::platform { class EglStackPresenter; }
namespace manganana::ui {
class GlesCanvas : public Canvas {
 public:
  GlesCanvas(platform::EglStackPresenter& presenter, std::string asset_root);
  ~GlesCanvas() override;
  GlesCanvas(const GlesCanvas&) = delete;
  GlesCanvas& operator=(const GlesCanvas&) = delete;

  void beginFrame(Color bg) override;
  void clear(Color c) override;
  void fill(Rect r, Color c) override;
  void stroke(Rect r, Color c, int width) override;
  void rect(Rect r, Color fill_color, Color stroke_color, int width) override;
  void line(int x1, int y1, int x2, int y2, Color c, int width) override;
  void card(Rect r, Color fill_color, bool selected, Color top_strip,
            bool has_top_strip) override;
  void image(const std::string& path, Rect r, bool cover) override;
  bool imageSize(const std::string& path, int& w, int& h) override;
  void imageFold(const std::string& path, Rect r, float t, bool expand) override;
  void imageCurl(const std::string& front, const std::string& back, Rect r,
                 float t) override;
  void imageCurlLeft(const std::string& front, const std::string& back, Rect r,
                     float t) override;
  void text(const std::string& s, int x, int y, int size, Color c, HAlign h,
            VAlign v) override;
  void pushClip(Rect r) override;
  void popClip() override;

  [[nodiscard]] unsigned int texture() const;
  bool saveBmp(const char* path) const;
  bool readArgb(std::vector<unsigned char>& out) const;

 private:
  struct Impl;
  Impl* gl_ = nullptr;
};
}
