// Manganana UI design tokens and layout contracts.
//
// This header is the C++ counterpart of docs/ui-system.md and
// mockups/pixel/README.md. Page code should pass Rects/content only;
// colors, borders, shadows, text alignment and control edges live here.
#pragma once

#include <cstdint>

namespace manganana::ui {

// ---- touch model ---------------------------------------------------------
// RG DS Plus has touch only on the bottom panel. When held sideways the
// bottom panel is the right page. Left page is display-only: no hit areas.
inline constexpr int kFrameW = 2048;
inline constexpr int kTopPanelX = 0;
inline constexpr int kTouchPanelX = 1024;
inline constexpr int kTouchPanelW = 1024;
static_assert(kTopPanelX + kTouchPanelW == kTouchPanelX);
static_assert(kTouchPanelX + kTouchPanelW == kFrameW);

enum class PageSide { LeftDisplay, RightTouch };

[[nodiscard]] constexpr bool accepts_touch(PageSide side) {
  return side == PageSide::RightTouch;
}

// ---- page geometry -------------------------------------------------------
inline constexpr int kPageW = 768;
inline constexpr int kPageH = 1024;
inline constexpr int kMargin = 40;
inline constexpr int kContentW = kPageW - kMargin * 2;  // 688
inline constexpr int kContentRight = kMargin + kContentW;  // 728
inline constexpr int kFootLineX = 40;
inline constexpr int kFootLineRight = 728;
inline constexpr int kFootLineY = 944;
inline constexpr int kFootTextY = 964;
static_assert(kFootLineX == kMargin);
static_assert(kFootLineRight == kContentRight);

// brand lockup: icon + wordmark inside the black bar on Home's left page
inline constexpr int kBrandX = 40;
inline constexpr int kBrandY = 28;
inline constexpr int kBrandW = 120;
inline constexpr int kBrandH = 34;
inline constexpr int kBrandIcon = 24;
inline constexpr int kBrandIconX = 48;
inline constexpr int kBrandIconY = 33;
inline constexpr int kBrandTextX = 80;
inline constexpr int kBrandCenterY = 45;
static_assert(kBrandIconY + kBrandIcon == kBrandCenterY + kBrandIcon / 2);
static_assert(kBrandTextX == kBrandIconX + kBrandIcon + 8);

// Home top toolbar: source chip + search + settings, one baseline.
// All three are 36px tall; the two icon buttons are 36x36.
inline constexpr int kToolbarY = 33;
inline constexpr int kIconButton = 36;
inline constexpr int kSourceChipX = 464;
inline constexpr int kSourceChipW = 176;
inline constexpr int kSearchButtonX = 648;
inline constexpr int kSettingsButtonX = 692;
static_assert(kSourceChipX + kSourceChipW + 8 == kSearchButtonX);
static_assert(kSearchButtonX + kIconButton + 8 == kSettingsButtonX);
static_assert(kSettingsButtonX + kIconButton == kContentRight);

// back button + page title on touch pages
inline constexpr int kGroupBarX = 40;
inline constexpr int kGroupBarW = 4;
inline constexpr int kGroupBarH = 12;
inline constexpr int kGroupLabelX = 52;
static_assert(kGroupBarX + kGroupBarW + 8 == kGroupLabelX);

inline constexpr int kBackX = 40;
inline constexpr int kBackW = 84;
inline constexpr int kTitleX = 148;  // 40 + 84 + 24
static_assert(kBackX + kBackW + 24 == kTitleX);

// ---- spacing -------------------------------------------------------------
inline constexpr int kGap = 16;
inline constexpr int kPad = 12;
inline constexpr int kColGap = 20;      // 3-column stat blocks
inline constexpr int kKeyGap = 4;
inline constexpr int kKeyW = 65;
inline constexpr int kKeyH = 54;

// ---- component metrics ---------------------------------------------------
inline constexpr int kCardBorder = 2;
inline constexpr int kCardShadow = 4;
inline constexpr int kSelectedBorder = 3;
inline constexpr int kCardTopStrip = 6;
inline constexpr int kButtonBorder = 2;
inline constexpr int kButtonShadow = 3;
inline constexpr int kButtonH = 44;
inline constexpr int kButtonHLarge = 48;
inline constexpr int kKeyBorder = 2;
inline constexpr int kKeyShadow = 2;
inline constexpr int kHintH = 24;
inline constexpr int kHintGap = 16;
inline constexpr int kHintY = 958;
inline constexpr int kRadius = 0;  // pixel style: square corners

// ---- home recent / cache / slider ---------------------------------------
inline constexpr int kRecentW = 88;
inline constexpr int kRecentH = 117;
inline constexpr int kRecentStep = 104;  // 88 + 16
inline constexpr int kRecentSlots = 4;
inline constexpr int kCacheW = 272;

inline constexpr int kSliderX = 440;
inline constexpr int kSliderTrackRight = 668;
inline constexpr int kSliderValueRight = kContentRight;  // 728
inline constexpr int kSliderValueW = 50;                 // reserves 100%
inline constexpr int kSliderGap = 10;
inline constexpr int kSliderH = 8;
inline constexpr int kSliderKnobW = 12;
inline constexpr int kSliderKnobH = 20;

static_assert(kSliderTrackRight + kSliderGap + kSliderValueW == kContentRight);
static_assert(kRecentW * 4 + kGap * 3 == 400);
static_assert(kMargin + 400 + kGap + kCacheW == kContentRight);

// ---- column widths -------------------------------------------------------
inline constexpr int kTwoColW = 336;    // 336*2 + 16 == 688
inline constexpr int kThreeColW = 216;  // 216*3 + 20*2 == 688
inline constexpr int kFourColW = 160;   // 160*4 + 16*3 == 688

static_assert(kMargin * 2 + kContentW == kPageW);
static_assert(kTwoColW * 2 + kGap == kContentW);
static_assert(kThreeColW * 3 + kColGap * 2 == kContentW);
static_assert(kFourColW * 4 + kGap * 3 == kContentW);
static_assert(kContentRight == 728);

// ---- typography ----------------------------------------------------------
// Zpix ("最像素") is the only UI font. Do not add fallback families.
inline constexpr const char* kFontFamily = "Zpix";
inline constexpr int kFontMicro = 10;
inline constexpr int kFontCaption = 12;
inline constexpr int kFontMeta = 12;
inline constexpr int kFontBody = 14;
inline constexpr int kFontLabel = 16;
inline constexpr int kFontSection = 18;
inline constexpr int kFontTitle = 20;
inline constexpr int kFontPage = 24;
inline constexpr int kFontDisplay = 30;
inline constexpr int kFontHero = 48;

// ---- colors --------------------------------------------------------------
struct Color {
  std::uint8_t r, g, b, a = 255;
};

// Active theme colors. App calls applyTheme() before rendering; the design
// tokens stay as globals so existing screens do not need a theme parameter.
struct ThemePalette {
  Color bg, card, ink, ink2, muted, coral, yellow, cyan, purple, mint, on_accent;
};

inline Color kBg{0xF7, 0xF8, 0xFC};
inline Color kCard{0xFF, 0xFF, 0xFF};
inline Color kInk{0x17, 0x15, 0x1C};
inline Color kInk2{0x4A, 0x45, 0x52};
inline Color kMuted{0x7A, 0x72, 0x80};
inline Color kCoral{0xFF, 0x5A, 0x5F};
inline Color kYellow{0xFF, 0xD4, 0x3B};
inline Color kCyan{0x22, 0xC7, 0xC7};
inline Color kPurple{0x8B, 0x5C, 0xF6};
inline Color kMint{0x6E, 0xE7, 0xB7};
inline Color kOnAccent{0x17, 0x15, 0x1C};

inline ThemePalette themePalette(int theme) {
  switch (theme) {
    case 1:  // night
      return {{0x17, 0x15, 0x1C}, {0x24, 0x21, 0x2D}, {0xF4, 0xF1, 0xFA},
              {0xD6, 0xCE, 0xE4}, {0x9B, 0x92, 0xA8}, {0xFF, 0x6B, 0x6B},
              {0xFF, 0xD4, 0x3B}, {0x2F, 0xD3, 0xD3}, {0xB1, 0x8C, 0xFF},
              {0x6E, 0xE7, 0xB7}, {0x0B, 0x0A, 0x0F}};
    case 2:  // candy
      return {{0xFF, 0xF3, 0xF8}, {0xFF, 0xFF, 0xFF}, {0x3B, 0x1F, 0x33},
              {0x5C, 0x34, 0x50}, {0x8C, 0x6A, 0x7E}, {0xFF, 0x4F, 0x8B},
              {0xFF, 0xC8, 0x57}, {0x38, 0xC6, 0xD9}, {0xA2, 0x59, 0xFF},
              {0x6E, 0xE7, 0xB7}, {0x0B, 0x0A, 0x0F}};
    case 3:  // high contrast
      return {{0xFF, 0xFF, 0xFF}, {0xFF, 0xFF, 0xFF}, {0x00, 0x00, 0x00},
              {0x11, 0x11, 0x11}, {0x33, 0x33, 0x33}, {0xE0, 0x00, 0x28},
              {0xFF, 0xC4, 0x00}, {0x00, 0x8C, 0xA8}, {0x6A, 0x00, 0xD4},
              {0x00, 0x8A, 0x5A}, {0x00, 0x00, 0x00}};
    default:  // cold white
      return {{0xF7, 0xF8, 0xFC}, {0xFF, 0xFF, 0xFF}, {0x17, 0x15, 0x1C},
              {0x4A, 0x45, 0x52}, {0x7A, 0x72, 0x80}, {0xFF, 0x5A, 0x5F},
              {0xFF, 0xD4, 0x3B}, {0x22, 0xC7, 0xC7}, {0x8B, 0x5C, 0xF6},
              {0x6E, 0xE7, 0xB7}, {0x0B, 0x0A, 0x0F}};
  }
}

inline void applyTheme(int theme) {
  const ThemePalette p = themePalette(theme);
  kBg = p.bg; kCard = p.card; kInk = p.ink; kInk2 = p.ink2; kMuted = p.muted;
  kCoral = p.coral; kYellow = p.yellow; kCyan = p.cyan; kPurple = p.purple;
  kMint = p.mint;
  kOnAccent = p.on_accent;
}

// ---- rect helpers --------------------------------------------------------
struct Rect {
  int x = 0, y = 0, w = 0, h = 0;

