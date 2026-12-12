#include "data/dok_source.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <openssl/evp.h>

#include "json.hpp"

namespace manganana {
namespace {
using json = nlohmann::json;

std::string jsUnescape(const std::string& in) {
  std::string out;
  for (size_t i = 0; i < in.size(); ++i) {
    if (in[i] != '\\' || i + 1 >= in.size()) {
      out.push_back(in[i]);
      continue;
    }
    const char n = in[i + 1];
    if (n == '/') { out.push_back('/'); ++i; }
    else if (n == 'u' && i + 5 < in.size()) {
      const int v = std::strtol(in.substr(i + 2, 4).c_str(), nullptr, 16);
      out.push_back(static_cast<char>(v));
      i += 5;
    } else { out.push_back(n); ++i; }
  }
  return out;
}

std::string b64Decode(const std::string& in) {
  static int8_t tbl[256];
  static bool init = false;
  if (!init) {
    for (int i = 0; i < 256; ++i) tbl[i] = -1;
    const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; i < 64; ++i) tbl[(unsigned char)a[i]] = static_cast<int8_t>(i);
    init = true;
  }
  std::string out;
  int val = 0, bits = 0;
  for (unsigned char c : in) {
    if (c == '=') break;
    int8_t d = tbl[c];
    if (d < 0) continue;
    val = (val << 6) | d;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<char>((val >> bits) & 0xFF));
    }
  }
  return out;
}

std::string b64Encode(const std::string& in) {
  static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  size_t i = 0;
  while (i + 3 <= in.size()) {
    unsigned v = (static_cast<unsigned char>(in[i]) << 16) |
                 (static_cast<unsigned char>(in[i + 1]) << 8) |
                 static_cast<unsigned char>(in[i + 2]);
    out.push_back(tbl[(v >> 18) & 63]);
    out.push_back(tbl[(v >> 12) & 63]);
    out.push_back(tbl[(v >> 6) & 63]);
    out.push_back(tbl[v & 63]);
    i += 3;
  }
  if (in.size() - i == 1) {
    unsigned v = static_cast<unsigned char>(in[i]) << 16;
    out.push_back(tbl[(v >> 18) & 63]);
    out.push_back(tbl[(v >> 12) & 63]);
    out += "==";
  } else if (in.size() - i == 2) {
    unsigned v = (static_cast<unsigned char>(in[i]) << 16) |
                 (static_cast<unsigned char>(in[i + 1]) << 8);
    out.push_back(tbl[(v >> 18) & 63]);
    out.push_back(tbl[(v >> 12) & 63]);
    out.push_back(tbl[(v >> 6) & 63]);
    out.push_back('=');
  }
  return out;
}

bool aesDecrypt(const std::string& raw, std::string& out) {
  if (raw.size() < 32) return false;
  const unsigned char* iv = reinterpret_cast<const unsigned char*>(raw.data());
  const unsigned char* ct = iv + 16;
  const int ct_len = static_cast<int>(raw.size() - 16);
  static const char* key_text = "5V&RoR%Jf@pJPydF";
  unsigned char key[16];
  std::memcpy(key, key_text, 16);
  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  if (!ctx) return false;
  std::string plain(static_cast<size_t>(ct_len) + 32, '\0');
  int n1 = 0, n2 = 0;
  const bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_128_cbc(), nullptr, key, iv) == 1 &&
                  EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char*>(&plain[0]), &n1,
                                    ct, ct_len) == 1 &&
                  EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(&plain[0]) + n1,
                                      &n2) == 1;
  if (ok) {
    plain.resize(static_cast<size_t>(n1 + n2));
    out = std::move(plain);
  }
  EVP_CIPHER_CTX_free(ctx);
  return ok;
}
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

std::string trim(std::string s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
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

std::vector<Comic> parseItems(const std::string& html) {
  std::vector<Comic> out;
  size_t pos = 0;
  while (true) {
    const size_t a = html.find("class=\"comic-item\"", pos);
    if (a == std::string::npos) break;
    const size_t end = html.find("<div class=\"comic-item\"", a + 10);
    const std::string block = html.substr(a, (end == std::string::npos ? html.size() : end) - a);
    const size_t h = block.find("/manhua/");
    if (h == std::string::npos) { pos = a + 10; continue; }
    const size_t b = h + 8;
    size_t e = b;
    while (e < block.size() && (std::isalnum(static_cast<unsigned char>(block[e])) ||
                               block[e] == '_' || block[e] == '-')) ++e;
    Comic c;
    c.id = block.substr(b, e - b);
    const size_t h4 = block.find("<h4");
    if (h4 != std::string::npos) {
      const size_t gt = block.find('>', h4);
      c.title = textBetween(block, gt == std::string::npos ? h4 : gt, "", "</h4>");
    }
    if (c.title.empty()) c.title = attr(block, 0, "title");
    c.title = trim(c.title);
    c.cover = attr(block, block.find("data-original"), "data-original");
    if (c.cover.empty()) c.cover = attr(block, block.find("<img"), "src");
    const size_t nm = block.find("class=\"name");
    if (nm != std::string::npos) {
      const size_t gt = block.find('>', nm);
      c.last_ep = textBetween(block, gt == std::string::npos ? nm : gt, "", "</span>");
    }
    c.last_ep = trim(c.last_ep);
    if (!c.id.empty() && !c.title.empty()) out.push_back(std::move(c));
    pos = a + 10;
  }
  return out;
}
}  // namespace

