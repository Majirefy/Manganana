# Manganana UI System 与变更协议

> 目标：UI 问题**按类修**，不按截图修。  
> 任何一次“这个按钮偏了/这个卡片不对/这个间距不一致”，先判断它属于 token、component，还是单页 layout；
> 能改 token/component 就不要改单个坐标。

---

## 0. 触摸模型

RG DS Plus 只有下屏触摸；竖握约定 **右页 = 触摸屏，左页 = 只读展示**。所有 hit area 只能在右页。
见 [`touch-model.md`](touch-model.md)。

## 0.1 三条硬规则

1. **页面代码不直接写组件样式。** 卡片、按钮、分段控件、滑杆、键盘键、标签、页脚，只能调用
   `design` 层；页面只负责位置/内容。
2. **同类元素共享同一组常量。** 颜色、边框、阴影、圆角、文字锚点、控件右边缘、页脚基线，
   不允许在页面里各写一份。
3. **改一个，检查全部。** 改完组件后重新生成 01–06 全部页面；至少检查首页、搜索、设置、翻页，
   再跑一次对齐清单。

---

## 1. 页面网格与 tokens

| token | 值 | 用途 |
|---|---:|---|
| `PAGE_W / PAGE_H` | 768 / 1024 | 单页逻辑尺寸 |
| `MARGIN` | 40 | 页面左右 margin |
| `CONTENT_W` | 688 | `768 - 40*2` |
| `FOOT_LINE_Y` | 944 | 页脚分隔线 |
| `FOOT_TEXT_Y` | 964 | 页脚文字基线 |
| `GAP` | 16 | 卡片/列间距 |
| `PAD` | 12 | 卡片内边距 |
| `CARD_BORDER` | 2 | 默认卡片边框 |
| `CARD_SHADOW` | 4 | 卡片硬阴影 |
| `SELECTED_BORDER` | 3 | 选中卡片边框（只改边框，不改尺寸） |
| `BTN_BORDER` | 2 | 按钮边框 |
| `BTN_SHADOW` | 3 | 按钮硬阴影 |
| `KEY_SHADOW` | 2 | 键盘键阴影 |
| `RADIUS` | 0 | 像素风：直角 |

### 常用列宽

| 类型 | 公式 |
|---|---|
| 两列卡片 | `336 + 16 + 336 = 688` |
| 三列数据块 | `216×3 + 20×2 = 688` |
| 四列主题块 | `160×4 + 16×3 = 688` |
| 键盘 | 10 列，`65×10 + 4×9 = 686`，左边 40，右边 726（留 2px 安全） |
| 底部键盘功能键 | `96 + 96 + 300 + 172 + 12×3 = 688` |

### 颜色

| token | 值 |
|---|---|
| `BG` | `#F7F8FC` |
| `CARD` | `#FFFFFF` |
| `INK` | `#17151C` |
| `MUTED` | `#7A7280` |
| `CORAL` | `#FF5A5F` |
| `YELLOW` | `#FFD43B` |
| `CYAN` | `#22C7C7` |
| `PURPLE` | `#8B5CF6` |
| `MINT` | `#6EE7B7` |

---

## 1.1 字体：Zpix（最像素）

- **唯一 UI 字体**：`mockups/fonts/zpix.ttf`；页面代码不允许引用其他字体。
- 字号自动吸附到 `10 / 12 / 14 / 16 / 18 / 20 / 24 / 30 / 48`；代码里写 11/13/15/17/28 会映射到最近档。
- 文本锚点：左对齐 `la`、右对齐 `ra`、居中 `ma` / `mm`；按钮必须用 `mm`。
- 结构性图标（电池、勾、chevron、音量）用 2px 像素线；简单符号 `→ ← × ★ − ▲` 直接使用 Zpix 字形。
- 字体覆盖：`python3 mockups/pixel/audit_font.py` 检查 `render_pixel.py` 所有字符串；
  当前 442 个唯一字符、0 缺失。新增文案若缺字，改为像素图标或换支持字符，不依赖 fallback。
