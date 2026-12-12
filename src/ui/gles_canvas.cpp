#include "ui/gles_canvas.hpp"
#include "platform/egl_stack_presenter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <cstdint>
#include <vector>

#include <GLES2/gl2.h>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#ifndef MANGANANA_NO_WEBP
#include <webp/decode.h>
#endif

namespace manganana::ui {
namespace {
constexpr int kW = 1536, kH = 1024;
GLuint compile(GLenum type, const char* src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char b[512];
    glGetShaderInfoLog(s, 512, nullptr, b);
    std::fprintf(stderr, "gles canvas shader: %s\n", b);
    glDeleteShader(s);
    return 0;
  }
  return s;
}
GLuint program(const char* vs, const char* fs, GLuint* pos, GLuint* uv,
               GLuint* us, bool textured) {
  GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
  if (!v || !f) return 0;
  GLuint p = glCreateProgram();
  glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
  glDeleteShader(v); glDeleteShader(f);
  GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) { glDeleteProgram(p); return 0; }
  *pos = glGetAttribLocation(p, "aPos");
  if (textured) { *uv = glGetAttribLocation(p, "aUV"); *us = glGetUniformLocation(p, "uTex"); }
  return p;
}
const char* kSolidVS =
    "attribute vec2 aPos; attribute vec4 aColor; varying vec4 vColor;"
    "uniform vec2 uRes; void main(){vColor=aColor;"
    "gl_Position=vec4(aPos.x/uRes.x*2.0-1.0, 1.0-aPos.y/uRes.y*2.0,0.0,1.0);}";
const char* kSolidFS =
    "precision mediump float; varying vec4 vColor; void main(){gl_FragColor=vColor;}";
const char* kTexVS =
    "attribute vec2 aPos; attribute vec2 aUV; attribute vec4 aColor;"
    "varying vec2 vUV; varying vec4 vColor; uniform vec2 uRes;"
    "void main(){vUV=aUV;vColor=aColor;"
    "gl_Position=vec4(aPos.x/uRes.x*2.0-1.0, 1.0-aPos.y/uRes.y*2.0,0.0,1.0);}";
const char* kTexFS =
    "precision mediump float; varying vec2 vUV; varying vec4 vColor;"
    "uniform sampler2D uTex; void main(){gl_FragColor=texture2D(uTex,vUV)*vColor;}";
}  // namespace

struct GlesCanvas::Impl {
  platform::EglStackPresenter* presenter = nullptr;
  GLuint fbo = 0, tex = 0, solid = 0, textured = 0;
  GLuint sp = 0, tp = 0, tuv = 0, tus = 0;
  GLuint cur_tex = 0;
  std::vector<Rect> clips;
  std::unordered_map<std::string, GLuint> tex_cache;
  std::unordered_map<std::string, std::pair<int, int>> tex_size;
  std::unordered_map<std::string, GLuint> text_cache;
  std::vector<std::string> image_order;

  void useSolid() {
    glUseProgram(solid);
    glUniform2f(glGetUniformLocation(solid, "uRes"), kW, kH);
    glEnableVertexAttribArray(sp);
  }
  void solidQuad(float x, float y, float w, float h, Color c) {
    if (w <= 0 || h <= 0) return;
    useSolid();
    const float a[6 * 6] = {
        x, y, 0, 0, 0, 0, x + w, y, 0, 0, 0, 0, x + w, y + h, 0, 0, 0, 0,
        x, y, 0, 0, 0, 0, x + w, y + h, 0, 0, 0, 0, x, y + h, 0, 0, 0, 0};
    const float col[6 * 4] = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f};
    GLfloat verts[6 * 6];
    for (int i = 0; i < 6; ++i) {
      verts[i * 6 + 0] = a[i * 6 + 0];
      verts[i * 6 + 1] = a[i * 6 + 1];
      verts[i * 6 + 2] = col[0];
      verts[i * 6 + 3] = col[1];
      verts[i * 6 + 4] = col[2];
      verts[i * 6 + 5] = col[3];
    }
    GLint cp = glGetAttribLocation(solid, "aColor");
    glEnableVertexAttribArray(cp);
    glVertexAttribPointer(sp, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), verts);
    glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), verts + 2);
    glDrawArrays(GL_TRIANGLES, 0, 6);
  }
  GLuint upload(SDL_Surface* s, const std::string& key) {
    auto it = tex_cache.find(key);
    if (it != tex_cache.end()) return it->second;
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
    if (!rgba) return 0;
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba->w, rgba->h, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, rgba->pixels);
    tex_size[key] = {rgba->w, rgba->h};
    tex_cache[key] = t;
    SDL_FreeSurface(rgba);
    if (key.rfind("T:", 0) != 0) {
      image_order.push_back(key);
      while (image_order.size() > 32) {
        const std::string old = image_order.front();
        image_order.erase(image_order.begin());
        auto ot = tex_cache.find(old);
        if (ot != tex_cache.end()) {
          glDeleteTextures(1, &ot->second);
          tex_cache.erase(ot);
          tex_size.erase(old);
        }
      }
    }
    return t;
  }
  GLuint textureFor(const std::string& path, int& w, int& h) {
    auto it = tex_cache.find(path);
    if (it != tex_cache.end()) {
      auto sz = tex_size[path]; w = sz.first; h = sz.second; return it->second;
    }
    int n = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 4);
    bool webp = false;
