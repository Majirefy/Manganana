#include "data/source_service.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <thread>

#include "data/cache_manager.hpp"
#include "data/copy_source.hpp"
#include "data/dok_source.hpp"
#include "data/gzm_source.hpp"
#include "data/mhg_source.hpp"
#include "net/http.hpp"
#include "json.hpp"

namespace manganana {
namespace {
std::string coverPath(const std::string& url) {
  const std::size_t h = std::hash<std::string>{}(url);
  std::filesystem::create_directories("cache/covers");
  char name[80];
  std::snprintf(name, sizeof(name), "cache/covers/%016llx.img",
                static_cast<unsigned long long>(h));
  return name;
}

std::string pagePath(const std::string& url) {
  const std::size_t h = std::hash<std::string>{}(url);
  std::filesystem::create_directories("cache/pages");
  char name[80];
  std::snprintf(name, sizeof(name), "cache/pages/%016llx.img",
                static_cast<unsigned long long>(h));
  return name;
}

void cacheCovers(std::vector<Comic>& list, int limit) {
  if (static_cast<int>(list.size()) > limit) list.resize(limit);
  if (list.empty()) return;
  std::atomic<int> next{0};
  std::vector<std::thread> workers;
  const int threads = std::min<int>(4, static_cast<int>(list.size()));
  for (int t = 0; t < threads; ++t) {
    workers.emplace_back([&] {
      net::HttpClient http;
      for (;;) {
        const int i = next.fetch_add(1);
        if (i >= static_cast<int>(list.size())) break;
        auto& c = list[i];
        if (c.cover.rfind("http", 0) != 0) continue;
        const std::string path = coverPath(c.cover);
        if (!std::filesystem::exists(path)) {
          auto r = http.get(c.cover, {}, 20, 86400);
          if (r.ok() && !r.body.empty()) {
            std::ofstream f(path, std::ios::binary | std::ios::trunc);
            if (f)
              f.write(r.body.data(), static_cast<std::streamsize>(r.body.size()));
          }
        }
        if (std::filesystem::exists(path)) c.cover = path;
      }
    });
  }
  for (auto& t : workers) t.join();
}

std::mutex offline_mu;
constexpr const char* kOfflineManifest = "cache/offline.json";

nlohmann::json readOfflineManifest() {
  std::ifstream in(kOfflineManifest);
  if (!in) return nlohmann::json::object();
  try {
    auto j = nlohmann::json::parse(in);
    return j.is_object() ? j : nlohmann::json::object();
  } catch (...) {
    return nlohmann::json::object();
  }
}

void saveOfflineChapter(const std::string& comic, const std::string& chapter,
                        const std::vector<std::string>& pages) {
  std::lock_guard<std::mutex> lk(offline_mu);
  auto j = readOfflineManifest();
  j[comic][chapter] = pages;
  std::filesystem::create_directories("cache");
  std::ofstream out(kOfflineManifest, std::ios::binary | std::ios::trunc);
  if (out) out << j.dump(2);
}

std::vector<std::string> offlineChapterPages(const std::string& comic,
                                             const std::string& chapter) {
  std::lock_guard<std::mutex> lk(offline_mu);
  const auto j = readOfflineManifest();
  if (!j.contains(comic)) return {};
  const auto& comic_obj = j[comic];
  nlohmann::json entry;
  if (comic_obj.is_object() && comic_obj.contains("chapters") &&
      comic_obj["chapters"].is_object()) {
    if (!comic_obj["chapters"].contains(chapter)) return {};
    entry = comic_obj["chapters"][chapter];
  } else if (comic_obj.is_object() && comic_obj.contains(chapter)) {
    entry = comic_obj[chapter];
  } else {
    return {};
  }
  std::vector<std::string> out;
  try {
    const auto& pages = entry.is_object() && entry.contains("pages")
                            ? entry["pages"]
                            : entry;
    for (const auto& p : pages) {
      const std::string path = p.get<std::string>();
      if (!std::filesystem::exists(path)) return {};
      out.push_back(path);
    }
  } catch (...) {
    return {};
  }
  return out;
}

std::vector<std::string> downloadChapter(int source_id, const std::string& comic,
                                         const std::string& chapter) {
  CopySource copy_source;
  MhgSource mhg_source;
  GzmSource gzm_source;
  DokSource dok_source;
  ComicSource* src = source_id == 1 ? static_cast<ComicSource*>(&mhg_source)
                     : source_id == 2 ? static_cast<ComicSource*>(&gzm_source)
                     : source_id == 3 ? static_cast<ComicSource*>(&dok_source)
                                      : static_cast<ComicSource*>(&copy_source);
  std::vector<std::string> urls;
  std::string err;
  if (!src->chapterImages(comic, chapter, urls, &err)) return {};
  const int max_pages = std::min(20, static_cast<int>(urls.size()));
  if (max_pages <= 0) return {};
  std::vector<std::string> paths(max_pages);
  for (int i = 0; i < max_pages; ++i) paths[i] = pagePath(urls[i]);

  auto download = [source_id, urls, &paths](int i) {
    const std::string& path = paths[i];
    if (std::filesystem::exists(path)) return true;
    std::vector<std::string> headers;
    if (source_id == 1)
      headers.push_back("Referer: https://www.manhuagui.com/");
    else if (source_id == 3)
      headers.push_back("Referer: https://www.duokanmh.com/");
    net::HttpClient http;
    auto r = http.get(urls[i], headers, 25, 86400);
    if (r.ok() && !r.body.empty()) {
      std::ofstream f(path, std::ios::binary | std::ios::trunc);
      if (f) f.write(r.body.data(), static_cast<std::streamsize>(r.body.size()));
    }
    return std::filesystem::exists(path);
  };

  // Make the first spread available before the rest of the chapter finishes.
  const int first_pages = std::min(6, max_pages);
  std::atomic<int> next{0};
  std::atomic<int> first_ok{0};
  std::vector<std::thread> pool;
  for (int t = 0; t < std::min(4, first_pages); ++t) {
    pool.emplace_back([&] {
      for (;;) {
        const int i = next.fetch_add(1);
        if (i >= first_pages) break;
        if (download(i)) first_ok.fetch_add(1);
      }
    });
  }
  for (auto& t : pool) t.join();
  if (first_ok.load() == 0) return {};

  // Continue the rest of the chapter in the background. The reader already
  // knows all page paths, so pages become available as their files land.
  std::thread([source_id, urls, paths, max_pages] {
    std::atomic<int> bg_next{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
      workers.emplace_back([&, source_id, urls, paths] {
        for (;;) {
          const int i = bg_next.fetch_add(1);
          if (i >= max_pages) break;
          const std::string& path = paths[i];
          if (std::filesystem::exists(path)) continue;
          std::vector<std::string> headers;
          if (source_id == 1)
            headers.push_back("Referer: https://www.manhuagui.com/");
          else if (source_id == 3)
            headers.push_back("Referer: https://www.duokanmh.com/");
          net::HttpClient http;
          auto r = http.get(urls[i], headers, 25, 86400);
          if (r.ok() && !r.body.empty()) {
            std::ofstream f(path, std::ios::binary | std::ios::trunc);
            if (f)
              f.write(r.body.data(), static_cast<std::streamsize>(r.body.size()));
          }
        }
      });
    }
    for (auto& w : workers) w.join();
  }).detach();

  return paths;
}
std::vector<std::string> downloadChapterFull(int source_id,
                                             const std::string& comic,
                                             const std::string& chapter) {
  CopySource copy_source;
  MhgSource mhg_source;
  GzmSource gzm_source;
  DokSource dok_source;
  ComicSource* src = source_id == 1 ? static_cast<ComicSource*>(&mhg_source)
                     : source_id == 2 ? static_cast<ComicSource*>(&gzm_source)
                     : source_id == 3 ? static_cast<ComicSource*>(&dok_source)
                                      : static_cast<ComicSource*>(&copy_source);
  std::vector<std::string> urls;
  std::string err;
  if (!src->chapterImages(comic, chapter, urls, &err)) return {};
  const int max_pages = std::min(20, static_cast<int>(urls.size()));
  if (max_pages <= 0) return {};
  std::vector<std::string> paths(max_pages);
  std::atomic<int> next{0};
  auto downloader = [&] {
    net::HttpClient http;
    for (;;) {
      const int i = next.fetch_add(1);
      if (i >= max_pages) break;
      const std::string path = pagePath(urls[i]);
      if (!std::filesystem::exists(path)) {
        std::vector<std::string> headers;
        if (source_id == 1)
          headers.push_back("Referer: https://www.manhuagui.com/");
        else if (source_id == 3)
          headers.push_back("Referer: https://www.duokanmh.com/");
        auto r = http.get(urls[i], headers, 25, 86400);
        if (r.ok() && !r.body.empty()) {
          std::ofstream f(path, std::ios::binary | std::ios::trunc);
          if (f) f.write(r.body.data(), static_cast<std::streamsize>(r.body.size()));
        }
      }
      if (std::filesystem::exists(path)) paths[i] = path;
    }
  };
  std::vector<std::thread> pool;
  for (int i = 0; i < 4; ++i) pool.emplace_back(downloader);
  for (auto& t : pool) t.join();
  for (const auto& p : paths)
    if (p.empty()) return {};
  return paths;
}

}  // namespace

SourceService::SourceService() : worker_([this] { workerLoop(); }) {}

SourceService::~SourceService() {
  {
    std::lock_guard<std::mutex> lk(mu_);
    stop_ = true;
  }
  cv_.notify_all();
  if (worker_.joinable()) worker_.join();
}

void SourceService::setSource(int source) {
  std::lock_guard<std::mutex> lk(mu_);
  source_ = std::clamp(source, 0, 3);
}

void SourceService::loadHot(int limit) {
  int tab = 0;
  {
    std::lock_guard<std::mutex> lk(mu_);
    tab = (source_ == 2 || source_ == 3) ? 1 : 0;
  }
  loadTab(tab, 1, limit);
}

void SourceService::loadTab(int tab, int page, int limit) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    requested_ = true;
    kind_ = RequestKind::Hot;
    tab_ = tab;
    page_ = std::max(1, page);
    limit_ = std::max(1, limit);
  }
  cv_.notify_one();
}

