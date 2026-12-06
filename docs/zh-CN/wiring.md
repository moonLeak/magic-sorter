[English](../en/wiring.md) | **简体中文**

# 接线与引脚

依据：`firmware/MagicSorter/MagicSorter.ino` 中的 `#define` 与文件头注释。

| 功能 | 引脚 / 总线 | 备注 |
|---|---|---|
| OLED（SSD1306 128×64） | SDA 18、SCL 19（`Wire`） | I²C 地址 `0x3C` |
| AS7341 颜色传感器 | SDA 14、SCL 13（`Wire1`） | I²C 地址 `0x39` |
| 步进 STEP（TMC2209） | 26 | |
| 步进 DIR（TMC2209） | 25 | |
| 步进 EN（TMC2209） | 27 | |
| 光电限位开关 | 33 | `INPUT_PULLUP` |
| 舵机信号 | 32 | 脉宽范围 500–2500 µs |
| 按钮 A | 16 | `INPUT_PULLUP`，另一端接 GND |
| 按钮 B | 17 | `INPUT_PULLUP`，另一端接 GND |
| 蜂鸣器 | 2 | 另一端接 GND |

舵机出口角度（`positions[]`）：18°、43°、66°、91°、117°、145°（槽位 0–5；红、橙、黄、绿、棕、蓝）。

## 供电

- 12 V 5 A 适配器为 TMC2209 的电机端供电（驱动 NEMA 17 步进电机）。
- LM2596S 降压模块把 12 V 降到 5 V，供逻辑部分使用。
- KCD1-101 船型开关控制整机通断。

步进驱动为 TMC2209，以普通 STEP/DIR 模式使用（固件中没有 UART 配置）。

本项目不提供接线图，以上方引脚表为准。
