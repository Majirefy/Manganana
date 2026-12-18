# Manganana

**中文** · [English](README.en.md)

> 给 **BananaOS / Anbernic RG DS Plus / RG DS** 的双屏像素漫画阅读器。
> 原生 C++17 + SDL2 + GLES2，右屏触控，左屏预览；右页在前，左页在后，按日漫 RTL 顺序阅读。

![首页](docs/screenshots/home.png)

| 双页阅读 | 跨源搜索 |
| --- | --- |
| ![阅读](docs/screenshots/reader.png) | ![搜索](docs/screenshots/search.png) |

## 功能

- **双屏双页**：左屏显示预览页，右屏显示当前页并负责全部触控。逻辑画布 1536×1024，两页各 768×1024；面板分辨率由 DRM/KMS 自动检测（RG DS Plus 1024×768，RG DS 640×480 时按 5/8 缩放），触摸 raw 坐标按实际范围映射回逻辑 1024×768。
- **RTL 阅读**：右屏为本章前一页、左屏为后一页；进度、页码和跳页都按“当前可见的最右页”计算。
- **书架首页**：继续阅读、热门榜（6 本/页，上一页/下一页）、更新/书架页、最近阅读、阅读统计、缓存占用、书源切换。
- **搜索**：四个书源、拼音/中文/英文输入、大写与 `123`、候选词分页、搜索历史、滚动懒加载结果（24 条/页），不自动选中结果。
- **详情**：简介、章节目录、正序/倒序、继续阅读、收藏、下载本话/全本。
- **阅读器**：滑动/覆盖/缩放三种翻页动画、自动隐藏 HUD、双屏页码、进度条拖拽跳页、章节选择、页面缩略图、章末自动衔接、首/末章边界提示。
- **缩放与平移**：双指缩放（右屏）、`L3` 切换缩放、摇杆平移；松开后保留位置，不弹回。
- **书签**：当前章节书签列表，可跳转/删除。
- **预读与离线**：下一章预读，离线章节下载队列、下载本话/全本、暂停/继续/重试、删除章节、清空缓存。
- **设置**：主题、翻页动画、缩放模式、亮度、预读章节数、书源、缓存管理。自动休眠在真机上无效，已在 1.0.0 移除。
- **只使用真实数据**：首页、搜索、详情、阅读页和统计都来自真实书源/本地记录，没有随机占位书目或伪造数字。

## 安装

### BananaOS Store

Release 页面提供 `Manganana-<version>-aarch64.zip`，目录结构符合 BananaOS Store：

```text
Manganana.sh
Manganana/
  bin/manganana
  launch.sh
  VERSION
  assets/
  config/
  cache/
```

将 `store/catalog-entry.json` 合并进 BananaOS Store 的上游 catalog 后，Store 会按 `v<version>` tag 和 asset 名称安装/更新。**必须从 Store（或 Ports）启动**：`banana-ui` 需要先释放 DRM master，直接 SSH 执行二进制通常拿不到显示。

### 手动 Ports

```sh
unzip Manganana-1.0.1-aarch64.zip -d /storage/roms/ports/
```

然后在 Ports 菜单运行 `Manganana.sh`。启动器会 `cd` 到应用目录、恢复面板供电、创建 `cache/` 与 `config/`，并用 `SDL_VIDEODRIVER=dummy` 启动双屏路径 `--banana-egl`（失败时回退 `--banana-drm`），把日志写到 `manganana.log`。不要直接裸启 `bin/manganana`，那样会进入桌面单窗口路径，在 RG DS Plus 上表现为卡在首页且下屏黑屏。

## 操作

真机（RG DS Plus）：

| 输入 | 功能 |
| --- | --- |
| A | 确认 / 打开 |
| B | 返回；首页再按退出 |
| Y | 首页进入搜索；阅读器显示/隐藏 HUD |
| X | 首页打开书源菜单 |
| L / R | 首页切换 热门 / 更新 / 书架 |
| Start | 设置 |
| 方向键 / 摇杆 | 列表导航；阅读器翻页/平移 |
| L3（按下摇杆） | 阅读器切换缩放 |
| 右屏触摸 | 所有按钮、列表、翻页热区、HUD、双指缩放 |

键盘（开发/截图）：

| 键 | 功能 |
| --- | --- |
| `1`–`5` | 首页 / 详情 / 搜索 / 设置 / 阅读器 |
| `H` `D` `Y` `S` `R` | 同上 |
| `←` `→` | 阅读器上一页/下一页 |
| `Tab` / `Y` | 阅读器 HUD |
| `Z` | 阅读器缩放 |
| `Esc` | 返回；首页退出 |
| `Ctrl+Q` | 强制退出 |

只有 `x >= 768` 的右屏参与命中测试；左屏永远不响应触摸。

## 书源