- 授权：Zpix 为商业字体；项目方已决定使用，发布前确认授权范围。

---

## 2. 组件契约

### Card

```text
fill: 白/彩色
border: 2px INK（选中 3px CORAL）
shadow: 4px 硬阴影
radius: 0
padding: 12px（封面内缩 8px）
```

- 彩色 Card 只换 `fill`，边框/阴影/内边距不变。
- 选中态只改边框宽度/颜色，不改变盒子尺寸。
- 卡片顶部色条固定 6px，画在边框内，不改变内容起点。

### Button

```text
height: 44（普通）/ 48（大按钮）
border: 2px INK
shadow: 3px 硬阴影
text: anchor="mm"（真正水平+垂直居中）
```

- **纯文字按钮**：文字在按钮盒子中心。
- **复合按钮**（左侧 keycap / 右侧箭头）：文字在“去掉 keycap 和箭头后的剩余区域”中心。
- 不允许用 `anchor="la"` + 手调 y 去“看起来差不多”。
- 同一个按钮内的 keycap 尺寸固定 `26×26`，箭头固定 `10px`。

### Segmented

```text
right edge: 728
height: 30 / 32
gap: 6 / 8
border: 2px
shadow: 2px
selected: fill YELLOW
text: anchor="mm"
```

- 所有分段控件的**右边缘**对齐 `728`；不同选项数量导致的左边缘差异是允许的。
- 同一行内的按钮宽度必须相等。

### Slider

```text
track: x=440 → 668
value column: 678 → 728（50px，预留 3 位）
gap: 10
height: 8
knob: 12×20
vertical center: 行中心（row y + 24）
track bottom: row y + 28
divider: row y + 48
```

- **轨道与百分比左右并列**，不是上下排；两者垂直中心对齐。
- 百分比右边缘 = 组件右边缘 `728`；轨道右边缘 `668`；中间留 10px。
- 百分比列固定 50px，`60%` 右对齐，`100%` 也不会挤到轨道。
- 轨道底部距分割线 20px，不能贴线。
- 滑杆的值不放轨道内部，避免和填充色冲突。

### Key

```text
size: 65×54（字母）
gap: 4
border: 2px
shadow: 2px
text: anchor="mm"
```

- 键盘排与排之间的错位是键盘自身的布局，不属于 margin 不一致；但每排内部键宽/间距必须一致。

### Back + Page title

```text
back: x=40..124, y=32..66, border 2, shadow 3
title: x=148, y=36, size 24
gap: 24px
underline: x=148..212, y=72..76
```

- 所有有返回键的页面统一：设置、详情、搜索等。
- 右侧 source chip 的垂直中心与页面标题中心对齐；文本用 `anchor="lm"`。

### Group header

```text
bar: x=40..44, h=12, fill CORAL
label: x=52, size 12, ink vertically centered on bar center (y+6)
```

- 小长方形与文字必须按**墨迹**垂直居中，不能用 top 坐标直接对齐。
- 组标题只用于设置/内容分组，不参与交互。

### Stepper

```text
button: 36×30, border 2, shadow 2
label: ink-centered in the button (center_ink)
```

- `+ / −` 用 10×10 像素图标绘制并居中（含 1px 视觉阴影补偿）。
- 数值用 `center_ink` 按字形墨迹居中。

### Footer divider

```text
x: 40 → 728
y: 944
height: 1px
color: #E2E5EF
both pages: identical position and width
```

- 左右页都必须有同一条分割线；右页在 key hints 上方。
- 搜索页的输入/结果/无结果三种状态、首页、详情、设置全部一致。
- 只有沉浸阅读/翻页 HUD 例外（全宽黑条，不放 key hints）。

### Home toolbar（首页右上）

```text
source chip: 464,33 176×36
search button: 648,33 36×36
settings button: 692,33 36×36
all centers: y=51
right edge: 728
icons: magnifier / three-slider settings glyph
```

- 首页右页必须有**搜索**和**设置**的触摸入口，不能只依赖键盘快捷键。
- 三个元素共用 `y=51` 中心线；右侧全部对齐 `728`。
- 三个控件高度统一 36；两个图标按钮 36×36。
- 按钮 2px 边框、2px 硬阴影；图标 16×16 像素线稿。