bool DokSource::fetch(const std::string& path, std::string& body, std::string* err) {
  const std::vector<std::string> headers = {
      "Referer: https://www.duokanmh.com/",
      "Accept: text/html,application/xhtml+xml,*/*",
  };
  auto r = http_.get("https://www.duokanmh.com" + path, headers, 25, 120);
  if (!r.ok()) {
    if (err) *err = "多看漫画请求失败: status=" + std::to_string(r.status);
    return false;
  }
  body = std::move(r.body);
  return body.size() > 800;
}

bool DokSource::loadTab(int tab_id, int page, std::vector<Comic>& out,
                        std::string* err) {
  const char* base = tab_id == 1 ? "/paihang" : (tab_id == 2 ? "/fenlei" : "/lianzai");
  const std::string path = std::string(base) + "?page=" +
                           std::to_string(std::max(1, page));
  std::string body;
  if (!fetch(path, body, err)) return false;
  out = parseItems(body);
  return !out.empty();
}

bool DokSource::search(const std::string& query, int page,
                       std::vector<Comic>& out, std::string* err) {
  std::string body;
  if (!fetch("/search?q=" + urlEncode(query) + "&page=" +
                 std::to_string(std::max(1, page)), body, err)) return false;
  out = parseItems(body);
  return true;
}

bool DokSource::detail(const std::string& key, Comic& out, std::string* err) {
  std::string body;
  if (!fetch("/manhua/" + urlEncode(key), body, err)) return false;
  out = Comic{};
  out.id = key;
  const size_t h1 = body.find("<h1");
  out.title = textBetween(body, h1 == std::string::npos ? 0 : h1, "<span>", "</span>");
  out.cover = attr(body, body.find("comic-cover"), "data-original");
  out.summary = textBetween(body, 0, "name=\"description\" content=\"", "\"");
  const size_t cl = body.find("chapter-list");
  if (cl != std::string::npos) {
    size_t pos = cl;
    while (true) {
      const size_t a = body.find("/manhua/" + key + "/", pos);
      if (a == std::string::npos) break;
      const size_t b = a + 8 + key.size() + 1;
      size_t e = b;
      while (e < body.size() && std::isdigit(static_cast<unsigned char>(body[e]))) ++e;
      if (e == b) { pos = a + 8; continue; }
      Chapter ch;
      ch.key = body.substr(b, e - b);
      ch.index = std::atoi(ch.key.c_str());
      ch.title = "第" + ch.key + "话";
      char num[16];
      std::snprintf(num, sizeof(num), "%02d", ch.index);
      ch.number = num;
      out.chapters.push_back(std::move(ch));
      pos = e;
    }
  }
  std::sort(out.chapters.begin(), out.chapters.end(),
            [](const Chapter& a, const Chapter& b) { return a.index < b.index; });
  out.total_ep = static_cast<int>(out.chapters.size());
  if (!out.chapters.empty()) out.last_ep = out.chapters.back().title;
  out.status = "连载中";
  return !out.title.empty();
}

bool DokSource::chapterImages(const std::string& comic_key,
                              const std::string& chapter_key,
                              std::vector<std::string>& urls, std::string* err) {
  std::string body;
  if (!fetch("/manhua/" + urlEncode(comic_key) + "/" + urlEncode(chapter_key) + ".html",
             body, err))
    return false;
  const size_t p = body.find("var params");
  if (p == std::string::npos) {
    if (err) *err = "多看漫画章节页没有加密参数";
    return false;
  }
  const size_t q = body.find('\'', p);
  const size_t r = q == std::string::npos ? std::string::npos : body.find('\'', q + 1);
  if (q == std::string::npos || r == std::string::npos) {
    if (err) *err = "多看漫画章节参数格式异常";
    return false;
  }
  const std::string raw = b64Decode(jsUnescape(body.substr(q + 1, r - q - 1)));
  std::string plain;
  if (!aesDecrypt(raw, plain)) {
    if (err) *err = "多看漫画章节解密失败";
    return false;
  }
  try {
    const json j = json::parse(plain);
    std::string host;
    if (j.contains("images_hosts") && j["images_hosts"].is_array() &&
        !j["images_hosts"].empty()) {
      host = j["images_hosts"][0].get<std::string>();
      while (!host.empty() && host.back() == '/') host.pop_back();
    }
    const bool b64mode = j.value("images_base64", false);
    if (j.contains("chapter_images") && j["chapter_images"].is_array()) {
      for (const auto& v : j["chapter_images"]) {
        std::string u = v.get<std::string>();
        if (u.empty()) continue;
        if (!host.empty() && b64mode) {
          // The CDN expects the base64 path segment as-is and a duokanmh
          // Referer; decoding the path produces a 404.
          if (u.rfind("http", 0) != 0) u = host + "/" + u;
        } else if (!host.empty() && u.rfind("http", 0) != 0) {
          if (u[0] != '/') u = "/" + u;
          u = host + u;
        } else if (u.rfind("//", 0) == 0) {
          u = "https:" + u;
        }
        urls.push_back(std::move(u));
      }
    }
    return !urls.empty();
  } catch (const std::exception& e) {
    if (err) *err = std::string("多看漫画章节 JSON 失败: ") + e.what();
    return false;
  }
}

}  // namespace manganana
