#include "data/copy_source.hpp"

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <chrono>
#include <thread>

#include "json.hpp"

namespace manganana {
namespace {
using json = nlohmann::json;

const std::vector<std::string> kHosts = {
    "api.copy202601.com", "api.copy4000.com", "api.mangacopy.com",
    "mapi.copy20.com", "api.manga2025.com",
};

std::string urlEncode(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(hex[c >> 4]);
      out.push_back(hex[c & 15]);
    }
  }
  return out;
}

std::string joinNames(const json& arr) {
  std::string out;
  if (!arr.is_array()) return out;
  for (const auto& e : arr) {
    std::string n = e.value("name", "");
    if (n.empty()) continue;
    if (!out.empty()) out += "、";
    out += n;
    if (out.size() > 120) break;
  }
  return out;
}

Comic parseComic(const json& raw) {
  json o = raw;
  if (o.contains("comic") && o["comic"].is_object()) o = o["comic"];
  Comic c;
  c.id = o.value("path_word", "");
  c.title = o.value("name", "");
  c.author = joinNames(o.value("author", json::array()));
  c.tags = joinNames(o.value("theme", json::array()));
  c.summary = o.value("brief", "");
  c.cover = o.value("cover", "");
  if (o.contains("status") && o["status"].is_object())
    c.status = o["status"].value("display", "");
  if (o.contains("last_chapter") && o["last_chapter"].is_object()) {
    c.last_ep = o["last_chapter"].value("name", "");
  }
  if (c.last_ep.empty()) c.last_ep = o.value("datetime_updated", "");
  if (o.contains("total") && o["total"].is_number_integer())
    c.total_ep = o["total"].get<int>();
  return c;
}
}  // namespace

CopySource::CopySource() = default;

bool CopySource::fetchJson(const std::string& path, std::string& body,
                           std::string* err) {
  // CopyManga asks clients to keep at least 2.5s between API calls.
  static auto last = std::chrono::steady_clock::time_point{};
  const auto now = std::chrono::steady_clock::now();
  const auto gap = std::chrono::milliseconds(2500) - (now - last);
  if (gap > std::chrono::milliseconds(0)) std::this_thread::sleep_for(gap);

  const std::vector<std::string> headers = {
      "Version: 2025.11.21", "Region: 0", "Webp: 0", "platform: 1",
      "Origin: https://www.mangacopy.com",
      "Referer: https://www.mangacopy.com/",
      "Accept: application/json",
  };
  for (const auto& host : kHosts) {
    auto r = http_.get("https://" + host + path, headers, 25, 120);
    if (!r.ok()) continue;
    try {
      json j = json::parse(r.body);
      if (j.value("code", 0) == 200) {
        body = r.body;
        last = std::chrono::steady_clock::now();
        return true;
      }
    } catch (const std::exception&) {
      // try next domain
    }
  }
  if (err) *err = "拷贝漫画接口失败（域名或风控）";
  return false;
}

bool CopySource::loadTab(int tab_id, int page, std::vector<Comic>& out,
                         std::string* err) {
  const int offset = std::max(0, page - 1) * 21;
  std::string path;
  if (tab_id == 0) {
    path = "/api/v3/comics?limit=21&offset=" + std::to_string(offset) +
           "&ordering=-datetime_modifier&_update=true";
  } else if (tab_id == 1) {
    path = "/api/v3/update/newest?limit=21&offset=" + std::to_string(offset) +
           "&_update=true";
  } else {
    path = "/api/v3/comics?limit=21&offset=" + std::to_string(offset) +
           "&ordering=-datetime_created&_update=true";
  }
  std::string body;
  if (!fetchJson(path, body, err)) return false;
  try {
    const json j = json::parse(body);
    const auto& list = j["results"]["list"];
    out.clear();
    for (const auto& item : list) {
      Comic c = parseComic(item);
      if (!c.id.empty()) out.push_back(std::move(c));
    }
    return !out.empty();
  } catch (const std::exception& e) {
    if (err) *err = std::string("拷贝漫画栏目解析失败: ") + e.what();
    return false;
  }
}