void SourceService::loadSearch(const std::string& query, int page) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    requested_ = true;
    kind_ = RequestKind::Search;
    query_ = query;
    page_ = std::max(1, page);
    limit_ = 24;
  }
  cv_.notify_one();
}

void SourceService::loadDetail(const std::string& key) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    requested_ = true;
    kind_ = RequestKind::Detail;
    key_ = key;
  }
  cv_.notify_one();
}

void SourceService::loadChapter(const std::string& comic_key,
                                const std::string& chapter_key) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    requested_ = true;
    kind_ = RequestKind::Chapter;
    key_ = comic_key;
    chapter_key_ = chapter_key;
  }
  cv_.notify_one();
}

void SourceService::loadOfflineChapter(const std::string& comic,
                                        const std::string& chapter) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    requested_ = true;
    kind_ = RequestKind::Offline;
    offline_comic_ = comic;
    offline_chapter_ = chapter;
  }
  cv_.notify_one();
}


void SourceService::prefetchChapter(const std::string& comic_key,
                                    const std::string& chapter_key) {
  int source_id = 0;
  {
    std::lock_guard<std::mutex> lk(mu_);
    source_id = source_;
  }
  std::thread([source_id, comic_key, chapter_key] {
    downloadChapter(source_id, comic_key, chapter_key);
    evictAllCaches();
  }).detach();
}

