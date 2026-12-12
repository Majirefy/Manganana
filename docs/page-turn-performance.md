# 翻页动画性能评估：Manganana / RG DS Plus

> 结论先行：**翻页动画应该走 GPU，而且必须走 GPU。**  
> 页面解码/缩放留在 CPU，页面纹理只上传一次，翻页时只做 GPU 变换/合成；这样 60fps 的折页在
> Mali-G52 上只占 1–3ms GPU 时间，CPU 每帧不到 1ms。  
> 用 CPU 每帧重画/拷贝两块 768×1024 页面，基本不可能稳定 60fps。

---

## 1. 设备与刷新

| 项 | 数值 |
|---|---|
| SoC | RK3568，4×Cortex-A55 @2.0 GHz |
| GPU | Mali-G52 2EE |
| 内存 | 1 GB |
| 屏幕 | 2×1024×768，60Hz（下屏可能按需刷新） |
| 应用画布 | 2048×768 或两个独立 1024×768 面板 |
| 单页纹理 | 768×1024×4 = 3 MB |
| 双页全屏像素 | 2048×768 = 1,572,864 px ≈ 6.3 MB RGBA |

60fps 下，双页全屏每帧 6.3 MB；仅“显示一次”就是约 **377 MB/s** 的带宽。再叠 2–3 层 UI，
约 0.8–1.1 GB/s。G52 + LPDDR4 完全吃得住，但这说明**每帧多一次全屏拷贝就是纯浪费**。

---

## 2. 四种翻页方案的成本

| 方案 | GPU 每帧 | CPU 每帧 | 适用 |
|---|---:|---:|---|
| 直接切换（无动画） | 1 次 present | ~0 | 低端/兜底 |
| 淡入/横向滑动 | 2 个 textured quad | <0.3ms | 默认推荐 |
| 24–32 条折页 | 24–64 个 quad / 1 个 vertex buffer | <0.5ms | 推荐，像素风很合适 |
| 着色器 page curl | 1 个全屏 shader，采样 2 张纹理 | <0.3ms（只更新 uniform） | 想要“翻纸”质感时 |

GPU 侧成本都远低于 16.7ms；真正的差别在**是否每帧重传纹理、是否 CPU 重画页面**。

---

## 3. 为什么 CPU 软件翻页不现实

以 2048×768 RGBA 为例：

- 每帧一次全屏拷贝 = 6.3 MB 读 + 6.3 MB 写；
- 加 alpha 混合/阴影，至少 2–3 次读写；
- A55 在 2 GHz 下，内存带宽和 NEON 都不是瓶颈，但 60fps 需要每帧 16.7ms 内完成
  “采样 + 变形 + 混合 + 写回”，实际通常要 **10–25ms**，而且会和图片解码抢 CPU。

结果就是：翻页时掉到 30–40fps，或者解码线程被拖慢，下一话加载变慢。  
**页面解码是 CPU 的活，翻页动画是 GPU 的活，两者不要混。**

---

## 4. 已有项目的证据

### Bilinana

- 双 EGL/GBM surface，UI 分层（top/cards/chrome/comments/progress），每层有 version，只有变化才重传；
- 两块屏先都发 flip，再 `waitFlips(2)` 一次 drain，Home 稳定 56fps / 16.9ms；
- 反例：每帧重建整页 chrome、或上下屏串行等 vblank，都会掉到 21fps。

对 Manganana 的启示：

1. 页面纹理是静态的，翻页期间**不要重画页面**；
2. 两块屏的 present 要批量/并行，不要串行等待；
3. 动画期间只更新顶点/ uniform，不重建纹理。

### eReaderDS

- LÖVE + SDL2 Banana 补丁，`SDL_BANANA_PANELS=side`；
- 官方 NOTICES 明确写：**零拷贝路径 60fps，读回路径只有 8fps**；
- 翻页用 mesh 折页 + 阴影，页面 canvas 预缩放后上传，静态时停绘。

对 Manganana 的启示：

1. 必须确认走的是 **zero-copy / GBM**，不是每帧 readback；
2. 折页可以用 20–32 条 mesh 近似，不必上复杂 shader；
3. 页面纹理/旧页纹理要缓存，翻页只改采样和顶点。

---

## 5. 推荐架构

### v1：SDL2 Banana + GLES2（推荐）

```text
decode/resize (CPU, worker)
        │  RGBA 3MB
        ▼
upload texture (只在换页时，1–3ms)
        │
        ▼
GPU: 两页静态纹理 + 翻页 mesh/shader
        │  每帧只更新顶点/uniform
        ▼
EGL/GBM zero-copy present（两块屏，批量 flip）
```

- 显示：eReaderDS 的 SDL2 2.32.10 + Banana 补丁，`SDL_VIDEODRIVER=offscreen`、
  `SDL_BANANA_PANELS=side`；
- 如果 SDL_Renderer 不支持自定义 shader/mesh：
  - 折页可用 `SDL_RenderGeometry`（SDL 2.0.18+）提交 24–32 条带纹理的三角形；
  - 或者用 `SDL_GLContext` + 原生 GLES2/`glow` 画一个带 32 段网格的 quad；
- UI 文本/列表：CPU 光栅化到缓存纹理，只有内容变化才上传；
- 页面纹理：当前左/右页 + 下一页/上一页，4–6 张常驻（12–18MB）；
- 不读回、不每帧 `glReadPixels`、不 CPU 旋转。

