#include "app/app.hpp"

#include "data/pinyin_ime.hpp"
#include "platform/haptics.hpp"
#include "platform/screen_control.hpp"
#include "json.hpp"

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cmath>
#include <ctime>
#include <fstream>
#include <filesystem>

#include "data/cache_manager.hpp"

#include "app/persistence.hpp"
#include "ui/screens.hpp"

namespace manganana {
namespace {
float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }

std::string localKey(const char* fmt) {
  std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_r(&now, &tm);
  char buf[32];
  std::strftime(buf, sizeof buf, fmt, &tm);
  return buf;
}
std::string dayKey() { return localKey("%Y-%m-%d"); }
std::string weekKey() { return localKey("%G-W%V"); }
}

App::App(std::string asset_root) : asset_root_(std::move(asset_root)) {
  ui::applyTheme(state_.theme);
  refreshCacheStats();
}

App::App(std::string asset_root, Screen initial)
    : asset_root_(std::move(asset_root)) {
  state_.screen = initial;
  state_.reader_demo = initial == Screen::Reader;
  ui::applyTheme(state_.theme);
  refreshCacheStats();
}

void App::setScreenForTest(Screen s) { state_.screen = s; }

void App::clearHomeData() {
  state_.comics.clear();
  state_.home_hot.clear();
  state_.home_update.clear();
  state_.home_hot_pages = 0;
  state_.home_update_pages = 0;
  state_.home_hot_more = true;
  state_.home_update_more = true;
  state_.home_tab_loading = false;
  state_.home_page = 0;
  state_.home_sel = 0;
  state_.comic = 0;
}

void App::setHomeTab(std::vector<Comic> items, int source, int tab, int page) {
  if (source >= 0 && source != state_.source) {
    state_.source = source;
    clearHomeData();
  }
  if (page <= 1) {
    if (tab == 0) {
      state_.comics.clear();
      state_.home_hot.clear();
      state_.home_update.clear();
      state_.home_hot_pages = 1;
      state_.home_update_pages = 0;
      state_.home_hot_more = true;
      state_.home_update_more = true;
    } else {
      state_.home_update.clear();
      state_.home_update_pages = 1;
      state_.home_update_more = true;
    }
  }
  std::vector<int>& indices = tab == 0 ? state_.home_hot : state_.home_update;
  for (auto& item : items) {
    int index = -1;
    for (int i = 0; i < static_cast<int>(state_.comics.size()); ++i)
      if (state_.comics[i].id == item.id) { index = i; break; }
    if (index < 0) {
      index = static_cast<int>(state_.comics.size());
      state_.comics.push_back(std::move(item));
    }
    if (std::find(indices.begin(), indices.end(), index) == indices.end())
      indices.push_back(index);
  }
  if (tab == 0) {
    state_.home_hot_pages = std::max(state_.home_hot_pages, page);
    state_.home_hot_more = !items.empty();
  } else {
    state_.home_update_pages = std::max(state_.home_update_pages, page);
    state_.home_update_more = !items.empty();
  }
  state_.home_tab_loading = false;
  state_.catalog_loading = false;
  state_.catalog_error.clear();
  if (state_.tab == 1 && state_.home_update.empty() &&
      !state_.home_tab_loading) {
    pending_home_tab_ = 1;
    pending_home_page_ = 1;
    state_.home_tab_loading = true;
  }
  if (state_.tab == tab) {
    if (home_goto_page_ >= 0) {
      state_.home_page = home_goto_page_;
      home_goto_page_ = -1;
    }
    const auto visible = homeVisible();
    const int pages = std::max(1, (static_cast<int>(visible.size()) + 7) / 8);
    state_.home_page = std::clamp(state_.home_page, 0, pages - 1);
    selectFirstHomePage();
  }
}

std::optional<std::pair<int, int>> App::takePendingHomeLoad() {
  if (pending_home_tab_ < 0) return std::nullopt;
  auto out = std::make_pair(pending_home_tab_, std::max(1, pending_home_page_));
  pending_home_tab_ = -1;
  pending_home_page_ = 0;
  return out;
}

void App::finishHomeLoad(bool more) {
  state_.home_tab_loading = false;
  home_goto_page_ = -1;
  if (state_.tab == 0) state_.home_hot_more = more;
  else if (state_.tab == 1) state_.home_update_more = more;
}

void App::setComics(std::vector<Comic> comics, int source) {
  if (source >= 0) state_.source = std::clamp(source, 0, 3);
  state_.comics.clear();
  state_.home_hot.clear();
  state_.home_update.clear();
  state_.home_hot_pages = 0;
  state_.home_update_pages = 0;
  setHomeTab(std::move(comics), source, 0, 1);
}

void App::setSource(int source) { state_.source = std::clamp(source, 0, 3); }
void App::setCatalogLoading(bool loading) {
  state_.catalog_loading = loading;
  if (loading) state_.catalog_error.clear();
}
void App::setCatalogError(const std::string& error) {
  state_.catalog_loading = false;
  state_.catalog_error = error.empty() ? "书源加载失败" : error;
}

void App::setSearchResults(std::vector<Comic> results, int source, int page) {
  const bool got_results = !results.empty();
  if (source >= 0) state_.source = std::clamp(source, 0, 3);
  if (page <= 1) {
    state_.search_results = std::move(results);
    state_.search_scroll = 0;
    state_.search_scroll_px = 0;
    state_.search_sel = -1;
  } else {
    for (auto& item : results) {
      const bool exists = std::any_of(
          state_.search_results.begin(), state_.search_results.end(),
          [&](const Comic& c) { return c.id == item.id; });
      if (!exists) state_.search_results.push_back(std::move(item));
    }
  }
  state_.search_page = std::max(1, page);
  state_.search_loading = false;
  state_.search_loading_more = false;
  state_.search_has_more = got_results;
  state_.screen = Screen::Search;
  if (state_.search != SearchMode::Results &&
      state_.search != SearchMode::Empty)
    state_.search_from = state_.search;
  state_.search = state_.search_results.empty() ? SearchMode::Empty : SearchMode::Results;
  if (!state_.search_results.empty()) {
    state_.detail_comic = state_.search_results.front();
    state_.has_detail = true;
    if (state_.search_sel >= static_cast<int>(state_.search_results.size()))
      state_.search_sel = -1;
  }
}

void App::beginSearchAfterSource(int source) {
  state_.source = std::clamp(source, 0, 3);
  state_.search_results.clear();
  state_.search_error.clear();
  state_.search_page = 1;
  state_.search_loading_more = false;
  state_.search_has_more = true;
  state_.search_scroll = 0;
  state_.search_scroll_px = 0;
  state_.search_sel = -1;
  if (state_.query.empty()) {
    state_.search = SearchMode::Input;
    state_.search_loading = false;
    return;
  }
  state_.search = SearchMode::Results;
  state_.search_loading = true;
  pending_search_ = state_.query;
  pending_search_page_ = 1;
}

bool App::touchResultListStart(float x, float y) {
  if (state_.source_menu_open || state_.screen != Screen::Search ||
      state_.search != SearchMode::Results || x < ui::kPageW || y < 300 ||
      y > 900)
    return false;
  result_list_dragging_ = true;
  result_drag_start_ = static_cast<int>(y);
  result_drag_scroll_ = state_.search_scroll_px;
  search_scroll_velocity_ = 0;
  search_scroll_inertia_ = false;
  state_.search_scrolling = true;
  state_.search_sel = -1;
  return true;
}

