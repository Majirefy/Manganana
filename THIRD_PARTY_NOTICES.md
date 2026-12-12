# 第三方组件与版权说明

Manganana 的原创源代码以 **MIT License** 发布，完整文本见 [`LICENSE`](LICENSE)。
以下资源/依赖有独立版权与许可，**不在 MIT 授权范围内**。

## 1. 字体：Zpix（最像素）

- 文件：`assets/fonts/zpix.ttf`
- 作者：SolidZORO
- 项目：https://github.com/SolidZORO/zpix-pixel-font
- Zpix 是**商业授权字体**，不是 OFL/MIT。个人/商业使用、再分发（包括放入
  GitHub Release 和 BananaOS Store 包）需要遵守作者授权条款；作者对商业产品
  单独收费。仓库中的字体由项目维护者提供，若你没有相应授权，请在发布前替换
  或取得授权。
- 本项目只把字体文件原样用于界面渲染，未修改字体。

## 2. 拼音词典

- 文件：`assets/pinyin.dat`
- 来源：作者此前项目整理的 Bilinana `PIN1` 词典，随本项目以 MIT 发布。
- 词典只包含拼音/汉字映射，不含第三方字典文本。

## 3. vendored 代码

| 文件/目录 | 版权 | 许可 |
| --- | --- | --- |
| `third_party/stb/stb_image.h` | Sean Barrett 及贡献者 | Public Domain / MIT |
| `third_party/json/` | Niels Lohmann | MIT |
| `third_party/curl/` | Daniel Stenberg 及贡献者 | curl license |
| `third_party/drm/` | libdrm / Mesa | MIT |
| `third_party/egl/` | The Khronos Group / Mesa | Apache-2.0（Khronos 头文件）/ MIT（gbm.h） |

这些组件的完整许可文本见各自目录/上游仓库；发布二进制时请保留版权声明。

## 4. 运行时依赖（不随仓库分发）

| 组件 | 许可 | 说明 |
| --- | --- | --- |
| SDL2 / SDL2_ttf | zlib | 窗口、输入、字体 |
| FreeType | FTL / GPLv2 | SDL2_ttf 后端 |
| libcurl | curl license | HTTP |
| OpenSSL | Apache-2.0 | TLS / 摘要 |
| libwebp | BSD-3-Clause | WebP 解码，目标包静态链接 |
| libdrm / libgbm | MIT | DRM/GBM 双面板 |
| EGL / GLES2 | Khronos 许可 | GPU 合成 |

## 5. 漫画内容与截图

- `docs/screenshots/`、`store/apps/manganana/screen-*.png` 中的封面、漫画页面、
  标题等来自对应漫画站点及原作者，版权归其权利人所有；仅用于展示本软件界面，
  不构成对这些内容的再授权。
- 仓库中的 `assets/pages/`、`assets/covers/` 是主机开发截图/测试用样张，**不提交
  到公开仓库，也不进入 Store 包**。Manganana 不内置漫画内容。
- Manganana 与拷贝漫画、漫画柜、瓜子漫画、多看漫画等站点无隶属或背书关系。
  请自行确认所在地区对相关站点的访问与使用条款。

## 6. 商标与免责声明

“Manganana”是本项目的名称。其他产品/站点名称和图标归各自权利人所有。

本项目按“现状”提供，不提供任何明示或暗示担保。因使用第三方书源、下载内容或
设备操作造成的账号、数据、设备或法律风险，由使用者自行承担。
