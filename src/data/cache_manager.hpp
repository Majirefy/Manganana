#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace manganana {

inline constexpr std::uintmax_t kPageCacheLimit = 1024ull * 1024 * 1024;
inline constexpr std::uintmax_t kCoverCacheLimit = 128ull * 1024 * 1024;
inline constexpr std::uintmax_t kHttpCacheLimit = 128ull * 1024 * 1024;

struct CacheStats {
  std::uintmax_t bytes = 0;
  std::size_t files = 0;
};

CacheStats cacheStats(const std::string& root);
void evictCache(const std::string& root, std::uintmax_t max_bytes);
void evictAllCaches();

}  // namespace manganana