  [[nodiscard]] constexpr int right() const { return x + w; }
  [[nodiscard]] constexpr int bottom() const { return y + h; }
  [[nodiscard]] constexpr int center_x() const { return x + w / 2; }
  [[nodiscard]] constexpr int center_y() const { return y + h / 2; }
  [[nodiscard]] constexpr bool contains(int px, int py) const {
    return px >= x && px < right() && py >= y && py < bottom();
  }
};

struct HitArea {
  Rect rect{};
  PageSide side = PageSide::LeftDisplay;
  int action = 0;

  [[nodiscard]] constexpr bool hit(int px, int py) const {
    return accepts_touch(side) && rect.contains(px, py);
  }
};

[[nodiscard]] constexpr Rect two_col(int column, int y, int h) {
  return Rect{kMargin + column * (kTwoColW + kGap), y, kTwoColW, h};
}

[[nodiscard]] constexpr Rect three_col(int column, int y, int h) {
  return Rect{kMargin + column * (kThreeColW + kColGap), y, kThreeColW, h};
}

[[nodiscard]] constexpr Rect four_col(int column, int y, int h) {
  return Rect{kMargin + column * (kFourColW + kGap), y, kFourColW, h};
}

// Control edges: every Segmented/Slider/Stepper must end here.
[[nodiscard]] constexpr bool right_aligned(const Rect& r,
                                           int edge = kContentRight) {
  return r.right() == edge;
}

// Text contracts. The renderer must center with real measured text, not a
// fixed baseline offset. These enums are here so page code can state intent.
enum class TextAlign { Left, Center, Right };
enum class TextVAlign { Top, Middle, Bottom };

struct TextSpec {
  TextAlign h = TextAlign::Left;
  TextVAlign v = TextVAlign::Top;
};

// Component intent. Keep page code declarative.
struct CardSpec {
  Rect rect{};
  Color fill = kCard;
  bool selected = false;
  Color top_strip{};  // alpha 0 == no strip
  bool has_top_strip = false;
  PageSide side = PageSide::LeftDisplay;
  bool interactive = false;  // only RightTouch cards get hit areas
};

struct ButtonSpec {
  Rect rect{};
  PageSide side = PageSide::RightTouch;  // buttons never belong on the display page
  Color fill = kInk;
  Color fg = kCard;
  bool keycap = false;  // 26x26 keycap at left
  bool arrow = false;   // 10px arrow at right
  int text_size = 14;
  bool centered_text = true;
};

// A composite button's label must be centered in the area that remains after
// the keycap/arrow. This helper returns that area; the renderer centers text
// inside it with measured glyph bounds.
[[nodiscard]] constexpr Rect button_label_area(const ButtonSpec& b) {
  const int left = b.rect.x + (b.keycap ? 46 : 12);
  const int right = b.rect.right() - (b.arrow ? 28 : 12);
  return Rect{left, b.rect.y, right - left, b.rect.h};
}

// Runtime checks the renderer should assert in debug builds.
[[nodiscard]] constexpr bool card_in_margins(const Rect& r) {
  return r.x >= kMargin && r.right() <= kContentRight;
}

}  // namespace manganana::ui