void App::touchResultListMove(float y) {
  if (!result_list_dragging_) return;
  const int n = static_cast<int>(state_.search_results.size());
  if (n <= 8) return;
  const int delta_px = result_drag_start_ - static_cast<int>(y);
  const int max_px = std::max(0, (n - 8) * 72);
  const int before = state_.search_scroll_px;
  state_.search_scroll_px =
      std::clamp(result_drag_scroll_ + delta_px, 0, max_px);
  state_.search_scroll = state_.search_scroll_px / 72;
  search_scroll_velocity_ = std::clamp(
      (state_.search_scroll_px - before) * 60.0f, -2400.0f, 2400.0f);
  if (state_.search_scroll_px + 8 * 72 >= n * 72 - 144)
    requestMoreSearch();
}

void App::touchResultListEnd(float y) {
  (void)y;
  result_list_dragging_ = false;
  search_scroll_inertia_ = std::abs(search_scroll_velocity_) > 180.0f;
  if (!search_scroll_inertia_) state_.search_scrolling = false;
}

void App::setSearchError(const std::string& error) {
  state_.search_loading = false;
  state_.search_loading_more = false;
  state_.search_error = error.empty() ? "搜索失败" : error;
  state_.search = SearchMode::Empty;
}

void App::requestMoreSearch() {
  if (state_.screen != Screen::Search || state_.query.empty() ||
      state_.search_loading || state_.search_loading_more ||
      !state_.search_has_more)
    return;
  state_.search_loading_more = true;
  pending_search_ = state_.query;
  pending_search_page_ = state_.search_page + 1;
}

void App::moveSearchSelection(int delta) {
  const int n = static_cast<int>(state_.search_results.size());
  if (n <= 0) return;
  state_.search_scrolling = false;
  state_.search_sel = state_.search_sel < 0
                          ? (delta >= 0 ? 0 : 0)
                          : std::clamp(state_.search_sel + delta, 0, n - 1);
  constexpr int visible = 8;
  const int max_px = std::max(0, (n - visible) * 72);
  int sel_top = state_.search_sel * 72;
  if (sel_top < state_.search_scroll_px)
    state_.search_scroll_px = sel_top;
  else if (sel_top + 72 > state_.search_scroll_px + visible * 72)
    state_.search_scroll_px = sel_top + 72 - visible * 72;
  state_.search_scroll_px = std::clamp(state_.search_scroll_px, 0, max_px);
  state_.search_scroll = state_.search_scroll_px / 72;
  if (state_.search_scroll_px + visible * 72 >= n * 72 - 144)
    requestMoreSearch();
}

std::optional<std::string> App::takePendingOffline() {
  if (pending_offline_.empty()) return std::nullopt;
  auto out = std::move(pending_offline_);
  pending_offline_.clear();
  return out;
}

void App::saveOfflineEntry(const DownloadJob& job,
                           const std::vector<std::string>& pages) {
  std::ifstream in("cache/offline.json");
  nlohmann::json j = nlohmann::json::object();
  if (in) {
    try { in >> j; } catch (...) { j = nlohmann::json::object(); }
  }
  j[job.comic]["_title"] = job.comic_title;
  j[job.comic][job.chapter] = {{"title", job.chapter_title}, {"pages", pages}};
  std::filesystem::create_directories("cache");
  std::ofstream out("cache/offline.json", std::ios::binary | std::ios::trunc);
  if (out) out << j.dump(2);
}

void App::startNextDownload() {
  if (state_.download_job_index < 0 ||
      state_.download_job_index >= static_cast<int>(state_.download_jobs.size())) {
    state_.download_active = false;
    state_.download_status = "下载队列已完成";
    return;
  }
  if (state_.download_paused) {
    state_.download_active = false;
    state_.download_status = "下载已暂停";
    return;
  }
  const auto& job = state_.download_jobs[state_.download_job_index];
  pending_offline_ = job.comic + "\x1f" + job.chapter;
  state_.download_active = true;
  state_.download_failed = false;
  state_.download_error.clear();
  state_.download_status =
      "下载中 " + std::to_string(state_.download_job_index + 1) + "/" +
      std::to_string(state_.download_jobs.size()) + " · " + job.chapter_title;
  state_.cache_toast = state_.download_status;
  state_.cache_toast_timer = 3.0f;
}

void App::finishOfflineDownload(bool ok, const std::string& error,
                                 const std::vector<std::string>& pages) {
  state_.download_active = false;
  if (ok && state_.download_job_index >= 0 &&
      state_.download_job_index < static_cast<int>(state_.download_jobs.size())) {
    saveOfflineEntry(state_.download_jobs[state_.download_job_index], pages);
    refreshOfflineEntries();
    ++state_.download_job_index;
    state_.download_failed = false;
    if (state_.download_paused) {
      state_.download_active = false;
      state_.download_status = "下载已暂停";
    } else {
      startNextDownload();
    }
  } else {
    state_.download_failed = true;
    state_.download_error = error.empty() ? "下载失败" : error;
    state_.download_status = state_.download_error;
    state_.cache_toast = state_.download_status;
    state_.cache_toast_timer = 2.5f;
  }
  refreshCacheStats();
}

void App::removeOfflineEntry(int index) {
  if (index < 0 || index >= static_cast<int>(state_.offline_entries.size())) return;
  const auto entry = state_.offline_entries[index];
  std::ifstream in("cache/offline.json");
  nlohmann::json j = nlohmann::json::object();
  if (in) { try { in >> j; } catch (...) {} }
  std::vector<std::string> old_pages;
  if (j.contains(entry.comic) && j[entry.comic].is_object()) {
    if (j[entry.comic].contains(entry.chapter) &&
        j[entry.comic][entry.chapter].is_object() &&
        j[entry.comic][entry.chapter].contains("pages")) {
      try {
        for (const auto& p : j[entry.comic][entry.chapter]["pages"])
          old_pages.push_back(p.get<std::string>());
      } catch (...) {
      }
    }
    j[entry.comic].erase(entry.chapter);
    if (j[entry.comic].empty() || (j[entry.comic].size() == 1 &&
                                   j[entry.comic].contains("_title")))
      j.erase(entry.comic);
  }
  std::ofstream out("cache/offline.json", std::ios::binary | std::ios::trunc);
  if (out) out << j.dump(2);
  std::error_code ec;
  for (const auto& p : old_pages)
    if (p.rfind("cache/pages/", 0) == 0) std::filesystem::remove(p, ec);
  refreshOfflineEntries();
}

void App::clearAllCache() {
  std::error_code ec;
  std::filesystem::remove_all("cache/pages", ec);
  std::filesystem::remove_all("cache/covers", ec);
  std::filesystem::remove_all("cache/http", ec);
  std::filesystem::remove("cache/offline.json", ec);
  state_.cache_files = 0;
  state_.cache_bytes = 0;
  state_.offline_chapters = 0;
  state_.offline_entries.clear();
  state_.cache_toast = "缓存已清除";
  state_.cache_toast_timer = 2.5f;
  state_.download_active = false;
  state_.download_jobs.clear();
  state_.download_job_index = -1;
}

void App::refreshOfflineEntries() {
  state_.offline_entries.clear();
  std::ifstream in("cache/offline.json");
  if (!in) { state_.offline_chapters = 0; return; }
  try {
    nlohmann::json j;
    in >> j;
    if (!j.is_object()) { state_.offline_chapters = 0; return; }
    for (auto c = j.begin(); c != j.end(); ++c) {
      if (!c.value().is_object()) continue;
      const std::string comic_title =
          c.value().value("_title", c.key());
      for (auto ch = c.value().begin(); ch != c.value().end(); ++ch) {
        if (ch.key() == "_title" || !ch.value().is_object() ||
            !ch.value().contains("pages"))
          continue;
        OfflineEntry e;
        e.comic = c.key();
        e.comic_title = comic_title;
        e.chapter = ch.key();
        e.chapter_title = ch.value().value("title", ch.key());
        try {
          const auto& pages = ch.value()["pages"];
          e.pages = static_cast<int>(pages.size());
          for (const auto& p : pages) {
            std::error_code ec;
            const auto path = p.get<std::string>();
            if (std::filesystem::exists(path, ec))
              e.bytes += std::filesystem::file_size(path, ec);
          }
        } catch (...) {
        }
        state_.offline_entries.push_back(std::move(e));
      }
    }
    state_.offline_chapters = static_cast<int>(state_.offline_entries.size());
  } catch (...) {
    state_.offline_chapters = 0;
  }
}