### Brand lockup（首页左上）

```text
bar: 40,28 120×34, INK
icon: 24×24 at 48,33
wordmark: x=80, size 12, ink vertically centered at y=45
gap: 8 between icon and wordmark
```

- 五个色块已废弃；统一用 App icon + 字标。
- icon 与字标都垂直居中在 bar 的中心线 `y=45`；icon 左边距 8，字标紧跟 8。

### KeyHint（页脚按键提示）

```text
key box: height 24, min width 30, horizontal padding 10, border 2px
text: ink-centered (not advance-centered), anchor computed from glyph bbox
description: outside the box, size 11, anchor="lm"
group gap: 16
y: 958（页脚线 944 下方）
```

- 按键名必须用方框包住，说明在方框外，不能写成 "A 打开" 纯文本。
- 按键名按**字形墨迹**居中（`center_ink`），不能只按 advance width 居中。
- 单键方框最小 `30×24`，左右各 10px 左右；多字键按文字宽度扩展。
- 方框与说明垂直居中；组与组间距 16；整体从 `x=40` 开始。
- 左右页都不放按键提示；只有右页 footer 放。

### Tag / Badge

```text
border: 2px
height: 24 / 30
text: anchor="mm"
shadow: 0
```

- 标签是“信息”，不是“卡片”，不要套 4px 阴影。
- 选中/状态标签只换 fill/描边，不换尺寸。

### Footer

```text
line y=944
text y=964
left x=40
right x=728 (ra)
```

- 所有内容页统一；阅读页 HUD 例外（全宽黑条）。

---

## 3. 页面模式

| 页面 | 关键布局 |
|---|---|
| 01 首页 | 左：主推卡 + 3 数据块 + 最近阅读；右：2×3 网格（336+16）；最近阅读 4 槽 88×117，step 104 |
| 02 详情 | 左：封面 240×320 + 简介 + 按钮；右：章节行 + 信息卡 + 推荐 |
| 03 阅读 | 双页真实漫画 + 56px 顶栏 + 64px 底栏 |
| 04 搜索 | 左：结果/最近/范围；右：候选 + 键盘 |
| 05 设置 | 左：预览/主题/方向/动画；右：分组设置 |
| 06 翻页 | 起手/折页/落页三帧 |

---

## 4. 发现问题时的变更协议

1. **复现**：在 01–06 全部页面找同类元素，不只截图那一处。
2. **归类**：
   - 颜色/间距/边框/阴影 → token
   - 按钮/卡片/分段/滑杆/标签 → component
   - 仅某一页的特殊构图 → page layout（最后才改）
3. **改组件/token**：优先改 `design` 层；如果只能改页面，记录原因。
4. **全量回归**：重新生成 6 页；检查对齐、居中、卡片风格、页脚、页码。
5. **跑清单**：见下节；发现同类问题继续回到第 2 步。
6. **更新文档**：`docs/ui-system.md` + `mockups/pixel/README.md` 同步。

> 反例：只把设置页“恢复默认设置”的 y 从 834 改成 844。  
> 正例：加 `Button` 组件，统一 `anchor="mm"`，然后检查所有纯文字按钮。

---

## 5. 提交前对齐清单

