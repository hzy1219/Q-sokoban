# Q / BOX · 基于 Q-learning 与 BFS 的推箱子智能求解及交互式演示系统

Windows 终端中的同一张地图可以由玩家、广度优先搜索（BFS）和表格型 Q-learning 分别挑战。统计口径为有效移动总步数。可比较同一策略在探索训练和冻结执行时的表现，也可专门观察传送门、死锁和多箱状态空间。

## 项目结构与提交

- `src/`：C++ 源码；`CMakeLists.txt`：构建入口。
- `docs/report/`：正式实验报告 PDF、TeX 源文件及数据对应说明。
- `docs/`：设计说明、分阶段实验说明和逐关诊断。
- `results/`：正式报告及阶段文档依赖的原始实验记录、环境、哈希和离线图表。
- `tests/`：核心测试、控制台验收脚本和可行路线样例。
- `scripts/`：实验、分析、核验与提交打包脚本。
- `policies/`：构建时复制的预训练策略；`bin/`：可直接运行的 Windows 程序及其策略。
- `dist/`：最终作业 ZIP；`build/`：需要编译时生成，不随作业提交。

正式实验报告见 [PDF](docs/report/推箱子智能求解实验报告.pdf)，可编辑源文件见 [TeX](docs/report/推箱子智能求解实验报告.tex)。报告使用 `results/report-v12*`，旧的阶段文档使用 `study-02`、`study-03` 与 `step-13`，均保留以便复核。

直接提交 `dist/Q-sokoban-作业提交.zip` 即可；包内包含源码、报告、实验数据、测试、脚本及 Windows 程序。在项目根目录运行 `./scripts/package.ps1` 可用 `bin` 中的程序重新打包；重新编译后使用 `./scripts/package.ps1 -Build build`。

## 开始游戏

解压整个提交包，进入 `bin`，双击 `sokoban.exe`。保留同目录的 `policies`。推荐 Windows 10/11 x64 的现代控制台，使用深色背景、中文等宽字体，窗口至少 80 列、23 行。游戏运行无需 Python、CMake 或 MinGW。

| 如何操作 | 可以看到什么 |
|---|---|
| 1 自由游戏 | 原单人 1–17 关，W/S 选择，空格进入。选关页有地图预览 |
| 2 双人竞技 | 原双人 1–5 关。WASD 与方向键分控两人，共用键盘，按收到按键的顺序行动 |
| 3 AI 教学 | 105 直推、101 绕行、102 双箱、103 陷阱、1 传送门。五关均配真实稀疏 Q 表 |
| 4 算法挑战 | 104 为专门构造的无解样例，另有数张原图，可检验计算预算 |
| 5 训练设置 | W/S 选项，空格编辑，输入数值后空格确认，Q 取消或返回。R 恢复默认 |
| 6 规则手册 | 图例、传送和对战规则。Q 或 Esc 逐层返回，主菜单 Q 退出 |

**第一次玩**可以按 3、空格、D、D 完成两步直推。再分别按 B 和 T，回放结束按 V 比成绩，按 H 看分批训练曲线。想仔细看动作时，按 P 从起点逐步重放。

## 观察势能如何影响训练

1. 进入 **3 → 空格** 的直线入门关。单人关右侧显示下次训练的势能开关，默认关闭。按 **J** 切换，也可在 **U** 里查看公式和调整参数。切换后已训练或读入的策略不变，其原始开关显示在四向 Q 值下方。
2. 开启势能后按 **T**，空格暂停，按 **N** 看下一批。每批右侧展示首次推箱的实际 Q 更新，没有推箱则展示首次合法更新。基础奖励加上塑形项就是训练奖励。固定更新前的 Q 表、动作和后继，单次更新的 **Q(开) − Q(关) = 学习率 × 塑形项**。两次完整训练可能走出不同轨迹，应另外用 **X → 3** 比较。
3. 训练后按 **V → H**，用左右方向键回看各批次。按 **P** 从起点暂停重播，底部按当前策略的训练参数预览下一步奖励，冻结回放不更新 Q。存档只保存策略和参数，读档后仍可看奖励预览，不含历史更新样本。

例如直线入门第一次向右推箱，势能从 −4 变为 −2。默认折扣下，塑形项为 `0.99 × (−2) − (−4) = +2.02`，训练奖励由 −1 变为 1.02。固定同一张旧表，学习率 0.4 使这一步更新后的 Q 比关闭时高 0.808。训练中的探索也可能把箱子推向死格，此时塑形项可能为负。

## 关卡内做实验

在任意单人关卡按 **X**，再按数字现场运行两组。返回关卡后保留手动局面、成绩和当前策略。B、T、V 仍分别负责最短路、Q-learning 训练和同一起点成绩对比。

| 按键 | 对照 | 观察方法 |
|---|---|---|
| X → 1 | 普通 BFS 与静态死格剪枝 | 原关 17 看展开量，两组上限均为 243 万，区别于 B 的 120 万 |
| X → 2 | Q-learning 与 SARSA | 原关 01 看训练胜局与关闭探索后的结果，受阻探索动作处理差异见设计文档 |
| X → 3 | 关闭与开启势能函数奖励塑形 | 原关 04 用默认 5000 回合比较首胜回合、首末批训练通关率及冻结结果 |
| X → 4 | 关闭与开启训练死格终止 | 104 可看到初始死锁与持续尝试到截断的区别 |

学习组分别从空表启动，使用 U 中相同的种子、回合和步限。只切换指定项，其余参数沿用设置。每组仅有一次冻结评估。对照期间需要等待计算完成，极大训练参数可能耗时较长。正式统计使用脚本批量跑多个种子。