int App::takePendingSearchPage() { return pending_search_page_; }

void App::setDetail(Comic detail) {
  state_.detail_comic = std::move(detail);
  state_.has_detail = true;
  state_.detail_loading = false;
}

void App::setReaderPages(std::vector<std::string> pages) {
  state_.reader_demo = false;
  state_.reader_loading = false;
  state_.reader_error = false;
  state_.reader_pages = std::move(pages);
  const int total = static_cast<int>(state_.reader_pages.size());
  const bool to_last = state_.chapter_transition_to_last;
  state_.reader_spread = to_last && total > 0 ? (total - 1) / 2 : 0;
  state_.chapter_transition_active = false;
  state_.chapter_transition_to_last = false;
  state_.reader_hud = false;
  state_.reader_hud_timer = 0.0f;
  state_.reader_seek_active = false;
  refreshCacheStats();
}

void App::setReaderError() {
  state_.reader_loading = false;
  state_.reader_error = true;
  state_.reader_pages.clear();
  state_.chapter_transition_active = false;
  state_.chapter_transition_to_last = false;
}

std::string App::nextChapterKey() const {
  if (!state_.has_detail || state_.detail_comic.chapters.empty()) return {};
  const int next = state_.chapter + 1;
  if (next < 0 || next >= static_cast<int>(state_.detail_comic.chapters.size())) return {};
  return state_.detail_comic.chapters[next].key;
}

std::vector<std::string> App::prefetchChapterKeys() const {
  std::vector<std::string> out;
  if (!state_.has_detail) return out;
  const auto& chapters = state_.detail_comic.chapters;
  const int count = std::clamp(state_.prefetch, 1, 20);
  for (int i = 1; i <= count; ++i) {
    const int idx = state_.chapter + i;
    if (idx < 0 || idx >= static_cast<int>(chapters.size())) break;
    if (!chapters[idx].key.empty()) out.push_back(chapters[idx].key);
  }
  return out;
}

std::optional<std::string> App::takePendingChapter() {
  if (pending_chapter_.empty()) return std::nullopt;
  auto out = std::move(pending_chapter_);
  pending_chapter_.clear();
  return out;
}

void App::setQueryForTest(std::string query) { state_.query = std::move(query); }

bool App::loadPersisted() {
  const bool ok = loadPersistedState(state_);
  ui::applyTheme(state_.theme);
  platform::setBacklightPercent(state_.brightness);
  refreshCacheStats();
  refreshOfflineEntries();
  return ok;
}

void App::refreshCacheStats() {
  const auto pages = cacheStats("cache/pages");
  state_.cache_files = pages.files;
  state_.cache_bytes = pages.bytes;
}
void App::savePersisted() const { savePersistedState(state_); }

std::optional<std::string> App::takePendingSearch() {
  if (pending_search_.empty()) return std::nullopt;
  auto out = std::move(pending_search_);
  pending_search_.clear();
  return out;
}

std::optional<std::string> App::takePendingDetail() {
  if (pending_detail_.empty()) return std::nullopt;
  auto out = std::move(pending_detail_);
  pending_detail_.clear();
  return out;
}

void App::setSearchForTest(SearchMode m) {
  state_.search = m;
  state_.search_from = m;
  state_.search_anim = 1.0f;
}

void App::navigate(Screen s) {
  state_.source_menu_open = false;
  if (state_.screen == s) return;
  if (state_.screen == Screen::Reader && s != Screen::Reader) {
    state_.chapter_transition_active = false;
    state_.chapter_transition_to_last = false;
    state_.reader_boundary = 0;
    state_.reader_boundary_timer = 0.0f;
  }
  if (s == Screen::Search) {
    state_.ime_buffer.clear();
    state_.ime_candidates.clear();
    state_.ime_candidate_page = 0;
    state_.keyboard_upper = false;
    state_.keyboard_numeric = false;
    state_.search_scroll = 0;
    state_.search_scroll_px = 0;
    state_.search_sel = -1;
  }
  state_.screen = s;
  // Search modes are a sub-state, not a separate screen.
  if (s == Screen::Search) {
    state_.search = SearchMode::Input;
    state_.search_from = SearchMode::Input;
    state_.search_anim = 1.0f;
  }
  fade_ = 0.0f;
}

void App::pointerDown(float x, float y) {
  // Host logical layout is two 768-wide pages. The right page is the only
  // touch surface; the left page never receives a hit test.
  if (state_.catalog_loading || state_.reader_loading || state_.search_loading ||
      state_.detail_loading)
    return;
  if (x < ui::kPageW) return;
  if (state_.search_anim < 0.999f) return;
  const int lx = static_cast<int>(x) - ui::kPageW;
  const int ly = static_cast<int>(y);
  for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
    if (!it->rect.contains(lx, ly)) continue;
    handle(it->action, it->arg, it->text);
    return;
  }
}

bool App::pointerPress(float x, float y) {
  if (state_.screen != Screen::Search || state_.search != SearchMode::Input ||
      state_.search_anim < 0.999f || x < ui::kPageW)
    return false;
  const int lx = static_cast<int>(x) - ui::kPageW;
  const int ly = static_cast<int>(y);
  for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
    if (!it->rect.contains(lx, ly)) continue;
    std::string label = it->text;
    if (label.empty()) {
      if (it->action == Action::SearchSubmit) label = "搜索";
      else if (it->action == Action::ImeToggleLanguage) label = "中/英";
    }
    if (!label.empty() ||
        it->action == Action::SearchSubmit ||
        it->action == Action::ImeToggleLanguage) {
      state_.pressed_key = label;
      state_.pressed_key_timer = 0.12f;
      platform::pulseHaptic(40);
    }
    handle(it->action, it->arg, it->text);
    return true;
  }
  return false;
}

namespace {
int readerSpreadCount(const AppState& st) {
  if (st.reader_pages.empty()) return 0;
  return static_cast<int>(st.reader_pages.size());
}
int readerMaxSpread(const AppState& st) {
  const int total = readerSpreadCount(st);
  return total > 0 ? (total - 1) / 2 : 0;
}
int seekSpreadAt(const AppState& st, float x) {
  const float local = std::clamp(x - ui::kPageW, 24.0f, 744.0f);
  const float t = (local - 24.0f) / 720.0f;
  const int max_spread = readerMaxSpread(st);
  return std::clamp(static_cast<int>(std::lround(t * max_spread)), 0, max_spread);
}
}  // namespace

bool App::touchSeekStart(float x, float y) {
  if (state_.screen != Screen::Reader || state_.reader_loading ||
      state_.reader_error || state_.reader_pages.empty() || !state_.reader_hud)
    return false;
  if (x < ui::kPageW + 24 || x > ui::kPageW + 744 || y < 978 || y > 1024)
    return false;
  state_.reader_seek_active = true;
  state_.reader_spread = seekSpreadAt(state_, x);
  state_.reader_from = state_.reader_spread;
  state_.reader_anim = 0.0f;
  state_.reader_hud = true;
  state_.reader_hud_timer = 3600.0f;
  return true;
}

void App::touchSeekMove(float x, float y) {
  if (!state_.reader_seek_active) return;
  state_.reader_spread = seekSpreadAt(state_, x);
  state_.reader_from = state_.reader_spread;
  state_.reader_hud_timer = 3600.0f;
}

