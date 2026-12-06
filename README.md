<p align="right"><b>English</b> | <a href="README.zh-CN.md">简体中文</a></p>

# Magic Sorter — ESP32 candy color sorter

[![Build firmware](https://github.com/moonLeak/magic-sorter/actions/workflows/build.yml/badge.svg)](https://github.com/moonLeak/magic-sorter/actions/workflows/build.yml)

<p align="center">
  <a href="media/demo.mp4"><img src="media/demo-preview.gif" alt="Magic Sorter demo" width="480"></a>
  <br><sub><a href="media/demo.mp4">▶ Click to watch the full demo video (51 s, with sound)</a></sub>
</p>

A desktop machine that sorts Skittles and M&M's by color. An AS7341 10-channel spectral sensor reads each candy, a Gaussian Naive Bayes classifier running on the ESP32 decides the color, and a servo steers the candy to one of six outlets. A stepper-driven rotating ring feeds candies one at a time.

![Magic Sorter](media/machine-overview.jpg)

> **Status:** finished course project (spring 2026). Software issues found during testing have been resolved; see [Known limitations](#known-limitations).

## Features

- AS7341 spectral sensing (10 channels) + on-device Gaussian Naive Bayes classifier
- Two candy modes: Skittles (6 classes incl. empty) and M&M (7 classes incl. empty), selected from the OLED menu
- Planetary-gear candy ring with a cone-shaped top cover, so candies can be poured in without a funnel
- Swappable candy rings: black for M&M's, white for Skittles
- Stepper feed kept in sync by an optical endstop and blocker ring, with jam detection and recovery
- Servo outlet selector (6 slots)
- OLED + two buttons user interface, buzzer feedback
- Built-in Wi-Fi access point with a live statistics web page
- Fully printable body (Bambu Studio `.3mf` + generic `.stl`) plus laser-cut parts (`.dxf`)

## Repository layout

| Path | Contents |
|---|---|
| `firmware/MagicSorter/` | Main ESP32 firmware (Arduino) |
| `firmware/model-training/` | Data-collection sketch + Gaussian Naive Bayes training notebook, raw sensor data |
| `hardware/3d-print/3mf/` | Bambu Studio project files |
| `hardware/3d-print/stl/` | Mesh export of the same parts (generated from the `.3mf`) |
| `hardware/laser-cut/` | `.dxf` files for laser cutting |
| `docs/en/`, `docs/zh-CN/` | Documentation, English and Chinese (kept in parity) |

## Documentation

| Topic | English | 简体中文 |
|---|---|---|
| Wiring & pin map | [wiring](docs/en/wiring.md) | [接线与引脚](docs/zh-CN/wiring.md) |
| How it works | [how-it-works](docs/en/how-it-works.md) | [工作原理](docs/zh-CN/how-it-works.md) |
| Color calibration / retraining | [calibration](docs/en/calibration.md) | [颜色标定与重训练](docs/zh-CN/calibration.md) |
| Parts & printing | [parts-and-printing](docs/en/parts-and-printing.md) | [零件与打印](docs/zh-CN/parts-and-printing.md) |
| Bill of materials | [bom](docs/en/bom.md) | [物料清单](docs/zh-CN/bom.md) |

| | |
|---|---|
| ![Control panel](media/control-panel.jpg) | ![Feeder](media/feeder-top-view.jpg) |

## Quick start (firmware)

1. Install the Arduino IDE (or `arduino-cli`) with the **ESP32** board package.
2. Install libraries: `Adafruit GFX Library`, `Adafruit SSD1306`, `Adafruit AS7341`, `ESP32Servo`.
3. Open `firmware/MagicSorter/MagicSorter.ino`, select your ESP32 board, upload.
4. Wire the hardware following [wiring](docs/en/wiring.md).

> **Security note:** the firmware opens a Wi-Fi access point named `Magic_Sorter` with the default password `12345678`. Change `CFG_AP_SSID` / `CFG_AP_PASS` in [`firmware/MagicSorter/config.h`](firmware/MagicSorter/config.h) before flashing. The password is shown on the OLED (menu → WiFi).

## Results

From the team's test log (`Test Outcome`, final build). Each trial is one feed cycle, including empty holes.

| Mode | Trials | Mean time per cycle | Accuracy |
|---|---|---|---|
| M&M's | 130 | 0.31 s | 98 % |
| Skittles | 268 | 0.36 s | 100 % |

The team's final report gives about 0.34 s per candy, i.e. 15–27 s for a 60-candy bag.

## Known limitations

No software issues remained in testing under the current design. The remaining limitations are in the hardware design and are outside the scope of this version — for example, the chute's rotation cannot calibrate or home itself to zero automatically; it has to be adjusted by hand together with the program (the outlet angles are set in `positions[]` in the firmware).

## License

- Source code (`firmware/`): [MIT](LICENSE)
- Hardware design files and documentation (`hardware/`, `docs/`, READMEs): [CC BY-SA 4.0](LICENSE-HARDWARE.md)

## Acknowledgements

Built as an EK210 team project (spring 2026, Section A5, Group 3) by **Carson Huang**, **Madison Carreiro**, **Bilqees D'Urso** and **Yua Esteban**.

References used by the team: tutorials on ESP32 + SSD1306 OLED wiring and use with the Arduino IDE. Code was written with assistance from ChatGPT and Claude.

Libraries: Adafruit GFX, Adafruit SSD1306, Adafruit AS7341, ESP32Servo.
