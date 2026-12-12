#include "data/cache_manager.hpp"

#include <algorithm>
#include <filesystem>
#include <vector>

namespace manganana {
namespace fs = std::filesystem;

CacheStats cacheStats(const std::string& root) {
  CacheStats out;
  std::error_code ec;
  if (!fs::exists(root, ec)) return out;
  for (const auto& e : fs::recursive_directory_iterator(root, ec)) {
    if (ec || !e.is_regular_file()) continue;
    out.bytes += e.file_size(ec);
    ++out.files;
  }
  return out;
}

void evictCache(const std::string& root, std::uintmax_t max_bytes) {
  std::error_code ec;
  if (!fs::exists(root, ec)) return;
  struct Item { fs::path path; std::uintmax_t size; fs::file_time_type time; };
  std::vector<Item> items;
  std::uintmax_t total = 0;
  for (const auto& e : fs::recursive_directory_iterator(root, ec)) {
    if (ec || !e.is_regular_file()) continue;
    const auto size = e.file_size(ec);
    if (ec) continue;
    items.push_back({e.path(), size, e.last_write_time(ec)});
    total += size;
  }
  std::sort(items.begin(), items.end(),
            [](const Item& a, const Item& b) { return a.time < b.time; });
  for (const auto& it : items) {
    if (total <= max_bytes) break;
    std::error_code rm;
    if (fs::remove(it.path, rm)) total -= it.size;
  }
}

void evictAllCaches() {
  evictCache("cache/pages", kPageCacheLimit);
  evictCache("cache/covers", kCoverCacheLimit);
  evictCache("cache/http", kHttpCacheLimit);
}

}  // namespace manganana