void App::touchSeekEnd(float x, float y) {
  if (!state_.reader_seek_active) return;
  state_.reader_spread = seekSpreadAt(state_, x);
  state_.reader_from = state_.reader_spread;
  state_.reader_seek_active = false;
  state_.reader_anim = 0.0f;
  state_.reader_hud_timer = 3.2f;
}

void App::keyDown(SDL_Keycode key, bool repeat) {
  if (key == SDLK_ESCAPE) {
    if (state_.source_menu_open) { state_.source_menu_open = false; return; }
    if (state_.catalog_loading) {
      state_.catalog_loading = false;
      state_.pending_source = -1;
      return;
    }
    if (state_.detail_loading) {
      state_.detail_loading = false;
      handle(Action::Back);
      return;
    }
    if (state_.reader_loading) {
      state_.reader_loading = false;
      navigate(Screen::Detail);
      return;
    }
    if (state_.search_loading) {
      state_.search_loading = false;
      return;
    }
    if (state_.screen == Screen::Home) quit_ = true;
    else handle(Action::Back);
    return;
  }
  if (repeat) return;
  if (state_.catalog_loading || state_.reader_loading || state_.search_loading ||
      state_.detail_loading)
    return;
  if (key == SDLK_TAB) {
    if (state_.screen == Screen::Reader) handle(Action::ReaderToggleHud);
    return;
  }
  switch (key) {
    case SDLK_1: navigate(Screen::Home); break;
    case SDLK_2: navigate(Screen::Detail); break;
    case SDLK_3:
      if (state_.screen == Screen::Home) navigate(Screen::Search);
      break;
    case SDLK_4:
      if (state_.screen == Screen::Home) navigate(Screen::Settings);
      break;
    case SDLK_5: navigate(Screen::Reader); break;
    case SDLK_h: navigate(Screen::Home); break;
    case SDLK_d: navigate(Screen::Detail); break;
    case SDLK_y:
      if (state_.screen == Screen::Reader) handle(Action::ReaderToggleHud);
      else if (state_.screen == Screen::Home) navigate(Screen::Search);
      break;
    case SDLK_z:
      if (state_.screen == Screen::Reader) handle(Action::ReaderZoom);
      break;
    case SDLK_x:
      if (state_.screen == Screen::Home) handle(Action::OpenSourceMenu);
      break;
    case SDLK_UP: pressDirection(0, -1); break;
    case SDLK_DOWN: pressDirection(0, 1); break;
    case SDLK_s:
      if (state_.screen == Screen::Home) navigate(Screen::Settings);
      break;
    case SDLK_r: navigate(Screen::Reader); break;
    case SDLK_LEFT:
      if (state_.screen == Screen::Reader) handle(Action::ReaderPrev);
      break;
    case SDLK_RIGHT:
      if (state_.screen == Screen::Reader) handle(Action::ReaderNext);
      break;
    default: break;
  }
}

void App::pressDirection(int dx, int dy) {
  if (state_.catalog_loading || state_.reader_loading || state_.search_loading ||
      state_.detail_loading)
    return;
  if (state_.source_menu_open) {
    const int delta = dy != 0 ? dy : dx;
    state_.source_menu_index =
        std::clamp(state_.source_menu_index + (delta < 0 ? -1 : 1), 0, 3);
    return;
  }
  if (state_.screen == Screen::Search && state_.search == SearchMode::Input &&
      state_.ime_candidates.size() > 4 && dx != 0) {
    handle(dx < 0 ? Action::ImePagePrev : Action::ImePageNext);
    return;
  }
  if (state_.screen == Screen::Offline && (dx != 0 || dy != 0)) {
    handle((dx < 0 || dy < 0) ? Action::OfflinePagePrev
                             : Action::OfflinePageNext);
    return;
  }
  if (state_.screen == Screen::Search && state_.search == SearchMode::Results &&
      dy != 0) {
    moveSearchSelection(dy);
    return;
  }
  if (state_.screen == Screen::Home) {
    const auto visible = homeVisible();
    if (visible.empty()) return;
    int pos = 0;
    for (int i = 0; i < static_cast<int>(visible.size()); ++i)
      if (visible[i] == state_.home_sel) { pos = i; break; }
    pos = (pos + dx + dy * 2) % static_cast<int>(visible.size());
    if (pos < 0) pos += static_cast<int>(visible.size());
    state_.home_sel = visible[pos];
    state_.comic = state_.home_sel;
    state_.home_page = pos / 8;
    return;
  }
  if (state_.screen == Screen::Detail) {
    const int n = static_cast<int>(state_.detail_comic.chapters.size());
    if (n <= 0) return;
    state_.chapter = std::clamp(state_.chapter + (dy != 0 ? dy : dx), 0, n - 1);
    return;
  }
  if (state_.screen == Screen::Reader) {
    if (dx < 0 || dy < 0) handle(Action::ReaderPrev);
    else if (dx > 0 || dy > 0) handle(Action::ReaderNext);
    return;
  }
}

void App::pressShoulder(int dir) {
  if (state_.catalog_loading || state_.reader_loading || state_.search_loading ||
      state_.detail_loading)
    return;
  if (state_.screen == Screen::Search && state_.search == SearchMode::Input &&
      state_.ime_candidates.size() > 4) {
    handle(dir < 0 ? Action::ImePagePrev : Action::ImePageNext);
    return;
  }
  if (state_.screen == Screen::Offline) {
    handle(dir < 0 ? Action::OfflinePagePrev : Action::OfflinePageNext);
    return;
  }
  if (state_.screen == Screen::Search && state_.search == SearchMode::Results) {
    moveSearchSelection(dir < 0 ? -6 : 6);
    return;
  }
  if (state_.screen == Screen::Home) {
    state_.tab = (state_.tab + (dir < 0 ? 2 : 1)) % 3;
    state_.home_page = 0;
    selectFirstHomePage();
    fade_ = 0.0f;
    return;
  }
  if (state_.screen == Screen::Detail) {
    const int n = static_cast<int>(state_.detail_comic.chapters.size());
    const int pages = std::max(1, (n + 8) / 9);
    state_.chapter_page = std::clamp(state_.chapter_page + (dir < 0 ? -1 : 1),
                                     0, pages - 1);
    return;
  }
  if (state_.screen == Screen::Reader) {
    handle(dir < 0 ? Action::ReaderPrev : Action::ReaderNext);
  }
}

void App::pressConfirm() {
  if (state_.catalog_loading || state_.reader_loading || state_.search_loading ||
      state_.detail_loading)
    return;
  if (state_.source_menu_open) {
    state_.pending_source = state_.source_menu_index;
    state_.source_menu_open = false;
    return;
  }
  switch (state_.screen) {
    case Screen::Home:
      handle(Action::OpenComic,
             state_.home_sel >= 0 ? state_.home_sel : state_.comic);
      break;
    case Screen::Detail:
      if (state_.chapter >= 0) handle(Action::Chapter, state_.chapter);
      break;
    case Screen::Reader: handle(Action::ReaderNext); break;
    case Screen::Search:
      if (!state_.ime_buffer.empty()) {
        const int start = state_.ime_candidate_page * 4;
        state_.query += static_cast<int>(state_.ime_candidates.size()) > start
                            ? state_.ime_candidates[start]
                            : state_.ime_buffer;
        if (state_.query.size() > 32) state_.query.resize(32);
        state_.ime_buffer.clear();
        state_.ime_candidates.clear();
        break;
      }
      if (!state_.search_results.empty()) {
        if (state_.search_sel < 0) {
          state_.search_sel = 0;
          state_.search_scrolling = false;
          break;
        }
        const int idx = std::clamp(state_.search_sel, 0,
                                   static_cast<int>(state_.search_results.size()) - 1);
        state_.has_detail = true;
        state_.detail_comic = state_.search_results[idx];
        state_.detail_from = Screen::Search;
        state_.detail_loading =
            state_.source <= 3 && !state_.detail_comic.id.empty();
        if (state_.detail_loading) pending_detail_ = state_.detail_comic.id;
        navigate(Screen::Detail);
      }
      break;
    case Screen::Settings:
    case Screen::Offline:
      break;
  }
}

