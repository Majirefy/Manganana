#pragma once

#include <string>
#include <vector>

namespace manganana::net {

struct HttpResult {
  int status = 0;
  std::string body;
  std::string error;

  [[nodiscard]] bool ok() const { return status >= 200 && status < 300 && error.empty(); }
};

// libcurl-backed GET with a small on-disk cache. The interface is intentionally
// network-library agnostic so the BananaOS build can swap in builtin HTTP.
class HttpClient {
 public:
  HttpClient();
  ~HttpClient();
  HttpClient(const HttpClient&) = delete;
  HttpClient& operator=(const HttpClient&) = delete;

  HttpResult get(const std::string& url,
                 const std::vector<std::string>& headers = {}, int timeout_sec = 20,
                 int cache_ttl_sec = 0);
};

}  // namespace manganana::net