| 源 | 实现 | 备注 |
| --- | --- | --- |
| 拷贝漫画（Copy） | JSON API、多域名回退、限速、封面缓存 | 搜索/详情/章节/阅读均可用 |
| 漫画柜（MHG） | HTML 列表/搜索/详情，LZString + packer 解章 | 依赖站点域名与网络；当前网络曾无法解析 |
| 瓜子漫画（GZM） | HTML 列表/搜索/详情，JSON-LD 目录 | 封面/页面含 WebP |
| 多看漫画（DOK） | HTML 列表/搜索/详情，AES-128-CBC 参数、base64 CDN、WebP | 需要 `duokanmh` Referer |

四个源都实现了**分页搜索**和**章节阅读**，但上游接口会变、会封 IP、会换域名。Manganana 不内置漫画内容，只做客户端；源不可用时界面会显示错误，不会假装成功。

## 构建

### 主机（macOS / Linux）

```sh
brew install sdl2 sdl2_ttf curl webp openssl@3   # macOS
make -j4
./manganana
```

依赖：SDL2、SDL2_ttf、libcurl、libwebp、OpenSSL 3、Zig（仅交叉编译需要）。`stb_image.h` 与 `nlohmann/json` 已 vendored，Zpix 字体在 `assets/fonts/`。

无头渲染/截图：

```sh
./manganana --screenshot /tmp/home.bmp
./manganana --screen reader --screenshot /tmp/reader.bmp
./manganana --screen search --search results --screenshot /tmp/search.bmp
./manganana --banana --screenshot /tmp/banana.bmp   # 1024×1536 双面板模拟
./manganana --version
```

### aarch64 / BananaOS

目标机没有系统 libwebp，必须静态链接 aarch64 的 `libwebp.a`；SDL2/SDL2_ttf/curl/OpenSSL/EGL/GLES/GBM/DRM 由设备提供。仓库内置 DRM/GBM 与 Khronos EGL/GLES 头文件，构建脚本：

```sh
TARGET_LIBS=$PWD/target-libs \
WEBP_A=/path/to/libwebp-aarch64.a \
OPENSSL_CFLAGS=-I/path/to/openssl/include \
./scripts/build-target.sh
# -> build/manganana-rg-ds-plus
```

`target-libs/` 需要放目标版本的 `libSDL2.so`、`libSDL2_ttf.so`、`libcurl.so`、`libcrypto.so`、`libEGL.so`、`libGLESv2.so`、`libgbm.so`、`libdrm.so`（链接期）。可以用设备 `/usr/lib` 里的库。Zig 目标默认 `aarch64-linux-gnu.2.41`，可用 `TARGET=` 覆盖。

### 版本

`VERSION` 是唯一版本源，格式 `MAJOR.MINOR.PATCH`：

```sh
cat VERSION                 # 1.0.1
./scripts/version-bump.sh patch   # 1.0.2，并生成头文件
./scripts/gen-version.sh          # 只重新生成 build/generated/manganana_version.hpp
./manganana --version             # Manganana 1.0.1
```

`src/ui/screens.cpp` 的设置页和全局页脚、`src/main.cpp --version` 都读生成头文件，不再手写版本号。

### 打包 Store

```sh
MANGANANA_BIN=/path/to/manganana-aarch64 ./store/package.sh
./store/validate.sh dist/Manganana-1.0.1-aarch64.zip
```

`store/package.sh` 会生成 `dist/Manganana-<version>-aarch64.zip`，并排除仅供本地开发截图的第三方漫画样张（`assets/pages`、`assets/covers`）。发布时：打 tag `v<version>`，上传同名 zip，合并 `store/catalog-entry.json`。

## 测试

```sh
make -j4
./tests/smoke.sh

./manganana --gpu-check
./manganana --copy-smoke
./manganana --mhg-smoke
./manganana --gzm-smoke
./manganana --dok-smoke
./manganana --prefetch-smoke
./manganana --live                    # Copy 热门
./manganana --source 2 --live         # GZM 热门
./manganana --service-search 星       # 异步搜索 worker
```

`tests/smoke.sh` 覆盖首页/搜索/详情/设置/阅读器截图、触摸左右屏隔离、翻页、HUD、缓存清理和面板校准。真机验证记录见 [`docs/device-validation-report.md`](docs/device-validation-report.md)。

## 结构

```text
src/main.cpp              SDL/EGL 主循环、触摸/按键、异步快照
src/app/                  AppState、动作分发、持久化、阅读进度
src/ui/                   Canvas、组件、五个主界面、阅读器 HUD
src/data/                 四个书源、SourceService worker、缓存、拼音 IME
src/platform/             DRM/EGL 双面板 presenter、背光、震动、状态
src/net/http.cpp          libcurl 封装、超时、缓存
assets/                   Zpix、拼音词典、图标、开发样张
store/                    BananaOS Store catalog/launcher/package/validate
scripts/                  版本生成、版本 bump、aarch64 构建
docs/                     架构、触摸、数据层、真机报告
```

运行时是**双面板 1536×1024 逻辑画布**：所有 UI 坐标以左页 `(0,0)`、右页 `(768,0)` 为原点。真机 presenter 把每页旋转到 1024×768 面板，并只把下屏触摸映射回右页。详见 [`docs/runtime-architecture.md`](docs/runtime-architecture.md)、[`docs/touch-model.md`](docs/touch-model.md)、[`docs/ui-system.md`](docs/ui-system.md)。

