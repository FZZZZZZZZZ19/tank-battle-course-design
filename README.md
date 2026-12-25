# 单机版坦克大战游戏（C++ / Win32 / GDI+）

课程设计作品：**课题5 单机版坦克大战游戏设计与实现**，使用 C++17 与 Win32 API + GDI+ 开发，
不依赖任何第三方运行时库，编译生成的单个 exe 即可独立运行（贴图已内嵌，也可放在 `res` 目录中替换）。

![主菜单](docs/figures/shot_menu.png)

| 人机大战（A* 寻路路径可视化） | 双人对战 |
| --- | --- |
| ![人机大战](docs/figures/shot_bot_path.png) | ![双人对战](docs/figures/shot_pvp_battle.png) |

> 完整报告见 [`docs/课程设计报告.pdf`](docs/课程设计报告.pdf)（38 页，17 幅插图、9 张表格）。

## 一、功能概览

| 功能 | 说明 |
| --- | --- |
| 动态主菜单 | 雷达风格动态背景 + 漂浮粒子；两个模式按钮支持鼠标悬停/点击与键盘选择 |
| 模式准备界面 | 键位示意图（按键按下实时高亮）+ 游戏规则；按 `M` / `Enter` 或点击按钮开始 |
| 人机大战 | 玩家一 vs 电脑 AI（A* 自动寻路、视线检测、自动瞄准连发） |
| 双人对战 | 玩家一（WASD + 鼠标瞄准 + 左键/空格开火） vs 玩家二（方向键移动 + Enter 开火） |
| 随机地图 | 24×18 网格对称随机迷宫（钢墙 / 砖墙 / 出生堡垒），生成时做全图连通性校验 |
| 子弹系统 | 每车最多同时 3 颗、可连续发射；撞钢墙镜面反弹（最多 12 次），反弹后可击中自己；撞砖墙两次摧毁（裂纹→消失）；子弹相撞抵消 |
| 碰撞检测 | 圆与旋转矩形（坦克-墙）、圆与圆（子弹-坦克、坦克-坦克、子弹-子弹）、移动线段与墙边求交（防穿透） |
| 最短路径 / 自动寻路 | 四邻域 A*（`f = g + h`，曼哈顿启发式），类模板 `CMinHeap<T>` 作为开放列表；按 `F1` 显示/隐藏电脑路径 |
| GDI+ 渲染 | 双缓冲（DIB 后台位图 + BitBlt 呈现）、矢量图形 + 旋转/缩放贴图 + 文字、爆炸序列帧、火花粒子、镜头震动、实时 FPS |

## 二、运行与操作

直接用 Visual Studio 2022 打开 `TankBattle.sln`，选择 `x64` 与 `Release`（或 `Debug`），按 `Ctrl+F5` 运行；
也可直接双击 `bin\Release\TankBattle.exe`（或交付包“可执行程序”目录中的 `TankBattle.exe`）。

### 按键说明

| 场景 | 操作 |
| --- | --- |
| 主菜单 | 鼠标悬停 / `↑` `↓` 或 `W` `S` 选择；鼠标左键、`Enter`、`M`、`空格` 确认 |
| 准备界面 | `M` / `Enter` 或点击“开始战斗”；`Esc` 返回主菜单 |
| 人机大战 · 玩家一 | `W A S D` 移动；鼠标瞄准；按住鼠标左键或 `空格` 连续开火；`F1` 切换路径显示；`Esc` 返回主菜单 |
| 双人对战 · 玩家一 | `W A S D` 移动；鼠标瞄准；按住鼠标左键或 `空格` 连续开火 |
| 双人对战 · 玩家二 | 方向键移动（炮塔随移动方向）；`Enter` / 右 `Shift` / 小键盘 `0` 开火 |
| 结算界面 | `Enter` / `R` 再来一局；`Esc` 返回主菜单 |

### 游戏规则