#ifndef MANGANANA_NO_WEBP
    if (!data) {
      std::FILE* f = std::fopen(path.c_str(), "rb");
      if (!f) return 0;
      std::fseek(f, 0, SEEK_END); long nbytes = std::ftell(f); std::fseek(f, 0, SEEK_SET);
      std::vector<unsigned char> bytes(std::max(0L, nbytes));
      if (!bytes.empty()) std::fread(bytes.data(), 1, bytes.size(), f);
      std::fclose(f);
      if (!WebPGetInfo(bytes.data(), bytes.size(), &w, &h)) return 0;
      data = WebPDecodeRGBA(bytes.data(), bytes.size(), &w, &h);
      webp = true;
    }
#endif
    if (!data) return 0;
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(data, w, h, 32, w * 4,
                                                        SDL_PIXELFORMAT_RGBA32);
    GLuint t = s ? upload(s, path) : 0;
    if (s) SDL_FreeSurface(s);
#ifndef MANGANANA_NO_WEBP
    if (webp) WebPFree(data); else stbi_image_free(data);
#else
    stbi_image_free(data);
#endif
    return t;
  }
  GLuint texQuad(const std::string& path, Rect r, bool cover) {
    int w = 0, h = 0;
    GLuint t = textureFor(path, w, h);
    if (!t) return 0;
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    if (cover && w > 0 && h > 0) {
      const double da = static_cast<double>(r.w) / r.h;
      const double sa = static_cast<double>(w) / h;
      if (sa > da) { u0 = static_cast<float>((w - h * da) / 2.0 / w); u1 = 1.0f - u0; }
      else { v0 = static_cast<float>((h - w / da) / 2.0 / h); v1 = 1.0f - v0; }
    }
    useTex();
    glBindTexture(GL_TEXTURE_2D, t);
    const float x = r.x, y = r.y, x2 = r.x + r.w, y2 = r.y + r.h;
    GLfloat a[] = {x,y,u0,v0, 1,1,1,1, x2,y,u1,v0, 1,1,1,1, x2,y2,u1,v1, 1,1,1,1,
                   x,y,u0,v0, 1,1,1,1, x2,y2,u1,v1, 1,1,1,1, x,y2,u0,v1, 1,1,1,1};
    glEnableVertexAttribArray(tp); glEnableVertexAttribArray(tuv);
    GLint cp = glGetAttribLocation(textured, "aColor");
    glEnableVertexAttribArray(cp);
    glVertexAttribPointer(tp, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), a);
    glVertexAttribPointer(tuv, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), a + 2);
    glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), a + 4);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    return t;
  }
  void useTex() {
    glUseProgram(textured);
    glUniform2f(glGetUniformLocation(textured, "uRes"), kW, kH);
    glUniform1i(tus, 0);
    glActiveTexture(GL_TEXTURE0);
  }
};

GlesCanvas::GlesCanvas(platform::EglStackPresenter& presenter, std::string asset_root)
    : Canvas(std::move(asset_root), true), gl_(new Impl) {
  gl_->presenter = &presenter;
  if (!presenter.makeCurrent()) throw std::runtime_error("GLES Canvas: no context");
  glGenFramebuffers(1, &gl_->fbo);
  glGenTextures(1, &gl_->tex);
  glBindTexture(GL_TEXTURE_2D, gl_->tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kW, kH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glBindFramebuffer(GL_FRAMEBUFFER, gl_->fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         gl_->tex, 0);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    throw std::runtime_error("GLES Canvas: FBO incomplete");
  gl_->solid = program(kSolidVS, kSolidFS, &gl_->sp, nullptr, nullptr, false);
  gl_->textured = program(kTexVS, kTexFS, &gl_->tp, &gl_->tuv, &gl_->tus, true);
  if (!gl_->solid || !gl_->textured) throw std::runtime_error("GLES Canvas: shader failed");
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_SCISSOR_TEST);
}

