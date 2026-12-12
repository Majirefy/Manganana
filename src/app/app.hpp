#pragma once

#include <SDL.h>

#include <string>
#include <optional>
#include <vector>

#include "app/state.hpp"
#include "ui/canvas.hpp"

namespace manganana {

class App {
 public:
  explicit App(std::string asset_root);
  App(std::string asset_root, Screen initial);
  ~App() = default;

  void setScreenForTest(Screen s);
  void setComics(std::vector<Comic> comics, int source = -1);
  void setHomeTab(std::vector<Comic> items, int source, int tab, int page);
  void clearHomeData();
  void finishHomeLoad(bool more);
  [[nodiscard]] std::optional<std::pair<int, int>> takePendingHomeLoad();
  [[nodiscard]] std::optional<std::string> takePendingOffline();
  void finishOfflineDownload(bool ok, const std::string& error,
                             const std::vector<std::string>& pages);
  void clearAllCache();
  void readerStick(float x, float y);
  void refreshOfflineEntries();
  void setSource(int source);
  void setCatalogLoading(bool loading);
  void setCatalogError(const std::string& error);
  void setReducedMotion(bool enabled) { state_.reduced_motion = enabled; }
  void setSearchResults(std::vector<Comic> results, int source, int page = 1);
  void beginSearchAfterSource(int source);
  void setSearchError(const std::string& error);
  [[nodiscard]] int takePendingSearchPage();
  bool touchResultListStart(float x, float y);
  void touchResultListMove(float y);
  void touchResultListEnd(float y);
  void setQueryForTest(std::string query);
  void setAnimationForTest(int animation) { state_.animation = animation; }
  void setAnimSpeed(float speed) { state_.anim_speed = speed; }
  void setReaderDemoForTest() { state_.reader_demo = true; }
  void setDetail(Comic detail);
  void setReaderPages(std::vector<std::string> pages);
  void setReaderError();
  [[nodiscard]] std::optional<std::string> takePendingChapter();
  [[nodiscard]] std::string nextChapterKey() const;
  [[nodiscard]] std::vector<std::string> prefetchChapterKeys() const;
  bool loadPersisted();
  void savePersisted() const;
  [[nodiscard]] std::optional<std::string> takePendingSearch();
  [[nodiscard]] std::optional<std::string> takePendingDetail();
  void setSearchForTest(SearchMode m);

  void pointerDown(float x, float y);
  bool pointerPress(float x, float y);
  bool touchSeekStart(float x, float y);
  void touchSeekMove(float x, float y);
  void touchSeekEnd(float x, float y);
  void keyDown(SDL_Keycode key, bool repeat);
  void textInput(const std::string& text);
  void pressConfirm();
  void requestQuit() { quit_ = true; }
  void pressDirection(int dx, int dy);
  void pressShoulder(int dir);
  std::optional<int> takePendingSource();
  void refreshCacheStats();
  void update(float dt_sec);
  [[nodiscard]] bool hudVisible() const { return state_.reader_hud; }
  [[nodiscard]] bool readerCacheIncomplete() const;
  void render(ui::Canvas& c);

  [[nodiscard]] bool quitRequested() const { return quit_; }
  [[nodiscard]] const AppState& state() const { return state_; }
  [[nodiscard]] bool isAnimating() const {
    return fade_ > 0.01f || !ripples_.empty() || state_.search_anim < 0.999f ||
           state_.reader_anim > 0.001f || state_.pressed_key_timer > 0.0f ||
           search_scroll_inertia_ || state_.reader_boundary_timer > 0.0f ||
           state_.cache_toast_timer > 0.0f ||
           state_.catalog_loading ||
           state_.reader_loading || state_.search_loading || state_.detail_loading;
  }

 private:
  void handle(Action a, int arg = 0, const std::string& text = {});
  void navigate(Screen s);
  void drawRipples(ui::Canvas& c);
  void appendQuery(char ch);
  void refreshIme();
  std::vector<int> homeVisible() const;
  void selectFirstHomePage();
  void startChapterTransition(int dir);
  void showReaderBoundary(int which);

  std::string asset_root_;
  AppState state_;
  std::vector<Hit> hits_;
  bool quit_ = false;
  float time_ = 0.0f;
  float fade_ = 0.0f;
  std::string pending_offline_;
  void startNextDownload();
  void saveOfflineEntry(const DownloadJob& job,
                        const std::vector<std::string>& pages);
  void removeOfflineEntry(int index);
  std::string pending_search_;
  int pending_search_page_ = 1;
  void requestMoreSearch();
  void moveSearchSelection(int delta);
  int pending_home_tab_ = -1;
  int pending_home_page_ = 0;
  int home_goto_page_ = -1;
  bool result_list_dragging_ = false;
  int result_drag_start_ = 0;
  int result_drag_scroll_ = 0;
  float search_scroll_velocity_ = 0;
  bool search_scroll_inertia_ = false;
  std::string pending_detail_;
  std::string pending_chapter_;

  struct Ripple {
    float x = 0;
    float y = 0;
    float t = 1.0f;
  };
  std::vector<Ripple> ripples_;
};

}  // namespace manganana
