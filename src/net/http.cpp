#include "net/http.hpp"

#include <curl/curl.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <fstream>
#include <mutex>
#include <sstream>
#include <system_error>

namespace manganana::net {
namespace {
std::once_flag g_curl_init;
void ensureCurl() {
  std::call_once(g_curl_init, [] {
    curl_global_init(CURL_GLOBAL_DEFAULT);
  });
}
size_t writeBody(char* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  out->append(ptr, size * nmemb);
  return size * nmemb;
}

std::string cachePath(const std::string& url) {
  const std::size_t h = std::hash<std::string>{}(url);
  std::filesystem::create_directories("cache/http");
  char name[64];
  std::snprintf(name, sizeof(name), "cache/http/%016llx.txt",
                static_cast<unsigned long long>(h));
  return name;
}

bool readCache(const std::string& path, int ttl_sec, std::string& body) {
  if (ttl_sec <= 0) return false;
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return false;
  const auto now = std::filesystem::file_time_type::clock::now();
  const auto mtime = std::filesystem::last_write_time(path, ec);
  if (ec) return false;
  const auto age = std::chrono::duration_cast<std::chrono::seconds>(now - mtime).count();
  if (age > ttl_sec) return false;
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  body = ss.str();
  return true;
}

void writeCache(const std::string& path, const std::string& body) {
  std::filesystem::create_directories("cache/http");
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (out) out.write(body.data(), static_cast<std::streamsize>(body.size()));
}
}  // namespace

HttpClient::HttpClient() { ensureCurl(); }
HttpClient::~HttpClient() = default;

HttpResult HttpClient::get(const std::string& url,
                           const std::vector<std::string>& headers, int timeout_sec,
                           int cache_ttl_sec) {
  HttpResult out;
  const std::string cp = cachePath(url);
  if (readCache(cp, cache_ttl_sec, out.body)) {
    out.status = 200;
    return out;
  }

  CURL* curl = curl_easy_init();
  if (!curl) {
    out.error = "curl init failed";
    return out;
  }
  curl_slist* list = nullptr;
  for (const auto& h : headers) list = curl_slist_append(list, h.c_str());
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(timeout_sec));
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeBody);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out.body);
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
  curl_easy_setopt(curl, CURLOPT_USERAGENT,
                   "Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:109.0) "
                   "Gecko/20100101 Firefox/114.0");
  const CURLcode rc = curl_easy_perform(curl);
  if (rc != CURLE_OK) out.error = curl_easy_strerror(rc);
  long status = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
  out.status = static_cast<int>(status);
  curl_slist_free_all(list);
  curl_easy_cleanup(curl);
  if (rc == CURLE_OK && out.ok()) writeCache(cp, out.body);
  return out;
}

}  // namespace manganana::net
