#pragma once

#include <M5Unified.h>
#include <math.h>
#include <stdint.h>

// RGB565 调色板常量 (经典 FC 魂斗罗鲜明高对比配色)
namespace Pal {
constexpr uint16_t TRANSP     = 0x0001; // 透明占位色（绘制时跳过）
constexpr uint16_t BLACK      = 0x0000;
constexpr uint16_t WHITE      = 0xFFFF;
constexpr uint16_t SKY_DARK   = 0x0024;
constexpr uint16_t SKY_MID    = 0x0049;
constexpr uint16_t JUNGLE_BG1 = 0x0202;
constexpr uint16_t JUNGLE_BG2 = 0x0364;
constexpr uint16_t GRASS_TOP  = 0x2F44;
constexpr uint16_t GRASS_HI   = 0x7FE8;
constexpr uint16_t DIRT_MID   = 0x6202;
constexpr uint16_t DIRT_DARK  = 0x3900;
constexpr uint16_t ROCK_LIGHT = 0x8C51;
constexpr uint16_t ROCK_DARK  = 0x4A49;
constexpr uint16_t WATER_TOP  = 0x3DFD;
constexpr uint16_t WATER_DEEP = 0x0256;
constexpr uint16_t WOOD_LIGHT = 0xCC44;
constexpr uint16_t WOOD_DARK  = 0x71E1;
constexpr uint16_t STEEL_HI   = 0xCE79;
constexpr uint16_t STEEL_MID  = 0x7BCF;
constexpr uint16_t STEEL_DARK = 0x39E7;

constexpr uint16_t SKIN       = 0xFD33;
constexpr uint16_t HAIR       = 0x5180;
constexpr uint16_t BANDANA    = 0xF800;
constexpr uint16_t PANTS_BLUE = 0x1A9F;
constexpr uint16_t PANTS_DARK = 0x0935;
constexpr uint16_t BOOT_GRAY  = 0x9CF3;

constexpr uint16_t ENEMY_GRN  = 0x2DE4;
constexpr uint16_t ENEMY_RED  = 0xF844;
constexpr uint16_t ENEMY_DK   = 0x6800;

constexpr uint16_t ORANGE     = 0xFC40;
constexpr uint16_t YELLOW     = 0xFFE0;
constexpr uint16_t CYAN       = 0x07FF;
constexpr uint16_t MAGENTA    = 0xF81F;
constexpr uint16_t RED_GLOW   = 0xFA04;
}  // namespace Pal

// 12x16 魂斗罗主角奔跑/站立像素图 (字符映射调色板)
// '.'=透明, 'R'=红头巾, 'S'=皮肤, 'H'=头发, 'B'=蓝裤, 'D'=深蓝, 'G'=金属枪/靴, 'W'=白高光
inline uint16_t mapCharColor(char c, bool isBlueP1 = true) {
  switch (c) {
    case '.': return Pal::TRANSP;
    case 'R': return Pal::BANDANA;
    case 'S': return Pal::SKIN;
    case 'H': return Pal::HAIR;
    case 'B': return isBlueP1 ? Pal::PANTS_BLUE : Pal::ENEMY_RED;
    case 'D': return isBlueP1 ? Pal::PANTS_DARK : Pal::ENEMY_DK;
    case 'G': return Pal::STEEL_MID;
    case 'L': return Pal::STEEL_HI;
    case 'K': return Pal::BLACK;
    case 'W': return Pal::WHITE;
    case 'E': return Pal::ENEMY_GRN;
    case 'Y': return Pal::YELLOW;
    case 'O': return Pal::ORANGE;
    default:  return Pal::TRANSP;
  }
}

inline void drawPixelSprite(LGFX_Sprite& dst, int x, int y,
                            const char* const* rows, int w, int h,
                            bool flipX, bool isBlueP1 = true,
                            bool flashWhite = false) {
  for (int row = 0; row < h; ++row) {
    const char* line = rows[row];
    for (int col = 0; col < w; ++col) {
      char ch = line[flipX ? (w - 1 - col) : col];
      if (ch == '.') continue;
      uint16_t color = flashWhite ? Pal::WHITE : mapCharColor(ch, isBlueP1);
      int px = x + col;
      int py = y + row;
      if (px >= 0 && px < dst.width() && py >= 0 && py < dst.height()) {
        dst.drawPixel(px, py, color);
      }
    }
  }
}