void App::readerStick(float x, float y) {
  if (state_.screen != Screen::Reader || state_.reader_loading) return;
  constexpr float kDead = 0.18f;
  auto dead = [](float v) {
    return std::abs(v) <= kDead ? 0.0f
                                : std::clamp(
                                      (v - std::copysign(kDead, v)) /
                                          (1.0f - kDead),
                                      -1.0f, 1.0f);
  };
  state_.reader_stick_x = dead(x);
  state_.reader_stick_y = dead(y);
}



std::optional<int> App::takePendingSource() {
  if (state_.pending_source < 0) return std::nullopt;
  const int source = state_.pending_source;
  state_.pending_source = -1;
  return source;
}

void App::textInput(const std::string& text) {
  if (state_.screen != Screen::Search || state_.search != SearchMode::Input) return;
  state_.search_error.clear();
  if (state_.ime_english) {
    for (unsigned char ch : text) {
      if (ch >= 32 && ch < 127 && state_.query.size() < 32)
        state_.query.push_back(static_cast<char>(ch));
    }
    return;
  }
  for (unsigned char ch : text) {
    if (std::isalpha(ch)) {
      if (state_.ime_buffer.size() < 24)
        state_.ime_buffer.push_back(static_cast<char>(std::tolower(ch)));
    } else if (ch == ' ' && !state_.ime_buffer.empty()) {
      if (state_.ime_buffer.size() < 24) state_.ime_buffer.push_back(' ');
    } else if (ch >= 32 && ch < 127) {
      if (state_.query.size() < 32) state_.query.push_back(static_cast<char>(ch));
    } else {
      state_.query += text;
      if (state_.query.size() > 32) state_.query.resize(32);
      break;
    }
  }
  refreshIme();
}

void App::refreshIme() {
  state_.ime_candidate_page = 0;
  state_.ime_candidates =
      state_.ime_english
          ? std::vector<std::string>{}
          : PinyinIme::instance().candidates(state_.ime_buffer, 8);
}

void App::appendQuery(char ch) {
  state_.search_error.clear();
  if (state_.ime_english) {
    if (ch >= 32 && ch < 127 && state_.query.size() < 32)
      state_.query.push_back(ch);
    return;
  }
  if (std::isalpha(static_cast<unsigned char>(ch))) {
    if (state_.ime_buffer.size() < 24)
      state_.ime_buffer.push_back(static_cast<char>(
          std::tolower(static_cast<unsigned char>(ch))));
    refreshIme();
  } else if (ch == ' ' && !state_.ime_buffer.empty()) {
    if (state_.ime_buffer.size() < 24) state_.ime_buffer.push_back(' ');
    refreshIme();
  } else if (state_.query.size() < 32) {
    state_.query.push_back(ch);
  }
}

void App::startChapterTransition(int dir) {
  if (!state_.has_detail || state_.chapter < 0) return;
  const auto& chapters = state_.detail_comic.chapters;
  const int target = state_.chapter + dir;
  if (target < 0 || target >= static_cast<int>(chapters.size())) {
    showReaderBoundary(dir < 0 ? 1 : 2);
    return;
  }
  const auto& ch = chapters[target];
  if (ch.key.empty()) {
    showReaderBoundary(dir < 0 ? 1 : 2);
    return;
  }
  const std::string wk = weekKey();
  if (state_.week_key != wk) { state_.week_key = wk; state_.week_reads = 0; }
  ++state_.week_reads;
  ++state_.chapters_read;
  state_.chapter = target;
  state_.chapter_transition_active = true;
  state_.chapter_transition_dir = dir;
  state_.chapter_transition_to_last = dir < 0;
  state_.chapter_transition_title = ch.title;
  state_.reader_loading = true;
  state_.reader_error = false;
  state_.reader_hud = false;
  state_.reader_hud_timer = 0.0f;
  state_.reader_boundary = 0;
  state_.reader_boundary_timer = 0.0f;
  for (auto& r : state_.recent)
    if (r.id == state_.detail_comic.id) r.chapter = target;
  pending_chapter_ = state_.detail_comic.id + "\x1f" + ch.key;
}

void App::showReaderBoundary(int which) {
  state_.reader_boundary = which;
  state_.reader_boundary_timer = 2.0f;
  state_.reader_hud = false;
  state_.reader_hud_timer = 0.0f;
  state_.reader_anim = 0.0f;
}

std::vector<int> App::homeVisible() const {
  if (state_.tab == 0) return state_.home_hot;
  if (state_.tab == 1) return state_.home_update;
  std::vector<int> visible;
  for (int i = 0; i < static_cast<int>(state_.comics.size()); ++i)
    if (isFavorite(state_.favorites, state_.comics[i].id)) visible.push_back(i);
  return visible;
}

void App::selectFirstHomePage() {
  const auto visible = homeVisible();
  const int pages = std::max(1, (static_cast<int>(visible.size()) + 7) / 8);
  state_.home_page = std::clamp(state_.home_page, 0, pages - 1);
  const int start = state_.home_page * 8;
  if (start < static_cast<int>(visible.size())) {
    state_.home_sel = visible[start];
    state_.comic = state_.home_sel;
  }
}

