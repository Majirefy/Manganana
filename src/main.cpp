#include <SDL.h>
#include <SDL_ttf.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#ifdef __linux__
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif
#include <string>
#include <thread>
#include <chrono>

#include "app/app.hpp"
#include "manganana_version.hpp"
#include "data/cache_manager.hpp"
#include "data/copy_source.hpp"
#include "data/dok_source.hpp"
#include "data/gzm_source.hpp"
#include "data/mhg_source.hpp"
#include "data/source_service.hpp"
#include "platform/drm_stack_presenter.hpp"
#include "platform/egl_stack_presenter.hpp"
#include "platform/target_presenter.hpp"
#include "ui/canvas.hpp"
#ifdef __linux__
#include "ui/gles_canvas.hpp"
#endif

namespace {

constexpr int kLogicalW = 1536;
constexpr int kLogicalH = 1024;
bool g_reader_next = false;
bool g_reader_hud = false;
bool g_reader_demo = false;
bool g_slow_anim = false;
int g_animation = -1;

bool waitLive(manganana::SourceService& service, manganana::App& app,
              int timeout_ms = 30000) {
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (snap->kind == manganana::RequestKind::Hot && snap->ok && !snap->items.empty())
        app.setComics(snap->items, snap->source);
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return false;
}

bool waitLiveChapter(manganana::SourceService& service, manganana::App& app,
                     int timeout_ms = 30000) {
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (snap->kind == manganana::RequestKind::Chapter) {
        if (snap->ok) app.setReaderPages(snap->pages);
        else app.setReaderError();
      }
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return false;
}

bool waitLiveDetail(manganana::SourceService& service, manganana::App& app,
                    int timeout_ms = 30000) {
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (snap->kind == manganana::RequestKind::Detail && snap->ok)
        app.setDetail(snap->detail);
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return false;
}

bool waitLiveSearch(manganana::SourceService& service, manganana::App& app,
                    const std::string& query, int timeout_ms = 30000) {
  service.loadSearch(query);
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (snap->kind == manganana::RequestKind::Search && snap->ok)
        app.setSearchResults(snap->items, snap->source, snap->page);
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return false;
}

int screenshot(const std::string& path, const std::string& screen,
               const std::string& search, int click_x, int click_y,
               float settle, bool live, const std::string& live_query,
               int click2_x, int click2_y, int source_id) {
  SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
      0, kLogicalW, kLogicalH, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!surface) {
    std::fprintf(stderr, "SDL_CreateRGBSurfaceWithFormat: %s\n", SDL_GetError());
    return 2;
  }
  SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
  if (!renderer) {
    std::fprintf(stderr, "SDL_CreateSoftwareRenderer: %s\n", SDL_GetError());
    SDL_FreeSurface(surface);
    return 2;
  }
  {
    manganana::ui::Canvas canvas(renderer, "assets");
    manganana::Screen initial = manganana::Screen::Home;
    if (screen == "detail") initial = manganana::Screen::Detail;
    else if (screen == "search") initial = manganana::Screen::Search;
    else if (screen == "settings") initial = manganana::Screen::Settings;
    else if (screen == "reader") initial = manganana::Screen::Reader;
    manganana::App app("assets", initial);
    app.setSource(source_id);
    if (g_animation >= 0) app.setAnimationForTest(g_animation);
    std::unique_ptr<manganana::SourceService> live_service;
    if (live || !live_query.empty()) {
      live_service = std::make_unique<manganana::SourceService>();
      live_service->setSource(source_id);
      if (!live_query.empty()) {
        app.setScreenForTest(manganana::Screen::Search);
        app.setQueryForTest(live_query);
        waitLiveSearch(*live_service, app, live_query);
      } else {
        live_service->loadHot(24);
        waitLive(*live_service, app);
      }
    }
    if (screen == "search" && live_query.empty()) {
      if (search == "results") app.setSearchForTest(manganana::SearchMode::Results);
      else if (search == "empty") app.setSearchForTest(manganana::SearchMode::Empty);
    }
    canvas.beginFrame({21, 19, 28});
    app.render(canvas);
    if (click_x >= 0 && click_y >= 0) {
      app.pointerDown(static_cast<float>(click_x), static_cast<float>(click_y));
      if (live_service) {
        if (auto key = app.takePendingDetail()) {
          live_service->loadDetail(*key);
          waitLiveDetail(*live_service, app);
        }
      }
      app.update(settle);
      canvas.beginFrame({21, 19, 28});
      app.render(canvas);
      if (click2_x >= 0 && click2_y >= 0) {
        app.pointerDown(static_cast<float>(click2_x), static_cast<float>(click2_y));
        if (live_service) {
          if (auto req = app.takePendingChapter()) {
            const auto sep = req->find('\x1f');
            if (sep != std::string::npos) {
              live_service->loadChapter(req->substr(0, sep), req->substr(sep + 1));
              waitLiveChapter(*live_service, app);
            }
          }
        }
        app.update(settle);
        canvas.beginFrame({21, 19, 28});
        app.render(canvas);
      }
      if (g_reader_next) {
        app.pointerDown(1200.0f, 512.0f);
        app.update(settle);
        canvas.beginFrame({21, 19, 28});
        app.render(canvas);
      }
      if (g_reader_hud) {
        app.pointerDown(1152.0f, 512.0f);
        app.update(0.01f);
        canvas.beginFrame({21, 19, 28});
        app.render(canvas);
      }
    }
  }
  const int rc = SDL_SaveBMP(surface, path.c_str());
  if (rc != 0) std::fprintf(stderr, "SDL_SaveBMP: %s\n", SDL_GetError());
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  return rc == 0 ? 0 : 2;
}

