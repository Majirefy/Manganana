#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace manganana {

struct Chapter {
  int index = 0;
  std::string key;
  std::string number;
  std::string title;
  std::string sub;
  bool read = false;
  bool current = false;
};

struct Comic {
  std::string id;
  std::string title;
  std::string author;
  std::string tags;
  std::string summary;
  std::string cover;
  std::string last_ep;
  std::string status;
  int total_ep = 0;
  int read_ep = 0;
  int progress = 0;
  std::vector<Chapter> chapters;
};

struct Source {
  std::string name;
  std::string hot_tab;
  std::string update_tab;
  std::string extra_tab;
};

inline const std::vector<Source>& sources() {
  static const std::vector<Source> s = {
      {"拷贝漫画", "人气", "更新", "新作"},
      {"漫画柜", "人气", "更新", "新作"},
      {"瓜子漫画", "排行", "更新", "分类"},
      {"多看漫画", "排行", "更新", "分类"},
  };
  return s;
}

inline const std::vector<Comic>& catalog() {
  static const std::vector<Comic> c = {
      {"beio", "北欧二人生活", "だたろう", "生活 · 爱情 · 美食",
       "作为社畜的末次冬美与田冈阳平向往咸鱼生活，火速结婚后搬去瑞典。等待他们的，是慢节奏的日常、奇怪的家居规则，以及两个人的第一顿饭。",
       "assets/covers/beio.png", "更新至 第 6 话", "连载中", 6, 5, 76, {}},
      {"ruoruo", "弱弱老师", "福地カミオ", "校园 · 恋爱",
       "新班主任的反差日常。看起来弱弱的老师，其实有让人意外的另一面。",
       "assets/covers/ruoruo.png", "更新至 第 11 话", "连载中", 11, 3, 32, {}},
      {"dun", "盾之勇者成名录", "アネコユサギ", "异世界 · 冒险",
       "被召唤的勇者，从零开始。盾之勇者要在不信任他的世界里活下去。",
       "assets/covers/dun.png", "更新至 第 93 话", "连载中", 93, 12, 18, {}},
      {"mori", "末日来袭", "作者", "末日 · 生存",
       "感染者出现之后，城市秩序崩塌，普通人必须在末日里找到活路。",
       "assets/covers/mori.png", "更新至 第 90 话", "连载中", 90, 0, 0, {}},
      {"chahui", "茶会日常", "作者", "日常 · 治愈",
       "兔子与下午茶。没有大事件，只有慢悠悠的茶会和小小的烦恼。",
       "assets/covers/chahui.png", "更新至 第 6 话", "连载中", 6, 2, 44, {}},
      {"jinji", "禁忌之间的我们", "作者", "恋爱 · 剧情",
       "不能说的关系。两个人越靠近，越知道这条线不能跨过去。",
       "assets/covers/jinji.png", "更新至 第 19 话", "连载中", 19, 1, 12, {}},
  };
  return c;
}

// Small fixture search used until the real source adapters land.
inline std::vector<int> searchIndices(const std::vector<Comic>& comics,
                                      const std::string& raw) {
  std::vector<int> out;
  if (raw.empty()) return out;
  std::string q = raw;
  std::transform(q.begin(), q.end(), q.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (q == "zzz") return out;
  // The pinyin query "bei ou" is the demo's broad search; other queries filter.
  if (q == "bei ou") {
    for (int i = 0; i < static_cast<int>(comics.size()); ++i) out.push_back(i);
    return out;
  }
  for (int i = 0; i < static_cast<int>(comics.size()); ++i) {
    const auto& c = comics[i];
    if (c.title.find(raw) != std::string::npos ||
        c.author.find(raw) != std::string::npos ||
        c.tags.find(raw) != std::string::npos ||
        c.id.find(q) != std::string::npos) {
      out.push_back(i);
    }
  }
  return out;
}

inline std::vector<int> searchIndices(const std::string& raw) {
  return searchIndices(catalog(), raw);
}

inline bool isFavorite(const std::vector<std::string>& favorites, const std::string& id) {
  return std::find(favorites.begin(), favorites.end(), id) != favorites.end();
}

inline std::vector<Chapter> chapters() {
  return {
      {1, "", "01", "第 1 话", "开始", true, false},
      {2, "", "02", "第 2 话", "两个人的餐桌", true, false},
      {3, "", "03", "第 3 话", "瑞典的规则", true, false},
      {4, "", "04", "第 4 话", "宜家与肉丸", true, false},
      {5, "", "05", "第 5 话", "雨天不出门", true, false},
      {6, "", "06", "第 6 话", "夏日餐桌", false, true},
  };
}

}  // namespace manganana