bool CopySource::search(const std::string& query, int page,
                        std::vector<Comic>& out, std::string* err) {
  const int offset = std::max(0, page - 1) * 21;
  const std::string path =
      "/api/v3/search/comic?limit=21&offset=" + std::to_string(offset) +
      "&q=" + urlEncode(query) + "&_update=true";
  std::string body;
  if (!fetchJson(path, body, err)) return false;
  try {
    const json j = json::parse(body);
    const auto& list = j["results"]["list"];
    out.clear();
    for (const auto& item : list) {
      Comic c = parseComic(item);
      if (!c.id.empty()) out.push_back(std::move(c));
    }
    return true;
  } catch (const std::exception& e) {
    if (err) *err = std::string("拷贝漫画搜索解析失败: ") + e.what();
    return false;
  }
}

bool CopySource::chapterImages(const std::string& comic_key,
                               const std::string& chapter_key,
                               std::vector<std::string>& urls, std::string* err) {
  std::string body;
  if (!fetchJson("/api/v3/comic/" + urlEncode(comic_key) + "/chapter2/" +
                     urlEncode(chapter_key) + "?_update=true",
                 body, err))
    return false;
  try {
    const json j = json::parse(body);
    const auto& ch = j["results"]["chapter"];
    const auto& contents = ch["contents"];
    const auto& words = ch["words"];
    urls.clear();
    if (words.is_array() && !words.empty()) {
      for (const auto& w : words) {
        const int idx = w.get<int>();
        if (idx >= 0 && idx < static_cast<int>(contents.size()))
          urls.push_back(contents[idx].value("url", ""));
      }
    } else {
      for (const auto& c : contents) urls.push_back(c.value("url", ""));
    }
    urls.erase(std::remove(urls.begin(), urls.end(), std::string{}), urls.end());
    return !urls.empty();
  } catch (const std::exception& e) {
    if (err) *err = std::string("拷贝漫画章节图片解析失败: ") + e.what();
    return false;
  }
}

bool CopySource::detail(const std::string& key, Comic& out, std::string* err) {
  std::string body;
  if (!fetchJson("/api/v3/comic2/" + urlEncode(key), body, err)) return false;
  try {
    const json j = json::parse(body);
    out = parseComic(j["results"]["comic"]);
    std::string group = "default";
    if (j["results"].contains("groups") && j["results"]["groups"].is_object() &&
        !j["results"]["groups"].empty()) {
      group = j["results"]["groups"].begin().key();
    }
    std::string chapters_body;
    const std::string chapter_path =
        "/api/v3/comic/" + urlEncode(key) + "/group/" + urlEncode(group) +
        "/chapters?limit=500&offset=0&_update=true";
    if (fetchJson(chapter_path, chapters_body, err)) {
      try {
        const json cj = json::parse(chapters_body);
        const auto& list = cj["results"]["list"];
        int n = 0;
        for (const auto& e : list) {
          Chapter ch;
          ch.index = e.value("index", n) + 1;
          ch.key = e.value("uuid", "");
          char num[8];
          std::snprintf(num, sizeof(num), "%02d", ch.index);
          ch.number = num;
          ch.title = e.value("name", "");
          ch.sub = "";
          out.chapters.push_back(std::move(ch));
          ++n;
        }
        std::stable_sort(out.chapters.begin(), out.chapters.end(),
                         [](const Chapter& a, const Chapter& b) {
                           return a.index < b.index;
                         });
        out.total_ep = static_cast<int>(out.chapters.size());
      } catch (const std::exception&) {
        // Keep the basic detail if the chapter endpoint changes.
      }
    }
    if (out.total_ep <= 0 && j["results"].contains("groups") &&
        j["results"]["groups"].contains(group)) {
      out.total_ep = j["results"]["groups"][group].value("count", 0);
    }
    return !out.id.empty();
  } catch (const std::exception& e) {
    if (err) *err = std::string("拷贝漫画详情解析失败: ") + e.what();
    return false;
  }
}

}  // namespace manganana