GlesCanvas::~GlesCanvas() {
  if (!gl_) return;
  for (auto& kv : gl_->tex_cache) glDeleteTextures(1, &kv.second);
  for (auto& kv : gl_->text_cache) glDeleteTextures(1, &kv.second);
  if (gl_->tex) glDeleteTextures(1, &gl_->tex);
  if (gl_->fbo) glDeleteFramebuffers(1, &gl_->fbo);
  if (gl_->solid) glDeleteProgram(gl_->solid);
  if (gl_->textured) glDeleteProgram(gl_->textured);
  delete gl_;
}

unsigned int GlesCanvas::texture() const { return gl_ ? gl_->tex : 0; }

void GlesCanvas::beginFrame(Color bg) {
  origin_x_ = 0; origin_y_ = 0;
  gl_->clips.clear();
  glBindFramebuffer(GL_FRAMEBUFFER, gl_->fbo);
  glViewport(0, 0, kW, kH);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(bg.r / 255.0f, bg.g / 255.0f, bg.b / 255.0f, bg.a / 255.0f);
  glClear(GL_COLOR_BUFFER_BIT);
}

void GlesCanvas::clear(Color c) { beginFrame(c); }
void GlesCanvas::fill(Rect r, Color c) {
  gl_->solidQuad(origin_x_ + r.x, origin_y_ + r.y, r.w, r.h, c);
}
void GlesCanvas::line(int x1, int y1, int x2, int y2, Color c, int width) {
  const float dx = x2 - x1, dy = y2 - y1;
  const float len = std::sqrt(dx * dx + dy * dy);
  if (len < 0.01f) return;
  const float nx = -dy / len * width * 0.5f, ny = dx / len * width * 0.5f;
  const float ax = origin_x_ + x1, ay = origin_y_ + y1;
  const float bx = origin_x_ + x2, by = origin_y_ + y2;
  gl_->useSolid();
  GLfloat v[] = {ax+nx,ay+ny, c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f,
                 bx+nx,by+ny, c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f,
                 bx-nx,by-ny, c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f,
                 ax+nx,ay+ny, c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f,
                 bx-nx,by-ny, c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f,
                 ax-nx,ay-ny, c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f};
  GLint cp = glGetAttribLocation(gl_->solid, "aColor");
  glEnableVertexAttribArray(cp);
  glVertexAttribPointer(gl_->sp, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), v);
  glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), v + 2);
  glDrawArrays(GL_TRIANGLES, 0, 6);
}
void GlesCanvas::stroke(Rect r, Color c, int width) {
  for (int i = 0; i < width; ++i) {
    line(r.x + i, r.y + i, r.x + r.w - i, r.y + i, c, 1);
    line(r.x + r.w - i, r.y + i, r.x + r.w - i, r.y + r.h - i, c, 1);
    line(r.x + r.w - i, r.y + r.h - i, r.x + i, r.y + r.h - i, c, 1);
    line(r.x + i, r.y + r.h - i, r.x + i, r.y + i, c, 1);
  }
}
void GlesCanvas::rect(Rect r, Color fill_color, Color stroke_color, int width) {
  fill(r, fill_color); stroke(r, stroke_color, width);
}
void GlesCanvas::card(Rect r, Color fill_color, bool selected, Color top_strip,
                      bool has_top_strip) {
  fill(Rect{r.x + 6, r.y + 6, r.w, r.h}, kInk);
  rect(r, fill_color, selected ? kCoral : kInk, selected ? 4 : 2);
  if (has_top_strip) fill(Rect{r.x, r.y, r.w, 6}, top_strip);
}
bool GlesCanvas::imageSize(const std::string& path, int& w, int& h) {
  return gl_ && gl_->textureFor(path, w, h) != 0 && w > 0 && h > 0;
}

