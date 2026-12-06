[English](../en/how-it-works.md) | **简体中文**

# 工作原理

内容依据 `firmware/MagicSorter/MagicSorter.ino` 与团队的期末报告。

## 机构

![送料机构俯视](../../media/feeder-top-view.jpg)

1. **投料：** 糖果直接倒在转盘顶盖上。顶盖是锥形，糖果顺势滑向外圈的糖果环，因此不需要漏斗，入口也不会堵。
2. **送料：** NEMA 17 步进电机驱动一组行星齿轮，带动外圈的糖果环转动。环上每个孔装一颗糖，挡块帮助把糖推进孔里。
3. **感应：** 糖果环把每颗糖送到暗盒中的 AS7341 下方。
4. **保持同步：** 光电限位开关与挡环配合，每走一格都由限位开关确认，防止步进电机长时间运行后丢步。
5. **分拣：** 糖果落入 3D 打印的导管，SG90 舵机把导管转到对应颜色的收纳盒。

糖果环可以更换：M&M 用**黑色**环，Skittles 用**白色**环。

![舵机导管与收纳盒](../../media/servo-chute-and-bins.jpg)

## 分拣循环（`runWorkflowCycle`）

1. **仅第一颗糖：** 步进电机前进，直到限位开关触发，让一颗糖停在感应位。
2. **颜色感应：** 读取 AS7341 并分类（见下）。
3. **舵机转向：** 若结果是真实颜色（不是 "Empty"），按各模式的查表（`COLOR_TO_SERVO_SK` / `COLOR_TO_SERVO_MNM`）把舵机转到对应出口角度。
4. **推进：** 步进电机再次前进直到限位开关触发，下一颗糖就位。
5. **计数与显示：** 更新各颜色计数和 OLED。
6. **终止条件：** 连续 `EMPTY_STOP_COUNT`（10）次读到 "Empty" 即结束，播放完成音并显示统计画面。

早期版本的流程图（Mermaid）：[`../workflow_logic_v2.mermaid`](../workflow_logic_v2.mermaid)。

## 分类器

- 输入：AS7341 的 10 个通道（`N_CHAN = 10`）。
- 模型：**高斯朴素贝叶斯**。每个类别、每个通道在固件中存一个均值和一个方差（Skittles 用 `_SK_MU/_SK_VAR`，M&M 用 `_MNM_MU/_MNM_VAR`），取对数似然最大的类别。
- 类别 —— Skittles：Brown、Empty、Green、Orange、Red、Yellow；M&M：Blue、Brown、Empty、Green、Orange、Red、Yellow。
- 置信度由最优与次优对数似然之差计算。
- 投票窗口与采样平均可配置（`VOTE_WINDOW`、`AVG_SAMPLES`，当前均为 1）。

## 卡壳保护

推进过程中若 `JAM_TIMEOUT_MS`（500 ms）内限位开关状态没有变化，记一次卡壳，步进电机倒退后重试；连续 `JAM_MAX_COUNT`（2）次卡壳则停机并报警。

## 用户界面

菜单（Skittles / M&M / Wi-Fi）→ 运行 ⇄ 暂停 → 统计。蜂鸣器对开机、模式选择、暂停/继续、卡壳、完成各有不同提示音。

## Wi-Fi 统计网页

ESP32 开启热点（名称与密码在 `config.h` 中设置，IP `1.2.3.4`），在 80 端口提供网页，显示各颜色计数、速度和糖果类型的快照。快照在暂停或完成时冻结；网页轮询 `/version` 判断是否需要刷新。