void App::handle(Action a, int arg, const std::string& text) {
  switch (a) {
    case Action::None: break;
    case Action::Home: navigate(Screen::Home); break;
    case Action::Detail: navigate(Screen::Detail); break;
    case Action::Search: navigate(Screen::Search); break;
    case Action::Settings: navigate(Screen::Settings); break;
    case Action::Reader: navigate(Screen::Reader); break;
    case Action::Back:
      if (state_.screen == Screen::Offline) {
        navigate(Screen::Settings);
      } else if (state_.screen == Screen::Home) {
        quit_ = true;
      } else if (state_.screen == Screen::Reader) {
        navigate(Screen::Detail);
      } else if (state_.screen == Screen::Detail &&
                 state_.detail_from == Screen::Search) {
        // Return to the result list, not the search input or Home.
        state_.source_menu_open = false;
        state_.screen = Screen::Search;
        state_.search = state_.search_results.empty()
                            ? (state_.search_error.empty() ? SearchMode::Input
                                                           : SearchMode::Empty)
                            : SearchMode::Results;
        state_.search_from = state_.search;
        state_.search_anim = 1.0f;
        fade_ = 0.0f;
      } else {
        navigate(Screen::Home);
      }
      break;
    case Action::CycleSource:
    case Action::OpenSourceMenu:
      state_.source_menu_open = true;
      state_.source_menu_index = state_.source;
      break;
    case Action::SourceOption:
      state_.pending_source = std::clamp(arg, 0, 3);
      state_.source_menu_open = false;
      break;
    case Action::CloseSourceMenu:
      state_.source_menu_open = false;
      break;
    case Action::TabHot:
      state_.tab = 0;
      state_.home_page = 0;
      if (state_.home_hot.empty() && !state_.home_tab_loading) {
        pending_home_tab_ = 0;
        pending_home_page_ = 1;
        state_.home_tab_loading = true;
      }
      selectFirstHomePage();
      fade_ = 0.0f;
      break;
    case Action::TabUpdate:
      state_.tab = 1;
      state_.home_page = 0;
      if (state_.home_update.empty() && !state_.home_tab_loading) {
        pending_home_tab_ = 1;
        pending_home_page_ = 1;
        state_.home_tab_loading = true;
      }
      selectFirstHomePage();
      fade_ = 0.0f;
      break;
    case Action::TabShelf:
      state_.tab = 2;
      state_.home_page = 0;
      selectFirstHomePage();
      fade_ = 0.0f;
      break;
    case Action::HomePagePrev:
    case Action::HomePageNext: {
      const auto visible = homeVisible();
      const int pages = std::max(1, (static_cast<int>(visible.size()) + 7) / 8);
      const int next = a == Action::HomePageNext ? state_.home_page + 1
                                                  : state_.home_page - 1;
      if (a == Action::HomePageNext && next >= pages && state_.tab < 2) {
        const bool more = state_.tab == 0 ? state_.home_hot_more
                                          : state_.home_update_more;
        const int loaded = state_.tab == 0 ? state_.home_hot_pages
                                           : state_.home_update_pages;
        if (more && !state_.home_tab_loading) {
          pending_home_tab_ = state_.tab;
          pending_home_page_ = loaded + 1;
          home_goto_page_ = next;
          state_.home_tab_loading = true;
        }
        break;
      }
      state_.home_page = std::clamp(next, 0, pages - 1);
      selectFirstHomePage();
      fade_ = 0.0f;
      break;
    }
    case Action::More: {
      int count = static_cast<int>(state_.comics.size());
      if (state_.tab == 2) {
        count = 0;
        for (const auto& c : state_.comics)
          if (isFavorite(state_.favorites, c.id)) ++count;
      }
      const int pages = std::max(1, (count + 7) / 8);
      state_.home_page = (state_.home_page + 1) % pages;
      selectFirstHomePage();
      fade_ = 0.0f;
      break;
    }
    case Action::OpenComic: {
      state_.comic = std::clamp(arg, 0, static_cast<int>(state_.comics.size()) - 1);
      state_.home_sel = state_.comic;
      state_.detail_comic = state_.comics[state_.comic];
      state_.has_detail = true;
      state_.chapter_page = 0;
      state_.detail_from = state_.screen;
      state_.detail_loading =
          state_.source <= 3 && !state_.detail_comic.id.empty();
      if (state_.detail_loading) pending_detail_ = state_.detail_comic.id;
      int last_chapter = -1;
      for (const auto& r : state_.recent)
        if (r.id == state_.detail_comic.id) { last_chapter = r.chapter; break; }
      state_.chapter = last_chapter;
      {
        RecentComic r{state_.detail_comic.id, state_.detail_comic.title,
                      state_.detail_comic.cover, state_.detail_comic.last_ep,
                      state_.detail_comic.progress, state_.source,
                      state_.chapter};
        state_.recent.erase(
            std::remove_if(state_.recent.begin(), state_.recent.end(),
                           [&](const RecentComic& x) { return x.id == r.id; }),
            state_.recent.end());
        state_.recent.insert(state_.recent.begin(), std::move(r));
        if (state_.recent.size() > 8) state_.recent.resize(8);
      }
      navigate(Screen::Detail);
      break;
    }
    case Action::Continue:
    case Action::Chapter: {
      if (a == Action::Continue && state_.chapter < 0) break;
      const std::string wk = weekKey();
      if (state_.week_key != wk) { state_.week_key = wk; state_.week_reads = 0; }
      ++state_.week_reads;
      ++state_.chapters_read;
      if (a == Action::Chapter) state_.chapter = std::max(0, arg);
      for (auto& r : state_.recent)
        if (r.id == state_.detail_comic.id) r.chapter = state_.chapter;
      state_.reader_pages.clear();
      state_.reader_loading = false;
      state_.reader_error = false;
      state_.reader_demo = false;
      state_.reader_hud = false;
      state_.reader_hud_timer = 0.0f;
      state_.reader_spread = 0;
      state_.chapter_transition_active = false;
      state_.chapter_transition_to_last = false;
      state_.reader_boundary = 0;
      state_.reader_boundary_timer = 0.0f;
      const Comic& detail = state_.has_detail
          ? state_.detail_comic
          : state_.comics[std::clamp(state_.comic, 0,
                static_cast<int>(state_.comics.size()) - 1)];
      if (!detail.chapters.empty()) {
        const int ci = std::clamp(state_.chapter, 0,
                                  static_cast<int>(detail.chapters.size()) - 1);
        if (!detail.chapters[ci].key.empty()) {
          state_.reader_loading = true;
          pending_chapter_ = detail.id + "\x1f" + detail.chapters[ci].key;
        } else {
          state_.reader_error = true;
        }
      }
      navigate(Screen::Reader);
      break;
    }
    case Action::ChapterSort:
      state_.chapter_desc = !state_.chapter_desc;
      state_.chapter_page = 0;
      break;
    case Action::DownloadChapter:
    case Action::DownloadAll: {
      if (!state_.has_detail || state_.detail_comic.chapters.empty()) {
        state_.download_status = "没有可下载章节";
        state_.cache_toast = state_.download_status;
        state_.cache_toast_timer = 2.0f;
        break;
      }
      if (state_.chapter < 0) state_.chapter = 0;
      const int ci = std::clamp(state_.chapter, 0,
                                static_cast<int>(state_.detail_comic.chapters.size()) - 1);
      state_.download_jobs.clear();
      if (a == Action::DownloadAll) {
        for (const auto& ch : state_.detail_comic.chapters)
          if (!ch.key.empty())
            state_.download_jobs.push_back(
                {state_.detail_comic.id, state_.detail_comic.title, ch.key,
                 ch.title});
      } else {
        const auto& ch = state_.detail_comic.chapters[ci];
        if (!ch.key.empty())
          state_.download_jobs.push_back(
              {state_.detail_comic.id, state_.detail_comic.title, ch.key,
               ch.title});
      }
      state_.download_job_index = state_.download_jobs.empty() ? -1 : 0;
      state_.download_paused = false;
      state_.download_failed = false;
      startNextDownload();
      break;
    }
    case Action::DownloadPause:
      state_.download_paused = true;
      if (state_.download_active)
        state_.download_status = "当前话完成后暂停";
      else
        state_.download_status = "下载已暂停";
      break;
    case Action::DownloadResume:
      state_.download_paused = false;
      if (!state_.download_active) startNextDownload();
      break;
    case Action::DownloadRetry:
      if (state_.download_failed && !state_.download_active) {
        state_.download_failed = false;
        startNextDownload();
      }
      break;
    case Action::OpenOffline:
      refreshOfflineEntries();
      state_.offline_scroll = 0;
      navigate(Screen::Offline);
      break;
    case Action::DeleteOffline:
      removeOfflineEntry(arg);
      break;
    case Action::OfflinePagePrev:
      state_.offline_scroll = std::max(0, state_.offline_scroll - 8);
      break;
    case Action::OfflinePageNext:
      state_.offline_scroll =
          std::min(std::max(0, static_cast<int>(state_.offline_entries.size()) - 1),
                   state_.offline_scroll + 8);
      break;
    case Action::ClearCache:
      clearAllCache();
      break;
    case Action::Favorite: {
      const std::string id = state_.has_detail
          ? state_.detail_comic.id
          : state_.comics[std::clamp(state_.comic, 0,
                static_cast<int>(state_.comics.size()) - 1)].id;
      auto it = std::find(state_.favorites.begin(), state_.favorites.end(), id);
      if (it == state_.favorites.end()) state_.favorites.push_back(id);
      else state_.favorites.erase(it);
      break;
    }
    case Action::SearchField:
      if (state_.screen != Screen::Search || state_.search != SearchMode::Input) {
        state_.screen = Screen::Search;
        state_.search_from = state_.search;
        state_.search = SearchMode::Input;
        state_.search_results.clear();
        state_.search_loading = false;
        state_.search_anim = state_.reduced_motion ? 1.0f : 0.0f;
        fade_ = 0.0f;
      }
      break;
    case Action::SearchSubmit: {
      state_.search_error.clear();
      if (!state_.ime_buffer.empty()) {
        state_.search_ime_anim_buffer = state_.ime_buffer;
        state_.search_ime_anim_candidates = state_.ime_candidates;
        state_.search_ime_anim_page = state_.ime_candidate_page;
        state_.search_ime_anim_valid = true;
        const int start = state_.ime_candidate_page * 4;
        if (static_cast<int>(state_.ime_candidates.size()) > start)
          state_.query += state_.ime_candidates[start];
        else
          state_.query += state_.ime_buffer;
        if (state_.query.size() > 32) state_.query.resize(32);
        state_.ime_buffer.clear();
        state_.ime_candidates.clear();
      }
      if (!state_.query.empty()) {
        auto& h = state_.search_history;
        h.erase(std::remove(h.begin(), h.end(), state_.query), h.end());
        h.insert(h.begin(), state_.query);
        if (h.size() > 10) h.resize(10);
      }
      if (state_.screen != Screen::Search || state_.search != SearchMode::Results) {
        state_.screen = Screen::Search;
        state_.search_from = state_.search;
        state_.search_anim = state_.reduced_motion ? 1.0f : 0.0f;
        fade_ = 0.0f;
        if (state_.source <= 3 && !state_.query.empty() && state_.query != "zzz") {
          state_.search_results.clear();
          state_.search_loading = true;
          state_.search_loading_more = false;
          state_.search_has_more = true;
          state_.search_page = 1;
          state_.search_scroll = 0;
          state_.search_scroll_px = 0;
          state_.search_sel = -1;
          state_.search = SearchMode::Results;
          pending_search_ = state_.query;
          pending_search_page_ = 1;
        } else {
          const auto matches = searchIndices(state_.comics, state_.query);
          state_.search = matches.empty() ? SearchMode::Empty : SearchMode::Results;
          if (!matches.empty()) state_.comic = matches.front();
        }
      }
      break;
    }
    case Action::SearchKey:
      if (arg == 8) {
        if (!state_.ime_buffer.empty() && !state_.ime_english) {
          state_.ime_buffer.pop_back();
          refreshIme();
        } else if (!state_.query.empty()) {
          state_.query.pop_back();
        }
        if (state_.query.empty() && state_.ime_buffer.empty())
          state_.search = SearchMode::Input;
      } else if (arg != 0) {
        appendQuery(static_cast<char>(arg));
      }
      break;
    case Action::ImePagePrev:
      if (state_.ime_candidates.size() > 4 && state_.ime_candidate_page > 0)
        --state_.ime_candidate_page;
      break;
    case Action::ImePageNext:
      if (state_.ime_candidates.size() > 4 &&
          (state_.ime_candidate_page + 1) * 4 <
              static_cast<int>(state_.ime_candidates.size()))
        ++state_.ime_candidate_page;
      break;
    case Action::SearchShift:
      state_.keyboard_upper = !state_.keyboard_upper;
      break;
    case Action::SearchNumeric:
      state_.keyboard_numeric = !state_.keyboard_numeric;
      break;
    case Action::ImeToggleLanguage:
      if (state_.ime_english) {
        state_.ime_english = false;
        refreshIme();
      } else {
        if (!state_.ime_buffer.empty()) {
          state_.query += state_.ime_buffer;
          if (state_.query.size() > 32) state_.query.resize(32);
          state_.ime_buffer.clear();
          state_.ime_candidates.clear();
        }
        state_.ime_english = true;
      }
      break;
    case Action::ImeCandidate:
      if (!text.empty()) {
        state_.query += text;
        if (state_.query.size() > 32) state_.query.resize(32);
        state_.ime_buffer.clear();
        state_.ime_candidates.clear();
      }
      break;
    case Action::Candidate:
      if (!text.empty()) {
        state_.query = text;
        state_.ime_buffer.clear();
        state_.ime_candidates.clear();
      }
      break;
    case Action::Result:
      state_.detail_from = Screen::Search;
      if (!state_.search_results.empty()) {
        state_.detail_comic =
            state_.search_results[std::clamp(arg, 0,
                static_cast<int>(state_.search_results.size()) - 1)];
        state_.has_detail = true;
        state_.chapter_page = 0;
        state_.detail_loading =
            state_.source <= 3 && !state_.detail_comic.id.empty();
        if (state_.detail_loading) pending_detail_ = state_.detail_comic.id;
      } else {
        state_.comic = std::clamp(arg, 0, static_cast<int>(state_.comics.size()) - 1);
        state_.detail_comic = state_.comics[state_.comic];
        state_.has_detail = true;
        state_.detail_loading = false;
      }
      state_.chapter = -1;
      for (const auto& r : state_.recent)
        if (r.id == state_.detail_comic.id) { state_.chapter = r.chapter; break; }
      navigate(Screen::Detail);
      break;
    case Action::Theme:
      state_.theme = std::clamp(arg, 0, 3);
      ui::applyTheme(state_.theme);
      break;
    case Action::SettingOption: {
      const int group = arg / 10;
      const int value = arg % 10;
      if (group == 0) state_.direction = std::clamp(value, 0, 1);
      else if (group == 1) state_.fit = std::clamp(value, 0, 2);
      else if (group == 2) state_.animation = std::clamp(value, 0, 3);
      break;
    }
    case Action::BrightnessMinus:
      state_.brightness = std::max(0, state_.brightness - 10);
      platform::setBacklightPercent(state_.brightness);
      break;
    case Action::BrightnessPlus:
      state_.brightness = std::min(100, state_.brightness + 10);
      platform::setBacklightPercent(state_.brightness);
      break;
    case Action::PrefetchMinus:
      state_.prefetch = std::max(1, state_.prefetch - 1);
      break;
    case Action::PrefetchPlus:
      state_.prefetch = std::min(20, state_.prefetch + 1);
      break;
    case Action::Reset:
      state_.theme = 0;
      state_.brightness = 60;
      state_.prefetch = 6;
      state_.direction = 0;
      state_.fit = 0;
      state_.animation = 2;
      ui::applyTheme(state_.theme);
      platform::setBacklightPercent(state_.brightness);
      break;
    case Action::ChapterPagePrev:
      state_.chapter_page = std::max(0, state_.chapter_page - 1);
      break;
    case Action::ChapterPageNext:
      if (state_.has_detail && !state_.detail_comic.chapters.empty()) {
        const int pages = (static_cast<int>(state_.detail_comic.chapters.size()) + 8) / 9;
        state_.chapter_page = std::min(pages - 1, state_.chapter_page + 1);
      }
      break;
    case Action::ReaderZoom:
      if (state_.screen == Screen::Reader) {
        if (state_.reader_zoom < 1.25f)
          state_.reader_zoom = 1.5f;
        else if (state_.reader_zoom < 1.75f)
          state_.reader_zoom = 2.0f;
        else
          state_.reader_zoom = 1.0f;
        state_.reader_pan_x = 0;
        state_.reader_pan_y = 0;
        state_.reader_stick_x = 0.0f;
        state_.reader_stick_y = 0.0f;
      }
      break;
    case Action::ReaderToggleHud:
      if (state_.screen == Screen::Reader) {
        state_.reader_hud = !state_.reader_hud;
        state_.reader_hud_timer = state_.reader_hud ? 3.2f : 0.0f;
      }
      break;
    case Action::ReaderPrev: {
      const int target = std::max(0, state_.reader_spread - 1);
      if (target == state_.reader_spread) {
        if (state_.chapter > 0)
          startChapterTransition(-1);
        else
          showReaderBoundary(1);
        break;
      }
      state_.reader_from = state_.reader_spread;
      state_.reader_dir = -1;
      state_.reader_spread = target;
      state_.reader_zoom = 1.0f;
      state_.reader_pan_x = 0;
      state_.reader_pan_y = 0;
      state_.reader_stick_x = 0.0f;
      state_.reader_stick_y = 0.0f;
      state_.reader_hud = false;
      state_.reader_hud_timer = 0.0f;
      state_.reader_fold = state_.animation == 2;
      if (state_.reduced_motion || state_.animation == 3) {
        state_.reader_anim = 0.0f;
      } else if (state_.animation == 1) {
        state_.reader_anim = 0.0f;
        fade_ = 1.0f;
      } else {
        state_.reader_anim = 1.0f;
        fade_ = 0.0f;
      }
      break;
    }
    case Action::ReaderNext: {
      const int max_spread = state_.reader_pages.empty()
          ? 2
          : std::max(0, (static_cast<int>(state_.reader_pages.size()) - 1) / 2);
      const int target = std::min(max_spread, state_.reader_spread + 1);
      if (target == state_.reader_spread) {
        if (state_.has_detail && state_.chapter + 1 <
                static_cast<int>(state_.detail_comic.chapters.size()))
          startChapterTransition(1);
        else
          showReaderBoundary(2);
        break;
      }
      state_.reader_from = state_.reader_spread;
      state_.reader_dir = 1;
      state_.reader_spread = target;
      state_.reader_zoom = 1.0f;
      state_.reader_pan_x = 0;
      state_.reader_pan_y = 0;
      state_.reader_stick_x = 0.0f;
      state_.reader_stick_y = 0.0f;
      state_.reader_hud = false;
      state_.reader_hud_timer = 0.0f;
      state_.reader_fold = state_.animation == 2;
      if (state_.reduced_motion || state_.animation == 3) {
        state_.reader_anim = 0.0f;
      } else if (state_.animation == 1) {
        state_.reader_anim = 0.0f;
        fade_ = 1.0f;
      } else {
        state_.reader_anim = 1.0f;
        fade_ = 0.0f;
      }
      break;
    }
  }
}

