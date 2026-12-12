#pragma once

#include <vector>

#include "app/state.hpp"
#include "ui/canvas.hpp"

namespace manganana::ui {

void drawHome(Canvas& c, const AppState& s, std::vector<Hit>& hits);
void drawDetail(Canvas& c, const AppState& s, std::vector<Hit>& hits);
void drawSearch(Canvas& c, const AppState& s, std::vector<Hit>& hits);
void drawSettings(Canvas& c, const AppState& s, std::vector<Hit>& hits);
void drawReader(Canvas& c, const AppState& s, std::vector<Hit>& hits);
void drawOffline(Canvas& c, const AppState& s, std::vector<Hit>& hits);

}  // namespace manganana::ui
