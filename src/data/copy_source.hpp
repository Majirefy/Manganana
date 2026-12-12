#pragma once

#include <string>
#include <vector>

#include "data/source.hpp"
#include "net/http.hpp"

namespace manganana {

class CopySource final : public ComicSource {
 public:
  CopySource();
  [[nodiscard]] std::string name() const override { return "拷贝漫画"; }
  [[nodiscard]] std::vector<SourceTab> tabs() const override {
    return {{"人气", 0}, {"更新", 1}, {"新作", 2}};
  }
  bool loadTab(int tab_id, int page, std::vector<Comic>& out,
               std::string* err) override;
  bool search(const std::string& query, int page, std::vector<Comic>& out,
              std::string* err) override;
  bool detail(const std::string& key, Comic& out, std::string* err) override;
  bool chapterImages(const std::string& comic_key, const std::string& chapter_key,
                     std::vector<std::string>& urls, std::string* err) override;

 private:
  bool fetchJson(const std::string& path, std::string& body, std::string* err);
  net::HttpClient http_;
};

}  // namespace manganana
