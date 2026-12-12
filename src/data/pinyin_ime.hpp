#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace manganana {

class PinyinIme {
 public:
  static PinyinIme& instance();
  std::vector<std::string> candidates(const std::string& buffer,
                                      std::size_t limit = 8) const;

 private:
  PinyinIme();
  struct Entry {
    std::string pinyin;
    std::string word;
  };
  std::vector<Entry> entries_;
  std::vector<std::size_t> order_;
  std::unordered_map<std::string, std::vector<std::string>> chars_;
};

}  // namespace manganana
