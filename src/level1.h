#pragma once

#include <stdint.h>

// 世界尺寸 (适配 240x135 全比例缩略版魂斗罗第一关：丛林 Jungle)
constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 135;
constexpr int WORLD_W = 2400;
constexpr int BOSS_CAM_X = 2128;  // 到达 2128 时镜头锁定在 Boss 基地大门战区
constexpr int BOSS_WALL_X = 2292;

enum PlatformType : uint8_t {
  PLAT_SOLID_GROUND = 0,  // 实心岩石/地面，不可向下穿
  PLAT_ONEWAY = 1,        // 单向高台/树干/钢架，可从下跳上、按 下+跳 向下穿
  PLAT_WATER_BED = 2,     // 浅水涉水区（水面在 y - 8）
};

struct PlatformDef {
  int16_t x1;
  int16_t x2;
  int16_t y;
  PlatformType type;
};

// 第一关完整地形定义
static const PlatformDef STAGE1_PLATFORMS[] = {
  // ===== 1. 丛林登陆段 (0 .. 496) =====
  {0,    220, 108, PLAT_SOLID_GROUND},
  {0,    112,  82, PLAT_ONEWAY},
  {96,   220,  54, PLAT_ONEWAY},
  // 第一段浅水沟 (220 .. 360)
  {220,  360, 120, PLAT_WATER_BED},
  {236,  344,  82, PLAT_ONEWAY},
  // 第一座木桥前岸 (360 .. 496)
  {360,  496, 108, PLAT_SOLID_GROUND},
  {404,  496,  82, PLAT_ONEWAY},

  // ===== 2. 第一座爆破木桥 (496 .. 704) 下方为致命悬崖 =====
  // (桥段由动态 BridgeSegment 数组提供站立碰撞)

  // ===== 3. 崖壁炮台与森林段 (704 .. 1152) =====
  {704,  900, 108, PLAT_SOLID_GROUND},
  {704,  760,  82, PLAT_ONEWAY},
  {740,  880,  82, PLAT_ONEWAY},
  {780,  864,  54, PLAT_ONEWAY},
  // 中段水潭与踏脚石 (900 .. 1020)
  {900, 1020, 120, PLAT_WATER_BED},
  {936,  988,  92, PLAT_ONEWAY},
  {904, 1044,  62, PLAT_ONEWAY},
  // 第二座木桥前岸 (1020 .. 1152)
  {1020, 1152, 108, PLAT_SOLID_GROUND},
  {1060, 1152,  82, PLAT_ONEWAY},

  // ===== 4. 第二座爆破木桥 (1152 .. 1360) 下方为致命悬崖 =====

  // ===== 5. 瀑布前哨与双层钢架 (1360 .. 2080) =====
  {1360, 1580, 108, PLAT_SOLID_GROUND},
  {1360, 1468,  82, PLAT_ONEWAY},
  {1440, 1564,  56, PLAT_ONEWAY},
  // 宽阔水道与浮台 (1580 .. 1760)
  {1580, 1760, 120, PLAT_WATER_BED},
  {1600, 1656,  84, PLAT_ONEWAY},
  {1688, 1744,  84, PLAT_ONEWAY},
  {1632, 1724,  56, PLAT_ONEWAY},
  // 基地外围高墙防线 (1760 .. 2080)
  {1760, 1900, 108, PLAT_SOLID_GROUND},
  {1784, 1924,  80, PLAT_ONEWAY},
  {1900, 1952, 120, PLAT_WATER_BED},
  {1952, 2080, 108, PLAT_SOLID_GROUND},
  {1952, 2052,  80, PLAT_ONEWAY},

  // ===== 6. 关底 BOSS 基地大门战区 (2080 .. 2400) =====
  {2080, 2368, 108, PLAT_SOLID_GROUND},
  {2148, 2224,  80, PLAT_ONEWAY},
};

constexpr int NUM_PLATFORMS = sizeof(STAGE1_PLATFORMS) / sizeof(PlatformDef);

// 爆破木桥定义（两座桥，每座 13 节 x 16px = 208px）
struct BridgeDef {
  int16_t startX;
  int16_t y;
  uint8_t numSegments;
};

static const BridgeDef STAGE1_BRIDGES[2] = {
  {496,  82, 13},   // 第一座爆破木桥: 496 .. 704
  {1152, 82, 13},   // 第二座爆破木桥: 1152 .. 1360
};