void App::update(float dt_sec) {
  time_ += dt_sec;
  state_.clock += dt_sec;
  for (auto& r : ripples_) r.t += dt_sec * 4.0f;
  ripples_.erase(std::remove_if(ripples_.begin(), ripples_.end(),
                                [](const Ripple& r) { return r.t >= 1.0f; }),
                 ripples_.end());
  fade_ = std::max(0.0f, fade_ - dt_sec * 2.8f);
  if (search_scroll_inertia_) {
    const int n = static_cast<int>(state_.search_results.size());
    const int max_px = std::max(0, (n - 8) * 72);
    state_.search_scroll_px = std::clamp(
        state_.search_scroll_px +
            static_cast<int>(search_scroll_velocity_ * dt_sec),
        0, max_px);
    state_.search_scroll = state_.search_scroll_px / 72;
    search_scroll_velocity_ *= std::max(0.0f, 1.0f - dt_sec * 5.0f);
    if (std::abs(search_scroll_velocity_) < 30.0f ||
        state_.search_scroll_px <= 0 ||
        state_.search_scroll_px >= max_px) {
      search_scroll_inertia_ = false;
      state_.search_scrolling = false;
      search_scroll_velocity_ = 0;
    }
    if (state_.search_scroll_px + 8 * 72 >= n * 72 - 144)
      requestMoreSearch();
  }
  if (state_.screen == Screen::Reader && !state_.reader_loading &&
      state_.reader_zoom > 1.01f) {
    const float speed = 520.0f;
    state_.reader_pan_x +=
        static_cast<int>(-state_.reader_stick_x * speed * dt_sec);
    state_.reader_pan_y +=
        static_cast<int>(-state_.reader_stick_y * speed * dt_sec);
    state_.reader_pan_x = std::clamp(state_.reader_pan_x, -500, 500);
    state_.reader_pan_y = std::clamp(state_.reader_pan_y, -500, 500);
  }
  if (state_.cache_toast_timer > 0.0f) {
    state_.cache_toast_timer = std::max(0.0f, state_.cache_toast_timer - dt_sec);
    if (state_.cache_toast_timer <= 0.0f) state_.cache_toast.clear();
  }
  if (state_.reader_boundary_timer > 0.0f) {
    state_.reader_boundary_timer =
        std::max(0.0f, state_.reader_boundary_timer - dt_sec);
    if (state_.reader_boundary_timer <= 0.0f) state_.reader_boundary = 0;
  }
  if (state_.pressed_key_timer > 0.0f) {
    state_.pressed_key_timer = std::max(0.0f, state_.pressed_key_timer - dt_sec);
    if (state_.pressed_key_timer <= 0.0f) state_.pressed_key.clear();
  }
  state_.search_anim = std::min(1.0f, state_.search_anim + dt_sec * 7.0f);
  if (state_.search_anim >= 0.999f) state_.search_ime_anim_valid = false;
  state_.reader_anim =
      std::max(0.0f, state_.reader_anim - dt_sec * 4.2f * state_.anim_speed);
  if (state_.screen == Screen::Reader && !state_.reader_loading &&
      !state_.reader_error) {
    const std::string today = dayKey();
    if (state_.reading_day != today) {
      state_.reading_day = today;
      state_.reading_seconds = 0;
    }
    state_.reading_seconds += static_cast<int>(dt_sec * 1000.0f);
    while (state_.reading_seconds >= 60000) {
      state_.reading_seconds -= 60000;
      ++state_.reading_minutes[today];
    }
  }
  if (state_.reader_hud_timer > 0.0f) {
    state_.reader_hud_timer = std::max(0.0f, state_.reader_hud_timer - dt_sec);
    if (state_.reader_hud_timer <= 0.0f) state_.reader_hud = false;
  }
}

