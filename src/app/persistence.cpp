#include "app/persistence.hpp"

#include <filesystem>
#include <fstream>

#include "json.hpp"

namespace manganana {
using json = nlohmann::json;
namespace {
constexpr const char* kPath = "config/state.json";
}

bool loadPersistedState(AppState& state) {
  std::ifstream in(kPath);
  if (!in) return false;
  try {
    json j;
    in >> j;
    state.theme = j.value("theme", state.theme);
    state.direction = j.value("direction", state.direction);
    state.fit = j.value("fit", state.fit);
    state.animation = j.value("animation", state.animation);
    state.brightness = j.value("brightness", state.brightness);
    state.prefetch = j.value("prefetch", state.prefetch);
    state.update_day = j.value("update_day", state.update_day);
    state.week_key = j.value("week_key", state.week_key);
    state.today_updates = j.value("today_updates", state.today_updates);
    state.week_reads = j.value("week_reads", state.week_reads);
    state.chapters_read = j.value("chapters_read", state.chapters_read);
    if (j.contains("search_history") && j["search_history"].is_array()) {
      state.search_history.clear();
      for (const auto& v : j["search_history"])
        state.search_history.push_back(v.get<std::string>());
    }
    state.reading_day = j.value("reading_day", state.reading_day);
    state.reading_seconds = j.value("reading_seconds", state.reading_seconds);
    if (j.contains("reading_minutes") && j["reading_minutes"].is_object()) {
      state.reading_minutes.clear();
      for (auto it = j["reading_minutes"].begin(); it != j["reading_minutes"].end(); ++it)
        state.reading_minutes[it.key()] = it.value().get<int>();
    }
    if (j.contains("recent") && j["recent"].is_array()) {
      state.recent.clear();
      for (const auto& r : j["recent"]) {
        RecentComic rc;
        rc.id = r.value("id", "");
        rc.title = r.value("title", "");
        rc.cover = r.value("cover", "");
        rc.last_ep = r.value("last_ep", "");
        rc.progress = r.value("progress", 0);
        rc.source = r.value("source", 0);
        rc.chapter = r.value("chapter", -1);
        if (!rc.id.empty()) state.recent.push_back(std::move(rc));
      }
    }
    if (j.contains("seen_eps") && j["seen_eps"].is_object()) {
      state.seen_eps.clear();
      for (auto it = j["seen_eps"].begin(); it != j["seen_eps"].end(); ++it)
        state.seen_eps[it.key()] = it.value().get<std::string>();
    }
    if (j.contains("favorites") && j["favorites"].is_array()) {
      state.favorites.clear();
      for (const auto& f : j["favorites"]) state.favorites.push_back(f.get<std::string>());
    }
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

bool savePersistedState(const AppState& state) {
  std::filesystem::create_directories("config");
  json j;
  j["theme"] = state.theme;
  j["direction"] = state.direction;
  j["fit"] = state.fit;
  j["animation"] = state.animation;
  j["brightness"] = state.brightness;
  j["prefetch"] = state.prefetch;
  j["update_day"] = state.update_day;
  j["week_key"] = state.week_key;
  j["today_updates"] = state.today_updates;
  j["week_reads"] = state.week_reads;
  j["chapters_read"] = state.chapters_read;
  j["search_history"] = state.search_history;
  j["reading_day"] = state.reading_day;
  j["reading_seconds"] = state.reading_seconds;
  j["reading_minutes"] = state.reading_minutes;
  j["favorites"] = state.favorites;
  j["recent"] = nlohmann::json::array();
  for (const auto& r : state.recent)
    j["recent"].push_back({{"id", r.id}, {"title", r.title}, {"cover", r.cover},
                           {"last_ep", r.last_ep}, {"progress", r.progress},
                           {"source", r.source}, {"chapter", r.chapter}});
  j["seen_eps"] = state.seen_eps;
  std::ofstream out(kPath, std::ios::trunc);
  if (!out) return false;
  out << j.dump(2);
  return true;
}

}  // namespace manganana