### v2（可选）：直接 DRM/EGL/GBM，类似 Bilinana

如果 SDL2 路径在真机上无法稳定 60fps，或者你要做**跟手拖动 page curl**：

- 自己管两块 CRTC、EGL/GBM surface、page flip；
- 双屏 flip 批量提交，一次 wait；
- 完全控制 present 时机和缓冲数量；
- 代价：+3–6 周，重新踩首帧/EGL config/双屏同步的坑。

**建议先走 v1**：eReaderDS 已经证明同一套 SDL2 在 RG DS Plus 上能 60fps；没有理由一开始就重写
Bilinana 那套 DRM。

---

## 6. 帧预算（翻页期间）

| 项目 | 预算 | 说明 |
|---|---:|---|
| 输入/状态更新 | <0.3ms | 只改动画进度 |
| 顶点/uniform 更新 | <0.2ms | 32 条 strip，预分配 |
| GPU 绘制 | 1–3ms | 2–4 张纹理，1–3 层 |
| present/vsync | 16.7ms 墙钟 | 不阻塞在解码上 |
| CPU 解码/预取 | 剩余 ~10ms | 后台线程，不能卡 UI |
| 纹理上传 | 1–3ms，仅换页 | 不发生在动画中 |

**动画期间不要做的事**：解码新页、重新排版文字、重建 UI 层、分配大缓冲、等待网络。

---

## 7. 怎么做到“跟手”

### 7.1 先保证页面已就绪

- 翻页前，下一页纹理必须已经在 GPU 上；预取 4–8 页；
- 如果下一页没准备好：不要卡住动画，用 80–120ms 的淡入/直接切换，等纹理到了再恢复折页；
- 永远不要让 `decode` 或 `network` 阻塞 UI 线程。

### 7.2 交互动画

- 触摸拖动：把拖动距离映射到折页角度/进度；
- 每帧只更新 uniform/顶点，GPU 重画；
- 松手：按速度决定完成/回弹，120–180ms 收尾；
- 点击/按键：默认 160–220ms 滑动或折页；再点一次可立即完成；
- 动画期间保持 60fps；如果 vsync 是 60，动画帧数约 10–13 帧。

### 7.3 不要串行等两块屏

- 两块屏各自 present，但要批量提交、统一等待；
- 不要“上屏 flip → wait → 下屏 flip → wait”；
- 参考 Bilinana 的 `waitFlips(2)` 思路。

### 7.4 帧率策略

- 动画：60fps；
- 静态阅读：停绘或 1–5fps，等输入；
- 列表滚动：30–60fps，取决于是否整页重绘；
- 下屏空闲时不要强制 60Hz 空转。

---

## 8. 对解码、内存、功耗的影响

| 项 | 影响 |
|---|---|
| 解码 | 无额外影响；动画不占解码线程，预取继续 |
| 内存 | 4–6 张页面纹理 12–18MB；mesh/顶点 <1MB |
| 带宽 | 动画期间约 0.4–0.8GB/s，短时 burst |
| 功耗 | 动画 200ms 的 GPU burst，远小于 CPU 软件翻页；静态时停绘更省电 |
| 发热 | 可忽略；真正热的是持续解码/网络 |

---

## 9. 风险与回退

| 风险 | 应对 |
|---|---|
| SDL2 走了 readback（8fps） | 启动时检测 zero-copy；失败则关闭折页，用 30fps 淡入或直接切换 |
| SDL_Renderer 不支持 shader/mesh | 用 `SDL_RenderGeometry` 或原生 GLES2；不要退回 CPU 全屏合成 |
| 下屏刷新率低/按需 | 动画期间请求 60Hz；两屏同步 present |
| 纹理上传卡顿 | 换页前预上传；动画中绝不 `glTexImage2D` 大纹理 |
| 内存不足 | 只保留 4–6 页纹理；LRU；1GB 设备不要缓存整章 RGBA |
| 动画掉帧 | 用 delta time；允许跳帧；不要用固定 sleep |

---

## 10. 实测计划

1. 同一台 RG DS Plus，跑 100 次翻页，记录：
   - 输入到首帧延迟；
   - 每帧 CPU/GPU 时间（`eglSwapBuffers` 前后计时）；
   - dropped frames / P95；
   - RSS、温度、电流。
2. 对比四种：直接切换、160ms 滑动、220ms 32 条折页、shader curl。
3. 对比 CPU 软件折页（仅用于证明不可行）。
4. 在“下一页已预取”和“下一页未预取”两种情况下分别测。
5. 结果写回本文档，确定默认动画时长和是否开启折页。

---

## 11. 结论

- **翻页动画适合 GPU，应该走 GPU**；CPU 只负责解码/缩放和 UI 光栅化。
- **v1 用 SDL2 Banana zero-copy + GLES2**，页面纹理只上传一次，翻页只做顶点/shader 变换；
  折页用 24–32 条 mesh 就够，像素风不需要复杂 3D。
- **默认 160–220ms 滑动/折页**，支持跟手拖动和“点击立即完成”；不要用 0.38s 的文字书折页节奏。
- **不要每帧重画/拷贝整页**，不要 readback，不要串行等两块屏。
- 如果真机上 SDL2 路径不能稳定 60fps，再考虑 Bilinana 式直接 EGL/GBM；不要一开始就重写。
