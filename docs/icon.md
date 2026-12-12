# Manganana App Icon

## 选定方向

**B · 页中少女**：漫画页 + 从右侧斜出的像素女孩 + 右上折角 + 左下青色书脊。

- 黄色底，和 UI 的主色一致。
- 白色漫画页，2px 黑边，直角；右侧页边被头发压住，形成“从页面里探出来”的感觉。
- 蓝色像素头发，冷色和 UI 的 CYAN/PURPLE 呼应。
- 眼睛**只有两颗黑色小点**，不做高光、不做睫毛，保证 32px 仍然干净。
- 头像（含头发）约 `22×29 / 44 内页`，即内页的**宽度 1/2、高度 2/3**；在 64 画布中约 `22×29`，页面留白明显。
- 右上珊瑚色折角、左下青色条保留，和原 M 页构图一致。
- 备选 **A · 翻开**：更直白的双页漫画书，但 32px 时页格和书脊细节偏多。

## 规格

```text
logical grid: 64×64
outer border: 2px INK
palette: INK / YELLOW / WHITE / CORAL / CYAN / HAIR_BLUE / SKIN / BLUSH
corners: square
gradient: none
scaling: nearest-neighbour only
```

- 图标本身不含文字；应用名靠系统 label。
- 不要加圆角、渐变、抗锯齿缩放。
- 48/32px 用 nearest 从 64 逻辑网格缩，不重新画。

## 文件

| 文件 | 用途 |
|---|---|
| `mockups/icon/manganana-icon-512.png` | 主图标 512 |
| `mockups/icon/manganana-icon-256.png` | 256 |
| `mockups/icon/manganana-icon-128.png` | 128 |
| `mockups/icon/manganana-icon-64.png` | 64 / BananaOS 常用 |
| `mockups/icon/manganana-icon-48.png` | 48 |
| `mockups/icon/manganana-icon-32.png` | 32 |
| `mockups/icon/alternate-book-*` | 备选“翻开”方向 |
| `mockups/icon/icon-preview.png` | 主图标与尺寸预览 |
| `mockups/icon/icon-directions.png` | A/B 两个方向对比 |
| `mockups/icon/render_icon.py` | 可重生成脚本 |

## 使用建议

- BananaOS 应用列表：优先 64 或 128。
- 启动器/商店：512。
- 深色背景上直接用黄色底图标；不要再加外发光。
- 如果系统需要单色图标，可只保留 M 和折角轮廓，不要把黄色底做成透明。
