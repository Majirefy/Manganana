#pragma once

#include <string>
#include <vector>

#include "data/source.hpp"
#include "net/http.hpp"

namespace manganana {

class GzmSource final : public ComicSource {
 public:
  [[nodiscard]] std::string name() const override { return "瓜子漫画"; }
  [[nodiscard]] std::vector<SourceTab> tabs() const override {
    return {{"更新", 0}, {"排行", 1}, {"分类", 2}};
  }
  bool loadTab(int tab_id, int page, std::vector<Comic>& out,
               std::string* err) override;
  bool search(const std::string& query, int page, std::vector<Comic>& out,
              std::string* err) override;
  bool detail(const std::string& key, Comic& out, std::string* err) override;
  bool chapterImages(const std::string& comic_key, const std::string& chapter_key,
                     std::vector<std::string>& urls, std::string* err) override;

 private:
  bool fetch(const std::string& path, std::string& body, std::string* err);
  net::HttpClient http_;
};

}  // namespace manganana