## 操作与规则

- 单人 WASD 或方向键移动。@ 把 $ 推到 . 上。双人 Y 把 M 推到 O 上。* 表示一只正确归位的箱子。先归齐己方箱子者胜，踩 ! 陷阱者负。箱子可以被推到陷阱，玩家踏上才死亡。
- % 为成对传送门，推箱入门会传到出口。玩家入门时可沿原方向推开出口的己方箱子。传送含出口推箱只计一步。对方和对方箱子不可穿过。
- Z 撤销上一次有效移动，双人共用撤销栈。R 重开，N 下一关，Q 返回选关。G 叠加静态死格 x，推入死格仍可撤销。死格图基于放宽的单箱问题，不能识别全部互锁。
- 单人 B 从初始局面搜索，T 用当前配置从空表训练并冻结评估。两者都保留玩家现场。策略失败时按 P 查看实际轨迹。V 查看本次进入该关以来的手动最佳、最近搜索和当前策略成绩。退出该关后清空临时成绩。
- L 读取教学预置，K 更新 EXE 同目录的 `local-ID.qsb`，O 载入该本地档。每关一个本地槽，保存会替换该槽。读表重现存档内参数，U 控制下一次训练。目录只读时请解压到可写文件夹。
- T 训练分为至多 10 批，批间默认显示 450 毫秒。空格暂停或继续，N 或右方向键推进一批，F 直接算完，Q 取消并保留原策略。按键在批次边界生效，展示时间不计入训练耗时。
- Q-learning 回放默认每步 900 毫秒，BFS 每步 260 毫秒。空格暂停或继续，N 或右方向键前进一步，左方向键退一步，+ / - 变速，Q 停止。手动步进后保持暂停，终帧也可回退。P 从第一帧暂停重看，空格开始自动播放。
- Q 表按上、下、左、右显示。-- 表示受阻或游戏已结束，? 表示未收录的状态，评估时按零处理。高亮为实际选择。回放时间包含暂停，提前退出不计完整回放。

## 构建和验证

PowerShell 中在项目根目录执行。使用 C++11、CMake 3.20 以上、Ninja 和 MinGW-w64，实测环境见 `results/study-03/environment.txt`。编译设置沿用原 Q-learning 项目，警告视为错误。

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 6
ctest --test-dir build --output-on-failure
.\build\sokoban.exe
python -B tests/console.py build/sokoban.exe
python -B scripts/diagnose.py
```

控制台验收脚本在 EXE 目录内创建临时副本和独立隐藏控制台，发送实际键盘事件并读回各页。它会测试本地保存，结束后清理副本。实验分析和辅助验证只使用 Python 3 标准库。带策略的程序目录由 CMake 配置时复制，更新预置后需再运行配置。

## 批处理入口

```powershell
.\build\sokoban.exe --help
.\build\sokoban.exe --bfs 17 2430000 0
.\build\sokoban.exe --bfs 17 2430000 1
.\build\sokoban.exe --train 102 seed=9 train_episodes=5000 save=trial.qsb
.\build\sokoban.exe --load 102 trial.qsb
.\build\sokoban.exe --train 1 seed=1 seeds=20 train_episodes=500 shape=1 prune=0
.\build\sokoban.exe --train 1 algo=sarsa seeds=20
.\scripts\experiment.ps1 -Exe .\build\sokoban.exe -Run repeat-01
.\scripts\experiment.ps1 -Exe .\build\sokoban.exe -Run repeat-long -LongStepsOnly
python -B scripts/analyze.py results/repeat-01
python -B scripts/diagnose.py results/repeat-01 results/repeat-long
```

命令行输出 CSV。BFS 参数为关卡 ID、最大展开量（0–300 万）、是否剪枝（0 或 1）。单人 B 默认剪枝、120 万上限。训练参数为 `seed`（0–2147483647）、`seeds`（连续种子个数 1–1000）、`train_episodes`（1–100000）、`max_steps`（1–2000）、`alpha`、`gamma`、`epsilon`、`epsilon_min`、`epsilon_decay`、`prune`、`shape`、`algo=q|sarsa`。学习率和衰减在 (0,1]，其余比例在 [0,1]，探索率下限不可大于初值。默认配置见 [config.h](src/config.h)。Q 表最多 100 万行。

命令行 save 要求单种子及未占用的文件名，建议使用 ASCII 相对路径。加载模式 loaded=1，训练统计留零且 first=-1。CSV 中 steps=-1 表示没有解，失败的 Q 评估仍记录实际动作与推箱数。CLI 对正常完成但未求解的实验返回 0，应检查 result。参数错误和存档错误返回非零。

## 源码与证据

- [设计与答辩要点](docs/design.md) 说明复用来源、规则、最优性、奖励、存档与边界。
- [逐关诊断与步数下界](docs/diagnosis.md) 汇总预算、奖励和训练失败的证据。可浏览[逐关对照表](results/study-03/diagnosis.html)或打开[逐组数据](results/study-03/diagnosis.csv)。
- [阶段实验说明](docs/experiments.md) 保留上轮计时，[离线图表](results/study-03/charts.html) 使用新版复测数据。
- [实验脚本](scripts/experiment.ps1) 只写新目录。[独立校验](scripts/analyze.py) 对照哈希、计算小图精确解、回放轨迹并生成汇总。
- [核心测试](tests/checks.cpp) 使用显式断言，即使 Release 定义了 NDEBUG 也会执行。运行包不携带编译工具或原始项目。