## 开发踩坑

这些是实际调试中花时间最多的地方，完整清单见 [`AGENTS.md`](AGENTS.md)。

1. **DRM master**：BananaOS 的 `banana-ui` 占着 DRM master。直接 SSH 启动可能只创建 GL 上下文但画面不更新；必须从 Store/Ports 启动，或先让 UI 释放 master。
2. **面板方向/触摸映射**：逻辑页是 768×1024，面板是 1024×768，且整机旋转 90°。触摸 X/Y 要按“右屏原点 + 旋转”换算；D-pad 也要跟着旋转，否则上下左右会错位。
3. **触摸旧坐标**：SDL 的 finger 事件可能先于最新 ABS 坐标；按下瞬间用旧坐标会点错。现在的做法是等新鲜 `ABS_X/ABS_Y` 再建立 touch start，并加拖动阈值区分点击/滚动。
4. **`-I.` 与 `VERSION`**：macOS 文件系统大小写不敏感，libc++ 的 `<version>` 会命中根目录 `VERSION`，报 `expected unqualified-id`。不要在编译参数里加 `-I.`；版本头放 `build/generated/`，用 `-Ibuild/generated`。
5. **`AppState` 布局变化必须全量重编**：主机增量编译时，`main.o` 和 `app.o` 对 `sizeof(AppState)` 的假设可能不同，出现状态错乱/崩溃。改完 `state.hpp` 后 `make clean && make`；交叉编译也要重编所有目标文件。
6. **目标机没有 libwebp**：`libwebp.so` 在设备上不可用，必须静态链 `libwebp.a`；只改 `-lwebp` 会在启动时报找不到 so。DRM/GBM/EGL/GLES 头文件设备也不全，仓库已 vendored。
7. **书源不是稳定 API**：Copy 会换域名/限流；MHG 会换域名、做 LZString/packer；GZM 的封面/页面是 WebP；DOK 需要 AES 参数和 Referer。所有请求都要带超时、错误 UI 和 `Referer`/UA，不能无限转圈。
8. **搜索分页与懒加载**：各源一页返回条数不同，必须把 `page` 传给适配器并在 worker 里做 request/source 守卫；滚动列表不要用“按下即选中”，否则拖动会误开漫画。
9. **震动**：RK3568 的 `EVIOCGBIT(EV_FF)` 返回 0，但 `EVIOCSFF` 实际可用。先 `rumble_enable=1` 再上传 `FF_RUMBLE`，否则完全没有反馈。
10. **RTL 进度**：不能用左页页码算进度，否则最后一页永远差一格；用 `max(左页, 右页)` 的右页页码。
11. **章节衔接**：自动下一章要先请求、成功后再切页；失败要留在当前章并显示错误。首/末章要显式边界提示，不能静默循环。
12. **相对路径**：`assets/`、`cache/`、`config/` 都是相对 cwd；Store 启动器必须 `cd` 到应用目录，否则字体/词典加载失败。
13. **版本单源**：不要在 UI 里手写 `0.1.0`；页脚、设置页、`--version`、Store zip、tag 全部从 `VERSION`/生成头文件来。
14. **面板供电**：部分固件在交给 Store app 前把面板置于低功耗；`launch.sh` 需要恢复 `/run/banana/panel-off` 指向的 `bl_power`，否则黑屏。
15. **自动休眠无效**：内核/固件不接受应用写 `/sys/power/state`，已移除；不要把它作为“省电”功能重新加回来，除非先在真机验证。
16. **启动参数**：裸启 `bin/manganana` 会走桌面单窗口 SDL 路径（单屏、只认键鼠），在 RG DS Plus 上表现为卡在首页且下屏黑屏；`launch.sh` 必须带 `SDL_VIDEODRIVER=dummy` 执行 `--banana-egl`（失败再回退 `--banana-drm`），才会驱动双屏和 evdev 手柄/触摸。

## 文档

- [架构](docs/runtime-architecture.md)
- [UI 系统](docs/ui-system.md)
- [触摸模型](docs/touch-model.md)
- [数据层](docs/data-layer.md)
- [书源能力](docs/source-capabilities.md)
- [真机验证](docs/device-validation-report.md)
- [翻页性能](docs/page-turn-performance.md)
- [图标](docs/icon.md)
- [Store 打包](store/README.md)

## 许可与声明

代码以 **MIT** 发布，见 [`LICENSE`](LICENSE)。字体、拼音词典、stb/json/curl 等第三方组件许可见 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。

Manganana 是非官方客户端，与任何漫画站点无隶属关系。书源内容、封面、漫画页面版权归原作者/站点所有；`assets/pages`、`assets/covers` 只是本地开发截图/测试样张，**不提交公开仓库、也不进入 Store 包**。请自行确认所在地区对相关站点的访问与使用条款。软件按“现状”提供，不提供担保。

---

[English README](README.en.md)
