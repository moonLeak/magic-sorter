**English** | [简体中文](../zh-CN/wiring.md)

# Wiring & pin map

Source of truth: the `#define`s and header comment in `firmware/MagicSorter/MagicSorter.ino`.

| Function | Pin / bus | Notes |
|---|---|---|
| OLED (SSD1306 128×64) | SDA 18, SCL 19 (`Wire`) | I²C address `0x3C` |
| AS7341 color sensor | SDA 14, SCL 13 (`Wire1`) | I²C address `0x39` |
| Stepper STEP (TMC2209) | 26 | |
| Stepper DIR (TMC2209) | 25 | |
| Stepper EN (TMC2209) | 27 | |
| Optical endstop | 33 | `INPUT_PULLUP` |
| Servo signal | 32 | pulse range 500–2500 µs |
| Button A | 16 | `INPUT_PULLUP`, other side to GND |
| Button B | 17 | `INPUT_PULLUP`, other side to GND |
| Buzzer | 2 | other side to GND |

Servo outlet angles (`positions[]`): 18°, 43°, 66°, 91°, 117°, 145° (slots 0–5; Red, Orange, Yellow, Green, Brown, Blue).

## Power

- A 12 V 5 A adapter feeds the TMC2209 motor supply (NEMA 17 stepper).
- An LM2596S buck converter steps 12 V down to 5 V for the logic side.
- A KCD1-101 rocker switch turns the machine on and off.

The stepper driver is a TMC2209 used in plain STEP/DIR mode (no UART configuration in the firmware).

No wiring diagram is provided; the pin table above is the reference.