void GlesCanvas::image(const std::string& path, Rect r, bool cover) {
  if (!gl_->texQuad(path, Rect{origin_x_ + r.x, origin_y_ + r.y, r.w, r.h}, cover)) {
    fill(r, Color{230, 232, 240}); stroke(r, kInk, 2);
  }
}
void GlesCanvas::text(const std::string& s, int x, int y, int size, Color c,
                      HAlign h, VAlign v) {
  if (s.empty()) return;
  const std::string key = std::to_string(size) + "|" + std::to_string(c.r) + "," +
                          std::to_string(c.g) + "," + std::to_string(c.b) + "|" + s;
  GLuint t = 0;
  auto it = gl_->text_cache.find(key);
  if (it != gl_->text_cache.end()) t = it->second;
  if (!t) {
    SDL_Color sc{c.r, c.g, c.b, c.a};
    SDL_Surface* surf = TTF_RenderUTF8_Blended(font(size), s.c_str(), sc);
    if (!surf) return;
    t = gl_->upload(surf, "T:" + key);
    SDL_FreeSurface(surf);
    if (!t) return;
    gl_->text_cache[key] = t;
  }
  auto sz = gl_->tex_size["T:" + key];
  int px = x;
  if (h == HAlign::Center) px = x - sz.first / 2;
  if (h == HAlign::Right) px = x - sz.first;
  int py = y;
  if (v == VAlign::Middle) py = y - sz.second / 2;
  if (v == VAlign::Bottom) py = y - sz.second;
  Rect r{origin_x_ + px, origin_y_ + py, sz.first, sz.second};
  gl_->useTex();
  glBindTexture(GL_TEXTURE_2D, t);
  const float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h;
  GLfloat a[] = {x0,y0,0,0, 1,1,1,1, x1,y0,1,0, 1,1,1,1, x1,y1,1,1, 1,1,1,1,
                 x0,y0,0,0, 1,1,1,1, x1,y1,1,1, 1,1,1,1, x0,y1,0,1, 1,1,1,1};
  GLint cp = glGetAttribLocation(gl_->textured, "aColor");
  glEnableVertexAttribArray(gl_->tp); glEnableVertexAttribArray(gl_->tuv);
  glEnableVertexAttribArray(cp);
  glVertexAttribPointer(gl_->tp, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), a);
  glVertexAttribPointer(gl_->tuv, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), a + 2);
  glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), a + 4);
  glDrawArrays(GL_TRIANGLES, 0, 6);
}
void GlesCanvas::pushClip(Rect r) {
  Rect rr{origin_x_ + r.x, origin_y_ + r.y, r.w, r.h};
  if (!gl_->clips.empty()) {
    const Rect& p = gl_->clips.back();
    const int x0 = std::max(rr.x, p.x), y0 = std::max(rr.y, p.y);
    const int x1 = std::min(rr.x + rr.w, p.x + p.w), y1 = std::min(rr.y + rr.h, p.y + p.h);
    rr = Rect{x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
  }
  gl_->clips.push_back(rr);
  glEnable(GL_SCISSOR_TEST);
  glScissor(rr.x, kH - (rr.y + rr.h), rr.w, rr.h);
}
void GlesCanvas::popClip() {
  if (!gl_->clips.empty()) gl_->clips.pop_back();
  if (gl_->clips.empty()) glDisable(GL_SCISSOR_TEST);
  else {
    const Rect& rr = gl_->clips.back();
    glEnable(GL_SCISSOR_TEST);
    glScissor(rr.x, kH - (rr.y + rr.h), rr.w, rr.h);
  }
}
void GlesCanvas::imageFold(const std::string& path, Rect r, float t, bool expand) {
  if (t <= 0.001f) { if (!expand) image(path, r, true); return; }
  if (t >= 0.999f) { if (expand) image(path, r, true); return; }
  int iw = 0, ih = 0;
  GLuint tex = gl_->textureFor(path, iw, ih);
  if (!tex || iw <= 0 || ih <= 0) return;
  const int kStrips = 10, kRows = 4;
  constexpr float kPi = 3.14159265358979323846f;
  const float span = r.w * (expand ? t : (1.0f - 0.92f * t));
  const float ox = origin_x_ + r.x;
  const float oy = origin_y_ + r.y;
  const float start = expand ? (r.x + r.w - span) : r.x;
  std::vector<GLfloat> v;
  v.reserve((kStrips + 1) * (kRows + 1) * 8);
  for (int row = 0; row <= kRows; ++row) {
    const float vv = static_cast<float>(row) / kRows;
    for (int col = 0; col <= kStrips; ++col) {
      const float u = static_cast<float>(col) / kStrips;
      const float bow = std::sin(kPi * vv) * std::sin(kPi * u) * 9.0f * t *
                        (expand ? -1.0f : 1.0f);
      const float x = ox + (start + span * u) - r.x + bow;
      const float y = oy + r.h * vv;
      const float edge = expand ? u : (1.0f - u);
      const float shade = 1.0f - 0.15f * t * (1.0f - edge);
      v.insert(v.end(), {x, y, u, vv, shade, shade, shade, 1.0f});
    }
  }
  gl_->useTex(); glBindTexture(GL_TEXTURE_2D, tex);
  for (int row = 0; row < kRows; ++row) {
    for (int col = 0; col < kStrips; ++col) {
      const int a = row * (kStrips + 1) + col;
      const int b = a + 1, c = a + (kStrips + 1), d = c + 1;
      const GLfloat idx[6] = {static_cast<GLfloat>(a), static_cast<GLfloat>(b), static_cast<GLfloat>(c),
                              static_cast<GLfloat>(c), static_cast<GLfloat>(b), static_cast<GLfloat>(d)};
      GLfloat tmp[6 * 8];
      for (int q = 0; q < 6; ++q) std::memcpy(tmp + q * 8, v.data() + static_cast<int>(idx[q]) * 8, 8 * sizeof(float));
      GLint cp = glGetAttribLocation(gl_->textured, "aColor");
      glEnableVertexAttribArray(gl_->tp); glEnableVertexAttribArray(gl_->tuv);
      glEnableVertexAttribArray(cp);
      glVertexAttribPointer(gl_->tp, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp);
      glVertexAttribPointer(gl_->tuv, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp + 2);
      glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp + 4);
      glDrawArrays(GL_TRIANGLES, 0, 6);
    }
  }
}
void GlesCanvas::imageCurl(const std::string& front, const std::string& back, Rect r,
                           float t) {
  if (t <= 0.001f) { image(front, r, true); return; }
  if (t >= 0.999f) { image(back, Rect{r.x - r.w, r.y, r.w, r.h}, true); return; }
  const bool is_back = t > 0.5f;
  int iw = 0, ih = 0;
  GLuint tex = gl_->textureFor(is_back ? back : front, iw, ih);
  if (!tex || iw <= 0 || ih <= 0) return;
  const int kU = 12, kV = 6;
  constexpr float kPi = 3.14159265358979323846f;
  const float theta = t * kPi, cs = std::cos(theta), sn = std::sin(theta);
  std::vector<GLfloat> v;
  v.reserve((kU + 1) * (kV + 1) * 8);
  for (int vi = 0; vi <= kV; ++vi) {
    const float vv = static_cast<float>(vi) / kV;
    for (int ui = 0; ui <= kU; ++ui) {
      const float u = static_cast<float>(ui) / kU;
      const float bend = std::sin(kPi * u) * sn * 24.0f;
      const float x = origin_x_ + r.x + r.w * u * cs + bend;
      const float scale = 1.0f - 0.05f * sn * std::sin(kPi * u);
      const float y = origin_y_ + r.y + r.h * (0.5f + (vv - 0.5f) * scale);
      const float tu = is_back ? 1.0f - u : u;
      const float shade = is_back ? 0.8f : (1.0f - 0.14f * t);
      v.insert(v.end(), {x, y, tu, vv, shade, shade, shade, 1.0f});
    }
  }
  gl_->useTex(); glBindTexture(GL_TEXTURE_2D, tex);
  for (int vi = 0; vi < kV; ++vi) {
    for (int ui = 0; ui < kU; ++ui) {
      const int a = vi * (kU + 1) + ui;
      const int b = a + 1, c = a + (kU + 1), d = c + 1;
      const GLfloat idx[6] = {static_cast<GLfloat>(a), static_cast<GLfloat>(b), static_cast<GLfloat>(c),
                              static_cast<GLfloat>(c), static_cast<GLfloat>(b), static_cast<GLfloat>(d)};
      GLfloat tmp[6 * 8];
      for (int q = 0; q < 6; ++q) std::memcpy(tmp + q * 8, v.data() + static_cast<int>(idx[q]) * 8, 8 * sizeof(float));
      GLint cp = glGetAttribLocation(gl_->textured, "aColor");
      glEnableVertexAttribArray(gl_->tp); glEnableVertexAttribArray(gl_->tuv);
      glEnableVertexAttribArray(cp);
      glVertexAttribPointer(gl_->tp, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp);
      glVertexAttribPointer(gl_->tuv, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp + 2);
      glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp + 4);
      glDrawArrays(GL_TRIANGLES, 0, 6);
    }
  }
}
void GlesCanvas::imageCurlLeft(const std::string& front, const std::string& back, Rect r,
                               float t) {
  if (t <= 0.001f) { image(front, r, true); return; }
  if (t >= 0.999f) { return; }
  const bool is_back = t > 0.5f;
  int iw = 0, ih = 0;
  GLuint tex = gl_->textureFor(is_back ? back : front, iw, ih);
  if (!tex || iw <= 0 || ih <= 0) return;
  const int kU = 12, kV = 6;
  constexpr float kPi = 3.14159265358979323846f;
  const float theta = t * kPi, cs = std::cos(theta), sn = std::sin(theta);
  std::vector<GLfloat> v;
  v.reserve((kU + 1) * (kV + 1) * 8);
  for (int vi = 0; vi <= kV; ++vi) {
    const float vv = static_cast<float>(vi) / kV;
    for (int ui = 0; ui <= kU; ++ui) {
      const float u = static_cast<float>(ui) / kU;
      const float bend = std::sin(kPi * u) * sn * 24.0f;
      const float x = origin_x_ + r.x + r.w * (1.0f - u * cs) - bend;
      const float scale = 1.0f - 0.05f * sn * std::sin(kPi * u);
      const float y = origin_y_ + r.y + r.h * (0.5f + (vv - 0.5f) * scale);
      const float tu = is_back ? u : 1.0f - u;
      const float shade = is_back ? 0.8f : (1.0f - 0.14f * t);
      v.insert(v.end(), {x, y, tu, vv, shade, shade, shade, 1.0f});
    }
  }
  gl_->useTex(); glBindTexture(GL_TEXTURE_2D, tex);
  for (int vi = 0; vi < kV; ++vi) {
    for (int ui = 0; ui < kU; ++ui) {
      const int a = vi * (kU + 1) + ui;
      const int b = a + 1, c = a + (kU + 1), d = c + 1;
      const GLfloat idx[6] = {static_cast<GLfloat>(a), static_cast<GLfloat>(b), static_cast<GLfloat>(c),
                              static_cast<GLfloat>(c), static_cast<GLfloat>(b), static_cast<GLfloat>(d)};
      GLfloat tmp[6 * 8];
      for (int q = 0; q < 6; ++q) std::memcpy(tmp + q * 8, v.data() + static_cast<int>(idx[q]) * 8, 8 * sizeof(float));
      GLint cp = glGetAttribLocation(gl_->textured, "aColor");
      glEnableVertexAttribArray(gl_->tp); glEnableVertexAttribArray(gl_->tuv);
      glEnableVertexAttribArray(cp);
      glVertexAttribPointer(gl_->tp, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp);
      glVertexAttribPointer(gl_->tuv, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp + 2);
      glVertexAttribPointer(cp, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), tmp + 4);
      glDrawArrays(GL_TRIANGLES, 0, 6);
    }
  }
}

