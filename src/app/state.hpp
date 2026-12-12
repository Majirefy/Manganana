#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "data/models.hpp"
#include "ui/design.hpp"

namespace manganana {

enum class Screen { Home, Detail, Search, Settings, Reader, Offline };
enum class SearchMode { Input, Results, Empty };

enum class Action {
  None,
  Home,
  Detail,
  Search,
  Settings,
  Reader,
  Back,
  CycleSource,
  OpenSourceMenu,
  SourceOption,
  CloseSourceMenu,
  TabHot,
  TabUpdate,
  TabShelf,
  OpenComic,
  Continue,
  Favorite,
  DownloadChapter,
  ChapterSort,
  ReaderZoom,
  DownloadAll,
  DownloadPause,
  DownloadResume,
  DownloadRetry,
  ClearCache,
  OpenOffline,
  DeleteOffline,
  OfflinePagePrev,
  OfflinePageNext,
  Chapter,
  ChapterPagePrev,
  ChapterPageNext,
  SearchField,
  SearchSubmit,
  SearchKey,
  Candidate,
  ImeCandidate,
  ImePagePrev,
  ImePageNext,
  ImeToggleLanguage,
  More,
  HomePagePrev,
  HomePageNext,
  SearchShift,
  SearchNumeric,
  Result,
  Theme,
  SettingOption,
  BrightnessMinus,
  BrightnessPlus,
  PrefetchMinus,
  PrefetchPlus,
  Reset,
  ReaderPrev,
  ReaderNext,
  ReaderToggleHud,
};

struct Hit {
  ui::Rect rect{};
  Action action = Action::None;
  int arg = 0;
  std::string text;
};

struct RecentComic {
  std::string id;
  std::string title;
  std::string cover;
  std::string last_ep;
  int progress = 0;
  int source = 0;
  int chapter = -1;
};

struct DownloadJob {
  std::string comic;
  std::string comic_title;
  std::string chapter;
  std::string chapter_title;
};

struct OfflineEntry {
  std::string comic;
  std::string comic_title;
  std::string chapter;
  std::string chapter_title;
  int pages = 0;
  std::uintmax_t bytes = 0;
};

struct AppState {
  Screen screen = Screen::Home;
  SearchMode search = SearchMode::Input;
  SearchMode search_from = SearchMode::Input;
  float search_anim = 1.0f;
  int comic = 0;
  int home_sel = 0;
  int source = 2;
  int pending_source = -1;
  int tab = 0;
  int home_page = 0;
  int chapter = -1;
  int chapter_page = 0;
  int theme = 0;
  int direction = 0;
  int fit = 0;
  int animation = 2;
  int brightness = 60;
  int prefetch = 6;
  std::vector<std::string> favorites;
  std::vector<Comic> comics = catalog();
  std::vector<int> home_hot;
  std::vector<int> home_update;
  int home_hot_pages = 0;
  int home_update_pages = 0;
  bool home_hot_more = true;
  bool home_update_more = true;
  bool home_tab_loading = false;
  bool chapter_desc = false;
  bool download_active = false;
  bool download_paused = false;
  bool download_failed = false;
  std::string download_status;
  std::string download_error;
  std::vector<DownloadJob> download_jobs;
  int download_job_index = -1;
  int offline_chapters = 0;
  std::vector<OfflineEntry> offline_entries;
  int offline_scroll = 0;
  std::string cache_toast;
  float cache_toast_timer = 0.0f;
  std::vector<Comic> search_results;
  int search_page = 1;
  bool search_loading_more = false;
  std::string search_error;
  bool search_has_more = true;
  int search_scroll = 0;
  int search_scroll_px = 0;
  int search_sel = -1;
  bool search_scrolling = false;
  std::vector<RecentComic> recent;
  std::string update_day;
  std::string week_key;
  int today_updates = 0;
  int week_reads = 0;
  int chapters_read = 0;
  std::map<std::string, std::string> seen_eps;
  std::size_t cache_files = 0;
  std::uintmax_t cache_bytes = 0;
  std::map<std::string, int> reading_minutes;
  std::string reading_day;
  int reading_seconds = 0;
  Comic detail_comic{};
  bool has_detail = false;
  bool detail_loading = false;
  Screen detail_from = Screen::Home;
  bool search_loading = false;
  bool reader_loading = false;
  bool reader_error = false;
  float reader_anim = 0.0f;
  float anim_speed = 1.0f;
  int reader_from = 0;
  int reader_dir = 1;
  bool reader_fold = false;
  bool reader_hud = false;
  bool reader_seek_active = false;
  float reader_zoom = 1.0f;
  int reader_pan_x = 0;
  int reader_pan_y = 0;
  float reader_stick_x = 0.0f;
  float reader_stick_y = 0.0f;
  bool chapter_transition_active = false;
  int chapter_transition_dir = 1;
  bool chapter_transition_to_last = false;
  std::string chapter_transition_title;
  int reader_boundary = 0;
  float reader_boundary_timer = 0.0f;
  bool reader_demo = false;
  bool catalog_loading = false;
  std::string catalog_error;
  bool source_menu_open = false;
  int source_menu_index = 0;
  bool reduced_motion = false;
  float reader_hud_timer = 0.0f;
  float clock = 0.0f;
  std::vector<std::string> reader_pages;
  int reader_spread = 0;
  std::string query;
  std::string ime_buffer;
  std::vector<std::string> ime_candidates;
  std::vector<std::string> search_history;
  int ime_candidate_page = 0;
  bool ime_english = false;
  bool keyboard_upper = false;
  bool keyboard_numeric = false;
  std::string search_ime_anim_buffer;
  std::vector<std::string> search_ime_anim_candidates;
  int search_ime_anim_page = 0;
  bool search_ime_anim_valid = false;
  std::string pressed_key;
  float pressed_key_timer = 0.0f;
};

}  // namespace manganana