// 主角站立/瞄准头部+上身 (14x22, 默认朝右)
static const char* const HERO_STAND_SPR[22] = {
  "....RRRRRR....",
  "...RRRRRRRRW..",
  "...HHHSSSS....",
  "...HHHSSKSS...",
  "....SSSSSS....",
  "....SSSS......",
  "..SSSSSSSSSS..",
  "..SSLLLLLLLL..",
  "..SSGGGGGGGK..",
  "...SSSSSS.....",
  "...BBBBBB.....",
  "...BBBBBB.....",
  "...BB..BB.....",
  "...BB..BB.....",
  "...DD..DD.....",
  "...DD..DD.....",
  "...DD..DD.....",
  "...GG..GG.....",
  "...GG..GG.....",
  "..GGG..GGG....",
  "..KKK..KKK....",
  "..............",
};

// 主角奔跑帧 A (14x22)
static const char* const HERO_RUN1_SPR[22] = {
  "....RRRRRR....",
  "...RRRRRRRRW..",
  "...HHHSSSS....",
  "...HHHSSKSS...",
  "....SSSSSS....",
  "....SSSS......",
  "..SSSSSSSSSS..",
  "..SSLLLLLLLL..",
  "..SSGGGGGGGK..",
  "...SSSSSS.....",
  "...BBBBBB.....",
  "..BBBB.BBB....",
  ".BBB....BBB...",
  ".DD......DD...",
  ".DD......DD...",
  "GGG......GGG..",
  "KKK......KK...",
  "..............",
  "..............",
  "..............",
  "..............",
  "..............",
};

// 主角奔跑帧 B (14x22)
static const char* const HERO_RUN2_SPR[22] = {
  "..............",
  "....RRRRRR....",
  "...RRRRRRRRW..",
  "...HHHSSSS....",
  "...HHHSSKSS...",
  "....SSSSSS....",
  "...SSSSSSSSS..",
  "...SSLLLLLLLL.",
  "...SSGGGGGGGK.",
  "....SSSSS.....",
  "....BBBBBB....",
  "....BBBBBB....",
  "...BBB..BBB...",
  "...DD....DD...",
  "..DDD....DDD..",
  "..GG......GG..",
  "..KK......KK..",
  "..............",
  "..............",
  "..............",
  "..............",
  "..............",
};

// 主角卧倒开火 (20x10, 朝右)
static const char* const HERO_PRONE_SPR[10] = {
  "..........RRRRRR....",
  ".........RRRRRRRRW..",
  ".........HHHSSSS....",
  ".........HHHSSKSS...",
  "..GGGGDBBBSSSSSSSS..",
  ".KKKKDDBBBBSSLLLLLL.",
  ".GGGGDDBBBBSSGGGGGG.",
  "....................",
  "....................",
  "....................",
};

// 主角水中涉水帧 (14x13, 水面以上部分)
static const char* const HERO_WADE_SPR[13] = {
  "....RRRRRR....",
  "...RRRRRRRRW..",
  "...HHHSSSS....",
  "...HHHSSKSS...",
  "....SSSSSS....",
  "....SSSS......",
  "..SSSSSSSSSS..",
  "..SSLLLLLLLL..",
  "..SSGGGGGGGK..",
  "...SSSSSS.....",
  "...BBBBBB.....",
  "..WWWWWWWWWW..",
  "..............",
};

// 跳跃空中旋转球 (12x12)
static const char* const HERO_SPIN_SPR[12] = {
  "...RRRRRR...",
  "..RRRRBBBB..",
  ".RRSSSSBBBB.",
  ".RSSHSSBBBB.",
  "SSSSSSSDDDDD",
  "SSLLLLDDDDDD",
  "SSSSGGDDDDGG",
  ".SSGGGGGGGG.",
  ".BBBBGGGGGG.",
  "..BBBBBBBB..",
  "...DDDDDD...",
  "............",
};