bool App::readerCacheIncomplete() const {
  if (state_.screen != Screen::Reader || state_.reader_loading ||
      state_.reader_pages.empty())
    return false;
  for (const auto& page : state_.reader_pages) {
    if (!page.empty() && !std::filesystem::exists(page)) return true;
  }
  return false;
}

void App::render(ui::Canvas& c) {
  hits_.clear();
  switch (state_.screen) {
    case Screen::Home: ui::drawHome(c, state_, hits_); break;
    case Screen::Detail: ui::drawDetail(c, state_, hits_); break;
    case Screen::Search: ui::drawSearch(c, state_, hits_); break;
    case Screen::Settings: ui::drawSettings(c, state_, hits_); break;
    case Screen::Reader: ui::drawReader(c, state_, hits_); break;
    case Screen::Offline: ui::drawOffline(c, state_, hits_); break;
  }
  drawRipples(c);
  if (fade_ > 0.01f) {
    c.setOrigin(0);
    ui::Color overlay{21, 19, 28, 255};
    overlay.a = static_cast<std::uint8_t>(255.0f * fade_ * fade_);
    c.fill(ui::Rect{0, 0, 1536, 1024}, overlay);
  }
}

void App::drawRipples(ui::Canvas& c) {
  c.setOrigin(ui::kPageW);
  for (const auto& r : ripples_) {
    const float p = clamp01(r.t);
    const int size = static_cast<int>(8 + p * 34);
    const int alpha = static_cast<int>(180 * (1.0f - p));
    ui::Color col = ui::kCyan;
    col.a = static_cast<std::uint8_t>(alpha);
    c.stroke(ui::Rect{static_cast<int>(r.x) - size / 2,
                      static_cast<int>(r.y) - size / 2, size, size},
             col, 2);
  }
}

}  // namespace manganana
