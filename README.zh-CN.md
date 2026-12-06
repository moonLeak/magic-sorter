<p align="right"><a href="README.md">English</a> | <b>简体中文</b></p>

# Magic Sorter —— 基于 ESP32 的糖果颜色分拣机

[![Build firmware](https://github.com/moonLeak/magic-sorter/actions/workflows/build.yml/badge.svg)](https://github.com/moonLeak/magic-sorter/actions/workflows/build.yml)

<p align="center">
  <a href="media/demo.mp4"><img src="media/demo-preview.gif" alt="Magic Sorter demo" width="480"></a>
  <br><sub><a href="media/demo.mp4">▶ 点击观看完整演示视频（51 秒，有声）</a></sub>
</p>

一台桌面分拣机，可按颜色分拣 Skittles 和 M&M's。AS7341 十通道光谱传感器读取每颗糖果，ESP32 上运行的高斯朴素贝叶斯分类器判定颜色，舵机把糖果导向六个出口之一，步进电机驱动的旋转环负责逐颗送料。

![Magic Sorter](media/machine-overview.jpg)

> **状态：** 已完成的课程项目（2026 年春）。测试中发现的软件问题均已解决，见 [已知限制](#已知限制)。

## 功能

- AS7341 光谱传感（10 通道）+ 设备端高斯朴素贝叶斯分类器
- 两种糖果模式：Skittles（6 类，含空位）与 M&M（7 类，含空位），通过 OLED 菜单切换
- 行星齿轮驱动的糖果环，配锥形转盘顶盖，糖果可以直接倒入，不需要漏斗
- 可更换糖果环：M&M 用黑色，Skittles 用白色
- 步进送料由光电限位开关与挡环保持同步，带卡壳检测与恢复
- 舵机出口选择（6 个槽位）
- OLED + 双按钮操作界面，蜂鸣器提示音
- 内置 Wi-Fi 热点与实时统计网页
- 机身全部可打印（Bambu Studio `.3mf` + 通用 `.stl`），另有激光切割件（`.dxf`）

## 仓库结构

| 路径 | 内容 |
|---|---|
| `firmware/MagicSorter/` | ESP32 主固件（Arduino） |
| `firmware/model-training/` | 数据采集程序 + 高斯朴素贝叶斯训练 notebook、原始传感器数据 |
| `hardware/3d-print/3mf/` | Bambu Studio 项目文件 |
| `hardware/3d-print/stl/` | 同一批零件的网格导出（由 `.3mf` 生成） |
| `hardware/laser-cut/` | 激光切割 `.dxf` 文件 |
| `docs/en/`、`docs/zh-CN/` | 中英文文档（内容保持对等） |

## 文档

| 主题 | English | 简体中文 |
|---|---|---|
| 接线与引脚 | [wiring](docs/en/wiring.md) | [接线与引脚](docs/zh-CN/wiring.md) |
| 工作原理 | [how-it-works](docs/en/how-it-works.md) | [工作原理](docs/zh-CN/how-it-works.md) |
| 颜色标定与重训练 | [calibration](docs/en/calibration.md) | [颜色标定与重训练](docs/zh-CN/calibration.md) |
| 零件与打印 | [parts-and-printing](docs/en/parts-and-printing.md) | [零件与打印](docs/zh-CN/parts-and-printing.md) |
| 物料清单 | [bom](docs/en/bom.md) | [物料清单](docs/zh-CN/bom.md) |

| | |
|---|---|
| ![控制面板](media/control-panel.jpg) | ![送料机构](media/feeder-top-view.jpg) |

## 快速开始（固件）

1. 安装 Arduino IDE（或 `arduino-cli`）并装好 **ESP32** 开发板支持包。
2. 安装库：`Adafruit GFX Library`、`Adafruit SSD1306`、`Adafruit AS7341`、`ESP32Servo`。
3. 打开 `firmware/MagicSorter/MagicSorter.ino`，选择你的 ESP32 板子并上传。
4. 按 [接线与引脚](docs/zh-CN/wiring.md) 连接硬件。

> **安全提示：** 固件会开启名为 `Magic_Sorter` 的 Wi-Fi 热点，默认密码为 `12345678`。烧录前请在 [`firmware/MagicSorter/config.h`](firmware/MagicSorter/config.h) 中修改 `CFG_AP_SSID` / `CFG_AP_PASS`。密码会显示在 OLED 上（菜单 → WiFi）。

## 测试结果

数据来自团队的测试记录（`Test Outcome`，最终版机器）。每次试验为一个送料周期，包含空孔。

| 模式 | 试验次数 | 平均每周期耗时 | 准确率 |
|---|---|---|---|
| M&M | 130 | 0.31 s | 98% |
| Skittles | 268 | 0.36 s | 100% |

团队期末报告给出的数字约为每颗 0.34 s，一袋 60 颗约 15–27 s。

## 已知限制

在当前设计条件下，测试中已不存在软件问题。剩下的都是硬件设计上的局限，不在本版本的考虑范围内 —— 例如导管旋转无法自动校准归零，必须配合程序手动调整（各出口角度在固件的 `positions[]` 中设置）。

## 许可证

- 源代码（`firmware/`）：[MIT](LICENSE)
- 硬件设计文件与文档（`hardware/`、`docs/`、README）：[CC BY-SA 4.0](LICENSE-HARDWARE.md)

## 致谢

本项目是 EK210 课程的团队项目（2026 年春，A5 班第 3 组），成员：**Carson Huang**、**Madison Carreiro**、**Bilqees D'Urso**、**Yua Esteban**。

团队参考资料：关于 ESP32 连接 SSD1306 OLED 及在 Arduino IDE 中使用的教程。代码在 ChatGPT 与 Claude 的辅助下编写。

所用开源库：Adafruit GFX、Adafruit SSD1306、Adafruit AS7341、ESP32Servo。
