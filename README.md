# ArkPets-Ubuntu-CPP（推进之王 / 维娜·维多利亚 极简原生版）

纯 **C++17 + Spine-CPP 3.8 + GLFW + OpenGL + X11** 原生桌宠，**零 Java 依赖**，仅保留推进之王与异格维娜·维多利亚的全部 5 套皮肤（模型仅 3.2 MB）。如需添加模型，可以去https://github.com/isHarryh/Ark-Models自行下载对应模型放入models文件夹

## 包含皮肤

| 编号 | 角色 / 皮肤 | 模型目录 |
| :---: | :--- | :--- |
| `1` | 维娜·维多利亚 - 时代/XLIX（默认） | `models/1019_siege2_epoque#50` |
| `2` | 维娜·维多利亚 - 默认服装 | `models/1019_siege2` |
| `3` | 推进之王 - 默认服装 | `models/112_siege` |
| `4` | 推进之王 - 生命之地/II | `models/112_siege_wild#2` |
| `5` | 推进之王 - 雷神推进者/II | `models/112_siege_striker#2` |

## 在 Ubuntu 上编译运行

将整个 `ArkPets-Ubuntu-CPP` 文件夹拷贝到 Ubuntu 后：

```bash
cd ArkPets-Ubuntu-CPP
chmod +x build_and_run.sh
./build_and_run.sh
```

或者手动编译：

```bash
sudo apt install build-essential cmake git libglfw3-dev libx11-dev libxext-dev libgl-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
cd build && ./siege_pet
```

> **提示**：
> - 首次 `cmake` 会自动从 GitHub 拉取官方 `spine-runtimes`（`3.8` 分支）和 `stb_image.h`，需要联网。如果访问 GitHub 慢，可预先 `git clone -b 3.8 --depth 1` 到本地或配置代理。
> - **显示会话建议**：Ubuntu 22.04/24.04 若默认是 Wayland，建议在登录界面右下角齿轮选择 **Ubuntu on Xorg (X11)**，透明背景、窗口自由移动、隐藏任务栏和鼠标穿透才能完整生效。

## 快捷键与交互

- **左键单击**：触发互动动作（`Interact`）
- **左键长按拖动**：拎起移动，松手后受重力落回屏幕底部
- **右键单击**：弹出原生功能菜单（更换模型、切换动作、开关自动散步、开关鼠标穿透、翻转朝向、缩放大小、退出程序）
- **`[` / `]`**：切换上一套 / 下一套皮肤
- **数字键 `1` ~ `5`**：直接切换对应的 5 套皮肤
- **`W`**：开/关自动散步
- **`S`**：循环切换特殊动作（`Special` / `Sit` / `Sleep`）
- **`F`**：水平翻转朝向
- **滚轮 或 `+` / `-`**：缩放大小
- **`T`**：开/关鼠标穿透（开启穿透后，**按住 `Alt` 键**即可临时解除穿透，随时拖动小人或右键打开菜单关闭穿透/退出）
- **`Q` / `Esc`**：退出

## 命令行参数

```bash
./siege_pet --skin 1 --scale 1.2 --fps 60 --margin-bottom 48
```
- `--skin <1-5>`：启动时默认皮肤
- `--scale <float>`：缩放比例（0.4 ~ 2.5，默认 1.0）
- `--fps <int>`：帧率上限（默认 60）
- `--margin-bottom <px>`：底部留白（避开 Dock/任务栏）
- `--no-walk`：启动时关闭自动散步
- `--models <dir>`：指定模型目录路径（默认自动查找当前目录或可执行文件同级目录下的 `models/`）

## 版权与免责声明

### 1. 游戏素材版权
- 本仓库 `models/` 目录下包含的角色形象、贴图及 Spine 骨骼动画资源均来源于手游《明日方舟》（Arknights），其全部知识产权与版权归 **上海鹰角网络科技有限公司（Hypergryph）** 所有。
- 本项目为非官方、非商业性质的爱好者技术学习项目，仅供个人学习、研究与桌面美化交流使用，**严禁用于任何商业用途或盈利行为**。
- 若相关版权方认为本仓库内容侵犯了合法权益，请通过 GitHub Issue 或邮件联系作者，确认后将第一时间配合移除相关资源。

### 2. 第三方依赖与致谢
- **[Spine Runtimes (`spine-cpp` 3.8)](https://github.com/EsotericSoftware/spine-runtimes)**：构建时自动从官方仓库拉取，使用需遵守 [Spine Runtimes License](https://github.com/EsotericSoftware/spine-runtimes/blob/3.8/LICENSE)。
- **[GLFW](https://www.glfw.org/)**（zlib/libpng License）、**[stb_image.h](https://github.com/nothings/stb)**（MIT / Public Domain）、**GTK3 / PyGObject**（LGPL）。
- 创意致谢开源桌宠项目 **[ArkPets](https://github.com/isHarryh/Ark-Pets)**。

### 3. 免责声明
- 本项目源代码按“现状（AS IS）”提供，不附带任何明示或暗示的保证。因使用、修改或分发本项目所引发的任何直接或间接后果，均由使用者自行承担。
