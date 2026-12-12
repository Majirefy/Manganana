#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "data/models.hpp"

namespace manganana {

enum class RequestKind { None, Hot, Search, Detail, Chapter, Offline };

struct SourceSnapshot {
  RequestKind kind = RequestKind::None;
  std::vector<Comic> items;
  Comic detail{};
  std::vector<std::string> pages;
  std::string query;
  int page = 1;
  int tab = 0;
  bool ok = false;
  std::string error;
  int source = 0;
};

// Off-main-thread source fetch. The UI polls takeSnapshot(); it never blocks
// on the network. The first implementation uses CopyManga and caches covers to
// local files.
class SourceService {
 public:
  SourceService();
  ~SourceService();
  SourceService(const SourceService&) = delete;
  SourceService& operator=(const SourceService&) = delete;

  void setSource(int source);
  void loadHot(int limit = 6);
  void loadTab(int tab, int page, int limit = 24);
  void loadSearch(const std::string& query, int page = 1);
  void loadDetail(const std::string& key);
  void loadChapter(const std::string& comic_key, const std::string& chapter_key);
  void loadOfflineChapter(const std::string& comic_key,
                          const std::string& chapter_key);
  void prefetchChapter(const std::string& comic_key, const std::string& chapter_key);
  [[nodiscard]] std::optional<SourceSnapshot> takeSnapshot();

 private:
  void workerLoop();

  std::thread worker_;
  std::mutex mu_;
  std::condition_variable cv_;
  bool stop_ = false;
  bool requested_ = false;
  RequestKind kind_ = RequestKind::None;
  int limit_ = 6;
  int source_ = 0;
  std::string query_;
  int page_ = 1;
  int tab_ = 0;
  std::string key_;
  std::string chapter_key_;
  std::string offline_comic_;
  std::string offline_chapter_;
  std::optional<SourceSnapshot> snapshot_;
};

}  // namespace manganana
