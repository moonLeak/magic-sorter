[English](../en/parts-and-printing.md) | **简体中文**

# 零件与打印

## 打印参数

只有一个文件带完整切片设置：`hardware/3d-print/3mf/ALL_PARTS_A1mini_project.3mf`（Bambu Studio 02.05.00.66，共 14 个盘）。其设置如下：

| 设置 | 值 |
|---|---|
| 打印机 | Bambu Lab A1 mini，0.4 mm 喷嘴 |
| 工艺预设 | 0.20mm Standard @BBL A1M，层高改为 **0.1 mm** |
| 耗材 | Bambu PLA Basic |
| 墙 / 顶层 / 底层 | 3 / 5 / 3 |
| 填充 | 15 %，gyroid |
| 支撑 | 关闭 |

其余 `.3mf` 只含几何，没有打印参数。`Locks-TPU-v2` 从文件名看是 TPU 件，文件中没有记录耗材。

## 零件清单

外形尺寸（mm）由 `.3mf` 网格计算得出。用途已由作者确认。

| 文件 | 内嵌标题 | 尺寸 X × Y × Z（mm） | 用途 |
|---|---|---|---|
| `Body-Low-2` | Electrical House | 114.6 × 80.2 × 35.0 | 电子仓，下半 |
| `Body-Up-2` | Electrical House | 114.6 × 80.2 × 37.0 | 电子仓，上半 |
| `ControlPanel_v3` | ControlPanel | 38.1 × 75.9 × 34.8 | 控制面板外壳（OLED + 按钮） |
| `ControlPanel_v0` | ControlPanel | 40.3 × 75.9 × 35.9 | 控制面板外壳，较早版本（打印工程中也包含） |
| `ButB` | ControlPanel | 16.1 × 14.4 × 10.9 | 按钮帽 |
| `CandyRingSv2` | Duo-Layer One_CandyRing-M1 v4 | 174.0 × 174.0 × 10.0 | 糖果环（M&M 用黑色打印，Skittles 用白色） |
| `RingBlockCambo-V1` | RingBlockCambo | 135.0 × 135.0 × 9.5 | 环形挡块 |
| `Sun4_Spur_Gear-v2` | Sun4 Spur Gear 24 teeth | 52.0 × 52.0 × 6.9 | 太阳轮，模数 2.0，24 齿 |
| `Planet_Gear`（在 `ALL_PARTS` 中） | Spur gear | 40.0 × 39.6 × 6.9 | 行星轮，模数 2.0，18 齿（工程内 3 个） |
| `axis-Connector_v6` | axis-Connector v5 | 20.0 × 20.0 × 25.4 | 轴连接件 |
| `BearingSrtand-v2` | PlanetColumn | 11.0 × 11.0 × 7.9 | 轴承支架 |
| `CS-head-v2` | head | 95.0 × 24.7 × 13.0 | 颜色传感器外壳，上半部分 |
| `cs-body-v2` | mainbody | 103.0 × 37.1 × 13.5 | 颜色传感器外壳，下半部分 |
| `CrossStrenthen-v1` | CrossStrenthen | 33.5 × 15.9 × 49.0 | 十字加强件 |
| `EjectionTube-v6` | ejectionTube | 28.9 × 53.8 × 39.6 | 出料管 |
| `SmoothSlope_v7` | SmoothSlope v6 | 134.0 × 134.0 × 37.6 | 转盘顶盖 —— 让糖果滑进糖果环的锥形（5 个实体） |
| `Wall-v2` | Wall | 180.2 × 180.2 × 55.0 | 外壁 |
| `OESstandv2` | OES_Stand | 30.0 × 11.0 × 28.2 | 限位开关支架 |
| `Locks-TPU-v2` | Locks2 | 34.4 × 61.1 × 55.0 | 锁扣（TPU） |
| `ALL_PARTS_A1mini_project` | — | 24 个对象 | 带打印参数的完整打印盘集合 |

激光切割文件（`hardware/laser-cut/*.dxf`，**4 mm 黑色亚克力**）：`BasePlate2d`、`BottomPlate`、`CPcover-v1`、`Fork2d`、`ForkOutline2d`、`LeftLegv3`、`RightLegv3`、`ServoStand2d`、`SwichHole-2`。

## STL 文件

`hardware/3d-print/stl/*.stl` 由 `.3mf` 自动生成（二进制 STL，单位毫米，保留原始摆放）。如果某个 STL 与你在切片软件里看到的 `.3mf` 不一致，以 `.3mf` 为准。
