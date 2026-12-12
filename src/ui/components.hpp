#pragma once

#include <string>
#include <utility>
#include <vector>

#include "ui/canvas.hpp"

namespace manganana::ui {

void drawTag(Canvas& c, int x, int y, const std::string& label, Color fill);
void drawCard(Canvas& c, Rect r, Color fill, bool selected = false,
              Color top_strip = {}, bool has_top_strip = false);
void drawButton(Canvas& c, Rect r, const std::string& label, Color fill = kInk,
                Color fg = kCard, bool keycap = false, bool arrow = false,
                int text_size = 14);
void drawKeyHints(Canvas& c, int x, int y,
                  const std::vector<std::pair<std::string, std::string>>& items);
void drawFooter(Canvas& c, const std::string& right_label,
                const std::vector<std::pair<std::string, std::string>>& hints,
                bool with_brand = true);
void drawStatus(Canvas& c, int right = 728, int y = 38);
void drawStatusOnDark(Canvas& c, int right = 728, int y = 38);
void drawBattery(Canvas& c, int x, int y, int pct, Color color = kInk,
                 int w = 24, int h = 12);
void drawBackTitle(Canvas& c, const std::string& title, Color underline = kCyan,
                   const std::string& right = "");
void drawGroupHead(Canvas& c, int y, const std::string& label);
void drawSegmented(Canvas& c, int x, int y, const std::vector<std::string>& opts,
                   int selected, int w, int h, int gap, int size = 11,
                   int right = -1);
void drawStepper(Canvas& c, int y, int value);
void drawSlider(Canvas& c, int y, int pct);
void drawProgress(Canvas& c, Rect r, double value, Color fill, Color track = {226, 229, 239});
void drawSourceChip(Canvas& c, int x, int y, int w, int h, const std::string& label);
void drawSectionTitle(Canvas& c, int x, int y, const std::string& s, int size = 20);

}  // namespace manganana::ui
