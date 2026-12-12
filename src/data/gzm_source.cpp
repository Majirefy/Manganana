#include "data/gzm_source.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

#include "json.hpp"

namespace manganana {
namespace {
using json = nlohmann::json;

std::string urlEncode(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
      out.push_back(static_cast<char>(c));
    else {
      out.push_back('%');
      out.push_back(hex[c >> 4]);
      out.push_back(hex[c & 15]);
    }
  }
  return out;
}

std::string attr(const std::string& html, size_t pos, const std::string& name) {
  const std::string needle = name + "=\"";
  const size_t p = html.find(needle, pos);
  if (p == std::string::npos) return {};
  const size_t b = p + needle.size();
  const size_t e = html.find('"', b);
  return e == std::string::npos ? std::string() : html.substr(b, e - b);
}

std::string stripTags(std::string s) {
  std::string out;
  bool tag = false;
  for (char c : s) {
    if (c == '<') { tag = true; continue; }
    if (c == '>') { tag = false; continue; }
    if (!tag) out.push_back(c);
  }
  return out;
}

std::string textBetween(const std::string& html, size_t pos, const std::string& open,
                        const std::string& close) {
  const size_t b = html.find(open, pos);
  if (b == std::string::npos) return {};
  const size_t s = b + open.size();
  const size_t e = html.find(close, s);
  return e == std::string::npos ? std::string() : stripTags(html.substr(s, e - s));
}

int numberIn(const std::string& s) {
  const size_t p = s.find_first_of("0123456789");
  return p == std::string::npos ? 0 : std::atoi(s.c_str() + p);
}

std::vector<Comic> parseArticles(const std::string& html) {
  std::vector<Comic> out;
  size_t pos = 0;
  while (true) {
    const size_t a = html.find("<article", pos);
    if (a == std::string::npos) break;
    const size_t end = html.find("</article>", a);
    if (end == std::string::npos) break;
    const std::string block = html.substr(a, end - a);
    const size_t c = block.find("comic.php?id=");
    if (c == std::string::npos) { pos = end + 10; continue; }
    const size_t b = c + 13;
    size_t e = b;
    while (e < block.size() && std::isdigit(static_cast<unsigned char>(block[e]))) ++e;
    Comic comic;
    comic.id = block.substr(b, e - b);
    if (comic.id.empty()) { pos = end + 10; continue; }
    comic.title = textBetween(block, 0, "<h2", "</h2>");
    if (comic.title.empty()) comic.title = textBetween(block, 0, "<h3", "</h3>");
    std::string cover = attr(block, block.find("<img"), "src");
    if (cover.rfind("//", 0) == 0) cover = "https:" + cover;
    comic.cover = cover;
    comic.last_ep = textBetween(block, 0, "<p>", "</p>");
    if (comic.last_ep.empty()) comic.last_ep = textBetween(block, 0, "class=\"meta\">", "</div>");
    if (comic.last_ep.empty()) comic.last_ep = textBetween(block, 0, "<small>", "</small>");
    out.push_back(std::move(comic));
    pos = end + 10;
  }
  return out;
}

std::vector<Chapter> parseJsonLdChapters(const std::string& html) {
  std::vector<Chapter> out;
  size_t pos = 0;
  while (true) {
    const size_t c = html.find("chapter.php?id=", pos);
    if (c == std::string::npos) break;
    const size_t b = c + 15;
    size_t e = b;
    while (e < html.size() && std::isdigit(static_cast<unsigned char>(html[e]))) ++e;
    if (e == b) { pos = c + 15; continue; }
    Chapter ch;
    ch.key = html.substr(b, e - b);
    const size_t name = html.find("\"name\":\"", e);
    if (name != std::string::npos && name < e + 160) {
      const size_t ns = name + 8;
      const size_t ne = html.find('"', ns);
      if (ne != std::string::npos) ch.title = html.substr(ns, ne - ns);
    }
    ch.index = numberIn(ch.title);
    char num[8];
    std::snprintf(num, sizeof(num), "%02d", ch.index);
    ch.number = num;
    out.push_back(std::move(ch));
    pos = e;
  }
  std::vector<Chapter> merged;
  for (const auto& ch : out) {
    auto it = std::find_if(merged.begin(), merged.end(),
                           [&](const Chapter& x) { return x.key == ch.key; });
    if (it == merged.end()) {
      merged.push_back(ch);
    } else if (it->title.empty() && !ch.title.empty()) {
      *it = ch;
    }
  }
  std::sort(merged.begin(), merged.end(), [](const Chapter& a, const Chapter& b) {
    return a.index < b.index;
  });
  return merged;
}
}  // namespace

