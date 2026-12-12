#include "ui/components.hpp"

#include "manganana_version.hpp"

#include "platform/device_status.hpp"

#include <algorithm>

namespace manganana::ui {

void drawTag(Canvas& c, int x, int y, const std::string& label, Color fill) {
  const int w = c.textWidth(label, 10) + 14;
  c.rect(Rect{x, y, w, 20}, fill, kInk, 2);
  c.text(label, x + w / 2, y + 10, 10, kOnAccent, HAlign::Center,
         VAlign::Middle);
}

void drawCard(Canvas& c, Rect r, Color fill, bool selected, Color top_strip,
              bool has_top_strip) {
  c.card(r, fill, selected, top_strip, has_top_strip);
}

void drawButton(Canvas& c, Rect r, const std::string& label, Color fill, Color fg,
                bool keycap, bool arrow, int text_size) {
  c.fill(Rect{r.x + kButtonShadow, r.y + kButtonShadow, r.w, r.h}, kInk);
  c.rect(r, fill, kInk, kButtonBorder);
  int left = r.x + 14;
  int right = r.right() - 14;
  if (keycap) {
    const Rect k{r.x + 12, r.y + (r.h - 26) / 2, 26, 26};
    c.rect(k, kCoral, kInk, 2);
    c.text("A", k.center_x(), k.center_y(), 11, kOnAccent, HAlign::Center,
           VAlign::Middle);
    left = k.right() + 12;
  }
  if (arrow) right -= 18;
  c.text(label, (left + right) / 2, r.center_y(), text_size, fg, HAlign::Center,
         VAlign::Middle);
  if (arrow) {
    const int ax = r.right() - 20;
    const int ay = r.center_y();
    c.line(ax - 4, ay - 5, ax + 3, ay, fg, 2);
    c.line(ax + 3, ay, ax - 4, ay + 5, fg, 2);
  }
}

void drawKeyHints(Canvas& c, int x, int y,
                  const std::vector<std::pair<std::string, std::string>>& items) {
  int cx = x;
  for (const auto& [key, desc] : items) {
    const int kw = std::max(30, c.textWidth(key, 11) + 20);
    c.rect(Rect{cx, y, kw, 24}, kCard, kInk, 2);
    c.text(key, cx + kw / 2, y + 12, 11, kInk, HAlign::Center, VAlign::Middle);
    const int tx = cx + kw + 8;
    c.text(desc, tx, y + 12, 11, {122, 114, 128}, HAlign::Left, VAlign::Middle);
    cx = tx + c.textWidth(desc, 11) + kHintGap;
  }
}

void drawFooter(Canvas& c, const std::string& right_label,
                const std::vector<std::pair<std::string, std::string>>& hints,
                bool with_brand) {
  c.line(40, 944, 728, 944, {226, 229, 239}, 1);
  if (with_brand) {
    c.text("MANGANANA", 40, 964, 11, kMuted);
    c.text(MANGANANA_VERSION_TAG, 728, 964, 11, kMuted, HAlign::Right);
  }
  if (!hints.empty()) drawKeyHints(c, 40, 958, hints);
  if (!right_label.empty())
    c.text(right_label, 728, 970, 10, kMuted, HAlign::Right, VAlign::Middle);
}

void drawStatusOnDark(Canvas& c, int right, int y) {
  const auto st = manganana::platform::readDeviceStatus();
  const std::string pct = std::to_string(st.battery) + "%";
  const Color text{235, 230, 245};
  const int pw = c.textWidth(pct, 12);
  const int pct_left = right - pw;
  const int bx = pct_left - 12 - 24;
  c.text(st.time, bx - 24, y, 12, text, HAlign::Right);
  drawBattery(c, bx, y, st.battery, st.charging ? Color{91, 211, 222} : text, 24, 12);
  c.text(pct, right, y, 12, text, HAlign::Right);
}

void drawBattery(Canvas& c, int x, int y, int pct, Color color, int w, int h) {
  // Draw the border as four solid strips so the 1px white gap around the
  // progress fill is identical on every side (SDL stroke rectangles are
  // inclusive and make the right/bottom gap differ by a pixel).
  c.fill(Rect{x, y, w, 2}, color);
  c.fill(Rect{x, y + h - 2, w, 2}, color);
  c.fill(Rect{x, y, 2, h}, color);
  c.fill(Rect{x + w - 2, y, 2, h}, color);
  c.fill(Rect{x + w, y + h / 3, 2, h / 3}, color);
  const Rect inner{x + 3, y + 3, w - 6, h - 6};
  Color track = kMuted;
  track.a = 70;
  c.fill(inner, track);
  const int fill_w = std::max(0, inner.w * std::clamp(pct, 0, 100) / 100);
  c.fill(Rect{inner.x, inner.y, fill_w, inner.h}, color);
}

void drawStatus(Canvas& c, int right, int y) {
  const auto st = manganana::platform::readDeviceStatus();
  const std::string pct = std::to_string(st.battery) + "%";
  const int pw = c.textWidth(pct, 12);
  const int pct_left = right - pw;
  const int bx = pct_left - 12 - 24;
  c.text(st.time, bx - 24, y, 12, kInk2, HAlign::Right);
  drawBattery(c, bx, y, st.battery, st.charging ? kCyan : kInk, 24, 12);
  c.text(pct, right, y, 12, kInk, HAlign::Right);
}

void drawBackTitle(Canvas& c, const std::string& title, Color underline,
                   const std::string& right) {
  c.fill(Rect{40 + kButtonShadow, 32 + kButtonShadow, 84, 34}, kInk);
  c.rect(Rect{40, 32, 84, 34}, kCard, kInk, 2);
  c.text("← 返回", 82, 49, 12, kInk, HAlign::Center, VAlign::Middle);
  c.text(title, 148, 36, 24, kInk);
  c.fill(Rect{148, 72, 64, 4}, underline);
  if (!right.empty()) c.text(right, 728, 44, 12, kMuted, HAlign::Right);
}

void drawGroupHead(Canvas& c, int y, const std::string& label) {
  c.rect(Rect{40, y, 4, 12}, kCoral, kCoral, 0);
  c.text(label, 52, y + 6, 12, kCoral, HAlign::Left, VAlign::Middle);
}

void drawSegmented(Canvas& c, int x, int y, const std::vector<std::string>& opts,
                   int selected, int w, int h, int gap, int size, int right) {
  if (right >= 0) x = right - (static_cast<int>(opts.size()) * w +
                               (static_cast<int>(opts.size()) - 1) * gap);
  for (int i = 0; i < static_cast<int>(opts.size()); ++i) {
    const int xx = x + i * (w + gap);
    c.rect(Rect{xx, y, w, h}, i == selected ? kYellow : kCard, kInk, 2);
    c.text(opts[i], xx + w / 2, y + h / 2, size,
           i == selected ? kOnAccent : kInk, HAlign::Center, VAlign::Middle);
  }
}

void drawStepper(Canvas& c, int y, int value) {
  const int xs[3] = {608, 650, 692};
  for (int i = 0; i < 3; ++i) {
    c.fill(Rect{xs[i] + 2, y + 11, 36, 30}, kInk);
    c.rect(Rect{xs[i], y + 9, 36, 30}, kCard, kInk, 2);
  }
  c.fill(Rect{622, y + 24, 10, 2}, kInk);
  c.text(std::to_string(value), 668, y + 24, 14, kInk, HAlign::Center, VAlign::Middle);
  c.fill(Rect{706, y + 24, 10, 2}, kInk);
  c.fill(Rect{710, y + 20, 2, 10}, kInk);
}

void drawSlider(Canvas& c, int y, int pct) {
  c.fill(Rect{440, y + 20, 228, 8}, {226, 229, 239});
  const int fill_w = 228 * pct / 100;
  c.fill(Rect{440, y + 20, fill_w, 8}, kCyan);
  c.fill(Rect{440 + fill_w - 6, y + 14, 12, 20}, kInk);
  c.text(std::to_string(pct) + "%", 728, y + 24, 12, kMuted, HAlign::Right,
         VAlign::Middle);
}

void drawProgress(Canvas& c, Rect r, double value, Color fill, Color track) {
  c.fill(r, track);
  c.fill(Rect{r.x, r.y, static_cast<int>(r.w * std::clamp(value, 0.0, 1.0)), r.h}, fill);
}

void drawSourceChip(Canvas& c, int x, int y, int w, int h, const std::string& label) {
  c.fill(Rect{x + 3, y + 3, w, h}, kInk);
  c.rect(Rect{x, y, w, h}, kCard, kInk, 2);
  c.fill(Rect{x + 14, y + h / 2 - 3, 6, 6}, kCyan);
  c.text(label, x + 28, y + h / 2, 12, kInk2, HAlign::Left, VAlign::Middle);
  const int ax = x + w - 24;
  const int ay = y + h / 2;
  c.line(ax - 5, ay - 4, ax, ay + 1, kMuted, 2);
  c.line(ax, ay + 1, ax + 5, ay - 4, kMuted, 2);
}

void drawSectionTitle(Canvas& c, int x, int y, const std::string& s, int size) {
  c.text(s, x, y, size, kInk);
}

}  // namespace manganana::ui