bool GlesCanvas::readArgb(std::vector<unsigned char>& out) const {
  if (!gl_) return false;
  out.resize(static_cast<size_t>(kW) * kH * 4);
  glBindFramebuffer(GL_FRAMEBUFFER, gl_->fbo);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  std::vector<unsigned char> rgba(out.size());
  glReadPixels(0, 0, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
  for (int y = 0; y < kH; ++y) {
    const int sy = kH - 1 - y;
    for (int x = 0; x < kW; ++x) {
      const size_t i = (static_cast<size_t>(y) * kW + x) * 4;
      const size_t j = (static_cast<size_t>(sy) * kW + x) * 4;
      out[i + 0] = rgba[j + 2];
      out[i + 1] = rgba[j + 1];
      out[i + 2] = rgba[j + 0];
      out[i + 3] = 255;
    }
  }
  return true;
}
bool GlesCanvas::saveBmp(const char* path) const {
  if (!gl_) return false;
  std::vector<uint8_t> px(static_cast<size_t>(kW) * kH * 4);
  glBindFramebuffer(GL_FRAMEBUFFER, gl_->fbo);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  std::vector<uint8_t> flip(px.size());
  for (int y = 0; y < kH; ++y)
    std::memcpy(flip.data() + static_cast<size_t>(y) * kW * 4,
                px.data() + static_cast<size_t>(kH - 1 - y) * kW * 4, kW * 4);
  SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(flip.data(), kW, kH, 32, kW * 4,
                                                      SDL_PIXELFORMAT_RGBA32);
  if (!s) return false;
  bool ok = SDL_SaveBMP(s, path) == 0;
  SDL_FreeSurface(s);
  return ok;
}
}
