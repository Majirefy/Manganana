# Data layer

## Current

- `net::HttpClient`: libcurl GET, redirects, timeout, disk cache (`cache/http`,
  120s for Copy API calls).
- `ComicSource` interface: tabs, loadTab, search, detail.
- `CopySource`: live CopyManga JSON API, 5-domain failover, 2.5s request
  throttle, code=200 check, list/search/detail normalization.
- `MhgSource`: live manhuagui HTML list/search/detail and Reader. Chapter pages
  are unpacked through window eval → LZString → Dean Edwards packer; images
  need a `https://www.manhuagui.com/` Referer.
- `GzmSource`: live guazimanhua HTML list/search/detail, JSON-LD chapter list,
  JPG chapter images, WebP covers decoded via libwebp.
- SourceService source selection: 0 = CopyManga, 1 = MHG, 2 = GZM, 3 = DOK.
  The source chip cycles all four implemented sources.
- `SourceService`: worker thread, Hot/Search/Detail requests, UI polling.
- Search loading/empty states, live result rows, live detail fields and chapter
  list (compact 9-row layout for longer chapter lists).
- Validated with:

```sh
./manganana --copy-smoke
./manganana --service-search 星
```

Example output:

```text
copy hot: 21
  StarSavior四格漫畫 | MUINE | 2026-12-11
  ...
copy search 星: 21
copy detail: 星之子 | 連載中 | 9 eps
```

## Not done

- UI Home consumes a live Copy hot snapshot (`--live`); Search submits a live
  Copy search, selecting a result fetches live Copy detail/chapters, and
  selecting a chapter fetches Copy chapter image URLs.
- Chapter image files are downloaded to `cache/pages/` (up to 20 pages, four
  parallel HTTP workers).
- `DokSource`: live duokanmh HTML list/search/detail with WebP covers and
  Reader. AES chapter params decrypt; the CDN expects the original base64 path
  and a duokanmh Referer.
- All four source tabs are selectable: Copy, MHG, GZM, DOK.
- Readers: Copy, MHG, GZM, DOK (all four).
- Page image download is limited to 20 pages per chapter; no background
  prefetch or eviction.
- Long chapter lists are paginated 9 rows per page (MHG 130-chapter fixture
  verified on page 2).
- Async worker + state store are not wired to the UI.
- BananaOS HTTP backend is not chosen; host uses libcurl.

## Next integration shape

```text
UI thread ── request ──> SourceService worker
   ^                         │
   └──── snapshot cache <────┘
```

The UI must never block on network. Source results should be normalized to the
same `Comic` model and cached before being handed to screens.