- [ ] 页面左右 margin = 40；内容右边缘 = 728。
- [ ] 所有分段控件/步进器右边缘 = 728；滑杆百分比右边缘 = 728，轨道右边缘 = 668。
- [ ] 滑杆轨道与百分比垂直居中；百分比预留 3 位；轨道与分割线留 20px。
- [ ] 纯文字按钮文字在盒子中心（`mm`）。
- [ ] 复合按钮文字在剩余区域中心。
- [ ] 卡片 border 2px、shadow 4px；选中 border 3px，尺寸不变。
- [ ] 同类卡片内边距一致；封面内缩 8px。
- [ ] 同类型行高/间距一致（章节行、键盘键、列表行）。
- [ ] 页脚线 `40→728 @ 944`、1px、左右页完全一致；右页 key hints 在线上方。
- [ ] 左页品牌 y=964；右页 key hints y=958、说明 y=970。
- [ ] key hint：按键有方框，说明在外，组间距 16。
- [ ] 有返回键的页面：back 40..124，标题 x=148，gap 24。
- [ ] 顶部 source chip 与标题中心对齐；箭头垂直居中。
- [ ] 首页右页有搜索 / 设置图标入口，且三者中心线一致、右边缘 728。
- [ ] 页面内的设计编号 01–06 只出现在画板 caption，不出现在应用 footer。
- [ ] 所有文字只用 Zpix；无系统字体/fallback；新增文案通过 `audit_font.py`。
- [ ] 阅读页 HUD 是唯一允许突破 40 margin 的元素（全宽黑条）。

### 已知例外（有意为之）

- 复合按钮（继续阅读/阅读/打开）文字不在整个按钮中心，而在“去掉 keycap/箭头后的区域”中心。
- 键盘第 2/3 排的左右错位是键盘布局，不是 margin 错误。
- 阅读页 HUD、翻页 HUD 使用全宽黑条，不遵循 40px 内容 margin。

---

## 6. 和 C++/SDL2 的对应关系

C++ 侧的 token/约束已经落在 [`../src/ui/design.hpp`](../src/ui/design.hpp)：
`static_assert` 保证列宽/margin 不漂移，`right_aligned()` / `button_label_area()` /
`card_in_margins()` 作为运行时 audit 的契约。后续组件实现应保持同名 token/组件：

```cpp
namespace manganana::ui {
constexpr int kPageW = 768, kPageH = 1024;
constexpr int kMargin = 40, kContentW = 688;
constexpr int kFootLineY = 944, kFootTextY = 964;
constexpr int kCardBorder = 2, kCardShadow = 4, kSelectedBorder = 3;
constexpr int kButtonBorder = 2, kButtonShadow = 3, kKeyShadow = 2;
}
```

组件函数建议签名为：

```cpp
void card(Canvas&, Rect, CardStyle);
void button(Canvas&, Rect, std::string_view label, ButtonStyle);
void segmented(Canvas&, Rect right_anchored, Span<const std::string_view>, int selected);
void slider(Canvas&, int x, int right, float value);
```

- 文字居中用真实的 `measure_text` 计算，不要用固定偏移。
- 组件内部做一次 `assert/audit`：右边缘、中心、最小点击区域。
- 页面只传 Rect/内容，不传颜色/边框/阴影。

---

## 6.1 顶部状态

- 时间/电池/百分比只在**左页右上角**显示；右页（触摸页）不再重复。
- 左页状态簇右边缘 `728`，y=38；顺序为 `时间 → 电池 → 百分比`。
- 阅读页 HUD 也放在左页右上角，右边缘 `728`、`y=38`；右页只有 RTL chip。
- 设置页右侧不再画状态簇；右侧标题从 `x=148` 开始。

## 6.2 空状态图标

- 无结果/无内容用**开口空盒子**：2px 黑边、内部虚线、底部珊瑚色小标签。
- 不要再用放大镜表示“无结果”；放大镜只用于搜索输入框。
- 左页空状态用大号图标居中；右页空状态用 64px 图标 + 左对齐说明。

## 6.3 App icon

主图标是「页中少女」：漫画页 + 斜出的像素女孩 + 右上折角 + 左下青色书脊。
图标逻辑网格 `64×64`、2px 硬边框、最近邻放大。见 [`icon.md`](icon.md)。

## 7. 数据源差异

四个源的栏目/字段并不一致；“本周热门/推荐”不是源能力。见
[`source-capabilities.md`](source-capabilities.md)。首页 v1 使用 `热门 / 更新 / 书架`，
“热门”映射到各源人气/排行；推荐后续由应用侧规则或编辑列表提供。

## 8. 性能

翻页动画的 GPU/CPU 预算、60fps、跟手拖动、纹理上传和回退策略见：
[`page-turn-performance.md`](page-turn-performance.md)。