- 坦克被任意子弹击中即被摧毁，先被击毁的一方失败；
- 子弹撞到钢墙会反弹，**反弹后的子弹可以击毁自己的坦克**；撞到砖墙会使砖墙受损（两次命中摧毁）并被吸收；
- 两颗子弹相撞会同时抵消；
- 电脑坦克会沿 A* 最短路径接近玩家，进入直线视线后自动瞄准并连发。

## 三、工程结构

```
TankBattle.sln / TankBattle.vcxproj   Visual Studio 2022 工程（x64 Debug/Release）
app.rc                                图标与贴图（RCDATA 内嵌）资源脚本
CMakeLists.txt                         CMake 构建脚本（含自测/压力/数据采集工具目标）
src/
  main.cpp             程序入口、窗口过程、PeekMessage 定帧主循环
  Game.h/.cpp          游戏核心 CGame：7 阶段状态机、输入、战斗逻辑、全部界面渲染
  GameMap.h/.cpp       地图生成（对称迷宫 + 连通性校验）、墙体碰撞查询
  Wall.h/.cpp          墙体 CWall：线段×4 边扫掠求交、反射、圆与旋转矩形判定
  TankEntry.h/.cpp     坦克 CTankEntry：移动、炮塔转向、连发、爆炸动画
  Bullet.h/.cpp        子弹 CBullet：拖尾、归属、反弹统计
  GameEntry.h          游戏对象基类 CGameEntry / CGameEntryMoveable
  Vec2.h               CVector2D、CLine、CMovePoint 等结构体与相交/反射算法
  PathFinder.h/.cpp    类模板 CMinHeap<T> 与四邻域 A* 最短路径
  Bot.h/.cpp           电脑坦克 AI（视线检测、重规划、中心线跟随、瞄准开火、防卡死）
  ResourceManager.h/.cpp  贴图加载（stb_image 解码，res 文件 → 内嵌资源回退）
  UI.h/.cpp            GDI+ 界面绘制辅助（文字、圆角面板、渐变按钮、键帽）
  stdafx.h / resource.h / stb_image.h
res/                   由 tools/gen_assets.py 生成的 PNG 贴图与图标（共 11 个）
tools/
  gen_assets.py        程序化生成全部贴图（Pillow）
  gen_diagrams.py      生成报告插图（matplotlib）
  gen_report.py        生成课程设计报告 docx 并调用 Word 导出 PDF
  selftest.cpp         无窗口自测 + 界面截图工具（TankBattleSelfTest）
  stress.cpp           帧循环压力测试（TankBattleStress）
  analytics.cpp        A* 与 BFS 对比、单元测试、帧耗时采集（TankBattleAnalytics）
docs/                  课程设计报告（docx/pdf）、插图与实验数据
```

## 四、构建说明

### 方式一：Visual Studio 2022

1. 打开 `TankBattle.sln`；
2. 配置选择 `Release | x64`，菜单“生成 → 生成解决方案”；
3. 生成结果在 `bin\Release\TankBattle.exe`。

### 方式二：CMake（同时生成测试工具）

```bash
cmake -G "Visual Studio 17 2022" -A x64 -S . -B build
cmake --build build --config Release
```

生成 `TankBattle.exe`（主程序）以及 `TankBattleSelfTest.exe`、`TankBattleStress.exe`、`TankBattleAnalytics.exe`。

## 五、自动化验证

```bash
cd build/Release
TankBattleSelfTest.exe snapshots      # 自动走完流程并保存 8 张界面截图
TankBattleStress.exe 4000             # 连续推进 4000 帧（含两局完整对战）
TankBattleAnalytics.exe               # 输出 10 张地图 A*/BFS 对比、6 项单元测试与帧耗时
```

实测数据：600 帧平均帧总耗时 4.55 ms（逻辑 0.013 ms），窗口运行 60~62 FPS；
A* 与 BFS 路径长度 10/10 一致，扩展节点平均 151.2 vs 247.8（减少约 39%）；6 项单元测试全部通过。
