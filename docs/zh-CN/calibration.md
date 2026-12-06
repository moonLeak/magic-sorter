[English](../en/calibration.md) | **简体中文**

# 颜色标定与重训练

固件里已内置均值/方差表。如果你的光照、传感器安装位置或糖果批次不同，需要重新训练。

## 仓库中有什么

- `firmware/model-training/gnb_train.ipynb` —— 作者的 notebook，包含：(1) ESP32 数据采集程序（每次读数 30 个样本、3 次平均，AS7341 接 SDA 14 / SCL 13）；(2) Python 代码：解析包含 F1–F8、Clear、NIR 原始读数的 CSV，计算各类别的均值与方差（高斯朴素贝叶斯）。
- `firmware/model-training/data/sheet1.csv`、`sheet2.csv` —— 作者导出的原始传感器读数。列：颜色标签、F1 415 nm、F2 445 nm、F3 480 nm、F4 515 nm、F5 555 nm、F6 590 nm、F7 630 nm、F8 680 nm、Clear、NIR（sheet1 还包含归一化列）。

## 流程概要

1. 烧录数据采集程序，在你自己的外壳与光照下，为每种糖果颜色以及空位分别记录读数。
2. 存为 CSV，运行 notebook，得到各类别 10 个通道的均值与方差。
3. 把结果数组粘贴到固件的 `_SK_MU/_SK_VAR` 或 `_MNM_MU/_MNM_VAR`，并保持与 `_SK_NAMES` / `_MNM_NAMES` 一致的类别顺序。
4. 重新烧录并测试。

## 仓库内数据的样本数

| 文件 | 标签与读数条数 |
|---|---|
| `sheet1.csv` | M_Yellow 47、M_Orange 34、M_Red 57、M_Green 64、M_Blue 64、Black 149 |
| `sheet2.csv` | MGreen 219、MBlue 482、MOrange 290、MRed 333、MYellow 430、Space 391 |

**注意：** 这两份是较早的 M&M 数据集（没有棕色，也没有 Skittles）。当前固件里的表还包含棕色和全部 Skittles 颜色，因此是用之后的数据集训练的 —— notebook 读取的是 `Machine2-ColorData - M&M_RedPackage (1).csv`，该文件不在本仓库中。要为自己的机器重新训练，请按上面的流程重新采集数据。
