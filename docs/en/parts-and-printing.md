**English** | [简体中文](../zh-CN/parts-and-printing.md)

# Parts & printing

## Print settings

Only one file carries full slicer settings: `hardware/3d-print/3mf/ALL_PARTS_A1mini_project.3mf` (Bambu Studio 02.05.00.66, 14 plates). Its settings:

| Setting | Value |
|---|---|
| Printer | Bambu Lab A1 mini, 0.4 mm nozzle |
| Process preset | 0.20mm Standard @BBL A1M, layer height overridden to **0.1 mm** |
| Filament | Bambu PLA Basic |
| Walls / top / bottom layers | 3 / 5 / 3 |
| Infill | 15 %, gyroid |
| Supports | off |

The other `.3mf` files are plain geometry (no print settings). `Locks-TPU-v2` is named for TPU; no filament is recorded in the file.

## Parts

Bounding boxes (mm) were computed from the `.3mf` meshes. Roles confirmed by the author.

| File | Embedded title | Size X × Y × Z (mm) | Role |
|---|---|---|---|
| `Body-Low-2` | Electrical House | 114.6 × 80.2 × 35.0 | Electronics housing, lower half |
| `Body-Up-2` | Electrical House | 114.6 × 80.2 × 37.0 | Electronics housing, upper half |
| `ControlPanel_v3` | ControlPanel | 38.1 × 75.9 × 34.8 | Control panel housing (OLED + buttons) |
| `ControlPanel_v0` | ControlPanel | 40.3 × 75.9 × 35.9 | Control panel housing, earlier revision (also in the print project) |
| `ButB` | ControlPanel | 16.1 × 14.4 × 10.9 | Button cap |
| `CandyRingSv2` | Duo-Layer One_CandyRing-M1 v4 | 174.0 × 174.0 × 10.0 | Candy ring (print in black for M&M's, white for Skittles) |
| `RingBlockCambo-V1` | RingBlockCambo | 135.0 × 135.0 × 9.5 | Ring block |
| `Sun4_Spur_Gear-v2` | Sun4 Spur Gear 24 teeth | 52.0 × 52.0 × 6.9 | Sun gear, module 2.0, 24 teeth |
| `Planet_Gear` (in `ALL_PARTS`) | Spur gear | 40.0 × 39.6 × 6.9 | Planet gear, module 2.0, 18 teeth (3 pcs in the project) |
| `axis-Connector_v6` | axis-Connector v5 | 20.0 × 20.0 × 25.4 | Shaft connector |
| `BearingSrtand-v2` | PlanetColumn | 11.0 × 11.0 × 7.9 | Bearing support |
| `CS-head-v2` | head | 95.0 × 24.7 × 13.0 | Color-sensor housing, upper part |
| `cs-body-v2` | mainbody | 103.0 × 37.1 × 13.5 | Color-sensor housing, lower part |
| `CrossStrenthen-v1` | CrossStrenthen | 33.5 × 15.9 × 49.0 | Cross stiffener |
| `EjectionTube-v6` | ejectionTube | 28.9 × 53.8 × 39.6 | Ejection tube |
| `SmoothSlope_v7` | SmoothSlope v6 | 134.0 × 134.0 × 37.6 | Turntable top cover — cone that slides candies into the ring (5 bodies) |
| `Wall-v2` | Wall | 180.2 × 180.2 × 55.0 | Outer wall |
| `OESstandv2` | OES_Stand | 30.0 × 11.0 × 28.2 | Limit-switch stand |
| `Locks-TPU-v2` | Locks2 | 34.4 × 61.1 × 55.0 | Locks (TPU) |
| `ALL_PARTS_A1mini_project` | — | 24 objects | Complete plate set with print settings |

Laser-cut files (`hardware/laser-cut/*.dxf`, **4 mm black acrylic**): `BasePlate2d`, `BottomPlate`, `CPcover-v1`, `Fork2d`, `ForkOutline2d`, `LeftLegv3`, `RightLegv3`, `ServoStand2d`, `SwichHole-2`.

## STL files

`hardware/3d-print/stl/*.stl` were generated automatically from the `.3mf` files (binary STL, millimetres, original placement preserved). If an STL looks different from what the `.3mf` shows in your slicer, trust the `.3mf`.
