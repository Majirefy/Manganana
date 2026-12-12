#include "ui/screens.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

#include "data/cache_manager.hpp"
#include "data/models.hpp"
#include "manganana_version.hpp"
#include "ui/components.hpp"

namespace manganana::ui {
namespace {

constexpr int kPageW = 768;
constexpr int kRightOrigin = 768;

std::string dateKeyOffset(int offset) {
  std::time_t t = std::time(nullptr) - static_cast<std::time_t>(offset) * 86400;
  std::tm tm{};
  localtime_r(&t, &tm);
  char buf[32];
  std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
  return buf;
}

std::string weekdayOffset(int offset) {
  std::time_t t = std::time(nullptr) - static_cast<std::time_t>(offset) * 86400;
  std::tm tm{};
  localtime_r(&t, &tm);
  static const char* names[7] = {"日", "一", "二", "三", "四", "五", "六"};
  return names[tm.tm_wday];
}

std::string formatMinutes(int minutes) {
  if (minutes <= 0) return "0 分";
  if (minutes < 60) return std::to_string(minutes) + " 分";
  const int h = minutes / 60;
  const int m = minutes % 60;
  return std::to_string(h) + "小时" + (m > 0 ? std::to_string(m) + "分" : "");
}

std::string fitText(Canvas& c, const std::string& s, int size, int maxw);

std::vector<std::string> splitTags(const std::string& tags) {
  std::vector<std::string> out;
  std::string cur;
  for (size_t i = 0; i < tags.size();) {
    if (tags.compare(i, 3, " · ") == 0 || tags.compare(i, 2, "·") == 0) {
      i += (tags.compare(i, 3, " · ") == 0 ? 3 : 2);
      if (!cur.empty()) {
        while (!cur.empty() && (cur.front() == ' ' || cur.front() == '/')) cur.erase(cur.begin());
        while (!cur.empty() && (cur.back() == ' ' || cur.back() == '/')) cur.pop_back();
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
      }
    } else {
      cur.push_back(tags[i++]);
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

void drawComicTags(Canvas& c, int x, int y, const std::string& raw, int max_tags = 3) {
  const auto tags = splitTags(raw);
  const Color colors[3] = {kCyan, kCoral, kYellow};
  int cx = x;
  for (int i = 0; i < static_cast<int>(tags.size()) && i < max_tags; ++i) {
    const std::string label = fitText(c, tags[i], 10, 72);
    if (label.empty()) continue;
    drawTag(c, cx, y, label, colors[i]);
    cx += c.textWidth(label, 10) + 14 + 22;
  }
}

void drawLoader(Canvas& c, int cx, int cy, float t, Color accent) {
  constexpr int kDots = 8;
  const float spin = t * 3.2f;
  for (int i = 0; i < kDots; ++i) {
    const float a = spin + i * 6.2831853f / kDots;
    const int x = cx + static_cast<int>(std::cos(a) * 26.0f);
    const int y = cy + static_cast<int>(std::sin(a) * 26.0f);
    const float fade = 0.25f + 0.75f *
        (0.5f + 0.5f * std::sin(spin + i * 0.9f));
    Color col = accent;
    col.a = static_cast<std::uint8_t>(fade * 230.0f);
    c.fill(Rect{x - 4, y - 4, 8, 8}, col);
  }
  c.fill(Rect{cx - 4, cy - 4, 8, 8}, accent);
}

void drawLoadingText(Canvas& c, int cx, int y, const std::string& title,
                     const std::string& sub, float t, Color accent,
                     Color text, Color sub_text) {
  drawLoader(c, cx, y - 46, t, accent);
  c.text(title, cx, y, 22, text, HAlign::Center, VAlign::Middle);
  c.text(sub, cx, y + 30, 12, sub_text, HAlign::Center, VAlign::Middle);
  const int n = static_cast<int>(t * 2.0f) % 4;
  std::string dots(static_cast<size_t>(n + 1), '.');
  c.text(dots, cx + c.textWidth(title, 22) / 2 + 12, y, 20, accent,
         HAlign::Left, VAlign::Middle);
}

void add(std::vector<Hit>& hits, Rect r, Action a, int arg = 0,
         const std::string& text = {}) {
  hits.push_back(Hit{r, a, arg, text});
}

void pageBg(Canvas& c, int origin) {
  c.setOrigin(origin);
  c.fill(Rect{0, 0, kPageW, 1024}, kBg);
}

void brand(Canvas& c) {
  c.fill(Rect{kBrandX, kBrandY, kBrandW, kBrandH}, kInk);
  c.image("assets/icon/icon-64.png",
          Rect{kBrandIconX, kBrandIconY, kBrandIcon, kBrandIcon});
  c.text("MANGANANA", kBrandTextX, kBrandCenterY, 12, kCard, HAlign::Left,
         VAlign::Middle);
}

void magnifier(Canvas& c, int x, int y) {
  const Color ink = kInk;
  c.line(x + 3, y, x + 11, y, ink, 2);
  c.line(x + 11, y, x + 14, y + 3, ink, 2);
  c.line(x + 14, y + 3, x + 14, y + 11, ink, 2);
  c.line(x + 14, y + 11, x + 11, y + 14, ink, 2);
  c.line(x + 11, y + 14, x + 3, y + 14, ink, 2);
  c.line(x + 3, y + 14, x, y + 11, ink, 2);
  c.line(x, y + 11, x, y + 3, ink, 2);
  c.line(x, y + 3, x + 3, y, ink, 2);
  c.line(x + 12, y + 12, x + 18, y + 18, ink, 2);
}

void emptyBox(Canvas& c, int x, int y, int size) {
  const int body_y = y + size * 42 / 100;
  c.fill(Rect{x + 2, body_y + 2, size, y + size - body_y - 2}, kInk);
  c.rect(Rect{x, body_y, size, y + size - body_y}, kCard, kInk, 2);
  c.line(x, body_y, x + size / 5, y + size / 4, kInk, 2);
  c.line(x + size / 5, y + size / 4, x + size - size / 5, y + size / 4, kInk, 2);
  c.line(x + size - size / 5, y + size / 4, x + size, body_y, kInk, 2);
  for (int row = 0; row < 2; ++row) {
    const int yy = body_y + size * 20 / 100 + row * size * 18 / 100;
    for (int i = 0; i < 3; ++i) {
      c.fill(Rect{x + size * 18 / 100 + i * size * 23 / 100, yy,
                  size * 14 / 100, 2},
             {226, 229, 239});
    }
  }
  c.fill(Rect{x + size * 16 / 100, y + size - 14, size * 18 / 100, 6}, kCoral);
}

std::string fitText(Canvas& c, const std::string& s, int size, int maxw) {
  if (c.textWidth(s, size) <= maxw) return s;
  std::string out = s;
  while (!out.empty()) {
    out.pop_back();
    while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80)
      out.pop_back();
    if (c.textWidth(out + "…", size) <= maxw) return out + "…";
  }
  return "";
}

void toolbarSearchIcon(Canvas& c, int cx, int cy) {
  const int x = cx - 8, y = cy - 8;
  c.line(x + 3, y, x + 9, y, kInk, 2);
  c.line(x + 9, y, x + 13, y + 4, kInk, 2);
  c.line(x + 13, y + 4, x + 13, y + 10, kInk, 2);
  c.line(x + 13, y + 10, x + 9, y + 14, kInk, 2);
  c.line(x + 9, y + 14, x + 3, y + 14, kInk, 2);
  c.line(x + 3, y + 14, x, y + 10, kInk, 2);
  c.line(x, y + 10, x, y + 4, kInk, 2);
  c.line(x, y + 4, x + 3, y, kInk, 2);
  c.line(x + 11, y + 12, x + 17, y + 18, kInk, 2);
}

void toolbarSettingsIcon(Canvas& c, int cx, int cy) {
  const int x = cx - 8;
  c.line(x, cy - 6, x + 16, cy - 6, kInk, 2);
  c.fill(Rect{x + 3, cy - 9, 4, 6}, kInk);
  c.line(x, cy, x + 16, cy, kInk, 2);
  c.fill(Rect{x + 10, cy - 3, 4, 6}, kInk);
  c.line(x, cy + 6, x + 16, cy + 6, kInk, 2);
  c.fill(Rect{x + 1, cy + 3, 4, 6}, kInk);
}

void iconButton(Canvas& c, Rect r, bool search) {
  c.fill(Rect{r.x + 2, r.y + 2, r.w, r.h}, kInk);
  c.rect(r, kCard, kInk, 2);
  if (search) toolbarSearchIcon(c, r.center_x(), r.center_y());
  else toolbarSettingsIcon(c, r.center_x(), r.center_y());
}

void drawComicCard(Canvas& c, Rect r, const Comic& comic, bool selected,
                   std::vector<Hit>& hits, int index) {
  c.card(r, selected ? kYellow : kCard, selected, kCyan, true);
  c.image(comic.cover, Rect{r.x + 12, r.y + 12, 100, 133});
  const Color card_text = selected ? kOnAccent : kInk;
  c.text(fitText(c, comic.title, 16, r.w - 140), r.x + 124, r.y + 14, 16,
         card_text);
  c.text(fitText(c, comic.last_ep, 12, r.w - 140), r.x + 124, r.y + 40, 12,
         selected ? kOnAccent : kMuted);
  c.text(fitText(c, comic.tags, 10, r.w - 140), r.x + 124, r.y + 62, 10,
         selected ? kOnAccent : kInk2);
  const int pct = comic.progress;
  c.text("已读 " + std::to_string(pct) + "%", r.x + 124, r.y + 96, 10,
         selected ? kOnAccent : kMuted);
  drawProgress(c, Rect{r.x + 124, r.y + 112, r.w - 140, 6}, pct / 100.0,
               selected ? kCoral : kCyan);
  c.fill(Rect{r.x + 124, r.y + 136, 100, 28}, selected ? kCoral : kInk);
  c.text(selected ? "继续" : "阅读", r.x + 174, r.y + 150, 11,
         selected ? kOnAccent : kCard, HAlign::Center, VAlign::Middle);
  add(hits, r, Action::OpenComic, index);
}

void drawComicCardCompact(Canvas& c, Rect r, const Comic& comic, bool selected,
                           std::vector<Hit>& hits, int index) {
  c.card(r, selected ? kYellow : kCard, selected, kCyan, true);
  c.image(comic.cover, Rect{r.x + 10, r.y + 10, 84, 102});
  const Color text = selected ? kOnAccent : kInk;
  c.text(fitText(c, comic.title, 14, r.w - 120), r.x + 106, r.y + 12, 14, text);
  c.text(fitText(c, comic.last_ep, 10, r.w - 120), r.x + 106, r.y + 38, 10,
         selected ? kOnAccent : kMuted);
  c.text(fitText(c, comic.tags, 10, r.w - 120), r.x + 106, r.y + 60, 10,
         selected ? kOnAccent : kInk2);
  c.text("已读 " + std::to_string(comic.progress) + "%", r.x + 106, r.y + 82,
         10, selected ? kOnAccent : kMuted);
  drawProgress(c, Rect{r.x + 106, r.y + 98, r.w - 118, 6},
               comic.progress / 100.0, selected ? kCoral : kCyan);
  c.fill(Rect{r.x + 106, r.y + 118, 100, 28}, selected ? kCoral : kInk);
  c.text(selected ? "继续" : "阅读", r.x + 156, r.y + 132, 10,
         selected ? kOnAccent : kCard, HAlign::Center, VAlign::Middle);
  add(hits, r, Action::OpenComic, index);
}

void drawLeftStatusAndFooter(Canvas& c) {
  drawStatus(c);
  c.line(40, 944, 728, 944, {226, 229, 239}, 1);
  c.text("MANGANANA", 40, 964, 11, kMuted);
  c.text(MANGANANA_VERSION_TAG, 728, 964, 11, kMuted, HAlign::Right);
}

void drawFooterRight(Canvas& c, const std::string& label,
                     const std::vector<std::pair<std::string, std::string>>& hints) {
  drawFooter(c, label, hints, false);
}

}  // namespace

void drawHome(Canvas& c, const AppState& s, std::vector<Hit>& hits) {
  const auto& all = s.comics;
  const auto& cur = all[std::clamp(s.comic, 0, static_cast<int>(all.size()) - 1)];

  // left: display and reading stats
  pageBg(c, 0);
  brand(c);
  drawStatus(c);
  c.text("继续阅读", 40, 78, 14, kCoral);
  c.card(Rect{40, 96, 688, 263}, kCard, false);
  c.image(cur.cover, Rect{56, 112, 160, 231});
  c.text(fitText(c, cur.title, 28, 456), 232, 128, 28, kInk);
  const int tag_y = 176;
  drawComicTags(c, 232, tag_y, cur.tags);
  c.text(cur.author.empty() ? "未知作者" : cur.author + " / 著", 232, 208, 12, kMuted);
  const std::string live_status = cur.status.empty() ? "连载中" : cur.status;
  c.text(cur.total_ep > 0 ? live_status + " · " + std::to_string(cur.total_ep) + " 话"
                          : live_status,
         232, 232, 12, kInk2);
  c.text(cur.last_ep.empty() ? "更新信息未知" : cur.last_ep, 232, 256, 12, kMuted);
  c.text(cur.read_ep > 0 ? "读到第 " + std::to_string(cur.read_ep) + " 话"
                          : "尚未开始阅读",
         232, 280, 12, kInk2);
  c.text(std::to_string(cur.progress) + "%", 712, 314, 12, kCyan, HAlign::Right);
  c.text("在右侧「热门」继续", 232, 304, 11, kMuted);
  drawProgress(c, Rect{232, 333, 480, 10}, cur.progress / 100.0, kCyan);

  // three compact stats cards
  const std::string values[3] = {
      std::to_string(s.favorites.size()), std::to_string(s.today_updates),
      std::to_string(s.week_reads)};
  const char* labels[3] = {"追更", "今日更新", "本周阅读"};
  const Color cols[3] = {kCyan, kYellow, kCoral};
  for (int i = 0; i < 3; ++i) {
    const int x = 40 + i * 236;
    const Rect r{x, 375, 216, 72};
    c.card(r, kCard, false, cols[i], true);
    c.text(values[i], x + 12, 391, 25, kInk);
    c.text(labels[i], x + 12, 425, 10, kMuted);
  }

  // full-width cache summary
  c.card(Rect{40, 463, 688, 72}, kCard, false);
  const int cache_mb = static_cast<int>(s.cache_bytes / (1024 * 1024));
  const int cap_mb = static_cast<int>(kPageCacheLimit / (1024 * 1024));
  c.text("离线缓存", 56, 486, 16, kInk, HAlign::Left, VAlign::Bottom);
  c.text(std::to_string(s.cache_files) + " 页", 712, 486, 11, kMuted,
         HAlign::Right, VAlign::Bottom);
  c.text(std::to_string(cache_mb) + " MB / " + std::to_string(cap_mb) + " MB",
         56, 496, 11, kMuted);
  drawProgress(c, Rect{56, 516, 656, 8},
               std::min<double>(1.0, static_cast<double>(s.cache_bytes) /
                                         static_cast<double>(kPageCacheLimit)),
               kYellow);

  // recent reading, two rows of four
  c.text("最近阅读", 40, 582, 20, kInk, HAlign::Left, VAlign::Bottom);
  c.text("最近 " + std::to_string(std::min<size_t>(8, s.recent.size())) + " 本",
         440, 582, 12, kMuted, HAlign::Right, VAlign::Bottom);
  for (int i = 0; i < 8; ++i) {
    if (i >= static_cast<int>(s.recent.size())) break;
    const int col = i % 4;
    const int row = i / 4;
    const int x = 40 + col * 104;
    const int y = 602 + row * 168;
    const auto& r = s.recent[i];
    c.image(r.cover, Rect{x, y, 88, 117});
    c.text(fitText(c, r.title, 10, 88), x, y + 123, 10, kInk2);
    drawProgress(c, Rect{x, y + 140, 88, 4}, r.progress / 100.0, kCyan);
  }
  if (s.recent.empty())
    c.text("暂无阅读记录", 40, 640, 12, kMuted);

  // seven-day reading statistics
  std::vector<int> minutes(7, 0);
  for (int i = 0; i < 7; ++i) {
    const std::string key = dateKeyOffset(6 - i);
    auto it = s.reading_minutes.find(key);
    if (it != s.reading_minutes.end()) minutes[i] = it->second;
  }
  const int today_minutes = minutes[6];
  int total_minutes = 0;
  int best_minutes = 0;
  for (int v : minutes) {
    total_minutes += v;
    best_minutes = std::max(best_minutes, v);
  }
  const int avg_minutes = total_minutes / 7;
  const int chart_max = std::max(1, best_minutes);
  int streak = 0;
  for (int i = 0; i < 7 && minutes[6 - i] > 0; ++i) ++streak;

  c.card(Rect{456, 602, 272, 312}, kCard, false);
  c.text("阅读数据", 472, 633, 16, kCoral, HAlign::Left, VAlign::Bottom);
  c.text("最近 7 天", 712, 633, 10, kMuted, HAlign::Right, VAlign::Bottom);
  for (int i = 0; i < 7; ++i) {
    const int x = 472 + i * 36;
    const int base = 772;
    const int h = minutes[i] * 112 / chart_max;
    c.fill(Rect{x, base - 112, 24, 112}, {239, 241, 246});
    if (h > 0) c.fill(Rect{x, base - h, 24, h}, i < 6 ? kCyan : kCoral);
    c.text(weekdayOffset(6 - i), x + 12, base + 4, 9, kMuted, HAlign::Center);
  }
  c.line(472, 790, 712, 790, {226, 229, 239}, 1);
  c.text("今日阅读", 472, 802, 10, kMuted);
  c.text(formatMinutes(today_minutes), 472, 816, 22, kInk);
  c.text("累计 " + std::to_string(s.chapters_read) + " 话", 712, 802, 10,
         kMuted, HAlign::Right);
  c.text("连续 " + std::to_string(streak) + " 天", 712, 828, 10, kCyan,
         HAlign::Right);
  c.line(472, 858, 712, 858, {226, 229, 239}, 1);
  c.text("本周总时长", 546, 882, 9, kMuted, HAlign::Right, VAlign::Bottom);
  c.text("日均阅读", 629, 882, 9, kMuted, HAlign::Right, VAlign::Bottom);
  c.text("最长单日", 712, 882, 9, kMuted, HAlign::Right, VAlign::Bottom);
  c.text(formatMinutes(total_minutes), 546, 898, 15, kInk, HAlign::Right,
         VAlign::Bottom);
  c.text(formatMinutes(avg_minutes), 629, 898, 15, kInk, HAlign::Right,
         VAlign::Bottom);
  c.text(formatMinutes(best_minutes), 712, 898, 15, kInk, HAlign::Right,
         VAlign::Bottom);
  drawLeftStatusAndFooter(c);

  // right: library and interaction
  pageBg(c, kRightOrigin);
  c.text("书库", 40, 36, 30, kInk);
  c.fill(Rect{40, 72, 64, 4}, kCyan);
  drawSourceChip(c, kSourceChipX, 33, kSourceChipW, 36, sources()[s.source].name);
  add(hits, Rect{kSourceChipX, 33, kSourceChipW, 36}, Action::OpenSourceMenu);
  const Rect search_btn{kSearchButtonX, kToolbarY, kIconButton, kIconButton};
  const Rect settings_btn{kSettingsButtonX, kToolbarY, kIconButton, kIconButton};
  iconButton(c, search_btn, true);
  iconButton(c, settings_btn, false);
  add(hits, search_btn, Action::Search);
  add(hits, settings_btn, Action::Settings);

  const char* tabs[3] = {"热门", "更新", "书架"};
  const int tab_x[3] = {40, 144, 236};
  const int tab_w[3] = {92, 80, 80};
  for (int i = 0; i < 3; ++i) {
    c.rect(Rect{tab_x[i], 96, tab_w[i], 38}, i == s.tab ? kYellow : kCard, kInk, 2);
    c.text(tabs[i], tab_x[i] + tab_w[i] / 2, 115, 16,
           i == s.tab ? kOnAccent : kInk, HAlign::Center, VAlign::Middle);
    add(hits, Rect{tab_x[i], 96, tab_w[i], 38},
        i == 0 ? Action::TabHot : (i == 1 ? Action::TabUpdate : Action::TabShelf));
  }
  std::vector<int> visible;
  if (s.tab == 2) {
    for (int i = 0; i < static_cast<int>(all.size()); ++i) {
      if (isFavorite(s.favorites, all[i].id)) visible.push_back(i);
    }
  } else {
    for (int i = 0; i < static_cast<int>(all.size()); ++i) visible.push_back(i);
    if (s.tab == 1) std::reverse(visible.begin(), visible.end());
  }
  const int pages = std::max(1, (static_cast<int>(visible.size()) + 7) / 8);
  const int page = std::clamp(s.home_page, 0, pages - 1);
  c.text(pages > 1 ? "第 " + std::to_string(page + 1) + " / " +
                         std::to_string(pages) + " 页"
                   : std::to_string(visible.size()) + " 本",
         728, 108, 12, kMuted, HAlign::Right);
  std::string section = s.tab == 0 ? "热门榜" : (s.tab == 1 ? "更新" : "书架");
  c.text(section, 40, 164, 20, kInk);
  if (visible.empty() && s.home_tab_loading) {
    c.card(Rect{40, 194, 688, 156}, kCard, false);
    c.text("正在加载书库…", 384, 260, 16, kMuted, HAlign::Center);
    c.text("结果会显示在这里", 384, 292, 11, kMuted, HAlign::Center);
  }
  const int start = page * 8;
  for (int i = start; i < static_cast<int>(visible.size()) && i < start + 8; ++i) {
    const int slot = i - start;
    const int col = slot % 2;
    const int row = slot / 2;
    const Rect r{40 + col * 352, 194 + row * 172, 336, 156};
    drawComicCardCompact(c, r, all[visible[i]], visible[i] == s.home_sel, hits,
                         visible[i]);
  }
  const int nav_y = 876;
  const bool has_prev = page > 0;
  const bool can_load_more =
      s.tab == 0 ? (s.home_hot_more && !s.home_tab_loading)
                 : (s.tab == 1 ? (s.home_update_more && !s.home_tab_loading)
                               : false);
  const bool has_next = page + 1 < pages || can_load_more;
  {
    const Rect prev{40, nav_y, 200, 38};
    c.fill(Rect{prev.x + 2, prev.y + 2, prev.w, prev.h}, kInk);
    c.rect(prev, has_prev ? kCard : kBg, has_prev ? kInk : kMuted, 2);
    c.text("← 上一页", prev.x + prev.w / 2, nav_y + 19, 12,
           has_prev ? kInk : kMuted, HAlign::Center, VAlign::Middle);
    if (has_prev) add(hits, prev, Action::HomePagePrev);
    const Rect next{528, nav_y, 200, 38};
    c.fill(Rect{next.x + 2, next.y + 2, next.w, next.h}, kInk);
    c.rect(next, has_next ? kCard : kBg, has_next ? kInk : kMuted, 2);
    c.text("下一页 →", next.x + next.w / 2, nav_y + 19, 12,
           has_next ? kInk : kMuted, HAlign::Center, VAlign::Middle);
    if (has_next) add(hits, next, Action::HomePageNext);
    c.text(std::to_string(page + 1) + " / " + std::to_string(pages), 384,
           nav_y + 19, 12, kMuted, HAlign::Center, VAlign::Middle);
  }
  drawFooterRight(c, pages > 1 ? std::to_string(page + 1) + " / " +
                                    std::to_string(pages) + " 页"
                              : std::to_string(visible.size()) + " 本",
                  {{"A", "打开"}, {"Y", "搜索"}, {"X", "书源"},
                   {"L/R", "切栏"}, {"Start", "设置"}});
  if (!s.catalog_error.empty()) {
    c.setOrigin(kRightOrigin);
    c.text(fitText(c, "源不可用：" + s.catalog_error, 10, 688), 40, 924, 10,
           kCoral);
    c.setOrigin(0);
  }

  if (s.source_menu_open) {
    c.setOrigin(kRightOrigin);
    add(hits, Rect{0, 0, 768, 1024}, Action::CloseSourceMenu);
    const int mx = kSourceChipX, my = 78, mw = kSourceChipW, row = 42;
    for (int i = 0; i < 4; ++i) {
      const Rect r{mx, my + i * row, mw, row};
      const bool hot = i == s.source_menu_index;
      c.fill(Rect{r.x + 4, r.y + 4, r.w, r.h}, kInk);
      c.rect(r, hot ? kYellow : kCard, kInk, 2);
      c.text(sources()[i].name, r.x + 16, r.y + r.h / 2, 12,
             hot ? kOnAccent : kInk, HAlign::Left, VAlign::Middle);
      if (i == s.source) c.text("✓", r.x + r.w - 26, r.y + r.h / 2, 12,
                                hot ? kOnAccent : kMint, HAlign::Center,
                                VAlign::Middle);
      add(hits, r, Action::SourceOption, i);
    }
  }

  if (s.catalog_loading) {
    c.setOrigin(0);
    c.fill(Rect{0, 0, 1536, 1024}, {21, 19, 28, 220});
    drawLoadingText(c, 384, 500, "正在获取源数据", "正在拉取列表与封面，请稍候",
                    s.clock, kCyan, Color{255, 255, 255},
                    Color{190, 182, 200});
    hits.clear();
  }
}

void drawDetail(Canvas& c, const AppState& s, std::vector<Hit>& hits) {
  const auto& all = s.comics;
  const Comic& cur = s.has_detail
      ? s.detail_comic
      : all[std::clamp(s.comic, 0, static_cast<int>(all.size()) - 1)];

  pageBg(c, 0);
  c.text("详情", 40, 36, 24, kInk);
  c.fill(Rect{40, 72, 64, 4}, kCoral);
  drawStatus(c);
  c.image(cur.cover, Rect{40, 96, 240, 320});
  c.text(fitText(c, cur.title, 30, 456), 304, 112, 30, kInk);
  drawComicTags(c, 304, 158, cur.tags);
  c.text(cur.author.empty() ? "未知作者" : cur.author + " / 著", 304, 194, 12, kMuted);
  const std::string live_status = cur.status.empty() ? "连载中" : cur.status;
  c.text(cur.total_ep > 0 ? live_status + " · " + std::to_string(cur.total_ep) + " 话"
                          : live_status,
         304, 216, 12, kInk2);
  const std::string stats[3] = {
      std::to_string(cur.total_ep), std::to_string(cur.read_ep),
      std::to_string(cur.progress) + "%"};
  const char* stat_l[3] = {"总话数", "已读", "进度"};
  const Color stat_c[3] = {kCyan, kYellow, kCoral};
  for (int i = 0; i < 3; ++i) {
    const int x = 304 + i * 146;
    c.card(Rect{x, 278, 132, 58}, kCard, false, stat_c[i], true);
    c.text(stats[i], x + 10, 292, 20, kInk);
    c.text(stat_l[i], x + 10, 316, 11, kMuted);
  }
  c.text("简介", 40, 456, 14, kCoral);
  c.text(fitText(c, cur.summary.empty() ? "来源暂未提供简介，打开详情可查看章节。"
                                        : cur.summary,
                 13, 688),
         40, 482, 13, kInk2);
  c.text("章节 / 继续阅读 / 收藏都在右侧", 40, 600, 11, kMuted);
  c.text("阅读进度", 40, 690, 12, kMuted);
  c.text(cur.read_ep > 0 ? "第 " + std::to_string(cur.read_ep) + " 话 · " +
                               std::to_string(cur.progress) + "%"
                         : "尚未开始 · " + std::to_string(cur.progress) + "%",
         728, 690, 12, kCoral, HAlign::Right);
  drawProgress(c, Rect{40, 712, 688, 10}, cur.progress / 100.0, kCoral);
  c.text("源：" + sources()[s.source].name, 40, 740, 11, kMuted);
  c.card(Rect{40, 800, 688, 100}, kCard, false, kCyan, true);
  c.text("本周阅读", 56, 820, 14, kInk);
  c.text(std::to_string(s.week_reads) + " 话", 56, 846, 28, kInk);
  drawLeftStatusAndFooter(c);
  pageBg(c, kRightOrigin);
  if (s.detail_loading) {
    drawBackTitle(c, "目录", kCoral, "加载中");
    add(hits, Rect{40, 32, 84, 34}, Action::Back);
    c.setOrigin(kRightOrigin);
    c.fill(Rect{0, 0, 768, 1024}, {21, 19, 28, 210});
    drawLoadingText(c, 384, 500, "正在加载目录", "正在获取章节信息，按 B 返回",
                    s.clock, kCyan, Color{255, 255, 255},
                    Color{190, 182, 200});
    drawFooterRight(c, "目录", {{"B", "停止加载/返回"}});
    return;
  }
  const auto& display_chapters = cur.chapters;
  const int total_chapters = static_cast<int>(display_chapters.size());
  std::vector<int> chapter_order(total_chapters);
  for (int i = 0; i < total_chapters; ++i) chapter_order[i] = i;
  if (s.chapter_desc) std::reverse(chapter_order.begin(), chapter_order.end());
  const int chapter_pages = std::max(1, (total_chapters + 8) / 9);
  const int chapter_page = std::clamp(s.chapter_page, 0, chapter_pages - 1);
  const int chapter_start = chapter_page * 9;
  drawBackTitle(c, "目录", kCoral,
                "共 " + std::to_string(total_chapters) + " 话");
  add(hits, Rect{40, 32, 84, 34}, Action::Back);
  {
    const int ci = std::clamp(s.chapter, 0,
                               std::max(0, static_cast<int>(cur.chapters.size()) - 1));
    const std::string chapter_label =
        s.chapter < 0 || cur.chapters.empty()
            ? "选择章节"
            : "继续阅读 · " + cur.chapters[ci].title;
    drawButton(c, Rect{40, 96, 300, 44}, chapter_label, kInk, kCard, true,
               true);
  }
  add(hits, Rect{40, 96, 300, 44}, Action::Continue);
  c.rect(Rect{356, 96, 160, 44}, kCard, kInk, 2);
  c.text(isFavorite(s.favorites, cur.id) ? "已收藏 ★" : "收藏", 436, 118, 12, kInk2,
         HAlign::Center, VAlign::Middle);
  add(hits, Rect{356, 96, 160, 44}, Action::Favorite);
  c.rect(Rect{532, 96, 196, 44}, kCard, kInk, 2);
  c.text(s.chapter_desc ? "排序：从新到旧" : "排序：从旧到新", 630, 118, 11,
         kInk, HAlign::Center, VAlign::Middle);
  add(hits, Rect{532, 96, 196, 44}, Action::ChapterSort);

  c.card(Rect{40, 156, 688, 50}, kCard, false);
  const int total_eps = std::max(1, cur.total_ep);
  c.text("已读 " + std::to_string(cur.read_ep) + " / " + std::to_string(total_eps),
         56, 170, 13, kInk);
  c.text(std::to_string(cur.progress) + "%", 712, 170, 12, kCoral, HAlign::Right);
  drawProgress(c, Rect{56, 188, 656, 8}, cur.progress / 100.0, kCoral);
  const auto& chs = display_chapters;
  const int visible_count = std::min(9, total_chapters - chapter_start);
  const int row_h = 52;
  const int step = 56;
  const int box = 40;
  for (int i = 0; i < visible_count; ++i) {
    const int actual = chapter_order[chapter_start + i];
    const int y = 222 + i * step;
    const bool cur_ch = s.chapter >= 0 && actual == s.chapter;
    c.card(Rect{40, y, 688, row_h}, cur_ch ? kYellow : kCard, cur_ch);
    c.rect(Rect{52, y + (row_h - box) / 2, box, box},
           cur_ch ? kCoral : Color{235, 226, 214}, kInk, 2);
    const Color row_text = cur_ch ? kOnAccent : kInk;
    c.text(chs[actual].number, 52 + box / 2, y + row_h / 2, 12, row_text,
           HAlign::Center, VAlign::Middle);
    c.text(chs[actual].title, 52 + box + 16, y + 12, 13, row_text);
    if (!chs[actual].sub.empty())
      c.text(chs[actual].sub, 52 + box + 16, y + 30, 10,
             cur_ch ? kOnAccent : kMuted);
    if (chs[actual].read)
      c.text("✓ 已读", 704, y + row_h / 2, 11,
             cur_ch ? kOnAccent : kMint, HAlign::Right, VAlign::Middle);
    add(hits, Rect{40, y, 688, row_h}, Action::Chapter, actual);
  }
  if (total_chapters > 9) {
    c.card(Rect{40, 812, 688, 96}, kCard, false, kYellow, true);
    c.text("章节分页", 56, 830, 14, kInk);
    c.text("第 " + std::to_string(chapter_page + 1) + " / " +
               std::to_string(chapter_pages) + " 页",
           56, 858, 17, kInk);
    c.text("共 " + std::to_string(total_chapters) + " 话", 56, 884, 11, kMuted);
    c.rect(Rect{528, 842, 76, 36}, kCard, kInk, 2);
    c.text("‹ 上页", 566, 860, 11, kInk, HAlign::Center, VAlign::Middle);
    c.rect(Rect{616, 842, 76, 36}, kCard, kInk, 2);
    c.text("下页 ›", 654, 860, 11, kInk, HAlign::Center, VAlign::Middle);
    add(hits, Rect{528, 842, 76, 36}, Action::ChapterPagePrev);
    add(hits, Rect{616, 842, 76, 36}, Action::ChapterPageNext);
  } else {
    c.card(Rect{40, 812, 688, 96}, kCard, false, kYellow, true);
    c.text("本话信息", 56, 830, 14, kInk);
    c.text(s.chapter < 0 || chs.empty()
               ? "未选择章节"
               : chs[std::clamp(s.chapter, 0,
                                static_cast<int>(chs.size()) - 1)].title,
           56, 858, 17, kInk);
    c.text("章节信息来自当前书源", 56, 884, 11, kMuted);
  }
  drawFooterRight(c, std::to_string(display_chapters.size()) + " / " +
                          std::to_string(display_chapters.size()) + " 话",
                  {{"A", "阅读"}, {"B", "返回"}});
  add(hits, Rect{40, 32, 84, 34}, Action::Back);
}

void drawSearch(Canvas& c, const AppState& s, std::vector<Hit>& hits) {
  const auto& all = s.comics;
  const bool live_results = !s.search_results.empty() || s.search_loading;
  const auto fixture_matches = searchIndices(s.comics, s.query);
  const auto& pool = live_results ? s.search_results : all;
  const int total = live_results ? static_cast<int>(s.search_results.size())
                                 : static_cast<int>(fixture_matches.size());
  const Comic* current = nullptr;
  if (live_results && s.search == SearchMode::Results && s.search_sel >= 0 &&
      s.search_sel < static_cast<int>(s.search_results.size()))
    current = &s.search_results[s.search_sel];

  pageBg(c, 0);
  c.text("搜索预览", 40, 36, 24, kInk);
  c.fill(Rect{40, 72, 64, 4}, kCyan);
  drawStatus(c);
  if (s.search_loading) {
    // Dimming overlay and loader are drawn from drawSearch() after both pages.
  } else if (!s.search_error.empty()) {
    emptyBox(c, 336, 150, 96);
    c.text("搜索失败", 384, 320, 24, kCoral);
    c.text(fitText(c, s.search_error, 11, 600), 384, 356, 11, kMuted,
           HAlign::Center);
    c.text("换一个书源，或按 B 返回", 384, 392, 11, kMuted, HAlign::Center);
  } else if (s.search == SearchMode::Input) {
    emptyBox(c, 336, 150, 96);
    c.text("输入关键词开始搜索", 384, 320, 24, kInk, HAlign::Center);
    c.text("支持中文、拼音、英文", 384, 356, 12, kMuted, HAlign::Center);
    c.text("结果会显示在右侧列表", 384, 392, 11, kMuted, HAlign::Center);
  } else if (s.search == SearchMode::Results && total > 0 && !current) {
    emptyBox(c, 336, 150, 96);
    c.text("请选择搜索结果", 384, 320, 24, kInk, HAlign::Center);
    c.text("点击右侧结果，或按 A 选择", 384, 356, 12, kMuted, HAlign::Center);
    c.text("滚动列表不会自动选中项目", 384, 392, 11, kMuted, HAlign::Center);
  } else if (s.search == SearchMode::Empty || total == 0 || !current) {
    emptyBox(c, 336, 150, 96);
    c.text("没有找到结果", 384, 320, 24, kInk, HAlign::Center);
    c.text("换个关键词，或试试更短的词", 384, 356, 12, kMuted, HAlign::Center);
    c.text("右侧可以直接修改输入", 384, 392, 11, kMuted, HAlign::Center);
  } else {
    c.image(current->cover, Rect{40, 96, 240, 320});
    c.text(fitText(c, current->title, 30, 456), 304, 112, 30, kInk);
    drawComicTags(c, 304, 158, current->tags, 2);
    c.text(current->author.empty() ? "未知作者" : current->author + " / 著",
           304, 194, 12, kMuted);
    c.text(current->last_ep, 304, 216, 12, kInk2);
    c.text("来源：" + sources()[s.source].name + " · 共 " +
               std::to_string(total) + " 个结果",
           304, 238, 11, kMuted);
    c.text("简介", 40, 456, 14, kCoral);
    c.text(current->summary.empty()
               ? "来源暂未提供简介，打开详情可查看章节。"
               : fitText(c, current->summary, 13, 688),
           40, 482, 13, kInk2);
    c.text("当前预览第 " + std::to_string(s.search_sel + 1) + " 个结果",
           40, 690, 11, kMuted);
  }
  c.text("输入和结果列表都在右侧", 40, 660, 11, kMuted);
  drawLeftStatusAndFooter(c);

  pageBg(c, kRightOrigin);
  drawBackTitle(c, "搜索", kCyan,
                s.search == SearchMode::Input ? "输入中"
                : (s.search_loading ? "搜索中"
                   : (total == 0 ? "0 条" : "共 " + std::to_string(total) + " 条")));
  add(hits, Rect{40, 32, 84, 34}, Action::Back);

  // The scope/hot/field row stays fixed in every state. Only the lower region
  // slides; this is the core of the search transition.
  c.card(Rect{40, 96, 688, 52}, kCard, false);
  c.text("书源", 56, 122, 14, kInk, HAlign::Left, VAlign::Middle);
  drawSourceChip(c, 464, 104, 248, 36, sources()[s.source].name);
  add(hits, Rect{464, 104, 248, 36}, Action::OpenSourceMenu);
  c.text("热门搜索", 40, 168, 14, kInk);
  int hx = 40;
  for (int i = 0; i < static_cast<int>(all.size()) && i < 4; ++i) {
    const std::string h = fitText(c, all[i].title, 12, 128);
    if (h.empty()) continue;
    const int w = c.textWidth(h, 12) + 20;
    c.rect(Rect{hx, 192, w, 30}, kCard, kInk, 2);
    c.text(h, hx + w / 2, 207, 12, kInk2, HAlign::Center, VAlign::Middle);
    add(hits, Rect{hx, 192, w, 30}, Action::Candidate, 0, h);
    hx += w + 8;
  }
  c.card(Rect{40, 248, 688, 48}, kCard, false);
  magnifier(c, 52, 258);
  const std::string shown_query = s.query + s.ime_buffer;
  if (shown_query.empty())
    c.text("输入漫画名 / 作者", 84, 272, 18, kMuted, HAlign::Left,
           VAlign::Middle);
  else
    c.text(fitText(c, shown_query, 18, 600), 84, 272, 18, kInk,
           HAlign::Left, VAlign::Middle);
  if (s.search == SearchMode::Input && s.search_anim >= 0.999f) {
    const int caret_x = 84 + c.textWidth(fitText(c, shown_query, 18, 600), 18) + 2;
    c.fill(Rect{caret_x, 262, 2, 20}, kCoral);
  }
  c.text("×", 712, 272, 18, kMuted, HAlign::Right, VAlign::Middle);
  add(hits, Rect{40, 248, 688, 48}, Action::SearchField);
  auto addIf = [&](std::vector<Hit>* h, Rect r, Action a, int arg = 0,
                   const std::string& text = {}) {
    if (h) h->push_back(Hit{r, a, arg, text});
  };

  auto drawCandidateRow = [&](const std::string& buffer,
                              const std::vector<std::string>& candidates,
                              int page, std::vector<Hit>* h) {
    if (buffer.empty()) return;
    const int slot = 166;
    const int gap = 8;
    const int start = page * 4;
    const int pages = (static_cast<int>(candidates.size()) + 3) / 4;
    if (pages > 1) {
      c.text("候选 " + std::to_string(page + 1) + " / " + std::to_string(pages),
             40, 501, 9, kMuted);
      c.text("‹", 640, 501, 13, kInk);
      c.text("›", 716, 501, 13, kInk);
      addIf(h, Rect{628, 490, 36, 28}, Action::ImePagePrev);
      addIf(h, Rect{704, 490, 36, 28}, Action::ImePageNext);
    }
    for (int i = 0; i < 4 && start + i < static_cast<int>(candidates.size()); ++i) {
      const int x = 40 + i * (slot + gap);
      const bool first = i == 0;
      const std::string label = fitText(c, candidates[start + i], 16, slot - 20);
      c.rect(Rect{x, 520, slot, 44}, first ? kCoral : kCard,
             first ? kCoral : kInk, 2);
      c.text(label, x + slot / 2, 542, 16, first ? kCard : kInk,
             HAlign::Center, VAlign::Middle);
      addIf(h, Rect{x, 520, slot, 44}, Action::ImeCandidate, 0,
            candidates[start + i]);
    }
    if (candidates.empty())
      c.text("暂无候选，按搜索使用拼音", 40, 540, 14, kMuted);
  };

  auto drawInputLower = [&](const AppState& st, std::vector<Hit>* h) {
    (void)st;
    if (!s.search_history.empty()) {
      c.text("历史", 40, 319, 9, kMuted, HAlign::Left, VAlign::Middle);
      int hx = 82;
      for (int i = 0; i < static_cast<int>(s.search_history.size()) && i < 4; ++i) {
        const std::string label = fitText(c, s.search_history[i], 10, 110);
        const int w = c.textWidth(label, 10) + 18;
        if (hx + w > 728) break;
        c.rect(Rect{hx, 306, w, 26}, kCard, kInk, 2);
        c.text(label, hx + w / 2, 319, 10, kInk2, HAlign::Center,
               VAlign::Middle);
        addIf(h, Rect{hx, 306, w, 26}, Action::Candidate, 0,
              s.search_history[i]);
        hx += w + 8;
      }
    }
    c.text("输入漫画名 / 作者 / 拼音", 40, 352, 14, kMuted);
    c.text("支持中文、拼音、英文", 40, 378, 11, kMuted);
    drawCandidateRow(s.ime_buffer, s.ime_candidates, s.ime_candidate_page, h);
    if (s.ime_buffer.empty())
      c.text("输入关键词后点下方「搜索」", 40, 540, 14, kMuted);
    const char* rows[3][10] = {
        {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
        {"a", "s", "d", "f", "g", "h", "j", "k", "l", ""},
        {"大写", "z", "x", "c", "v", "b", "n", "m", "退格", ""}};
    const char* num_rows[3][10] = {
        {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
        {"-", "_", "=", "+", ".", ",", "/", "\\", ":", ";"},
        {"退格", "!", "?", "@", "#", "%", "&", "*", "(", ")"}};
    for (int ri = 0; ri < 3; ++ri) {
      const int y = 588 + ri * 84;
      int x = (ri == 1 && !s.keyboard_numeric ? 76 : 40);
      for (int ci = 0; ci < 10; ++ci) {
        std::string label = s.keyboard_numeric ? num_rows[ri][ci] : rows[ri][ci];
        if (label.empty()) continue;
        if (!s.keyboard_numeric && s.keyboard_upper && label.size() == 1)
          label[0] = static_cast<char>(std::toupper(
              static_cast<unsigned char>(label[0])));
        if (!s.keyboard_numeric && label == "大写" && s.keyboard_upper)
          label = "小写";
        const int w = (label == "大写" || label == "小写" || label == "退格") ? 84 : 65;
        const bool pressed = s.pressed_key == label;
        c.fill(Rect{x + 2, y + 2, w, 76}, kInk);
        c.rect(Rect{x, y, w, 76}, pressed ? kCoral : kCard, kInk, 2);
        c.text(label, x + w / 2, y + 38, (label.size() > 1 ? 11 : 16),
               pressed ? kCard : kInk, HAlign::Center, VAlign::Middle);
        if (label == "退格")
          addIf(h, Rect{x, y, w, 76}, Action::SearchKey, 8, label);
        else if (label == "大写" || label == "小写")
          addIf(h, Rect{x, y, w, 76}, Action::SearchShift, 0, label);
        else
          addIf(h, Rect{x, y, w, 76}, Action::SearchKey, label[0], label);
        x += w + 4;
      }
    }
    const int by = 840;
    auto lastKey = [&](Rect r, const std::string& label, Color fill, Color fg,
                       int size) {
      const bool pressed = s.pressed_key == label;
      c.fill(Rect{r.x + 2, r.y + 2, r.w, r.h}, kInk);
      c.rect(r, pressed ? kCoral : fill, kInk, 2);
      c.text(label, r.x + r.w / 2, r.y + r.h / 2, size, pressed ? kCard : fg,
             HAlign::Center, VAlign::Middle);
    };
    lastKey(Rect{40, by, 96, 76},
            s.keyboard_numeric ? "abc" : "123", kCard, kInk, 16);
    addIf(h, Rect{40, by, 96, 76}, Action::SearchNumeric, 0,
          s.keyboard_numeric ? "abc" : "123");
    lastKey(Rect{144, by, 96, 76}, "中/英",
            s.ime_english ? kCyan : kCard,
            s.ime_english ? kCard : kInk, 12);
    addIf(h, Rect{144, by, 96, 76}, Action::ImeToggleLanguage, 0, "中/英");
    lastKey(Rect{248, by, 300, 76}, "空格", kCard, kInk, 16);
    addIf(h, Rect{248, by, 300, 76}, Action::SearchKey, ' ', "空格");
    lastKey(Rect{556, by, 172, 76}, "搜索", kCoral, kCard, 16);
    addIf(h, Rect{556, by, 172, 76}, Action::SearchSubmit, 0, "搜索");
  };

  auto drawResultsLower = [&](const AppState& st, std::vector<Hit>* h) {
    (void)st;
    if (s.search_loading) {
      c.text("正在搜索…", 40, 380, 20, kMuted);
      c.text("键盘/候选词已收起", 40, 414, 12, kMuted);
      return;
    }
    if (!s.search_results.empty()) {
      const int total_results = static_cast<int>(s.search_results.size());
      const int max_px = std::max(0, (total_results - 8) * 72);
      const int scroll_px = std::clamp(s.search_scroll_px, 0, max_px);
      const int first = scroll_px / 72;
      const int offset = scroll_px % 72;
      c.pushClip(Rect{40, 306, 688, 590});
      for (int i = first; i < total_results && i < first + 9; ++i) {
        const int y = 316 + (i - first) * 72 - offset;
        const auto& item = s.search_results[i];
        const bool sel = i == s.search_sel;
        c.card(Rect{40, y, 688, 64}, sel ? kYellow : kCard, sel);
        c.image(item.cover, Rect{52, y + 5, 40, 53});
        c.text(fitText(c, item.title, 14, 600), 104, y + 10, 14,
               sel ? kOnAccent : kInk);
        c.text(fitText(c, item.tags.empty() ? sources()[s.source].name : item.tags,
                       10, 600),
               104, y + 30, 10, sel ? kOnAccent : kMuted);
        c.text(fitText(c, item.last_ep.empty() ? "搜索来源" : item.last_ep, 10, 600),
               104, y + 46, 10, sel ? kOnAccent : kInk2);
        if (y >= 300 && y + 64 <= 900)
          addIf(h, Rect{40, y, 688, 64}, Action::Result, i);
      }
      c.popClip();
      if (total_results > 8) {
        const int track_h = 568;
        const int thumb_h = std::max(32, track_h * 8 / total_results);
        const int thumb_y = 316 + (track_h - thumb_h) * scroll_px / max_px;
        c.fill(Rect{734, 316, 4, track_h}, {226, 229, 239});
        c.fill(Rect{734, thumb_y, 4, thumb_h}, kCyan);
      }
      c.text("共 " + std::to_string(total_results) + " 个结果" +
                 (s.search_loading_more ? " · 加载更多…" : ""),
             40, 902, 12, kInk);
      c.text(s.search_has_more ? "下滑加载更多 · 点搜索框继续输入"
                               : "已到末尾 · 点搜索框继续输入",
             728, 902, 10, kMuted, HAlign::Right);
      return;
    }
    for (int i = 0; i < static_cast<int>(fixture_matches.size()) && i < 6; ++i) {
      const int idx = fixture_matches[i];
      const int y = 316 + i * 72;
      const auto& item = all[idx];
      const bool sel = idx == s.comic;
      c.card(Rect{40, y, 688, 64}, sel ? kYellow : kCard, sel);
      c.image(item.cover, Rect{52, y + 5, 40, 53});
      c.text(fitText(c, item.title, 14, 600), 104, y + 10, 14, kInk);
      c.text(fitText(c, item.tags, 10, 600), 104, y + 30, 10, kMuted);
      c.text(fitText(c, item.last_ep, 10, 600), 104, y + 46, 10, kInk2);
      addIf(h, Rect{40, y, 688, 64}, Action::Result, idx);
    }
    c.text("共 " + std::to_string(fixture_matches.size()) + " 个结果", 40,
           902, 12, kInk);
    c.text("滑动选择 · 点搜索框继续输入", 728, 902, 10, kMuted, HAlign::Right);
  };

  auto drawEmptyLower = [&](const AppState& st, std::vector<Hit>* h) {
    (void)h;
    c.card(Rect{40, 330, 688, 230}, kCard, false);
    emptyBox(c, 80, 360, 64);
    c.text("没有找到「" + st.query + "」", 56, 450, 20, kInk);
    c.text("试试更短的关键词，或换一个字", 56, 482, 12, kMuted);
    c.text("也可以点上方搜索框重新输入", 56, 510, 11, kMuted);
    c.text("0 条结果", 40, 902, 12, kInk);
  };

  auto drawLower = [&](SearchMode m, std::vector<Hit>* h) {
    if (m == SearchMode::Input) drawInputLower(s, h);
    else if (m == SearchMode::Results) drawResultsLower(s, h);
    else drawEmptyLower(s, h);
  };

  const bool animating = s.search_anim < 0.999f;
  if (!animating) {
    drawLower(s.search, &hits);
  } else {
    const float t = std::clamp(s.search_anim, 0.0f, 1.0f);
    const float e = 1.0f - std::pow(1.0f - t, 3.0f);
    const float H = 1024.0f;
    const bool to_input = s.search == SearchMode::Input;
    const int dy_prev = static_cast<int>((to_input ? -e : e) * H);
    const int dy_curr = static_cast<int>((to_input ? (1.0f - e) : -(1.0f - e)) * H);

    c.setOriginY(0);
    c.pushClip(Rect{0, 300, 768, 644});
    c.setOriginY(dy_prev);
    drawLower(s.search_from, nullptr);
    if (s.search_from == SearchMode::Input && s.search_ime_anim_valid) {
      c.setOriginY(dy_prev);
      drawCandidateRow(s.search_ime_anim_buffer, s.search_ime_anim_candidates,
                       s.search_ime_anim_page, nullptr);
    }
    c.setOriginY(dy_curr);
    drawLower(s.search, nullptr);
    c.setOriginY(0);
    c.popClip();
  }

  if (s.search == SearchMode::Input) {
    auto hints = std::vector<std::pair<std::string, std::string>>{
        {"A", "选字/上屏"}, {"B", "退格"}};
    if (s.ime_candidates.size() > 4)
      hints.push_back({"L/R", "候选翻页"});
    drawFooterRight(c, "输入中", hints);
  } else if (s.search == SearchMode::Results) {
    drawFooterRight(c, s.search_loading ? "搜索中"
                                        : "共 " + std::to_string(total) + " 个结果",
                    {{"A", s.search_sel < 0 ? "选择" : "打开"}, {"B", "返回"}});
  } else {
    drawFooterRight(c, "0 个结果", {{"A", "重输"}, {"B", "返回"}});
  }

  if (s.source_menu_open) {
    c.setOrigin(kRightOrigin);
    add(hits, Rect{0, 0, 768, 1024}, Action::CloseSourceMenu);
    const int mx = 464, my = 148, mw = 248, row = 42;
    for (int i = 0; i < 4; ++i) {
      const Rect r{mx, my + i * row, mw, row};
      const bool hot = i == s.source_menu_index;
      c.fill(Rect{r.x + 4, r.y + 4, r.w, r.h}, kInk);
      c.rect(r, hot ? kYellow : kCard, kInk, 2);
      c.text(sources()[i].name, r.x + 16, r.y + r.h / 2, 12,
             hot ? kOnAccent : kInk, HAlign::Left, VAlign::Middle);
      if (i == s.source)
        c.text("✓", r.x + r.w - 26, r.y + r.h / 2, 12,
               hot ? kOnAccent : kMint, HAlign::Center, VAlign::Middle);
      add(hits, r, Action::SourceOption, i);
    }
  }

  if (s.search_loading) {
    c.setOrigin(0);
    c.fill(Rect{0, 0, 1536, 1024}, {21, 19, 28, 220});
    drawLoadingText(c, 1152, 500, "正在搜索", "正在请求在线结果", s.clock,
                    kCyan, Color{255, 255, 255}, {190, 182, 200});
    hits.clear();
  }
}

Rect fitPageRect(int iw, int ih, int pw, int ph, int fit) {
  if (iw <= 0 || ih <= 0) return Rect{0, 0, pw, ph};
  float scale = 1.0f;
  if (fit == 0) scale = std::min(static_cast<float>(pw) / iw,
                                 static_cast<float>(ph) / ih);
  else if (fit == 1) scale = std::max(static_cast<float>(pw) / iw,
                                      static_cast<float>(ph) / ih);
  else scale = static_cast<float>(pw) / iw;
  const int w = std::max(1, static_cast<int>(iw * scale));
  const int h = std::max(1, static_cast<int>(ih * scale));
  return Rect{(pw - w) / 2, (ph - h) / 2, w, h};
}

void drawSettings(Canvas& c, const AppState& s, std::vector<Hit>& hits) {
  pageBg(c, 0);
  c.text("设置预览", 40, 36, 24, kInk);
  c.fill(Rect{40, 68, 64, 4}, kCyan);
  drawStatus(c);
  c.card(Rect{40, 96, 688, 324}, {23, 21, 28}, false);
  c.image("assets/pages/beio3.png", Rect{56, 108, 210, 302});
  c.image("assets/pages/beio4.png", Rect{282, 108, 210, 302});
  c.text("当前主题", 516, 116, 11, {160, 152, 174});
  const char* theme_names[4] = {"冷白", "暗夜", "糖果", "高对比"};
  c.text(theme_names[std::clamp(s.theme, 0, 3)], 516, 140, 22, kCard);
  const char* anims[4] = {"滑动", "淡入", "折页", "关闭"};
  const char* fits[3] = {"适合页面", "铺满", "适合宽度"};
  c.text(std::string(anims[s.animation]) + "翻页", 516, 190, 12,
         {190, 182, 200});
  c.text("当前设置", 40, 456, 12, kCoral);
  c.text(std::string(theme_names[std::clamp(s.theme, 0, 3)]) + " · 右 → 左",
         40, 488, 24, kInk);
  c.text(std::string("翻页动画  ") + anims[s.animation], 40, 528, 14, kInk2);
  c.text(std::string("缩放模式  ") + fits[std::clamp(s.fit, 0, 2)], 40, 552,
         14, kInk2);
  c.text("所有可交互设置都在右侧", 40, 576, 11, kMuted);
  drawLeftStatusAndFooter(c);

  pageBg(c, kRightOrigin);
  drawBackTitle(c, "设置", kCyan);
  add(hits, Rect{40, 32, 84, 34}, Action::Back);

  drawGroupHead(c, 96, "外观");
  for (int i = 0; i < 4; ++i) {
    const int x = 40 + i * 176;
    const auto p = themePalette(i);
    const bool selected = i == s.theme;
    c.fill(Rect{x + 3, 119, 160, 64}, kInk);
    c.rect(Rect{x, 116, 160, 64}, p.card, selected ? kCoral : p.ink,
           selected ? 3 : 2);
    c.fill(Rect{x + 10, 126, 18, 18}, p.coral);
    c.fill(Rect{x + 34, 126, 18, 18}, p.cyan);
    c.fill(Rect{x + 58, 126, 18, 18}, p.yellow);
    c.text(theme_names[i], x + 10, 154, 12, p.ink);
    if (selected) c.text("✓", x + 140, 154, 12, kCoral, HAlign::Center,
                         VAlign::Middle);
    add(hits, Rect{x, 116, 160, 64}, Action::Theme, i);
  }
  c.line(40, 198, 728, 198, {226, 229, 239}, 1);

  drawGroupHead(c, 220, "阅读");
  c.text("翻页动画", 40, 268, 14, kInk, HAlign::Left, VAlign::Middle);
  drawSegmented(c, 438, 252, {"滑动", "淡入", "折页", "关闭"}, s.animation,
                68, 30, 6, 10);
  for (int j = 0; j < 4; ++j)
    add(hits, Rect{438 + j * 74, 252, 68, 30}, Action::SettingOption, 20 + j);
  c.text("缩放模式", 40, 322, 14, kInk, HAlign::Left, VAlign::Middle);
  drawSegmented(c, 436, 306, {"适合页面", "铺满", "适合宽度"}, s.fit,
                92, 30, 6, 10);
  for (int j = 0; j < 3; ++j)
    add(hits, Rect{436 + j * 98, 306, 92, 30}, Action::SettingOption, 10 + j);
  c.line(40, 354, 728, 354, {226, 229, 239}, 1);

  auto stepper = [&](int y, const std::string& label, const std::string& value,
                      Action minus, Action plus) {
    c.text(label, 40, y, 14, kInk, HAlign::Left, VAlign::Middle);
    const Rect minus_r{560, y - 20, 48, 40};
    const Rect plus_r{680, y - 20, 48, 40};
    c.fill(Rect{minus_r.x + 2, minus_r.y + 2, minus_r.w, minus_r.h}, kInk);
    c.rect(minus_r, kCard, kInk, 2);
    c.text("−", minus_r.x + minus_r.w / 2, y, 20, kInk, HAlign::Center,
           VAlign::Middle);
    add(hits, minus_r, minus);
    c.fill(Rect{plus_r.x + 2, plus_r.y + 2, plus_r.w, plus_r.h}, kInk);
    c.rect(plus_r, kCard, kInk, 2);
    c.text("+", plus_r.x + plus_r.w / 2, y, 20, kInk, HAlign::Center,
           VAlign::Middle);
    add(hits, plus_r, plus);
    c.text(value, 644, y, 13, kInk, HAlign::Center, VAlign::Middle);
  };

  drawGroupHead(c, 384, "显示与预读");
  stepper(430, "亮度", std::to_string(s.brightness) + "%",
          Action::BrightnessMinus, Action::BrightnessPlus);
  stepper(490, "预读章节", std::to_string(s.prefetch) + " 章",
          Action::PrefetchMinus, Action::PrefetchPlus);
  c.line(40, 530, 728, 530, {226, 229, 239}, 1);

  drawGroupHead(c, 560, "内容");
  c.text("漫画源", 40, 606, 14, kInk, HAlign::Left, VAlign::Middle);
  c.text(sources()[s.source].name, 728, 606, 12, kMuted, HAlign::Right,
         VAlign::Middle);
  c.line(40, 636, 728, 636, {226, 229, 239}, 1);
  c.text("缓存", 40, 666, 14, kInk, HAlign::Left, VAlign::Middle);
  const int settings_mb = static_cast<int>(s.cache_bytes / (1024 * 1024));
  const int settings_cap = static_cast<int>(kPageCacheLimit / (1024 * 1024));
  c.text(std::to_string(s.cache_files) + " 页 · " +
             std::to_string(settings_mb) + " MB / " + std::to_string(settings_cap) +
             " MB",
         728, 666, 11, kMuted, HAlign::Right, VAlign::Middle);
  c.text("点按清除", 728, 686, 9, kCoral, HAlign::Right, VAlign::Middle);
  add(hits, Rect{40, 646, 688, 48}, Action::ClearCache);
  c.line(40, 696, 728, 696, {226, 229, 239}, 1);

  drawGroupHead(c, 726, "关于");
  c.text("版本", 40, 770, 14, kInk, HAlign::Left, VAlign::Middle);
  c.text(MANGANANA_VERSION, 728, 770, 12, kMuted, HAlign::Right, VAlign::Middle);
  c.line(40, 800, 728, 800, {226, 229, 239}, 1);
  c.text("字体", 40, 820, 14, kInk, HAlign::Left, VAlign::Middle);
  c.text("Zpix", 728, 820, 12, kMuted, HAlign::Right, VAlign::Middle);
  c.line(40, 850, 728, 850, {226, 229, 239}, 1);

  c.rect(Rect{40, 880, 260, 48}, kCard, kInk, 2);
  c.text("恢复默认设置", 170, 904, 12, kCoral, HAlign::Center, VAlign::Middle);
  add(hits, Rect{40, 880, 260, 48}, Action::Reset);
  if (!s.cache_toast.empty())
    c.text(fitText(c, s.cache_toast, 10, 680), 40, 946, 10, kCoral);
  drawFooterRight(c, "设置", {{"A", "选择"}, {"B", "返回"}});
}

void drawReader(Canvas& c, const AppState& s, std::vector<Hit>& hits) {
  pageBg(c, 0);
  c.fill(Rect{0, 0, 1536, 1024}, {23, 21, 28});

  std::string chapter = "未选择章节";
  if (s.has_detail && !s.detail_comic.chapters.empty()) {
    const int ci = std::clamp(s.chapter, 0,
                              static_cast<int>(s.detail_comic.chapters.size()) - 1);
    chapter = s.detail_comic.chapters[ci].title;
  }
  const std::string title = s.has_detail ? s.detail_comic.title : "";

  const std::string source_name = sources()[s.source].name;
  auto hud = [&](int left_page, int right_page, int total) {
    if (!s.reader_hud) return;
    const int lo = std::max(1, std::min(left_page, right_page));
    const int hi = std::min(total, std::max(left_page, right_page));
    const int shown = total > 0 ? std::clamp(hi, 0, total) : 0;
    const int pct = total > 0 ? shown * 100 / total : 0;

    // Top: compact dark band, same height on both screens.
    c.setOrigin(0);
    c.fill(Rect{0, 0, 1536, 72}, {16, 14, 22, 168});
    c.fill(Rect{0, 70, 1536, 2}, {91, 211, 222, 55});
    c.text(fitText(c, title.empty() ? "阅读" : title, 16, 470), 24, 8, 16,
           {245, 242, 250});
    c.text(fitText(c, chapter, 10, 470), 24, 32, 10, {205, 195, 220});
    c.text(fitText(c, source_name + "  ·  右 → 左", 9, 470), 24, 48, 9,
           {170, 160, 185});
    drawStatusOnDark(c, 728, 38);
    c.setOrigin(kRightOrigin);
    c.fill(Rect{24, 16, 108, 30}, {15, 13, 20, 120});
    c.rect(Rect{24, 16, 108, 30}, {15, 13, 20, 0}, {91, 211, 222}, 2);
    c.text("右 → 左", 78, 31, 10, {91, 211, 222}, HAlign::Center,
           VAlign::Middle);
    c.text("第 " + std::to_string(lo) + "–" + std::to_string(hi) + " 页 / 共 " +
               std::to_string(total) + " 页",
           744, 16, 10, {220, 212, 235}, HAlign::Right);
    c.text("本章进度 " + std::to_string(pct) + "%", 744, 34, 9,
           {170, 160, 185}, HAlign::Right);
    if (s.reader_zoom > 1.01f)
      c.text(std::to_string(static_cast<int>(s.reader_zoom * 10) / 10.0f) +
                 "x · 左摇杆平移 · L3 缩放",
             744, 48, 9, {91, 211, 222}, HAlign::Right);

    // Bottom HUD lives on the right screen; page numbers stay separate.
    c.setOrigin(kRightOrigin);
    c.fill(Rect{0, 956, 768, 68}, {16, 14, 22, 168});
    c.fill(Rect{0, 956, 768, 2}, {91, 211, 222, 55});
    c.text("阅读进度", 24, 986, 10, {190, 182, 205}, HAlign::Left,
           VAlign::Middle);
    c.text(fitText(c, "第 " + std::to_string(s.chapter + 1) + " 话  ·  P." +
                          std::to_string(lo) + "–" + std::to_string(hi) + " / " +
                          std::to_string(total),
                      10, 500),
           744, 986, 10, {180, 170, 195}, HAlign::Right, VAlign::Middle);
    drawProgress(c, Rect{24, 1002, 720, 8}, total > 0 ? shown / double(total) : 0.0,
                 {91, 211, 222}, {58, 52, 72});
    if (total > 0) {
      const int knob = 24 + static_cast<int>(720.0 * shown / total);
      c.fill(Rect{knob - 4, 996, 8, 20}, {255, 255, 255, 210});
    }
    if (s.reader_seek_active) {
      c.fill(Rect{226, 914, 316, 34}, {15, 13, 20, 215});
      c.rect(Rect{226, 914, 316, 34}, {15, 13, 20, 0}, {91, 211, 222}, 2);
      c.text("定位 第 " + std::to_string(lo) + "–" + std::to_string(hi) +
                 " 页 / 共 " + std::to_string(total) + " 页",
             384, 931, 11, {91, 211, 222}, HAlign::Center, VAlign::Middle);
    }

    // Page number overlays: mirrored, centered, no text labels.
    auto page_plate = [&](int panel, int page, bool mirror) {
      if (page <= 0 || page > total) return;
      c.setOrigin(panel);
      const int x = mirror ? 686 : 24;
      const int y = 850;
      const int sx = mirror ? -3 : 3;
      c.fill(Rect{x + sx, y + 3, 58, 72}, {0, 0, 0, 70});
      c.fill(Rect{x, y, 58, 72}, {8, 7, 12, 145});
      c.rect(Rect{x, y, 58, 72}, {8, 7, 12, 0}, {255, 255, 255}, 2);
      if (mirror) c.fill(Rect{x + 55, y, 3, 72}, {91, 211, 222});
      else c.fill(Rect{x, y, 3, 72}, {91, 211, 222});
      c.fill(Rect{x + 3, y, 52, 1}, {255, 255, 255, 60});
      c.text(std::to_string(page), x + 29, y + 36, 42, {255, 255, 255},
             HAlign::Center, VAlign::Middle);
    };
    page_plate(0, left_page, false);
    page_plate(kRightOrigin, right_page, true);
    c.setOrigin(0);
  };

  auto chapter_overlays = [&] {
    if (s.chapter_transition_active) {
      c.setOrigin(0);
      c.fill(Rect{0, 0, 1536, 1024}, {10, 8, 14, 105});
      c.setOrigin(kRightOrigin);
      c.fill(Rect{140, 423, 500, 190}, {0, 0, 0});
      c.fill(Rect{134, 417, 500, 190}, {14, 12, 19, 232});
      c.rect(Rect{134, 417, 500, 190}, {14, 12, 19, 0}, {255, 255, 255, 65}, 2);
      c.fill(Rect{134, 417, 500, 4}, kCyan);
      c.text("自动切换章节", 162, 441, 10, kCyan);
      c.text(fitText(c, s.chapter_transition_title, 26, 440), 162, 470, 26,
             kCard);
      c.line(162, 550, 606, 550, {70, 62, 84}, 1);
      for (int i = 0; i < 3; ++i) {
        const bool on = (static_cast<int>(s.clock * 4.0f) % 3) == i;
        c.fill(Rect{162 + i * 20, 568, 8, 8},
               on ? kCyan : Color{70, 62, 84});
      }
      c.text(s.chapter_transition_dir < 0 ? "正在加载上一章" : "正在加载下一章",
             254, 566, 10, {180, 170, 195});
    } else if (s.reader_boundary > 0) {
      c.setOrigin(0);
      c.fill(Rect{0, 0, 1536, 1024}, {10, 8, 14, 95});
      c.setOrigin(kRightOrigin);
      c.fill(Rect{140, 438, 500, 160}, {0, 0, 0});
      c.fill(Rect{134, 432, 500, 160}, {14, 12, 19, 232});
      c.rect(Rect{134, 432, 500, 160}, {14, 12, 19, 0}, {255, 255, 255, 65}, 2);
      c.fill(Rect{134, 432, 500, 4}, kCoral);
      c.text(s.reader_boundary == 1 ? "已经是第一章" : "已经是最后一章", 384,
             462, 24, kCard, HAlign::Center);
      c.text(s.reader_boundary == 1 ? "前面没有更多内容了" : "后面没有更多内容了",
             384, 502, 12, kMuted, HAlign::Center);
      c.line(190, 536, 578, 536, {70, 62, 84}, 1);
      c.text("按 B 返回目录", 384, 558, 10, {180, 170, 195}, HAlign::Center);
    }
    c.setOrigin(0);
  };

  auto page_placeholder = [&](int panel, int page_no) {
    c.setOrigin(panel);
    c.fill(Rect{0, 0, 768, 1024}, {23, 21, 28});
    c.fill(Rect{334, 470, 100, 84}, {16, 14, 22});
    c.rect(Rect{334, 470, 100, 84}, {16, 14, 22, 0}, {91, 211, 222, 140}, 2);
    c.text("缓存中", 384, 500, 12, {160, 152, 174}, HAlign::Center,
           VAlign::Middle);
    c.text("P." + std::to_string(page_no), 384, 530, 10, {91, 211, 222},
           HAlign::Center, VAlign::Middle);
    c.setOrigin(0);
  };

  auto zones = [&] {
    add(hits, Rect{0, 0, 240, 1024}, Action::ReaderPrev);
    add(hits, Rect{240, 0, 288, 1024}, Action::ReaderToggleHud);
    add(hits, Rect{528, 0, 240, 1024}, Action::ReaderNext);
  };

  if (s.reader_loading && !s.chapter_transition_active) {
    c.fill(Rect{0, 0, 1536, 1024}, {23, 21, 28});
    drawLoadingText(c, 384, 500, "正在加载章节", "图片会缓存到本地",
                    s.clock, kCyan, Color{255, 255, 255}, {160, 152, 174});
    return;
  }
  if (s.reader_error) {
    c.text("章节图片暂不可用", 384, 480, 20, kCard, HAlign::Center);
    c.text("返回目录换一章试试", 384, 514, 12, {160, 152, 174}, HAlign::Center);
    return;
  }

  if (!s.reader_pages.empty()) {
    const int total = static_cast<int>(s.reader_pages.size());
    const int spread = std::clamp(s.reader_spread, 0, std::max(0, (total - 1) / 2));
    const int li = spread * 2;
    const int ri = li + 1;
    auto page_at = [&](int sp, int side) -> std::string {
      // Right-to-left: right panel holds the first page, left panel the second.
      const int idx = sp * 2 + (side == 0 ? 1 : 0);
      return idx >= 0 && idx < total ? s.reader_pages[idx] : std::string();
    };
    auto draw_panel_page = [&](int panel, const std::string& path, int offset) {
      c.setOrigin(panel);
      c.pushClip(Rect{0, 0, 768, 1024});
      c.setOrigin(panel + offset);
      if (!path.empty()) {
        int iw = 0, ih = 0;
        if (c.imageSize(path, iw, ih)) {
          c.image(path, fitPageRect(iw, ih, 768, 1024, s.fit), false);
        } else {
          c.fill(Rect{0, 0, 768, 1024}, {23, 21, 28});
          c.text("缓存中", 384, 512, 14, {160, 152, 174}, HAlign::Center,
                 VAlign::Middle);
        }
      }
      c.setOrigin(panel);
      c.popClip();
    };
    if (s.reader_anim > 0.001f) {
      const int from = std::clamp(s.reader_from, 0, total - 1);
      const int to = spread;
      const float t = 1.0f - std::clamp(s.reader_anim, 0.0f, 1.0f);
      // Right-to-left reading: next page enters from the left and slides right.
      const int old_shift = static_cast<int>(s.reader_dir * 768.0f * t);
      const int new_shift =
          static_cast<int>(-s.reader_dir * 768.0f * (1.0f - t));
      if (s.reader_fold && s.reader_dir == 1) {
        draw_panel_page(0, page_at(to, 0), 0);
        draw_panel_page(kRightOrigin, page_at(from, 1), 0);
        c.setOrigin(0);
        c.imageCurlLeft(page_at(from, 0), page_at(to, 1), Rect{0, 0, 768, 1024},
                        t);
      } else if (s.reader_fold && s.reader_dir == -1) {
        draw_panel_page(0, page_at(from, 0), 0);
        draw_panel_page(kRightOrigin, page_at(to, 1), 0);
        c.setOrigin(0);
        c.imageCurl(page_at(from, 1), page_at(to, 0), Rect{768, 0, 768, 1024},
                    t);
      } else {
        for (int side = 0; side < 2; ++side) {
          const int panel = side == 0 ? 0 : kRightOrigin;
          draw_panel_page(panel, page_at(from, side), old_shift);
          draw_panel_page(panel, page_at(to, side), new_shift);
        }
      }
      c.setOrigin(0);
      hud(std::min(to * 2 + 2, total), to * 2 + 1, total);
      zones();
      chapter_overlays();
      return;
    }

    auto zoom_page_rect = [&](int iw, int ih) {
      Rect base = fitPageRect(iw, ih, 768, 1024, s.fit);
      const int w = std::max(1, static_cast<int>(base.w * s.reader_zoom));
      const int h = std::max(1, static_cast<int>(base.h * s.reader_zoom));
      int x = base.x + (base.w - w) / 2 + s.reader_pan_x;
      int y = base.y + (base.h - h) / 2 + s.reader_pan_y;
      if (w <= 768) x = (768 - w) / 2;
      else x = std::clamp(x, 768 - w, 0);
      if (h <= 1024) y = (1024 - h) / 2;
      else y = std::clamp(y, 1024 - h, 0);
      return Rect{x, y, w, h};
    };
    c.setOrigin(0);
    c.pushClip(Rect{0, 0, 768, 1024});
    if (ri >= 0 && ri < total && !s.reader_pages[ri].empty()) {
      int iw = 0, ih = 0;
      if (c.imageSize(s.reader_pages[ri], iw, ih))
        c.image(s.reader_pages[ri], zoom_page_rect(iw, ih), false);
      else
        page_placeholder(0, ri + 1);
    }
    c.popClip();
    c.setOrigin(kRightOrigin);
    c.pushClip(Rect{0, 0, 768, 1024});
    if (!s.reader_pages[li].empty()) {
      int iw = 0, ih = 0;
      if (c.imageSize(s.reader_pages[li], iw, ih))
        c.image(s.reader_pages[li], zoom_page_rect(iw, ih), false);
      else
        page_placeholder(kRightOrigin, li + 1);
    }
    c.popClip();
    c.setOrigin(0);
    hud(ri + 1, li + 1, total);
    zones();
    chapter_overlays();
    return;
  }

  if (!s.reader_demo) {
    c.text("该作品没有在线章节数据", 384, 480, 20, kCard, HAlign::Center);
    c.text("请从在线源打开漫画，或换一个源", 384, 514, 12,
           {160, 152, 174}, HAlign::Center);
    return;
  }
  // Fixture fallback for the design demo only.
  static const char* pages[3] = {"assets/pages/beio4.png", "assets/pages/beio3.png",
                                 "assets/pages/beio2.png"};
  const int spread = std::clamp(s.reader_spread, 0, 2);
  int left_page = 99 - spread * 2;
  int right_page = left_page - 1;
  const char* left_image = pages[spread];
  const char* right_image = pages[(spread + 1) % 3];
  if (s.direction == 1) {
    std::swap(left_page, right_page);
    std::swap(left_image, right_image);
  }
  c.setOrigin(0);
  c.image(left_image, Rect{0, 0, 768, 1024});
  c.setOrigin(kRightOrigin);
  c.image(right_image, Rect{0, 0, 768, 1024});
  c.setOrigin(0);
  hud(left_page, right_page, 100);
  zones();
  chapter_overlays();
}

void drawOffline(Canvas& c, const AppState& s, std::vector<Hit>& hits) {
  pageBg(c, 0);
  brand(c);
  drawStatus(c);
  c.text("离线管理", 40, 96, 24, kInk);
  c.fill(Rect{40, 132, 64, 4}, kCyan);
  c.text("已下载 " + std::to_string(s.offline_chapters) + " 话", 40, 164, 14,
         kInk2);
  std::uintmax_t bytes = 0;
  for (const auto& e : s.offline_entries) bytes += e.bytes;
  c.text("占用 " + std::to_string(bytes / (1024 * 1024)) + " MB", 40, 190, 11,
         kMuted);

  c.card(Rect{40, 230, 688, 142}, kCard, false, kYellow, true);
  c.text("下载队列", 56, 248, 14, kInk);
  const int total_jobs = static_cast<int>(s.download_jobs.size());
  const int job_no = s.download_job_index < 0 ? 0 : s.download_job_index + 1;
  c.text(total_jobs == 0 ? "暂无下载任务"
                         : (s.download_failed
                                ? "下载失败"
                                : (s.download_paused ? "已暂停" : "进行中")),
         56, 278, 12,
         s.download_failed ? kCoral : (s.download_paused ? kYellow : kMint));
  if (total_jobs > 0)
    c.text(std::to_string(job_no) + " / " + std::to_string(total_jobs), 712,
           278, 11, kMuted, HAlign::Right);
  c.text(fitText(c, s.download_status, 10, 620), 56, 304, 10, kMuted);
  c.text("暂停/继续只影响后续章节，当前话会完成", 56, 346, 9, kMuted);

  const int by = 512;
  const bool active = s.download_active;
  const char* action_label = active ? "暂停" : (s.download_paused ? "继续" : "重试");
  Action action = active ? Action::DownloadPause
                         : (s.download_paused ? Action::DownloadResume
                                               : Action::DownloadRetry);
  c.rect(Rect{40, by, 200, 44}, kCard, kInk, 2);
  c.text(action_label, 140, by + 22, 13, kInk, HAlign::Center, VAlign::Middle);
  add(hits, Rect{40, by, 200, 44}, action);
  c.rect(Rect{256, by, 200, 44}, kCard, kInk, 2);
  c.text("清空全部缓存", 356, by + 22, 12, kCoral, HAlign::Center,
         VAlign::Middle);
  add(hits, Rect{256, by, 200, 44}, Action::ClearCache);
  c.rect(Rect{472, by, 256, 44}, kCard, kInk, 2);
  c.text("返回设置", 600, by + 22, 12, kInk, HAlign::Center, VAlign::Middle);
  add(hits, Rect{472, by, 256, 44}, Action::Back);
  if (!s.cache_toast.empty())
    c.text(fitText(c, s.cache_toast, 10, 620), 40, 580, 10, kCoral);
  drawLeftStatusAndFooter(c);

  pageBg(c, kRightOrigin);
  drawBackTitle(c, "离线章节", kCyan,
                std::to_string(s.offline_entries.size()) + " 话");
  add(hits, Rect{40, 32, 84, 34}, Action::Back);
  if (s.offline_entries.empty()) {
    c.card(Rect{40, 96, 688, 156}, kCard, false);
    c.text("还没有离线章节", 384, 156, 18, kMuted, HAlign::Center);
    c.text("在详情页点「下载本话」或「全本」", 384, 194, 11, kMuted,
           HAlign::Center);
  } else {
    const int start = std::clamp(s.offline_scroll, 0,
                                 std::max(0, static_cast<int>(s.offline_entries.size()) - 8));
    for (int i = start; i < static_cast<int>(s.offline_entries.size()) &&
                        i < start + 8;
         ++i) {
      const int y = 96 + (i - start) * 78;
      const auto& e = s.offline_entries[i];
      c.card(Rect{40, y, 688, 70}, kCard, false);
      c.text(fitText(c, e.comic_title, 14, 430), 56, y + 10, 14, kInk);
      c.text(fitText(c, e.chapter_title, 11, 430), 56, y + 32, 11, kMuted);
      c.text(std::to_string(e.pages) + " 页 · " +
                 std::to_string(e.bytes / (1024 * 1024)) + " MB",
             56, y + 52, 9, kMuted);
      c.rect(Rect{612, y + 17, 96, 36}, kCard, kCoral, 2);
      c.text("删除", 660, y + 35, 11, kCoral, HAlign::Center,
             VAlign::Middle);
      add(hits, Rect{612, y + 17, 96, 36}, Action::DeleteOffline, i);
    }
    c.text("第 " + std::to_string(start / 8 + 1) + " / " +
               std::to_string(std::max(1, (static_cast<int>(s.offline_entries.size()) + 7) / 8)) +
               " 页",
           40, 792, 10, kMuted);
    c.rect(Rect{40, 816, 160, 38}, kCard, kInk, 2);
    c.text("← 上一页", 120, 835, 11, kInk, HAlign::Center, VAlign::Middle);
    add(hits, Rect{40, 816, 160, 38}, Action::OfflinePagePrev);
    c.rect(Rect{568, 816, 160, 38}, kCard, kInk, 2);
    c.text("下一页 →", 648, 835, 11, kInk, HAlign::Center, VAlign::Middle);
    add(hits, Rect{568, 816, 160, 38}, Action::OfflinePageNext);
  }
  drawFooterRight(c, "离线管理", {{"A", "选择"}, {"B", "返回"}});
}

}  // namespace manganana::ui