int screenshot_panel_test(const std::string& path, bool banana = false) {
  const int sw = banana ? 1024 : 2048;
  const int sh = banana ? 1536 : 768;
  SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
      0, sw, sh, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!surface) return 2;
  SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
  if (!renderer) { SDL_FreeSurface(surface); return 2; }
  {
    manganana::platform::TargetPresenter presenter(
        renderer, banana ? manganana::platform::TargetLayout::Stacked
                         : manganana::platform::TargetLayout::SideBySide);
    if (!presenter.ok()) {
      SDL_DestroyRenderer(renderer);
      SDL_FreeSurface(surface);
      return 2;
    }
    manganana::ui::Canvas c(renderer, "assets");
    presenter.beginLogical();
    c.beginFrame({21, 19, 28});
    c.fill({0, 0, 768, 1024}, {18, 16, 24});
    c.fill({768, 0, 768, 1024}, {244, 245, 250});
    c.rect({20, 20, 728, 984}, {18, 16, 24}, {236, 84, 112}, 4);
    c.rect({788, 20, 728, 984}, {244, 245, 250}, {52, 198, 196}, 4);
    c.text("LEFT", 384, 100, 48, {236, 84, 112}, manganana::ui::HAlign::Center);
    c.text("DISPLAY ONLY", 384, 168, 20, {190, 182, 200},
           manganana::ui::HAlign::Center);
    c.text("left panel must not receive touch", 384, 210, 12, {120, 112, 130},
           manganana::ui::HAlign::Center);
    c.line(384, 300, 384, 720, {236, 84, 112}, 3);
    c.line(240, 510, 528, 510, {236, 84, 112}, 3);
    c.text("PAGE 0..767", 384, 760, 16, {236, 84, 112},
           manganana::ui::HAlign::Center);

    c.text("RIGHT", 1152, 100, 48, {52, 198, 196},
           manganana::ui::HAlign::Center);
    c.text("TOUCH ONLY", 1152, 168, 20, {60, 64, 76},
           manganana::ui::HAlign::Center);
    c.text("tap maps to page 384,512 below", 1152, 210, 12, {90, 96, 110},
           manganana::ui::HAlign::Center);
    // Crosshair at logical page-local (384,512), drawn at right page origin.
    c.line(768 + 384, 260, 768 + 384, 760, {52, 198, 196}, 3);
    c.line(768 + 120, 512, 768 + 648, 512, {52, 198, 196}, 3);
    c.rect({768 + 360, 488, 48, 48}, {244, 245, 250}, {236, 84, 112}, 3);
    c.text("page 384,512", 1152, 780, 14, {60, 64, 76},
           manganana::ui::HAlign::Center);
    c.text(banana ? "native bottom panel y=768..1535" : "native right panel x=1024..2047",
           1152, 812, 11, {90, 96, 110}, manganana::ui::HAlign::Center);
    c.text("rotate +90 / mirror check", 1152, 840, 11, {90, 96, 110},
           manganana::ui::HAlign::Center);
    presenter.present();
  }
  const int rc = SDL_SaveBMP(surface, path.c_str());
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  return rc == 0 ? 0 : 2;
}

int screenshot_target(const std::string& path, const std::string& screen,
                      const std::string& search, int click_x, int click_y,
                      float settle, bool live, const std::string& live_query,
                      int click2_x, int click2_y, int source_id, bool banana) {
  const int sw = banana ? 1024 : 2048;
  const int sh = banana ? 1536 : 768;
  SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
      0, sw, sh, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!surface) return 2;
  SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
  if (!renderer) {
    SDL_FreeSurface(surface);
    return 2;
  }
  SDL_RenderSetLogicalSize(renderer, sw, sh);
  {
    manganana::platform::TargetPresenter presenter(
        renderer, banana ? manganana::platform::TargetLayout::Stacked
                         : manganana::platform::TargetLayout::SideBySide);
    if (!presenter.ok()) {
      SDL_DestroyRenderer(renderer);
      SDL_FreeSurface(surface);
      return 2;
    }
    manganana::ui::Canvas canvas(renderer, "assets");
    manganana::Screen initial = manganana::Screen::Home;
    if (screen == "detail") initial = manganana::Screen::Detail;
    else if (screen == "search") initial = manganana::Screen::Search;
    else if (screen == "settings") initial = manganana::Screen::Settings;
    else if (screen == "reader") initial = manganana::Screen::Reader;
    manganana::App app("assets", initial);
    app.setSource(source_id);
    std::unique_ptr<manganana::SourceService> live_service;
    if (live) {
      live_service = std::make_unique<manganana::SourceService>();
      live_service->setSource(source_id);
      live_service->loadHot(24);
      waitLive(*live_service, app);
    }
    if (screen == "search" && live_query.empty()) {
      if (search == "results") app.setSearchForTest(manganana::SearchMode::Results);
      else if (search == "empty") app.setSearchForTest(manganana::SearchMode::Empty);
    }
    presenter.beginLogical();
    canvas.beginFrame({21, 19, 28});
    app.render(canvas);
    presenter.present();
    if (click_x >= 0 && click_y >= 0) {
      float px = 0, py = 0;
      if (manganana::platform::TargetPresenter::touchToPage(
              click_x, click_y, px, py,
              banana ? manganana::platform::TargetLayout::Stacked
                     : manganana::platform::TargetLayout::SideBySide)) {
        app.pointerDown(768.0f + px, py);
        app.update(settle);
        presenter.beginLogical();
        canvas.beginFrame({21, 19, 28});
        app.render(canvas);
        presenter.present();
      }
    }
  }
  const int rc = SDL_SaveBMP(surface, path.c_str());
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  return rc == 0 ? 0 : 2;
}

