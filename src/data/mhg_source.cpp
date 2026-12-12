#include "data/mhg_source.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "data/lzstring.hpp"
#include "data/unpacker.hpp"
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

std::string textBetween(const std::string& html, size_t pos, const std::string& open,
                        const std::string& close) {
  const size_t b = html.find(open, pos);
  if (b == std::string::npos) return {};
  const size_t s = b + open.size();
  const size_t e = html.find(close, s);
  return e == std::string::npos ? std::string() : html.substr(s, e - s);
}

std::vector<Comic> parseCards(const std::string& html) {
  std::vector<Comic> out;
  size_t pos = 0;
  while (true) {
    const size_t c = html.find("class=\"bcover\"", pos);
    if (c == std::string::npos) break;
    const size_t end = html.find("</li>", c);
    if (end == std::string::npos) break;
    const std::string block = html.substr(c, end - c);
    const std::string href = attr(block, 0, "href");
    const size_t idb = href.find("/comic/");
    if (idb == std::string::npos) { pos = end + 5; continue; }
    const size_t ide = href.find('/', idb + 7);
    Comic comic;
    comic.id = href.substr(idb + 7, ide == std::string::npos ? std::string::npos
                                                             : ide - idb - 7);
    comic.title = attr(block, 0, "title");
    std::string cover = attr(block, 0, "src");
    if (cover.rfind("//", 0) == 0) cover = "https:" + cover;
    comic.cover = cover;
    std::string last = textBetween(block, 0, "class=\"tt\">", "</span>");
    const std::string prefix = "更新至";
    if (last.rfind(prefix, 0) == 0) last = last.substr(prefix.size());
    comic.last_ep = last;
    if (!comic.id.empty() && !comic.title.empty()) out.push_back(std::move(comic));
    pos = end + 5;
  }
  return out;
}

std::string percentPath(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '/' || c == '.' || c == '-' || c == '_' || c == '~')
      out.push_back(static_cast<char>(c));
    else {
      out.push_back('%');
      out.push_back(hex[c >> 4]);
      out.push_back(hex[c & 15]);
    }
  }
  return out;
}

bool isB64Char(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
         (c >= '0' && c <= '9') || c == '+' || c == '/' || c == '=';
}


size_t matchParen(const std::string& s, size_t open_pos) {
  int depth = 0;
  size_t i = open_pos;
  while (i < s.size()) {
    const char c = s[i];
    if (c == '\'' || c == '"' || c == '`') {
      const char q = c;
      ++i;
      while (i < s.size()) {
        if (s[i] == '\\') { i += 2; continue; }
        if (s[i] == q) { ++i; break; }
        ++i;
      }
      continue;
    }
    if (c == '/' && i + 1 < s.size()) {
      if (s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') ++i; continue; }
      if (s[i + 1] == '*') {
        const size_t e = s.find("*/", i + 2);
        i = e == std::string::npos ? s.size() : e + 2;
        continue;
      }
    }
    if (c == '(') ++depth;
    else if (c == ')') { --depth; if (depth == 0) return i; }
    ++i;
  }
  return std::string::npos;
}

bool extractImgCode(const std::string& html, std::string& out) {
  size_t from = 0;
  while (true) {
    const size_t w = html.find("window[\"", from);
    if (w == std::string::npos) return false;
    const size_t close = html.find("\"](", w);
    if (close == std::string::npos) return false;
    const size_t start = close + 2;
    const size_t pe = matchParen(html, start);
    if (pe == std::string::npos) { from = close + 6; continue; }
    const std::string cand = html.substr(start + 1, pe - start - 1);
    if (cand.find("function(p,a,c,k,e,d){") != std::string::npos) {
      out = cand;
      return true;
    }
    from = pe;
  }
}

std::string replaceLzDict(const std::string& img) {
  std::string out;
  const size_t n = img.size();
  size_t i = 0;
  while (i < n) {
    const char q = img[i];
    if (q != '\'' && q != '"') { out.push_back(img[i++]); continue; }
    size_t j = i + 1;
    while (j < n && isB64Char(img[j])) ++j;
    const size_t blen = j - i - 1;
    if (blen < 16 || j >= n || img[j] != q) { out.push_back(img[i++]); continue; }
    size_t k = j + 1;
    if (k >= n || img[k] != '[') { out.push_back(img[i++]); continue; }
    size_t q2 = k + 1;
    if (q2 >= n || (img[q2] != '\'' && img[q2] != '"')) { out.push_back(img[i++]); continue; }
    const char qc = img[q2];
    const size_t e2 = img.find(qc, q2 + 1);
    if (e2 == std::string::npos || e2 + 1 >= n || img[e2 + 1] != ']') {
      out.push_back(img[i++]); continue;
    }
    const size_t k2 = e2 + 2;
    if (k2 >= n || img[k2] != '(') { out.push_back(img[i++]); continue; }
    const size_t q3 = k2 + 1;
    if (q3 >= n || (img[q3] != '\'' && img[q3] != '"')) { out.push_back(img[i++]); continue; }
    const char qc3 = img[q3];
    const size_t e3 = img.find(qc3, q3 + 1);
    if (e3 == std::string::npos) { out.push_back(img[i++]); continue; }
    const std::string b64 = img.substr(i + 1, blen);
    const std::string dec = lzDecompressFromBase64(b64);
    out += "'";
    out += dec;
    out += "'.split('|')";
    i = e3 + 2;
  }
  return out;
}

std::string unescapeQuotes(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\'') {
      out += '-';
      ++i;
    } else {
      out += s[i];
    }
  }
  return out;
}
}  // namespace

