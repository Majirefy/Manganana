#pragma once

#include <string>
#include <vector>

#include "data/models.hpp"

namespace manganana {

struct SourceTab {
  std::string label;
  int id = 0;
};

class ComicSource {
 public:
  virtual ~ComicSource() = default;
  [[nodiscard]] virtual std::string name() const = 0;
  [[nodiscard]] virtual std::vector<SourceTab> tabs() const = 0;
  virtual bool loadTab(int tab_id, int page, std::vector<Comic>& out,
                      std::string* err) = 0;
  virtual bool search(const std::string& query, int page,
                      std::vector<Comic>& out, std::string* err) = 0;
  virtual bool detail(const std::string& key, Comic& out, std::string* err) = 0;
  virtual bool chapterImages(const std::string& comic_key, const std::string& chapter_key,
                             std::vector<std::string>& urls, std::string* err) {
    (void)comic_key; (void)chapter_key; (void)urls;
    if (err) *err = "该源暂不支持章节图片";
    return false;
  }
};

}  // namespace manganana