std::optional<SourceSnapshot> SourceService::takeSnapshot() {
  std::lock_guard<std::mutex> lk(mu_);
  if (!snapshot_) return std::nullopt;
  auto out = std::move(snapshot_);
  snapshot_.reset();
  return out;
}

void SourceService::workerLoop() {
  std::unique_lock<std::mutex> lk(mu_);
  while (!stop_) {
    cv_.wait(lk, [this] { return stop_ || requested_; });
    if (stop_) break;
    requested_ = false;
    const RequestKind kind = kind_;
    const int limit = limit_;
    const int tab = tab_;
    const int source_id = source_;
    const std::string query = query_;
    const int page = page_;
    const std::string key = key_;
    const std::string chapter_key = chapter_key_;
    const std::string offline_comic = offline_comic_;
    const std::string offline_chapter = offline_chapter_;
    kind_ = RequestKind::None;
    lk.unlock();

    CopySource copy_source;
    MhgSource mhg_source;
    GzmSource gzm_source;
    DokSource dok_source;
    ComicSource* source = source_id == 1 ? static_cast<ComicSource*>(&mhg_source)
                          : source_id == 2 ? static_cast<ComicSource*>(&gzm_source)
                          : source_id == 3 ? static_cast<ComicSource*>(&dok_source)
                                           : static_cast<ComicSource*>(&copy_source);
    SourceSnapshot snap;
    snap.kind = kind;
    snap.query = query;
    snap.page = page;
    snap.tab = tab;
    snap.source = source_id;
    std::string err;

    if (kind == RequestKind::Hot) {
      if (source->loadTab(tab, page, snap.items, &err)) {
        cacheCovers(snap.items, limit);
        snap.ok = true;
      } else {
        snap.error = err;
      }
    } else if (kind == RequestKind::Search) {
      if (source->search(query, page, snap.items, &err)) {
        cacheCovers(snap.items, limit);
        snap.ok = true;
      } else {
        snap.error = err;
      }
    } else if (kind == RequestKind::Chapter) {
      snap.pages = offlineChapterPages(key, chapter_key);
      if (snap.pages.empty())
        snap.pages = downloadChapter(source_id, key, chapter_key);
      snap.ok = !snap.pages.empty();
      if (!snap.ok) snap.error = "章节图片不可用";
    } else if (kind == RequestKind::Offline) {
      snap.pages = downloadChapterFull(source_id, offline_comic, offline_chapter);
      snap.ok = !snap.pages.empty();
      if (!snap.ok) snap.error = "离线下载失败";
    } else if (kind == RequestKind::Detail) {
      if (source->detail(key, snap.detail, &err)) {
        // cacheCovers works on a local vector; copy the cover back.
        std::vector<Comic> one{snap.detail};
        cacheCovers(one, 1);
        snap.detail.cover = one.front().cover;
        snap.ok = true;
      } else {
        snap.error = err;
      }
    }

    {
      std::lock_guard<std::mutex> guard(mu_);
      snapshot_ = std::move(snap);
    }
    lk.lock();
  }
}

}  // namespace manganana