bool MhgSource::fetch(const std::string& path, std::string& body, std::string* err) {
  const std::vector<std::string> headers = {
      "Referer: https://www.manhuagui.com/",
      "Accept: text/html,application/xhtml+xml,*/*",
      "Cookie: isAdult=1",
  };
  auto r = http_.get("https://www.manhuagui.com" + path, headers, 6, 60);
  if (!r.ok()) {
    if (err) *err = "漫画柜请求失败: " + r.error;
    return false;
  }
  body = std::move(r.body);
  return body.size() > 400;
}

bool MhgSource::loadTab(int tab_id, int page, std::vector<Comic>& out,
                        std::string* err) {
  const char* kind = tab_id == 1 ? "update" : (tab_id == 2 ? "index" : "view");
  std::string body;
  if (!fetch(std::string("/list/") + kind + "_p" + std::to_string(std::max(1, page)) +
                 ".html", body, err))
    return false;
  out = parseCards(body);
  return !out.empty();
}

bool MhgSource::search(const std::string& query, int page,
                       std::vector<Comic>& out, std::string* err) {
  std::string body;
  if (!fetch("/s/" + urlEncode(query) + "_p" + std::to_string(std::max(1, page)) +
                 ".html", body, err)) return false;
  out = parseCards(body);
  return true;
}