// 敌军绿衣冲锋兵 (Runner 12x20)
static const char* const ENEMY_RUN1_SPR[20] = {
  "...EEEEEE...",
  "..EEEEEEEE..",
  "...SSSSSS...",
  "...SKSSSS...",
  "....SSSS....",
  "..EEEEEEEE..",
  "..EEGGGGGG..",
  "..EEEEEEEE..",
  "...EEEEEE...",
  "..EEE..EEE..",
  ".EEE....EEE.",
  ".EE......EE.",
  "DD........DD",
  "KK........KK",
  "............",
  "............",
  "............",
  "............",
  "............",
  "............",
};

static const char* const ENEMY_RUN2_SPR[20] = {
  "............",
  "...EEEEEE...",
  "..EEEEEEEE..",
  "...SSSSSS...",
  "...SKSSSS...",
  "....SSSS....",
  "..EEEEEEEE..",
  "..EEGGGGGG..",
  "...EEEEEE...",
  "...EEEEEE...",
  "...EE..EE...",
  "..EE....EE..",
  "..DD....DD..",
  "..KK....KK..",
  "............",
  "............",
  "............",
  "............",
  "............",
  "............",
};

// 敌军红衣狙击兵 (Sniper 14x18)
static const char* const ENEMY_SNIPER_SPR[18] = {
  "....RRRRRR....",
  "...RRRRRRRR...",
  "....SSSSSS....",
  "....SKSSSS....",
  ".....SSSS.....",
  "..RRRRRRRRRR..",
  ".RRRGGGGGGGG..",
  ".RRRGGGGGGGG..",
  "..RRRRRRRR....",
  "..RRRRRRRR....",
  "..DDD..DDD....",
  "..DDD..DDD....",
  "..KKK..KKK....",
  "..............",
  "..............",
  "..............",
  "..............",
  "..............",
};

// 绘制经典魂斗罗 L 弹（厚实发光青白激光束，沿速度方向延伸）
inline void drawLaserBeam(LGFX_Sprite& dst, int bx, int by,
                          float vx, float vy, uint32_t frame) {
  float spd = sqrtf(vx * vx + vy * vy);
  float ux = (spd > 0.05f) ? (vx / spd) : 1.0f;
  float uy = (spd > 0.05f) ? (vy / spd) : 0.0f;
  int nx = static_cast<int>(roundf(-uy));
  int ny = static_cast<int>(roundf(ux));
  if (nx == 0 && ny == 0) ny = 1;

  int x0 = bx - static_cast<int>(roundf(ux * 18.0f));
  int y0 = by - static_cast<int>(roundf(uy * 18.0f));
  int x1 = bx + static_cast<int>(roundf(ux * 14.0f));
  int y1 = by + static_cast<int>(roundf(uy * 14.0f));

  // 外层青色高能光晕（3px 宽）
  dst.drawLine(x0 + nx, y0 + ny, x1 + nx, y1 + ny, Pal::CYAN);
  dst.drawLine(x0 - nx, y0 - ny, x1 - nx, y1 - ny, Pal::CYAN);
  dst.drawLine(x0, y0, x1, y1, Pal::CYAN);

  // 经典 FC 分段脉冲高光节
  int phase = static_cast<int>(frame & 3);
  for (int s = -14 + phase * 2; s <= 10; s += 8) {
    int sx0 = bx + static_cast<int>(roundf(ux * s));
    int sy0 = by + static_cast<int>(roundf(uy * s));
    int sx1 = bx + static_cast<int>(roundf(ux * (s + 4)));
    int sy1 = by + static_cast<int>(roundf(uy * (s + 4)));
    dst.drawLine(sx0, sy0, sx1, sy1, Pal::WHITE);
    dst.drawPixel(sx0 + nx, sy0 + ny, Pal::WHITE);
    dst.drawPixel(sx0 - nx, sy0 - ny, Pal::WHITE);
  }

  // 内层亮白核心与激光头部耀斑
  int cx0 = bx - static_cast<int>(roundf(ux * 14.0f));
  int cy0 = by - static_cast<int>(roundf(uy * 14.0f));
  dst.drawLine(cx0, cy0, x1, y1, Pal::WHITE);
  dst.fillCircle(x1, y1, 2, Pal::CYAN);
  dst.fillCircle(x1, y1, 1, Pal::WHITE);
}