bool GzmSource::fetch(const std::string& path, std::string& body, std::string* err) {
  const std::vector<std::string> headers = {
      "Referer: https://www.guazimanhua.com/",
      "Accept: text/html,application/xhtml+xml,*/*",
  };
  auto r = http_.get("https://www.guazimanhua.com" + path, headers, 25, 120);
  if (!r.ok()) {
    if (err) *err = "瓜子漫画请求失败: " + r.error + " status=" +
                           std::to_string(r.status);
    return false;
  }
  body = std::move(r.body);
  return body.size() > 800;
}

bool GzmSource::loadTab(int tab_id, int page, std::vector<Comic>& out,
                        std::string* err) {
  const char* base = tab_id == 1 ? "/top.php" : "/update.php";
  const std::string path = std::string(base) + "?page=" +
                           std::to_string(std::max(1, page));
  std::string body;
  if (!fetch(path, body, err)) return false;
  out = parseArticles(body);
  return !out.empty();
}

bool GzmSource::search(const std::string& query, int page,
                       std::vector<Comic>& out, std::string* err) {
  std::string body;
  if (!fetch("/category.php?keyword=" + urlEncode(query) + "&page=" +
                 std::to_string(std::max(1, page)), body, err))
    return false;
  out = parseArticles(body);
  return true;
}

bool GzmSource::detail(const std::string& key, Comic& out, std::string* err) {
  std::string body;
  if (!fetch("/comic.php?id=" + urlEncode(key), body, err)) return false;
  out = Comic{};
  out.id = key;
  out.title = textBetween(body, 0, "mobile-comic-title\">", "</div>");
  out.summary = textBetween(body, 0, "mobile-comic-desc\">", "</p>");
  std::string cover = attr(body, body.find("mobile-comic-cover"), "src");
  if (cover.rfind("//", 0) == 0) cover = "https:" + cover;
  out.cover = cover;
  out.chapters = parseJsonLdChapters(body);
  out.total_ep = static_cast<int>(out.chapters.size());
  if (!out.chapters.empty()) out.last_ep = out.chapters.back().title;
  out.status = "连载中";
  return !out.title.empty();
}

bool GzmSource::chapterImages(const std::string& comic_key,
                              const std::string& chapter_key,
                              std::vector<std::string>& urls, std::string* err) {
  (void)comic_key;
  std::string body;
  if (!fetch("/chapter.php?id=" + urlEncode(chapter_key), body, err)) return false;
  size_t pos = body.find("reading-image");
  if (pos == std::string::npos) {
    if (err) *err = "瓜子漫画章节图片容器未找到";
    return false;
  }
  while (true) {
    const size_t img = body.find("<img", pos);
    if (img == std::string::npos) break;
    const size_t end = body.find('>', img);
    if (end == std::string::npos) break;
    const std::string tag = body.substr(img, end - img + 1);
    if (tag.find("reading-image") != std::string::npos) {
      std::string src = attr(tag, 0, "src");
      if (src.rfind("//", 0) == 0) src = "https:" + src;
      if (src.find("http") == 0) urls.push_back(src);
    }
    pos = end + 1;
  }
  return !urls.empty();
}

}  // namespace manganana
