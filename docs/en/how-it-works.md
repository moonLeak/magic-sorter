**English** | [简体中文](../zh-CN/how-it-works.md)

# How it works

Derived from `firmware/MagicSorter/MagicSorter.ino` and the team's final report.

## Mechanism

![Feeder, top view](../../media/feeder-top-view.jpg)

1. **Loading:** candies are poured straight onto the turntable top cover. Its cone shape slides them outward into the ring, so no funnel is needed and nothing clogs at the inlet.
2. **Feeding:** the NEMA 17 stepper turns a planetary gear set, which drives the outer candy ring. Each hole in the ring carries one candy. A blocker helps push candies into the holes.
3. **Sensing:** the ring carries each candy under the AS7341 inside a dark housing.
4. **Staying in sync:** an optical endstop works with a blocker ring. Every ring step is confirmed by the endstop, which keeps the stepper from drifting out of step over long runs.
5. **Sorting:** the candy drops into a 3D-printed chute. The SG90 servo swings the chute to the matching bin.

The candy ring is swappable: a **black** ring for M&M's and a **white** ring for Skittles.

![Servo chute and bins](../../media/servo-chute-and-bins.jpg)

## Sorting cycle (`runWorkflowCycle`)

1. **First candy only:** advance the stepper until the limit switch triggers so a candy sits at the sensing position.
2. **Sense color:** read the AS7341 and classify (see below).
3. **Aim the servo:** if the result is a real color (not "Empty"), move the servo to that color's outlet angle through a per-mode lookup (`COLOR_TO_SERVO_SK` / `COLOR_TO_SERVO_MNM`).
4. **Advance:** the stepper moves until the limit switch triggers again, so the next candy is brought into position.
5. **Count & display:** update per-color counters and the OLED.
6. **Stop condition:** `EMPTY_STOP_COUNT` (10) consecutive "Empty" readings end the run, play a completion sound and show the statistics screen.

Mermaid flow chart of an earlier revision: [`../workflow_logic_v2.mermaid`](../workflow_logic_v2.mermaid).

## Classifier

- Input: 10 channels from the AS7341 (`N_CHAN = 10`).
- Model: **Gaussian Naive Bayes**. Per class, the firmware stores a mean and a variance for each channel (`_SK_MU/_SK_VAR` for Skittles, `_MNM_MU/_MNM_VAR` for M&M's) and picks the class with the highest log-likelihood.
- Classes — Skittles: Brown, Empty, Green, Orange, Red, Yellow. M&M's: Blue, Brown, Empty, Green, Orange, Red, Yellow.
- A confidence value is computed from the gap between the best and second-best log-likelihood.
- Voting window and sample averaging are configurable (`VOTE_WINDOW`, `AVG_SAMPLES`; both currently 1).

## Jam protection

If the limit switch does not change state within `JAM_TIMEOUT_MS` (500 ms) during an advance, the machine counts a jam, backs the stepper up, and retries. After `JAM_MAX_COUNT` (2) consecutive jams it stops and sounds an alarm.

## User interface

Menu (Skittles / M&M / Wi-Fi) → Running ⇄ Paused → Statistics. The buzzer plays a different sound for startup, mode selection, pause/resume, jam and completion.

## Wi-Fi statistics page

The ESP32 starts an access point (name and password set in `config.h`, IP `1.2.3.4`) and serves a web page on port 80 with a snapshot of the counts, speed and candy type. The snapshot is frozen on pause or completion; the page polls `/version` to decide when to refresh.