enum WeaponType : uint8_t {
  WPN_N = 0,  // Normal 步枪
  WPN_M = 1,  // Machine Gun 机枪
  WPN_S = 2,  // Spread Gun 5发散弹
  WPN_L = 3,  // Laser 激光枪
  WPN_F = 4,  // Fireball 螺旋火球
};

enum PowerupKind : uint8_t {
  PWR_M = 0,
  PWR_S = 1,
  PWR_L = 2,
  PWR_F = 3,
  PWR_R = 4,  // Rapid 射速提升
  PWR_B = 5,  // Barrier 无敌护盾
};

// 空中飞囊（Flying Capsule）触发点定义
struct CapsuleSpawnDef {
  int16_t triggerCamX;
  int16_t y;
  PowerupKind reward;
};

static const CapsuleSpawnDef STAGE1_CAPSULES[] = {
  {60,   32, PWR_M},   // 第一段丛林: 机枪 M
  {560,  30, PWR_S},   // 第一桥后/森林前: 灵魂散弹 S
  {1020, 32, PWR_R},   // 第二桥前: 加速弹 R
  {1360, 28, PWR_F},   // 第二桥后: 螺旋火球 F
  {1620, 28, PWR_L},   // 水道前哨: 激光枪 L
  {1840, 30, PWR_B},   // 基地前总攻: 无敌护盾 B
  {2020, 30, PWR_S},   // Boss 战前再补给一次 S 散弹
};

constexpr int NUM_CAPSULES = sizeof(STAGE1_CAPSULES) / sizeof(CapsuleSpawnDef);

enum EnemyKind : uint8_t {
  ENM_RUNNER = 0,       // 绿衣冲锋杂兵（跑动+遇崖跳跃）
  ENM_SNIPER = 1,       // 红衣固定狙击兵（8向瞄准射击）
  ENM_WALL_TURRET = 2,  // 墙壁旋转红炮台（12向旋转瞄准）
  ENM_PILLBOX = 3,      // 地面红帽暗堡炮塔（露出射击/缩回无敌）
};

struct EnemySpawnDef {
  int16_t x;
  int16_t y;
  EnemyKind kind;
  int8_t dir;  // -1 朝左, +1 朝右
};

static const EnemySpawnDef STAGE1_ENEMIES[] = {
  // 段1: 丛林
  {190,  54, ENM_SNIPER, -1},
  {230, 108, ENM_RUNNER, -1},
  {310,  82, ENM_SNIPER, -1},
  {350, 108, ENM_RUNNER, -1},
  {455,  82, ENM_SNIPER, -1},
  {485, 108, ENM_RUNNER, -1},

  // 段2: 第一座桥上的冲锋兵
  {620,  82, ENM_RUNNER, -1},
  {680,  82, ENM_RUNNER, -1},

  // 段3: 森林与墙壁炮台
  {760, 108, ENM_RUNNER, -1},
  {796,  92, ENM_WALL_TURRET, -1},
  {830,  54, ENM_SNIPER, -1},
  {870, 108, ENM_PILLBOX, -1},
  {960,  62, ENM_SNIPER, -1},
  {1010, 62, ENM_WALL_TURRET, -1},
  {1075, 108, ENM_RUNNER, -1},
  {1115, 82, ENM_SNIPER, -1},

  // 段4: 第二座桥上的迎面敌兵
  {1260, 82, ENM_RUNNER, -1},
  {1330, 82, ENM_RUNNER, -1},
  {1395, 82, ENM_SNIPER, -1},

  // 段5: 瀑布前哨与基地防线
  {1440, 108, ENM_RUNNER, -1},
  {1495,  90, ENM_WALL_TURRET, -1},
  {1520,  56, ENM_SNIPER, -1},
  {1560, 108, ENM_PILLBOX, -1},
  {1635,  84, ENM_SNIPER, -1},
  {1685,  56, ENM_WALL_TURRET, -1},
  {1730,  84, ENM_RUNNER, -1},
  {1825, 108, ENM_PILLBOX, -1},
  {1865,  80, ENM_SNIPER, -1},
  {1935,  90, ENM_WALL_TURRET, -1},
  {1990, 108, ENM_RUNNER, -1},
  {2020,  80, ENM_SNIPER, -1},
  {2065, 108, ENM_PILLBOX, -1},
};

constexpr int NUM_ENEMY_SPAWNS = sizeof(STAGE1_ENEMIES) / sizeof(EnemySpawnDef);
