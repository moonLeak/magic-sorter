**English** | [简体中文](../zh-CN/bom.md)

# Bill of materials

Sources: the firmware, the team's purchase record and power budget, and the author's confirmation. Unit costs are what the team paid (USD, spring 2026) and are only a guide.

## Electronics

| Item | Qty | Model / spec | Unit cost (USD) |
|---|---|---|---|
| ESP32 development board | 1 | ESP32-WROOM-32E DevKit, 38-pin (classic ESP32). Not ESP32-C3/S3: the firmware uses GPIO 25/26/27/32/33 and two I²C buses | 9.39 |
| Spectral color sensor | 1 | AS7341 module (I²C) | 10.00 |
| OLED display | 1 | 0.96" SSD1306, 128×64, I²C | 3.00 |
| Stepper motor | 1 | NEMA 17, 17HS19-2004S1 | 13.99 |
| Stepper driver | 1 | TMC2209 (BIGTREETECH TMC2209 V1.3, STEP/DIR mode) | — |
| Servo | 1 | SG90 9 g micro servo | 2.33 |
| Optical endstop | 1 | RAMPS 1.4-style optical endstop | 2.00 |
| Push buttons | 2 | momentary | 0.05 |
| Buzzer | 1 | passive buzzer | 0.60 |
| Power switch | 1 | KCD1-101 rocker switch | 0.80 |
| Buck converter | 1 | LM2596S, 12 V → 5 V | 2.50 |
| Power supply | 1 | 12 V 5 A adapter | 9.99 |

Estimated electrical load from the team's power budget: about **9.9 W** including a 20 % margin, well within the 60 W supply.

## Mechanical

| Item | Spec |
|---|---|
| Laser-cut parts | **4 mm black acrylic**, files in `hardware/laser-cut/` |
| 3D-printed parts | see [parts-and-printing](parts-and-printing.md) |
| Screws and nuts | Match the hole sizes in the CAD files. |
