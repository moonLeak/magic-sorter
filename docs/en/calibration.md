**English** | [简体中文](../zh-CN/calibration.md)

# Color calibration / retraining

The firmware ships with mean/variance tables baked in. If your lighting, sensor mounting or candy batch differs, retrain them.

## What is in the repository

- `firmware/model-training/gnb_train.ipynb` — the author's notebook. It contains (1) an ESP32 data-collection sketch (30 samples per reading, 3 averaged readings, AS7341 on SDA 14 / SCL 13) and (2) Python that parses a CSV of raw F1–F8, Clear, NIR readings and computes per-class mean and variance for Gaussian Naive Bayes.
- `firmware/model-training/data/sheet1.csv`, `sheet2.csv` — raw sensor readings exported by the author. Columns: color label, F1 415 nm, F2 445 nm, F3 480 nm, F4 515 nm, F5 555 nm, F6 590 nm, F7 630 nm, F8 680 nm, Clear, NIR (sheet 1 also has normalized columns).

## Outline of the procedure

1. Flash the data-collection sketch and record readings for each candy color, plus empty-slot readings, in your own housing and lighting.
2. Save them as CSV and run the notebook to get per-class mean and variance (10 channels).
3. Paste the resulting arrays into `_SK_MU/_SK_VAR` or `_MNM_MU/_MNM_VAR` in the firmware, keeping the class order in `_SK_NAMES` / `_MNM_NAMES`.
4. Re-flash and test.

## Sample counts in the included data

| File | Labels and number of readings |
|---|---|
| `sheet1.csv` | M_Yellow 47, M_Orange 34, M_Red 57, M_Green 64, M_Blue 64, Black 149 |
| `sheet2.csv` | MGreen 219, MBlue 482, MOrange 290, MRed 333, MYellow 430, Space 391 |

**Note:** these files are an earlier M&M dataset (no Brown, no Skittles). The tables in the current firmware also cover Brown and all Skittles colors, so they were trained on a later dataset — the notebook loads `Machine2-ColorData - M&M_RedPackage (1).csv`, which is not in this repository. To retrain for your own build, collect a fresh dataset with the procedure above.
