#include "data/pinyin_ime.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_set>

namespace manganana {
namespace {
std::uint32_t readLe32(const unsigned char* p) {
  return static_cast<std::uint32_t>(p[0]) |
         (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) |
         (static_cast<std::uint32_t>(p[3]) << 24);
}
}  // namespace

PinyinIme& PinyinIme::instance() {
  static PinyinIme ime;
  return ime;
}

PinyinIme::PinyinIme() {
  std::ifstream in("assets/pinyin.dat", std::ios::binary);
  if (!in) return;
  std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)),
                                  std::istreambuf_iterator<char>());
  if (data.size() < 8 || data[0] != 'P' || data[1] != 'I' || data[2] != 'N' ||
      data[3] != '1')
    return;
  const std::uint32_t count = readLe32(data.data() + 4);
  std::size_t off = 8;
  entries_.reserve(std::min<std::uint32_t>(count, 60000));
  for (std::uint32_t i = 0; i < count && off < data.size(); ++i) {
    const std::size_t pl = data[off++];
    if (off + pl > data.size()) break;
    std::string pinyin(reinterpret_cast<const char*>(data.data() + off), pl);
    off += pl;
    if (off >= data.size()) break;
    const std::size_t wl = data[off++];
    if (off + wl > data.size()) break;
    std::string word(reinterpret_cast<const char*>(data.data() + off), wl);
    off += wl;
    if (!pinyin.empty() && !word.empty())
      entries_.push_back({std::move(pinyin), std::move(word)});
  }
  order_.resize(entries_.size());
  for (std::size_t i = 0; i < entries_.size(); ++i) order_[i] = i;
  std::stable_sort(order_.begin(), order_.end(), [&](std::size_t a, std::size_t b) {
    return entries_[a].pinyin < entries_[b].pinyin;
  });
  for (const auto& entry : entries_) {
    if (entry.word.size() != 3) continue;
    auto& list = chars_[entry.pinyin];
    if (list.size() < 8 &&
        std::find(list.begin(), list.end(), entry.word) == list.end())
      list.push_back(entry.word);
  }
}

std::vector<std::string> PinyinIme::candidates(const std::string& buffer,
                                               std::size_t limit) const {
  std::vector<std::string> out;
  std::string key;
  key.reserve(buffer.size());
  for (unsigned char ch : buffer)
    if (std::isalpha(ch)) key.push_back(static_cast<char>(std::tolower(ch)));
  if (key.empty()) return out;
  std::unordered_set<std::string> seen;
  auto addWord = [&](const std::string& word) {
    if (word.empty() || !seen.insert(word).second) return;
    out.push_back(word);
  };
  // Phrase entries from the Bilinana dictionary come first.
  auto it = std::lower_bound(order_.begin(), order_.end(), key,
                             [&](std::size_t idx, const std::string& k) {
                               return entries_[idx].pinyin < k;
                             });
  for (; it != order_.end(); ++it) {
    const auto& entry = entries_[*it];
    if (entry.pinyin.size() < key.size() ||
        entry.pinyin.compare(0, key.size(), key) != 0)
      break;
    addWord(entry.word);
    if (out.size() >= limit) return out;
  }

  // For multi-syllable pinyin, build real two-character combinations from the
  // per-syllable character candidates. This mirrors the compact candidate row
  // used by Bilinana for inputs like "bei ou".
  auto charsFor = [&](const std::string& py) -> std::vector<std::string> {
    auto found = chars_.find(py);
    return found == chars_.end() ? std::vector<std::string>{}
                                 : found->second;
  };
  std::string spaced = buffer;
  std::vector<std::string> syllables;
  {
    std::string cur;
    for (unsigned char ch : spaced) {
      if (ch == ' ') {
        if (!cur.empty()) syllables.push_back(cur);
        cur.clear();
      } else if (std::isalpha(ch)) {
        cur.push_back(static_cast<char>(std::tolower(ch)));
      }
    }
    if (!cur.empty()) syllables.push_back(cur);
  }
  auto addCombos = [&](const std::string& a, const std::string& b) {
    const auto ca = charsFor(a);
    const auto cb = charsFor(b);
    for (const auto& x : ca)
      for (const auto& y : cb) {
        addWord(x + y);
        if (out.size() >= limit) return;
      }
  };
  if (syllables.size() >= 2) {
    addCombos(syllables[0], syllables[1]);
  } else {
    for (std::size_t i = 1; i + 1 < key.size(); ++i) {
      const std::string a = key.substr(0, i);
      const std::string b = key.substr(i);
      if (charsFor(a).empty() || charsFor(b).empty()) continue;
      addCombos(a, b);
      if (out.size() >= limit) break;
    }
  }
  return out;
}

}  // namespace manganana
