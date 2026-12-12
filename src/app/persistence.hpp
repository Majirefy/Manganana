#pragma once

#include "app/state.hpp"

namespace manganana {

bool loadPersistedState(AppState& state);
bool savePersistedState(const AppState& state);

}  // namespace manganana