bool MhgSource::detail(const std::string& key, Comic& out, std::string* err) {
  std::string body;
  if (!fetch("/comic/" + urlEncode(key) + "/", body, err)) return false;
  out = Comic{};
  out.id = key;
  out.title = textBetween(body, 0, "<h1>", "</h1>");
  const size_t intro = body.find("intro-all");
  if (intro != std::string::npos) out.summary = textBetween(body, intro, "<p>", "</p>");
  const size_t cover = body.find("book-cover");
  if (cover != std::string::npos) {
    std::string c = attr(body, cover, "src");
    if (c.rfind("//", 0) == 0) c = "https:" + c;
    out.cover = c;
  }
  const size_t author = body.find("作者：");
  if (author != std::string::npos) {
    const size_t atag = body.find("<a", author);
    if (atag != std::string::npos) {
      const size_t gt = body.find('>', atag);
      const size_t close = body.find("</a>", gt);
      if (gt != std::string::npos && close != std::string::npos)
        out.author = body.substr(gt + 1, close - gt - 1);
    }
  }
  const size_t cl = body.find("chapter-list");
  if (cl == std::string::npos) return false;
  size_t pos = cl;
  int n = 0;
  while (true) {
    const size_t a = body.find("<a href=\"/comic/" + key + "/", pos);
    if (a == std::string::npos) break;
    const std::string href = attr(body, a, "href");
    const size_t slash = href.rfind('/');
    const size_t dot = href.find('.', slash);
    if (slash == std::string::npos || dot == std::string::npos) { pos = a + 4; continue; }
    Chapter ch;
    ch.key = href.substr(slash + 1, dot - slash - 1);
    ch.title = attr(body, a, "title");
    const bool is_chapter = ch.title.find("话") != std::string::npos &&
                            ch.title.find("卷") == std::string::npos &&
                            ch.title.find("附录") == std::string::npos &&
                            ch.title.find("动画") == std::string::npos;
    if (!is_chapter) { pos = a + 4; continue; }
    const size_t di = ch.title.find_first_of("0123456789");
    ch.index = di == std::string::npos ? ++n : std::atoi(ch.title.c_str() + di);
    if (ch.index <= 0) ch.index = ++n;
    char num[8];
    std::snprintf(num, sizeof(num), "%02d", ch.index);
    ch.number = num;
    out.chapters.push_back(std::move(ch));
    pos = a + 4;
  }
  // MHG returns newest first; normalize to ascending chapter number.
  std::sort(out.chapters.begin(), out.chapters.end(),
            [](const Chapter& a, const Chapter& b) { return a.index < b.index; });
  out.total_ep = static_cast<int>(out.chapters.size());
  if (!out.chapters.empty()) out.last_ep = out.chapters.back().title;
  return !out.title.empty();
}

bool MhgSource::chapterImages(const std::string& comic_key,
                              const std::string& chapter_key,
                              std::vector<std::string>& urls, std::string* err) {
  std::string html;
  if (!fetch("/comic/" + urlEncode(comic_key) + "/" + urlEncode(chapter_key) + ".html",
             html, err))
    return false;
  if (html.find("erroraudit_show") != std::string::npos) {
    if (err) *err = "漫画柜章节被下架/审核";
    return false;
  }
  std::string code;
  if (!extractImgCode(html, code)) {
    if (err) *err = "漫画柜找不到章节图片数据";
    return false;
  }
  code = unescapeQuotes(replaceLzDict(code));
  const std::string decoded = packerUnpack(code);
  const size_t a = decoded.find('{');
  const size_t b = decoded.rfind('}');
  if (a == std::string::npos || b == std::string::npos || b <= a) {
    if (err) *err = "漫画柜章节 JSON 提取失败";
    return false;
  }
  try {
    const json j = json::parse(decoded.substr(a, b - a + 1));
    if (!j.contains("files") || !j["files"].is_array() || j["files"].empty() ||
        !j.contains("path")) {
      if (err) *err = "漫画柜章节没有图片";
      return false;
    }
    std::string e_param, m_param;
    if (j.contains("sl") && j["sl"].is_object()) {
      if (j["sl"].contains("e") && j["sl"]["e"].is_number())
        e_param = std::to_string(j["sl"]["e"].get<long long>());
      m_param = j["sl"].value("m", "");
    }
    const std::string base_path = percentPath(j["path"].get<std::string>());
    for (const auto& f : j["files"]) {
      std::string name = f.get<std::string>();
      if (name.size() > 5 && name.compare(name.size() - 5, 5, ".webp") == 0)
        name.erase(name.size() - 5);
      std::string u = "https://i.hamreus.com" + base_path + percentPath(name);
      if (!e_param.empty()) u += "?e=" + e_param;
      if (!m_param.empty()) u += (e_param.empty() ? "?m=" : "&m=") + m_param;
      urls.push_back(std::move(u));
    }
    return !urls.empty();
  } catch (const std::exception& e) {
    if (err) *err = std::string("漫画柜章节 JSON 失败: ") + e.what();
    return false;
  }
}

}  // namespace manganana
