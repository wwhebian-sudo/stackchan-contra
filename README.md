<!-- en-overview-added -->
> **English Overview** · *Full Chinese documentation is preserved below.*

# stackchan-contra

8-stage retro NES-style Contra firmware for **StackChan** controlled with **M5StickC Plus**.

- **Hardware / Platform**: StackChan + M5StickC Plus
- **Author**: [Hebian (`wwhebian-sudo`)](https://github.com/wwhebian-sudo)

---

# StackChan Contra（魂斗罗全 8 关完整版）

![StackChan Contra Cover](docs/cover.jpg)

为 M5Stack StackChan 套装官方无线遥控器（**M5StickC-Plus / M5StickC-Plus2 + Hat Mini JoyC**）打造的复古 FC《魂斗罗》（Contra）**全 8 关完整仿真固件**。

> An 8-stage retro NES Contra recreation firmware built for the M5Stack StackChan controller (**M5StickC-Plus / M5StickC-Plus2 + Hat Mini JoyC**), featuring side-scrolling, 3D pseudo-perspective corridors, vertical waterfall climbing, classic N/M/S/L/F/R/B weapons, and built-in buzzer chiptune audio.

---

## 硬件要求与握持布局

- **主机**：`M5StickC-Plus`（ESP32-PICO-D4, 240×135 LCD）或 `M5StickC-Plus2`
- **外设**：`Hat Mini JoyC`（I2C 地址 `0x54`，`SDA=G0, SCL=G26`，支持热插拔自动重连与 NVS 掉电保存三步校准）

将 **Hat Mini JoyC** 插在机身顶部 HAT 接口后，**逆时针横握 90°**（**摇杆在左侧**，屏幕居中 `rotation = 1`，**M5 大按钮在右侧**）：

| 按键 / 外设 | 游戏内功能 | 菜单 / 系统功能 |
| :--- | :--- | :--- |
| **左侧摇杆** (`Hat Mini JoyC`) | 8 向移动与瞄准（站立纯下 = 卧倒，水中纯下 = 潜水） | 上下/左右切换选项与选关 |
| **自动开火**（默认开启） | 全程自动连续发射当前武器子弹（潜入水底停止） | 暂停菜单可切换自动 / 手动 |
| **右侧 M5 大键 (`BtnA`)** | **跳跃**（高台按 `下 + 跳` 落到底层）；手动模式下用于开火 | 确认 / 开始游戏 |
| **摇杆按键 / `BtnB` / `BtnPWR` 短按** | 打开暂停与设置菜单（含难度、连发开关、摇杆三步校准） | 返回 / 取消 |
| **JoyC RGB 灯效** | 随武器（`N/M/S/L/F`）、护盾（七彩）与阵亡（红闪）实时联动 | — |

---

## 全 8 关完整战役

1. **Stage 1: JUNGLE（丛林）**：双层平台、涉水潜伏、两座爆破坍塌木桥、旋转炮台与基地大门 Boss。
2. **Stage 2: BASE 1（纵深基地 1）**：3D 伪纵深走廊视角、能量节点、滚地雷球、横扫激光与防御电脑核心 Boss。
3. **Stage 3: WATERFALL（瀑布攀岩）**：垂直向上攀岩滚屏、移动桥梁、顶部落石与瀑布顶端触手巨兽 Boss。
4. **Stage 4: BASE 2（纵深基地 2）**：紫金异形纵深基地、装甲开合节点与双生分裂幻影核心 Boss。
5. **Stage 5: SNOW FIELD（雪原）**：飘雪冰原、重装甲雪地坦克与 UFO 母舰 Boss。
6. **Stage 6: ENERGY ZONE（能源区）**：工业管线、节奏喷火陷阱与能源重装机械巨人 Boss。
7. **Stage 7: HANGAR（飞机库）**：大跨度深渊、移动矿车平台与双联重炮防卫墙 Boss。
8. **Stage 8: ALIEN LAIR（异形巢穴 + 大结局）**：跳蜘蛛卵囊、异形红色大心脏最终 Boss，通关后触发直升机逃离与红隼岛大爆炸结局动画！

标题画面可用摇杆左右直接选择 **1~8 关** 开打，也可从第 1 关一路连打通关。

---

## 武器与道具系统

- **`N`（Normal）**：初始步枪
- **`M`（Machine Gun）**：高速连射机枪
- **`S`（Spread Gun）**：经典 5 发扇形散弹
- **`L`（Laser）**：高能穿透青白激光束（含第 2/4 关 3D 透视收缩光束）
- **`F`（Fireball）**：螺旋轨迹火球弹
- **`R`（Rapid）**：提升武器射速与弹速
- **`B`（Barrier）**：限时无敌能量护盾

---

## 下载与烧录（Releases）

前往本仓库的 [Releases 页面](https://github.com/wwhebian-sudo/stackchan-contra/releases) 下载预编译固件：

- `stackchan-contra-stickc-plus-v1.0.0-factory.bin`：适用于 **M5StickC-Plus**（完整合并工厂镜像，从 `0x0` 起始烧录）
- `stackchan-contra-stickc-plus2-v1.0.0-factory.bin`：适用于 **M5StickC-Plus2**（完整合并工厂镜像，从 `0x0` 起始烧录）

使用 `esptool` 一键烧录示例（请将 `COM7` 替换为实际串口号；若插着 `Hat Mini JoyC` 导致握持下载失败，可先拔下摇杆烧录后再插回）：

```powershell
esptool --chip esp32 --port COM7 --baud 115200 write_flash 0x0 stackchan-contra-stickc-plus-v1.0.0-factory.bin
```

---

## 从源码编译（PlatformIO）

依赖工具：[PlatformIO Core](https://platformio.org/)、`M5Unified (>= 0.2.17)`。

```bash
# 编译 M5StickC-Plus（默认环境）
pio run -e stickc_plus

# 编译并烧录到 M5StickC-Plus
pio run -e stickc_plus -t upload --upload-port COM7

# 编译 M5StickC-Plus2
pio run -e stickc_plus2
```

---

## 目录结构

```text
stackchan_contra/
├── platformio.ini          # PlatformIO 多环境配置 (stickc_plus / stickc_plus2)
├── docs/cover.jpg          # 项目封面图
└── src/
    ├── main.cpp            # 系统初始化、屏幕旋转、帧调度与全局循环
    ├── joyc_input.h/.cpp   # Hat Mini JoyC I2C 驱动、总线恢复、热插拔与 NVS 三步校准
    ├── sound_fx.h/.cpp     # M5.Speaker 蜂鸣器 8-bit 音效与各关卡 BGM 合成器
    ├── sprites.h           # RGB565 调色板、像素精灵与 L 激光光束绘制
    ├── level1.h            # 第 1 关地形、飞囊与刷怪配置
    ├── game.h/.cpp         # 主游戏状态机、第 1 关主引擎与统一菜单/HUD 渲染
    ├── stage2.h/.cpp       # 第 2/4 关 3D 纵深基地走廊引擎
    ├── stage3.h/.cpp       # 第 3 关垂直瀑布攀岩引擎
    └── stages5to8.h/.cpp   # 第 5~8 关横版战役与结局演出引擎
```

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。