int service_search_smoke(const std::string& query, int source) {
  manganana::SourceService service;
  service.setSource(source);
  service.loadSearch(query);
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  while (std::chrono::steady_clock::now() < deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (!snap->ok) {
        std::fprintf(stderr, "service search failed: %s\n", snap->error.c_str());
        return 3;
      }
      std::printf("service search %s: %zu\n", query.c_str(), snap->items.size());
      for (size_t i = 0; i < snap->items.size() && i < 4; ++i)
        std::printf("  %s | %s\n", snap->items[i].title.c_str(),
                    snap->items[i].cover.c_str());
      return 0;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  std::fprintf(stderr, "service search timeout\n");
  return 3;
}

int dok_smoke() {
  manganana::DokSource src;
  std::vector<manganana::Comic> list;
  std::string err;
  if (!src.loadTab(0, 1, list, &err)) {
    std::fprintf(stderr, "dok list failed: %s\n", err.c_str());
    return 3;
  }
  std::printf("dok list: %zu\n", list.size());
  for (size_t i = 0; i < list.size() && i < 3; ++i)
    std::printf("  %s | %s | %s\n", list[i].title.c_str(), list[i].last_ep.c_str(),
                list[i].cover.c_str());
  if (!list.empty()) {
    manganana::Comic d;
    if (src.detail(list.front().id, d, &err)) {
      std::printf("dok detail: %s | %d chapters | %d stored | %s\n", d.title.c_str(),
                  d.total_ep, static_cast<int>(d.chapters.size()),
                  d.summary.substr(0, 40).c_str());
      if (!d.chapters.empty()) {
        std::vector<std::string> urls;
        if (src.chapterImages(d.id, d.chapters.front().key, urls, &err))
          std::printf("dok chapter images: %zu | %s\n", urls.size(),
                      urls.empty() ? "" : urls.front().c_str());
        else
          std::fprintf(stderr, "dok chapter failed: %s\n", err.c_str());
      }
    } else {
      std::fprintf(stderr, "dok detail failed: %s\n", err.c_str());
    }
  }
  return 0;
}

int gzm_smoke() {
  manganana::GzmSource src;
  std::vector<manganana::Comic> list;
  std::string err;
  if (!src.search("黑夜", 1, list, &err)) {
    std::fprintf(stderr, "gzm search failed: %s\n", err.c_str());
    return 3;
  }
  std::printf("gzm search: %zu\n", list.size());
  for (size_t i = 0; i < list.size() && i < 3; ++i)
    std::printf("  %s | %s | %s\n", list[i].title.c_str(), list[i].last_ep.c_str(),
                list[i].cover.c_str());
  if (!list.empty()) {
    manganana::Comic d;
    if (src.detail(list.front().id, d, &err)) {
      std::printf("gzm detail: %s | %d chapters | %s\n", d.title.c_str(),
                  d.total_ep, d.summary.substr(0, 50).c_str());
      for (size_t i = 0; i < d.chapters.size() && i < 3; ++i)
        std::printf("  ch %s | %s | %d\n", d.chapters[i].key.c_str(),
                    d.chapters[i].title.c_str(), d.chapters[i].index);
    } else
      std::fprintf(stderr, "gzm detail failed: %s\n", err.c_str());
  }
  return 0;
}

int mhg_smoke() {
  manganana::MhgSource src;
  std::vector<manganana::Comic> list;
  std::string err;
  if (!src.loadTab(1, 1, list, &err)) {
    std::fprintf(stderr, "mhg update failed: %s\n", err.c_str());
    return 3;
  }
  std::printf("mhg update: %zu\n", list.size());
  for (size_t i = 0; i < list.size() && i < 4; ++i)
    std::printf("  %s | %s | %s\n", list[i].title.c_str(), list[i].last_ep.c_str(),
                list[i].cover.c_str());
  std::vector<manganana::Comic> found;
  if (src.search("弱弱", 1, found, &err)) {
    std::printf("mhg search: %zu\n", found.size());
    for (size_t i = 0; i < found.size() && i < 3; ++i)
      std::printf("  %s | %s\n", found[i].title.c_str(), found[i].last_ep.c_str());
    if (!found.empty()) {
      manganana::Comic d;
      if (src.detail(found.front().id, d, &err)) {
        std::printf("mhg detail: %s | %s | %d chapters | %s\n", d.title.c_str(),
                    d.author.c_str(), d.total_ep, d.summary.substr(0, 40).c_str());
        if (!d.chapters.empty()) {
          std::vector<std::string> urls;
          if (src.chapterImages(d.id, d.chapters.front().key, urls, &err))
            std::printf("mhg chapter images: %zu | %s\n", urls.size(),
                        urls.empty() ? "" : urls.front().c_str());
          else
            std::fprintf(stderr, "mhg chapter failed: %s\n", err.c_str());
        }
      } else
        std::fprintf(stderr, "mhg detail failed: %s\n", err.c_str());
    }
  }
  return 0;
}

int prefetch_smoke() {
  manganana::SourceService service;
  service.setSource(0);
  service.loadDetail("starsaviorsigemanhua");
  manganana::SourceSnapshot detail;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  while (std::chrono::steady_clock::now() < deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (snap->kind == manganana::RequestKind::Detail) { detail = std::move(*snap); break; }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  if (!detail.ok || detail.detail.chapters.size() < 2) {
    std::fprintf(stderr, "prefetch detail failed\n");
    return 3;
  }
  service.loadChapter(detail.detail.id, detail.detail.chapters[0].key);
  bool chapter_ok = false;
  const auto chapter_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  while (std::chrono::steady_clock::now() < chapter_deadline) {
    if (auto snap = service.takeSnapshot()) {
      if (snap->kind == manganana::RequestKind::Chapter) { chapter_ok = snap->ok; break; }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  if (!chapter_ok) { std::fprintf(stderr, "prefetch chapter failed\n"); return 3; }
  const auto before = manganana::cacheStats("cache/pages");
  service.prefetchChapter(detail.detail.id, detail.detail.chapters[1].key);
  std::this_thread::sleep_for(std::chrono::seconds(6));
  const auto after = manganana::cacheStats("cache/pages");
  std::printf("prefetch pages: %zu files/%llu bytes -> %zu files/%llu bytes\n",
              before.files, static_cast<unsigned long long>(before.bytes),
              after.files, static_cast<unsigned long long>(after.bytes));
  if (after.files == before.files)
    std::printf("prefetch cache already warm\n");
  return after.files >= before.files && after.files > 0 ? 0 : 4;
}

int copy_smoke() {
  manganana::CopySource src;
  std::vector<manganana::Comic> list;
  std::string err;
  if (!src.loadTab(0, 1, list, &err)) {
    std::fprintf(stderr, "copy hot failed: %s\n", err.c_str());
    return 3;
  }
  std::printf("copy hot: %zu\n", list.size());
  for (size_t i = 0; i < list.size() && i < 3; ++i) {
    std::printf("  %s | %s | %s\n", list[i].title.c_str(), list[i].author.c_str(),
                list[i].last_ep.c_str());
  }
  std::vector<manganana::Comic> found;
  if (!src.search("星", 1, found, &err)) {
    std::fprintf(stderr, "copy search failed: %s\n", err.c_str());
    return 3;
  }
  std::printf("copy search 星: %zu\n", found.size());
  if (!found.empty()) {
    manganana::Comic detail;
    if (src.detail(found.front().id, detail, &err)) {
      std::printf("copy detail: %s | %s | %d eps\n", detail.title.c_str(),
                  detail.status.c_str(), detail.total_ep);
    } else {
      std::fprintf(stderr, "copy detail failed: %s\n", err.c_str());
    }
  }
  return 0;
}

int gpu_check() {
  SDL_Window* window = SDL_CreateWindow("Manganana GPU check", 0, 0, 2048, 768,
                                        SDL_WINDOW_HIDDEN | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!window) {
    std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
    return 2;
  }
  SDL_Renderer* renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer) {
    std::fprintf(stderr, "GPU renderer unavailable: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    return 3;
  }
  SDL_RendererInfo info{};
  SDL_GetRendererInfo(renderer, &info);
  std::printf("gpu_renderer=%s flags=0x%x\n", info.name ? info.name : "?", info.flags);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  return 0;
}

namespace {
int sourceTabForHome(int source, int home_tab) {
  if (source == 2 || source == 3) return home_tab == 0 ? 1 : 0;
  return home_tab == 0 ? 0 : 1;
}
int homeTabFromSource(int source, int source_tab) {
  if (source == 2 || source == 3) return source_tab == 1 ? 0 : 1;
  return source_tab == 1 ? 1 : 0;
}
}  // namespace

int interactive_banana_drm(bool use_egl) {
  SDL_Surface* surface = nullptr;
  SDL_Renderer* renderer = nullptr;
  manganana::platform::DrmStackPresenter drm;
  manganana::platform::EglStackPresenter egl;
  std::unique_ptr<manganana::ui::Canvas> canvas;
#ifdef __linux__
  manganana::ui::GlesCanvas* gles_canvas = nullptr;
  if (use_egl) {
    if (!egl.init()) {
      std::fprintf(stderr, "EGL presenter init failed\n");
      return 2;
    }
    std::fprintf(stderr, "display: panel %dx%d (EGL/GBM), logical 1024x768\n",
                 egl.panelWidth(), egl.panelHeight());
    try {
      auto c = std::make_unique<manganana::ui::GlesCanvas>(egl, "assets");
      gles_canvas = c.get();
      canvas = std::move(c);
    } catch (const std::exception& e) {
      std::fprintf(stderr, "GLES Canvas failed: %s\n", e.what());
      return 2;
    }
  } else
#endif
  {
    surface = SDL_CreateRGBSurfaceWithFormat(
        0, 1536, 1024, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) return 2;
    renderer = SDL_CreateSoftwareRenderer(surface);
    if (!renderer) { SDL_FreeSurface(surface); return 2; }
    if (!drm.init()) {
      std::fprintf(stderr, "DRM presenter init failed\n");
      SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
      return 2;
    }
    std::fprintf(stderr, "display: panel %dx%d (DRM), logical 1024x768\n",
                 drm.panelWidth(), drm.panelHeight());
    canvas = std::make_unique<manganana::ui::Canvas>(renderer, "assets");
  }
  manganana::App app("assets");
  app.setReducedMotion(false);
  app.loadPersisted();
  app.setSource(2);
  manganana::evictAllCaches();
  manganana::SourceService live_service;
  live_service.setSource(2);
  app.setCatalogLoading(true);
  live_service.loadHot(24);
  Uint64 loading_started = SDL_GetTicks64();
  int last_source = app.state().source;
  int loading_source = app.state().source;
  bool home_load_request = false;
  std::vector<uint8_t> rotated(static_cast<size_t>(1024) * 1536 * 4);

#ifdef __linux__
  int touch_fd = open("/dev/input/event1", O_RDONLY | O_NONBLOCK);
  int pad_fd = open("/dev/input/event6", O_RDONLY | O_NONBLOCK);
  // Touch digitizers report their own raw range (Goodix on RG DS Plus is
  // 0..1023 / 0..767; RG DS is 0..639 / 0..479). Map the raw range into the
  // fixed logical panel space (1024x768) so all UI hit boxes stay unchanged.
  int touch_min_x = 0, touch_max_x = 1023, touch_min_y = 0, touch_max_y = 767;
  if (touch_fd >= 0) {
    input_absinfo ax {}, ay {};
    if (ioctl(touch_fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) == 0 &&
        ioctl(touch_fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) == 0 &&
        ax.maximum > ax.minimum && ay.maximum > ay.minimum) {
      touch_min_x = ax.minimum; touch_max_x = ax.maximum;
      touch_min_y = ay.minimum; touch_max_y = ay.maximum;
    }
    std::fprintf(stderr, "touch: raw x=%d..%d y=%d..%d -> logical 1024x768\n",
                 touch_min_x, touch_max_x, touch_min_y, touch_max_y);
  }
  auto mapAxis = [](int v, int lo, int hi, int out_max) {
    if (hi <= lo) return 0;
    int r = (v - lo) * (out_max + 1) / (hi - lo);
    return r < 0 ? 0 : (r > out_max ? out_max : r);
  };
  input_absinfo pad_abs_x{}, pad_abs_y{};
  if (pad_fd >= 0) {
    ioctl(pad_fd, EVIOCGABS(ABS_X), &pad_abs_x);
    ioctl(pad_fd, EVIOCGABS(ABS_Y), &pad_abs_y);
  }
  int pad_axis_x = 0, pad_axis_y = 0;
  int back_fd = open("/dev/input/event2", O_RDONLY | O_NONBLOCK);
  int touch_x = 0, touch_y = 0;
  bool touch_down = false;
  bool touch_seek = false;
  bool touch_moved = false;
  bool touch_consumed = false;
  bool touch_press_pending = false;
  Uint64 touch_down_at = 0;
  bool touch_list = false;
  bool touch_start_valid = false;
  int touch_start_y = 0;
  int touch_start_x = 0;
  float touch_start_lx = 0;
  float touch_start_ly = 0;
  auto touchLogical = [&](float& lx, float& ly) {
    lx = 768.0f + static_cast<float>(touch_y);
    ly = static_cast<float>(1024 - touch_x);
  };
#endif
  Uint64 last = SDL_GetTicks64();
  Uint64 last_reader_probe = 0;
  bool dirty = true;
  while (true) {
    bool shot_request = false;
#ifdef __linux__
    if (touch_fd >= 0) {
      struct input_event ev {};
      touch_moved = false;
      while (read(touch_fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type == EV_ABS && ev.code == ABS_MT_POSITION_X) {
          touch_x = mapAxis(ev.value, touch_min_x, touch_max_x, 1023);
          if (touch_down) touch_moved = true;
        } else if (ev.type == EV_ABS && ev.code == ABS_MT_POSITION_Y) {
          touch_y = mapAxis(ev.value, touch_min_y, touch_max_y, 767);
          if (touch_down) touch_moved = true;
        } else if (ev.type == EV_ABS && ev.code == ABS_MT_TRACKING_ID) {
          if (ev.value >= 0) {
            touch_down = true;
            touch_seek = false;
            touch_moved = false;
            touch_consumed = false;
            touch_press_pending = true;
            touch_down_at = SDL_GetTicks64();
            touch_list = false;
            touch_start_valid = false;
            touch_start_x = 0;
            touch_start_y = 0;
          } else if (touch_down) {
            touch_down = false;
            if (touch_x >= 0 && touch_x < 1024 && touch_y >= 0 && touch_y < 768) {
              if (!touch_start_valid) {
                touch_start_x = touch_x;
                touch_start_y = touch_y;
                touch_start_lx = 768.0f + static_cast<float>(touch_y);
                touch_start_ly = static_cast<float>(1024 - touch_x);
                touch_start_valid = true;
              }
              if (touch_seek) {
                app.touchSeekEnd(touch_start_lx, touch_start_ly);
              } else if (touch_list) {
                app.touchResultListEnd(touch_start_ly);
                if (std::abs(touch_y - touch_start_y) <= 8 &&
                    std::abs(touch_x - touch_start_x) <= 8)
                  app.pointerDown(touch_start_lx, touch_start_ly);
              } else {
                if (std::abs(touch_y - touch_start_y) <= 20 &&
                    std::abs(touch_x - touch_start_x) <= 20) {
                  if (touch_press_pending && !touch_consumed)
                    touch_consumed =
                        app.pointerPress(touch_start_lx, touch_start_ly);
                  if (!touch_consumed) {
                    if (app.touchSeekStart(touch_start_lx, touch_start_ly))
                      app.touchSeekEnd(touch_start_lx, touch_start_ly);
                    else
                      app.pointerDown(touch_start_lx, touch_start_ly);
                  }
                }
              }
              touch_seek = false;
              touch_consumed = false;
              touch_press_pending = false;
              touch_list = false;
              dirty = true;
            }
          }
        }
      }
      if (touch_down && touch_x >= 0 && touch_x < 1024 && touch_y >= 0 &&
          touch_y < 768) {
        if (!touch_start_valid) {
          touch_start_x = touch_x;
          touch_start_y = touch_y;
          touch_start_lx = 768.0f + static_cast<float>(touch_y);
          touch_start_ly = static_cast<float>(1024 - touch_x);
          touch_start_valid = true;
        }
        if (!touch_list)
          touch_list =
              app.touchResultListStart(touch_start_lx, touch_start_ly);
        float lx = 0, ly = 0;
        touchLogical(lx, ly);
        if (touch_list) {
          app.touchResultListMove(ly);
          dirty = true;
        }
        if (!touch_seek)
          touch_seek = app.touchSeekStart(touch_start_lx, touch_start_ly);
        if (touch_seek) {
          app.touchSeekMove(lx, ly);
          dirty = true;
        }
      }
      if (touch_down && touch_press_pending && touch_start_valid &&
          std::abs(touch_y - touch_start_y) <= 20 &&
          std::abs(touch_x - touch_start_x) <= 20 &&
          SDL_GetTicks64() - touch_down_at >= 8) {
        if (!touch_list)
          touch_consumed = app.pointerPress(touch_start_lx, touch_start_ly);
        touch_press_pending = false;
        dirty = true;
      }
    }
    auto handle_key = [&](int code, int value) {
      if (value != 1) return;
      switch (code) {
        // BananaOS retrogame_joypad: 304 is physical B, 305 is physical A.
        case 304: app.keyDown(SDLK_ESCAPE, false); break;
        case 305: app.pressConfirm(); break;
        case 307: app.keyDown(SDLK_x, false); break;
        case 308: app.keyDown(SDLK_y, false); break;
        case 310: app.pressShoulder(-1); break;
        case 311: app.pressShoulder(1); break;
        case 312: app.keyDown(SDLK_LEFT, false); break;
        case 313: app.keyDown(SDLK_RIGHT, false); break;
        case 314:
          if (app.state().screen != manganana::Screen::Reader)
            app.keyDown(SDLK_h, false);
          break;
        case BTN_THUMBL:
        case BTN_THUMBR:
          if (app.state().screen == manganana::Screen::Reader)
            app.keyDown(SDLK_z, false);
          break;
        case 315: app.keyDown(SDLK_s, false); break;
        case 316: app.requestQuit(); break;
        // The display is rotated 90° clockwise. Rotate the D-pad with it:
        // physical up -> logical left, right -> logical up, etc.
        case BTN_DPAD_UP: case KEY_UP: app.pressDirection(-1, 0); break;
        case BTN_DPAD_DOWN: case KEY_DOWN: app.pressDirection(1, 0); break;
        case BTN_DPAD_LEFT: case KEY_LEFT: app.pressDirection(0, 1); break;
        case BTN_DPAD_RIGHT: case KEY_RIGHT: app.pressDirection(0, -1); break;
        case KEY_ENTER: case KEY_SPACE: app.pressConfirm(); break;
        case KEY_BACK: case KEY_ESC: app.keyDown(SDLK_ESCAPE, false); break;
        default: break;
      }
      dirty = true;
    };
    if (pad_fd >= 0) {
      struct input_event ev {};
      while (read(pad_fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type == EV_KEY) handle_key(ev.code, ev.value);
        else if (ev.type == EV_ABS && ev.code == ABS_HAT0X && ev.value != 0)
          app.pressDirection(0, -ev.value);
        else if (ev.type == EV_ABS && ev.code == ABS_HAT0Y && ev.value != 0)
          app.pressDirection(ev.value, 0);
        else if (ev.type == EV_ABS && (ev.code == ABS_X || ev.code == ABS_Y)) {
          const input_absinfo& a = ev.code == ABS_X ? pad_abs_x : pad_abs_y;
          const int center = (a.minimum + a.maximum) / 2;
          const int span = std::max(1, (a.maximum - a.minimum) / 2);
          const float norm =
              std::clamp(static_cast<float>(ev.value - center) / span, -1.0f,
                         1.0f);
          if (ev.code == ABS_X) pad_axis_x = static_cast<int>(norm * 1000);
          else pad_axis_y = static_cast<int>(norm * 1000);
          // Screen is rotated 90° clockwise: rotate the physical stick
          // vector into logical screen space, same as the D-pad mapping.
          app.readerStick(pad_axis_y / 1000.0f, -pad_axis_x / 1000.0f);
          dirty = true;
        }
      }
    }
    if (back_fd >= 0) {
      struct input_event ev {};
      while (read(back_fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev)))
        if (ev.type == EV_KEY)
          handle_key(ev.code == KEY_BACK ? KEY_BACK : ev.code, ev.value);
    }
    shot_request = access("/data/manganana-test/shot.request", F_OK) == 0;
    if (shot_request) unlink("/data/manganana-test/shot.request");
#endif
    if (auto pending = app.takePendingSource()) {
      live_service.setSource(*pending);
      loading_source = *pending;
      if (app.state().screen == manganana::Screen::Search) {
        last_source = *pending;
        app.beginSearchAfterSource(*pending);
      } else {
        app.setCatalogLoading(true);
        loading_started = SDL_GetTicks64();
        live_service.loadHot(24);
      }
      std::fprintf(stderr, "source: pending %d -> loading_source %d\n", *pending,
                   loading_source);
      dirty = true;
    }
    if (app.state().source != last_source) {
      last_source = app.state().source;
      loading_source = last_source;
      live_service.setSource(last_source);
      app.setCatalogLoading(true);
      loading_started = SDL_GetTicks64();
      live_service.loadHot(24);
      dirty = true;
    }
    if (auto home = app.takePendingHomeLoad()) {
      live_service.loadTab(sourceTabForHome(app.state().source, home->first),
                           home->second, 24);
      home_load_request = true;
      dirty = true;
    }
    if (auto snap = live_service.takeSnapshot()) {
      if (snap->ok) {
        if (snap->kind == manganana::RequestKind::Hot && !snap->items.empty() &&
            snap->source == loading_source &&
            (app.state().catalog_loading || home_load_request)) {
          app.setHomeTab(snap->items, snap->source,
                         homeTabFromSource(snap->source, snap->tab),
                         snap->page);
          last_source = snap->source;
          home_load_request = false;
          std::fprintf(stderr, "source: hot accepted %d (%zu items)\n",
                       snap->source, snap->items.size());
        } else if (snap->kind == manganana::RequestKind::Hot) {
          if (home_load_request) {
            app.finishHomeLoad(false);
            home_load_request = false;
          }
          std::fprintf(stderr, "source: hot ignored %d loading=%d want=%d\n",
                       snap->source, app.state().catalog_loading ? 1 : 0,
                       loading_source);
        }
        else if (snap->kind == manganana::RequestKind::Search &&
                 snap->source == app.state().source)
          app.setSearchResults(snap->items, snap->source, snap->page);
        else if (snap->kind == manganana::RequestKind::Detail &&
                 app.state().detail_loading)
          app.setDetail(snap->detail);
        else if (snap->kind == manganana::RequestKind::Chapter)
          app.setReaderPages(snap->pages);
        else if (snap->kind == manganana::RequestKind::Offline)
          app.finishOfflineDownload(snap->ok, snap->error, snap->pages);
      } else if (snap->kind == manganana::RequestKind::Hot &&
                 snap->source == loading_source) {
        if (home_load_request) {
          app.finishHomeLoad(false);
          home_load_request = false;
        }
        app.setCatalogError(snap->error);
        std::fprintf(stderr, "source: hot failed %d: %s\n", snap->source,
                     snap->error.c_str());
      } else if (snap->kind == manganana::RequestKind::Search &&
                 snap->source == app.state().source) {
        app.setSearchError(snap->error);
        std::fprintf(stderr, "search failed %d: %s\n", snap->source,
                     snap->error.c_str());
      }
      dirty = true;
    }
    if (app.state().catalog_loading && SDL_GetTicks64() - loading_started > 8000) {
      if (loading_source != app.state().source)
        app.setCatalogError("源响应超时，已保留原书源");
      else
        app.setCatalogLoading(false);
    }
    if (auto query = app.takePendingSearch())
      live_service.loadSearch(*query, app.takePendingSearchPage());
    if (auto key = app.takePendingDetail()) live_service.loadDetail(*key);
    if (auto req = app.takePendingChapter()) {
      const auto sep = req->find('\x1f');
      if (sep != std::string::npos) {
        live_service.loadChapter(req->substr(0, sep), req->substr(sep + 1));
        for (const auto& key : app.prefetchChapterKeys())
          live_service.prefetchChapter(req->substr(0, sep), key);
      }
    }
    if (auto offline = app.takePendingOffline()) {
      const auto sep = offline->find('\x1f');
      if (sep != std::string::npos)
        live_service.loadOfflineChapter(offline->substr(0, sep),
                                        offline->substr(sep + 1));
    }
    const bool was_hud = app.hudVisible();
    const bool was_anim = app.isAnimating();
    const Uint64 now = SDL_GetTicks64();
    float dt = static_cast<float>(now - last) / 1000.0f;
    last = now;
    dt = std::min(dt, 0.05f);
    app.update(dt);
    if (app.readerCacheIncomplete() && now - last_reader_probe > 400) {
      last_reader_probe = now;
      dirty = true;
    }
    if (!shot_request && !app.isAnimating() && !was_anim && !dirty &&
        was_hud == app.hudVisible()) {
      SDL_Delay(8);
      continue;
    }
    canvas->beginFrame({21, 19, 28});
    app.render(*canvas);
    if (shot_request) {
#ifdef __linux__
      if (gles_canvas) gles_canvas->saveBmp("/data/manganana-test/shot.bmp");
      else
#endif
      {
        SDL_SaveBMP(surface, "/data/manganana-test/shot.bmp");
      }
    }
    bool present_ok = false;
#ifdef __linux__
    if (gles_canvas) {
      present_ok = egl.presentTexture(gles_canvas->texture(), 1536, 1024);
    } else
#endif
    {
      const uint8_t* src = static_cast<const uint8_t*>(surface->pixels);
      for (int y = 0; y < 1024; ++y) {
        const uint8_t* row = src + static_cast<size_t>(y) * surface->pitch;
        const int dx = 1023 - y;
        for (int x = 0; x < 1536; ++x) {
          const int dy = x;
          std::memcpy(&rotated[(static_cast<size_t>(dy) * 1024 + dx) * 4],
                      row + x * 4, 4);
        }
      }
      present_ok = drm.present(rotated.data(), 1024 * 4, 1024, 1536);
    }
    if (!present_ok) {
#ifdef __linux__
      std::fprintf(stderr, "%s present failed\n", gles_canvas ? "EGL" : "DRM");
#else
      std::fprintf(stderr, "DRM present failed\n");
#endif
      break;
    }
    dirty = false;
    if (app.quitRequested()) break;
  }
#ifdef __linux__
  if (touch_fd >= 0) close(touch_fd);
  if (pad_fd >= 0) close(pad_fd);
  if (back_fd >= 0) close(back_fd);
#endif
  canvas.reset();
  if (renderer) SDL_DestroyRenderer(renderer);
  if (surface) SDL_FreeSurface(surface);
  return 0;
}

int interactive_target(bool banana) {
  const int sw = banana ? 1024 : 2048;
  const int sh = banana ? 1536 : 768;
  SDL_Window* window = SDL_CreateWindow(
      banana ? "Manganana · Banana stack 1024×1536" : "Manganana · target 2048×768",
      SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
      banana ? 1024 : 1280, banana ? 1536 : 480,
      SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!window) return 2;
  SDL_Renderer* renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer) {
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  }
  if (!renderer) {
    SDL_DestroyWindow(window);
    return 2;
  }
  SDL_RendererInfo target_info{};
  SDL_GetRendererInfo(renderer, &target_info);
  std::fprintf(stderr, "target renderer=%s flags=0x%x\n",
               target_info.name ? target_info.name : "?", target_info.flags);
  SDL_RenderSetLogicalSize(renderer, sw, sh);
  const auto layout = banana ? manganana::platform::TargetLayout::Stacked
                             : manganana::platform::TargetLayout::SideBySide;
  manganana::platform::TargetPresenter presenter(renderer, layout);
  if (!presenter.ok()) {
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 2;
  }
#ifdef __linux__
  int touch_fd = -1;
  int touch_x = 0, touch_y = 0;
  bool touch_down = false;
  int touch_min_x = 0, touch_max_x = 1023, touch_min_y = 0, touch_max_y = 767;
  if (banana) {
    touch_fd = open("/dev/input/event1", O_RDONLY | O_NONBLOCK);
    if (touch_fd >= 0) {
      input_absinfo ax {}, ay {};
      if (ioctl(touch_fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) == 0 &&
          ioctl(touch_fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) == 0 &&
          ax.maximum > ax.minimum && ay.maximum > ay.minimum) {
        touch_min_x = ax.minimum; touch_max_x = ax.maximum;
        touch_min_y = ay.minimum; touch_max_y = ay.maximum;
      }
    }
  }
  auto mapAxis = [](int v, int lo, int hi, int out_max) {
    if (hi <= lo) return 0;
    int r = (v - lo) * (out_max + 1) / (hi - lo);
    return r < 0 ? 0 : (r > out_max ? out_max : r);
  };
#endif
  {
    manganana::ui::Canvas canvas(renderer, "assets");
    manganana::App app("assets");
    if (target_info.flags & SDL_RENDERER_SOFTWARE) app.setReducedMotion(true);
    if (g_reader_demo) {
      app.setScreenForTest(manganana::Screen::Reader);
      app.setReaderDemoForTest();
    }
    if (g_animation >= 0) app.setAnimationForTest(g_animation);
    if (g_slow_anim) app.setAnimSpeed(0.12f);
    app.loadPersisted();
    manganana::evictAllCaches();
    manganana::SourceService live_service;
    live_service.setSource(app.state().source);
    app.setCatalogLoading(true);
    live_service.loadHot(24);
    Uint64 loading_started = SDL_GetTicks64();
    int last_source = app.state().source;
    Uint64 last = SDL_GetTicks64();
    bool running = true;
    bool dirty = true;
    while (running) {
      SDL_Event e;
      if (SDL_WaitEventTimeout(&e, app.isAnimating() ? 8 : 200) != 0) {
        do {
          if (e.type == SDL_QUIT) {
            running = false;
          } else if (e.type == SDL_KEYDOWN) {
            app.keyDown(e.key.keysym.sym, e.key.repeat != 0);
            if (e.key.keysym.sym == SDLK_q && (e.key.keysym.mod & KMOD_CTRL)) running = false;
          } else if (e.type == SDL_TEXTINPUT) {
            app.textInput(e.text.text);
          } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            float lx = 0, ly = 0;
            SDL_RenderWindowToLogical(renderer, e.button.x, e.button.y, &lx, &ly);
            float px = 0, py = 0;
            if (manganana::platform::TargetPresenter::touchToPage(
                    static_cast<int>(lx), static_cast<int>(ly), px, py, layout)) {
              app.pointerDown(768.0f + px, py);
            }
          } else if (e.type == SDL_FINGERDOWN) {
            float px = 0, py = 0;
            if (manganana::platform::TargetPresenter::touchToPage(
                    static_cast<int>(e.tfinger.x * sw),
                    static_cast<int>(e.tfinger.y * sh), px, py, layout)) {
              app.pointerDown(768.0f + px, py);
            }
          } else if (e.type == SDL_WINDOWEVENT &&
                     (e.window.event == SDL_WINDOWEVENT_EXPOSED ||
                      e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
            dirty = true;
          }
          if (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT ||
              e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_FINGERDOWN) {
            dirty = true;
          }
        } while (SDL_PollEvent(&e));
      }
#ifdef __linux__
      if (touch_fd >= 0) {
        struct input_event ev {};
        while (read(touch_fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
          if (ev.type == EV_ABS && ev.code == ABS_MT_POSITION_X)
            touch_x = mapAxis(ev.value, touch_min_x, touch_max_x, 1023);
          else if (ev.type == EV_ABS && ev.code == ABS_MT_POSITION_Y)
            touch_y = mapAxis(ev.value, touch_min_y, touch_max_y, 767);
          else if (ev.type == EV_ABS && ev.code == ABS_MT_TRACKING_ID) {
            if (ev.value >= 0) {
              touch_down = true;
            } else if (touch_down) {
              touch_down = false;
              if (touch_x >= 0 && touch_x < 1024 && touch_y >= 0 && touch_y < 768) {
                const float px = static_cast<float>(touch_y);
                const float py = static_cast<float>(1024 - touch_x);
                std::fprintf(stderr, "evdev tap native=%d,%d page=%.0f,%.0f\n",
                             touch_x, touch_y, px, py);
                app.pointerDown(768.0f + px, py);
                dirty = true;
              }
            }
          }
        }
      }
#endif
      if (auto snap = live_service.takeSnapshot()) {
        if (snap->ok) {
          if (snap->kind == manganana::RequestKind::Hot && !snap->items.empty() &&
              app.state().catalog_loading)
            app.setComics(snap->items, snap->source);
          else if (snap->kind == manganana::RequestKind::Search &&
                   app.state().screen == manganana::Screen::Search &&
                   app.state().search_loading)
            app.setSearchResults(snap->items, snap->source, snap->page);
          else if (snap->kind == manganana::RequestKind::Detail &&
                   app.state().detail_loading)
            app.setDetail(snap->detail);
          else if (snap->kind == manganana::RequestKind::Chapter) {
            if (snap->ok) app.setReaderPages(snap->pages);
            else app.setReaderError();
          } else if (snap->kind == manganana::RequestKind::Offline) {
            app.finishOfflineDownload(snap->ok, snap->error, snap->pages);
          }
        }
        dirty = true;
      }
      if (auto pending = app.takePendingSource()) {
        live_service.setSource(*pending);
        app.setCatalogLoading(true);
        loading_started = SDL_GetTicks64();
        live_service.loadHot(24);
        dirty = true;
      }
      if (app.state().source != last_source) {
        last_source = app.state().source;
        live_service.setSource(last_source);
        app.setCatalogLoading(true);
        loading_started = SDL_GetTicks64();
        live_service.loadHot(24);
        dirty = true;
      }
      if (app.state().catalog_loading && SDL_GetTicks64() - loading_started > 8000)
        app.setCatalogLoading(false);
      if (auto query = app.takePendingSearch())
      live_service.loadSearch(*query, app.takePendingSearchPage());
      if (auto key = app.takePendingDetail()) live_service.loadDetail(*key);
      if (auto req = app.takePendingChapter()) {
        const auto sep = req->find('\x1f');
        if (sep != std::string::npos) {
          const std::string comic = req->substr(0, sep);
          const std::string chapter = req->substr(sep + 1);
          live_service.loadChapter(comic, chapter);
          for (const auto& key : app.prefetchChapterKeys())
            live_service.prefetchChapter(comic, key);
        }
      }
      if (auto offline = app.takePendingOffline()) {
        const auto sep = offline->find('\x1f');
        if (sep != std::string::npos)
          live_service.loadOfflineChapter(offline->substr(0, sep),
                                          offline->substr(sep + 1));
      }
      const bool was_hud = app.hudVisible();
      const bool was_anim = app.isAnimating();
      const Uint64 now = SDL_GetTicks64();
      float dt = static_cast<float>(now - last) / 1000.0f;
      last = now;
      dt = std::min(dt, 0.05f);
#ifdef __linux__
      const bool shot_request =
          access("/data/manganana-test/shot.request", F_OK) == 0;
      if (shot_request) unlink("/data/manganana-test/shot.request");
#else
      const bool shot_request = false;
#endif
      app.update(dt);
      if (!shot_request && !app.isAnimating() && !was_anim && !dirty &&
          was_hud == app.hudVisible())
        continue;
      presenter.beginLogical();
      canvas.beginFrame({21, 19, 28});
      app.render(canvas);
#ifdef __linux__
      if (shot_request) {
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(
            0, 1536, 1024, 32, SDL_PIXELFORMAT_ARGB8888);
        if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                                         shot->pixels, shot->pitch) == 0) {
          SDL_SaveBMP(shot, "/data/manganana-test/shot.bmp");
          std::fprintf(stderr, "captured /data/manganana-test/shot.bmp\n");
        }
        if (shot) SDL_FreeSurface(shot);
      }
#endif
      presenter.present();
      SDL_RenderPresent(renderer);
      dirty = app.isAnimating();
      if (app.quitRequested()) running = false;
    }
  }
#ifdef __linux__
  if (touch_fd >= 0) close(touch_fd);
#endif
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  return 0;
}

int interactive() {
  SDL_Window* window = SDL_CreateWindow(
      "Manganana", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 854,
      SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!window) {
    std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
    return 2;
  }

  SDL_Renderer* renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer) {
    std::fprintf(stderr, "accelerated renderer unavailable, falling back: %s\n",
                 SDL_GetError());
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  }
  if (!renderer) {
    std::fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    return 2;
  }
  SDL_RenderSetLogicalSize(renderer, kLogicalW, kLogicalH);
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

  SDL_RendererInfo info{};
  SDL_GetRendererInfo(renderer, &info);
  std::fprintf(stderr, "renderer=%s flags=0x%x\n", info.name ? info.name : "?",
               info.flags);

  {
    manganana::ui::Canvas canvas(renderer, "assets");
    manganana::App app("assets");
    Uint64 last = SDL_GetTicks64();
    bool running = true;
    bool dirty = true;
    while (running) {
      SDL_Event e;
      if (SDL_WaitEventTimeout(&e, app.isAnimating() ? 8 : 200) != 0) {
        do {
          if (e.type == SDL_QUIT) {
            running = false;
          } else if (e.type == SDL_KEYDOWN) {
            app.keyDown(e.key.keysym.sym, e.key.repeat != 0);
            if (e.key.keysym.sym == SDLK_q && (e.key.keysym.mod & KMOD_CTRL)) running = false;
          } else if (e.type == SDL_TEXTINPUT) {
            app.textInput(e.text.text);
          } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            float lx = 0, ly = 0;
            SDL_RenderWindowToLogical(renderer, e.button.x, e.button.y, &lx, &ly);
            app.pointerDown(lx, ly);
          } else if (e.type == SDL_FINGERDOWN) {
            app.pointerDown(e.tfinger.x * kLogicalW, e.tfinger.y * kLogicalH);
          } else if (e.type == SDL_WINDOWEVENT &&
                     (e.window.event == SDL_WINDOWEVENT_EXPOSED ||
                      e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
            dirty = true;
          }
          if (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT ||
              e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_FINGERDOWN) {
            dirty = true;
          }
        } while (SDL_PollEvent(&e));
      }
      const bool was_hud = app.hudVisible();
      const bool was_anim = app.isAnimating();
      const Uint64 now = SDL_GetTicks64();
      float dt = static_cast<float>(now - last) / 1000.0f;
      last = now;
      dt = std::min(dt, 0.05f);
      app.update(dt);
      if (!app.isAnimating() && !was_anim && !dirty &&
          was_hud == app.hudVisible())
        continue;
      canvas.beginFrame({21, 19, 28});
      app.render(canvas);
      SDL_RenderPresent(renderer);
      dirty = app.isAnimating();
      if (app.quitRequested()) running = false;
    }
    app.savePersisted();
  }

  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  std::string shot;
  std::string screen = "home";
  bool gpu = false;
  bool target = false;
  bool banana = false;
  bool banana_drm = false;
  bool banana_egl = false;
  bool copy = false;
  bool mhg = false;
  bool gzm = false;
  bool dok = false;
  bool prefetch = false;
  bool live = false;
  bool panel_test = false;
  bool cache_evict = false;
  bool show_version = false;
  std::string service_search;
  std::string live_query;
  int requested_source = 0;
  std::string search = "input";
  int click_x = -1, click_y = -1;
  int click2_x = -1, click2_y = -1;
  float settle = 1.0f;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--screenshot") && i + 1 < argc) shot = argv[++i];
    else if (!std::strcmp(argv[i], "--screen") && i + 1 < argc) screen = argv[++i];
    else if (!std::strcmp(argv[i], "--search") && i + 1 < argc) search = argv[++i];
    else if (!std::strcmp(argv[i], "--click") && i + 1 < argc) {
      std::sscanf(argv[++i], "%d,%d", &click_x, &click_y);
    } else if (!std::strcmp(argv[i], "--gpu-check")) {
      gpu = true;
    } else if (!std::strcmp(argv[i], "--target")) {
      target = true;
    } else if (!std::strcmp(argv[i], "--banana")) {
      banana = true;
      target = true;
    } else if (!std::strcmp(argv[i], "--banana-drm")) {
      banana = true;
      target = true;
      banana_drm = true;
    } else if (!std::strcmp(argv[i], "--banana-egl")) {
      banana = true;
      target = true;
      banana_drm = true;
      banana_egl = true;
    } else if (!std::strcmp(argv[i], "--copy-smoke")) {
      copy = true;
    } else if (!std::strcmp(argv[i], "--mhg-smoke")) {
      mhg = true;
    } else if (!std::strcmp(argv[i], "--gzm-smoke")) {
      gzm = true;
    } else if (!std::strcmp(argv[i], "--dok-smoke")) {
      dok = true;
    } else if (!std::strcmp(argv[i], "--prefetch-smoke")) {
      prefetch = true;
    } else if (!std::strcmp(argv[i], "--live")) {
      live = true;
    } else if (!std::strcmp(argv[i], "--panel-test")) {
      panel_test = true;
    } else if (!std::strcmp(argv[i], "--cache-evict")) {
      cache_evict = true;
    } else if (!std::strcmp(argv[i], "--version")) {
      show_version = true;
    } else if (!std::strcmp(argv[i], "--service-search") && i + 1 < argc) {
      service_search = argv[++i];
    } else if (!std::strcmp(argv[i], "--live-search") && i + 1 < argc) {
      live_query = argv[++i];
    } else if (!std::strcmp(argv[i], "--source") && i + 1 < argc) {
      requested_source = std::atoi(argv[++i]);
    } else if (!std::strcmp(argv[i], "--reader-next")) {
      g_reader_next = true;
    } else if (!std::strcmp(argv[i], "--reader-hud")) {
      g_reader_hud = true;
    } else if (!std::strcmp(argv[i], "--reader-demo")) {
      g_reader_demo = true;
    } else if (!std::strcmp(argv[i], "--slow-anim")) {
      g_slow_anim = true;
    } else if (!std::strcmp(argv[i], "--animation") && i + 1 < argc) {
      g_animation = std::atoi(argv[++i]);
    } else if (!std::strcmp(argv[i], "--click2") && i + 1 < argc) {
      std::sscanf(argv[++i], "%d,%d", &click2_x, &click2_y);
    } else if (!std::strcmp(argv[i], "--settle") && i + 1 < argc) {
      settle = static_cast<float>(std::atof(argv[++i]));
    }
  }
  if (show_version) {
    std::printf("Manganana %s\n", MANGANANA_VERSION);
    return 0;
  }
  if (SDL_Init(shot.empty() ? (SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER)
                            : 0) != 0) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 2;
  }
  if (TTF_Init() != 0) {
    std::fprintf(stderr, "TTF_Init: %s\n", TTF_GetError());
    SDL_Quit();
    return 2;
  }
  int rc = 0;
  if (cache_evict) {
    manganana::evictAllCaches();
    const auto pages = manganana::cacheStats("cache/pages");
    const auto covers = manganana::cacheStats("cache/covers");
    std::printf("cache pages: %zu files / %llu bytes\n", pages.files,
                static_cast<unsigned long long>(pages.bytes));
    std::printf("cache covers: %zu files / %llu bytes\n", covers.files,
                static_cast<unsigned long long>(covers.bytes));
    return 0;
  }
  if (gpu) rc = gpu_check();
  else if (copy) rc = copy_smoke();
  else if (mhg) rc = mhg_smoke();
  else if (gzm) rc = gzm_smoke();
  else if (dok) rc = dok_smoke();
  else if (prefetch) rc = prefetch_smoke();
  else if (!service_search.empty())
    rc = service_search_smoke(service_search, requested_source);
  else if (shot.empty()) rc = banana_drm ? interactive_banana_drm(banana_egl)
                              : target ? interactive_target(banana)
                                       : interactive();
  else if (panel_test && !shot.empty()) rc = screenshot_panel_test(shot, banana);
  else rc = target ? screenshot_target(shot, screen, search, click_x, click_y, settle,
                                       live, live_query, click2_x, click2_y,
                                       requested_source, banana)
                   : screenshot(shot, screen, search, click_x, click_y, settle, live,
                                live_query, click2_x, click2_y, requested_source);
  TTF_Quit();
  SDL_Quit();
  return rc;
}
