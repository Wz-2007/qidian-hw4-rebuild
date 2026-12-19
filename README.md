# 奇点第四次作业：装甲板识别与方块打击特效

这个项目读取一段机器人比赛视频，识别蓝色灯条组成的装甲板，在画面中画出瞄准框、中心十字和像素血条，并在装甲板亮度突然升高时播放《我的世界》风格的方块粒子、`HIT!` 和 `-25` 特效。

本仓库不是从零训练模型，而是在 MIT 开源项目 `Kisketch/rm-autoaim` 的固定版本上做增量开发。上游来源和许可证见 [UPSTREAM.md](UPSTREAM.md)。

- 提交仓库（Gitee）：`https://gitee.com/TMB2018-wz/qidian-hw4-rebuild`
- 同步镜像（GitHub）：`https://github.com/Wz-2007/qidian-hw4-rebuild`

> 如果只想快速运行，直接跳到 [从零运行：照着八步做](#从零运行照着八步做)。

## 先看结果

- 输入视频：`video/target.mp4`，720×1280，30 FPS，共 272 帧。
- 原始处理视频：`docs/demo.avi`。
- 浏览器更容易播放的版本：`docs/demo.mp4`。
- 预览图片：`docs/preview.png`。
- 实测结果：272 帧中 128 帧有新的装甲板观测；最长连续漏检 12 帧，小于 20 帧保留上限；正面装甲板保持锁定，触发 1 次方块打击特效。

预览图：

![识别与打击特效预览](docs/preview.png)

效果视频：[打开 `docs/demo.mp4`](docs/demo.mp4)

## 零基础先认识几个词

不需要先学完 C++ 或 OpenCV，先知道这些词就够了。

| 词 | 大白话解释 |
|---|---|
| 仓库 | 一个保存代码、图片、视频和修改记录的文件夹。GitHub 上是云端仓库，电脑里是本地仓库 |
| 终端 | Ubuntu 里输入命令的黑窗口。下面代码块中的命令直接复制运行，不要把开头提示符 `$` 也复制进去 |
| 视频帧 | 视频其实是一张张连续图片。30 FPS 表示每秒播放 30 张图片 |
| 像素 | 图片里的小色点。一张 720×1280 的图片有 92 万个像素 |
| BGR | OpenCV 保存彩色图片的顺序是蓝、绿、红三个通道 |
| 灰度图 | 只有亮暗、没有颜色的图片。值越小越黑，越大越白 |
| 阈值 / 二值化 | 设定一个分界线，例如“比 70 亮就当成 1，否则当成 0” |
| 形态学开闭运算 | 清理小白点、连接小缝隙的图像处理方法 |
| 轮廓 | 一块亮色区域的外边缘 |
| ROI | 感兴趣区域，也就是“程序重点观察的那一小块画面” |
| 编译 | 把 `.cpp` 源代码变成电脑能运行的程序 |
| CMake | 编译项目的总指挥，告诉编译器要编译哪些文件、怎样连接成程序 |

## 从零运行：照着八步做

以下操作在 Ubuntu 终端中完成。推荐 Ubuntu 22.04；本项目也已在 Ubuntu 24.04 的 GitHub Actions 自动验证。

### 第 0 步：打开终端

在 Ubuntu 桌面按：

```text
Ctrl + Alt + T
```

会打开一个终端窗口。后面的命令都粘贴到这里，每粘贴一行按一次回车。

### 第 1 步：安装依赖

先更新软件源：

```bash
sudo apt update
```

再安装 Git、编译器、CMake、OpenCV 和 FFmpeg：

```bash
sudo apt install -y git build-essential cmake libopencv-dev ffmpeg
```

说明：

- `sudo` 表示用管理员权限安装软件，终端可能会让你输入 Ubuntu 密码。
- 输入密码时屏幕上不会显示星号或任何字符，这是正常现象；输完直接按回车。
- `git` 用来从 GitHub 下载代码。
- `build-essential` 提供 C++ 编译器。
- `cmake` 负责组织编译。
- `libopencv-dev` 提供图像处理库 OpenCV。
- `ffmpeg` 用来把 AVI 视频转成 MP4。

检查版本：

```bash
cmake --version | head -n 1
pkg-config --modversion opencv4
ffmpeg -version | head -n 1
```

三行都打印出版本号就说明安装成功。

### 第 2 步：下载仓库

先回到用户主目录：

```bash
cd ~
```

从 GitHub 下载本项目：

```bash
git clone https://gitee.com/TMB2018-wz/qidian-hw4-rebuild.git
```

进入项目目录：

```bash
cd qidian-hw4-rebuild
```

说明：

- `~` 表示 Ubuntu 的用户主目录，例如 `/home/wangzhi`。
- `cd` 是进入某个文件夹。
- 后面所有编译和运行命令，都必须在这个项目根目录里执行。

### 第 3 步：确认项目文件

查看当前目录：

```bash
pwd
```

最后一段应是 `qidian-hw4-rebuild`。

查看文件：

```bash
ls
```

应能看到：

```text
README.md  CMakeLists.txt  apps  config  docs  include  src  video
```

### 第 4 步：配置编译

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

含义：

- `-S .`：源代码就在当前目录。
- `-B build`：新建 `build` 文件夹保存编译文件。
- `-DCMAKE_BUILD_TYPE=Release`：生成优化后的发布版本，运行更快。

成功时会看到类似：

```text
-- Build files have been written to: .../qidian-hw4-rebuild/build
```

### 第 5 步：编译程序

```bash
cmake --build build -j2
```

含义：

- `--build build`：按照上一步生成的规则开始编译。
- `-j2`：最多同时编译 2 个任务，电脑内存较小也不容易卡死。
- 想加快速度且内存足够时，可以改成 `cmake --build build -j"$(nproc)"`。

编译完成后应看到：

```text
[100%] Built target qidian_effect_demo
```

生成的程序在：

```text
build/qidian_effect_demo
```

### 第 6 步：运行程序并生成结果

复制下面整条命令：

```bash
./build/qidian_effect_demo video/target.mp4 \
  --snapshot-frame 172 \
  --snapshot docs/preview.png \
  --out docs/demo.avi
```

参数含义：

| 参数 | 含义 |
|---|---|
| `./build/qidian_effect_demo` | 运行刚刚编译出来的程序 |
| `video/target.mp4` | 输入视频 |
| `--snapshot-frame 172` | 把第 172 帧保存成预览图 |
| `--snapshot docs/preview.png` | 预览图的保存路径 |
| `--out docs/demo.avi` | 处理后视频的保存路径 |

正常终端会打印类似结果：

```text
input: 720x1280, 30.000 fps, 272 frames
...
snapshot: docs/preview.png
flash debug: ...

output: docs/demo.avi
processed: 272 frames, tracked: 128, temp lost: 144, max lost streak: 12, triggered hits: 1
```

这行统计的含义：

- `processed: 272`：处理了 272 帧。
- `tracked: 128`：128 帧直接检测到新装甲板。
- `temp lost: 144`：144 帧暂时没有新候选，由历史框补位。
- `max lost streak: 12`：最长连续漏检 12 帧，小于 20 帧保留上限。
- `triggered hits: 1`：当前视频触发 1 次打击特效。

### 第 7 步：把 AVI 转成 MP4

AVI 文件体积较大；MP4 更适合浏览器、手机和社交软件播放。

```bash
ffmpeg -y -i docs/demo.avi \
  -c:v libx264 -preset medium -crf 20 \
  -pix_fmt yuv420p -movflags +faststart \
  docs/demo.mp4
```

参数说明：

- `-y`：如果目标文件已存在，直接覆盖。
- `-i docs/demo.avi`：输入文件。
- `-c:v libx264`：使用 H.264 视频编码。
- `-crf 20`：画质和体积的平衡值，数值越小画质越高。
- `-pix_fmt yuv420p`：提高普通播放器兼容性。
- `-movflags +faststart`：把视频索引放到文件开头，方便网页快速开始播放。

### 第 8 步：检查结果

查看生成的文件：

```bash
ls -lh docs/demo.avi docs/demo.mp4 docs/preview.png
```

三个文件都存在且大小不为 0，就说明运行成功。

在 Ubuntu 桌面打开视频：

```bash
xdg-open docs/demo.mp4
```

如果出现“无法找到处理内容类型 video/mp4 的默认应用程序”，说明当前 Ubuntu 还没有安装视频播放器，和程序运行无关。可以安装 VLC：

```bash
sudo apt install -y vlc
vlc docs/demo.mp4
```

打开预览图：

```bash
xdg-open docs/preview.png
```

也可以打开 Ubuntu 的文件管理器，进入 `hw4-readme-test/docs`，双击 `demo.mp4` 或 `preview.png` 查看。

### 六步速查表

以后已经安装过依赖时，只需记住这条最短流程：

```bash
cd ~/qidian-hw4-rebuild
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
./build/qidian_effect_demo video/target.mp4 \
  --snapshot-frame 172 \
  --snapshot docs/preview.png \
  --out docs/demo.avi
ffmpeg -y -i docs/demo.avi -c:v libx264 -preset medium -crf 20 -pix_fmt yuv420p -movflags +faststart docs/demo.mp4
ls -lh docs/demo.avi docs/demo.mp4 docs/preview.png
```

## 常见问题排查

| 现象 | 原因 | 解决方法 |
|---|---|---|
| 输入 `sudo` 密码时屏幕没有变化 | Linux 密码输入默认不回显 | 正常输入后直接按回车 |
| `git: command not found` | 没装 Git | `sudo apt install -y git` |
| CMake 报找不到 OpenCV | 没装开发包 | `sudo apt install -y libopencv-dev` |
| `ffmpeg: command not found` | 没装 FFmpeg | `sudo apt install -y ffmpeg` |
| `CMakeLists.txt not found` | 当前目录不正确 | `cd ~/qidian-hw4-rebuild` 后重试 |
| `cannot open video: video/target.mp4` | 不在项目根目录，或视频缺失 | 先 `cd ~/qidian-hw4-rebuild`，再 `ls video/target.mp4` |
| `git clone` 提示目录已存在 | 之前已经下载过 | 直接 `cd qidian-hw4-rebuild`，不要重复克隆 |
| `git clone` 网络失败 | 网络不稳定或 GitHub 访问受限 | 换网络后重试；已有仓库时可直接 `git pull` |
| 运行程序提示找不到可执行文件 | 还没编译成功 | 重新执行第 4、5 步，并确认看到 `Built target qidian_effect_demo` |
| 画面窗口打不开 | 无桌面环境或不支持弹窗 | 本项目默认不弹窗；仅 `--preview` 会尝试打开实时窗口 |
| `xdg-open` 提示找不到 `video/mp4` 默认应用 | Ubuntu 未设置视频默认播放器 | `sudo apt install -y vlc`，或从文件管理器双击视频 |

## 如果还要查看处理过程

运行时加上调试输出目录：

```bash
./build/qidian_effect_demo video/target.mp4 \
  --snapshot-frame 172 \
  --snapshot video/output/debug.png \
  --out video/output/debug.avi
```

程序会在终端打印灯条数量、配对数量和装甲板数量，并生成颜色筛选掩膜：

```text
video/output/debug_mask.png
```

这适合排查“为什么没识别到”“为什么误识别”的问题。

## 项目结构：为什么这样建

```text
qidian-hw4-rebuild/
├── apps/
│   └── qidian_effect_demo.cpp     # 作业程序入口：读视频、选择目标、触发特效、写视频
├── include/autoaim/
│   ├── detector.hpp               # 检测器对外接口
│   ├── qidian_hit_effect.hpp      # 方块特效对外接口
│   └── ...                        # 上游保留的其他接口
├── src/
│   ├── detector.cpp               # 灯条提取、过曝亮芯恢复、装甲板配对
│   ├── qidian_hit_effect.cpp      # 方块粒子、HIT、伤害文字、震屏
│   ├── config.cpp                 # 读取 YAML 配置
│   └── ...                        # 上游保留的其他实现
├── config/
│   └── default.yaml               # 相机、检测、跟踪、弹道等默认参数
├── model/
│   ├── mlp.onnx                   # 可选数字分类模型
│   └── label.txt                  # 模型标签
├── video/
│   └── target.mp4                 # 输入测试视频
├── docs/
│   ├── demo.avi                   # 程序直接生成的处理视频
│   ├── demo.mp4                   # 浏览器兼容版效果视频
│   ├── preview.png                # 预览帧
│   └── ...                        # 上游文档和调试记录
├── tests/                         # 自动测试
├── tools/                         # 标定、评估、调试脚本
├── .github/workflows/             # GitHub Actions 自动编译和渲染
├── CMakeLists.txt                 # 编译总入口
├── LICENSE                        # 上游 MIT 许可证
├── UPSTREAM.md                    # 开源来源和修改边界
└── README.md                      # 本说明书
```

为什么这样分：

- `apps` 只放程序入口，负责把各模块串联起来。
- `include` 放接口声明，别人只看头文件就知道模块能做什么。
- `src` 放具体实现，检测、特效各自独立，修改时不用在超大文件里翻找。
- `config` 放可调参数，调阈值时不用改 C++ 代码。
- `video` 放输入，`docs` 放输出，避免把原始素材和结果混在一起。
- `CMakeLists.txt` 负责告诉编译器要编译哪些文件。

## 代码应该从哪里开始读

不需要一上来读完上游全部文件。这个作业真正走到的核心代码只有下面几处。

### 1. 程序总指挥：`apps/qidian_effect_demo.cpp`

建议按出现顺序读：

- `Options` 和 `parseArgs`：程序有哪些参数、默认值是什么。
- `selectTarget`：一帧里检测到多个候选时，选哪一个当目标。
- `drawTargetFrame`：画瞄准框、中心十字和 10 格像素血条。
- `roiMean`：计算目标框内的平均亮度。
- `main` 里的 `while (cap.read(frame))`：逐帧循环，是整条处理流程的主线。

### 2. 装甲板怎么找到：`src/detector.cpp`

- `findLightsIn`：蓝色通道减红色通道、阈值二值化、开闭运算、找轮廓、筛选灯条。
- 白色亮芯恢复：处理过曝后变成白色短块的灯条，防止正确装甲板被过滤。
- `matchLights`：把两根灯条配成一块装甲板，并排除角度、长度、高度、间距不合理的组合。
- `detect`：把灯条和配对串成一次完整检测。

### 3. 特效怎么画出来：`src/qidian_hit_effect.cpp`

- `trigger`：收到一次命中信号，记录中心、伤害和触发时间，生成 22 个方块粒子。
- `update`：每一帧更新粒子的位置、速度和剩余寿命。
- `draw`：绘制爆开方块、粒子、`HIT!` 和 `-25`。
- `shakeOffset`：触发后前 0.18 秒产生轻微震屏。

### 4. 参数在哪里改：`config/default.yaml`

里面有：

- `camera`：相机内参；
- `detector`：颜色差阈值、灯条长度、角度、配对比例；
- `pose`、`tracker`、`ballistic`、`aimer`：上游完整自瞄模块的参数。

本次视频真正使用的检测参数会被 `apps/qidian_effect_demo.cpp` 中的作业参数覆盖一部分，具体见下一节。

## 图像处理流程

```mermaid
flowchart TD
    A[读取视频帧] --> B[蓝色通道减红色通道]
    B --> C[阈值二值化]
    C --> D[开闭运算去噪]
    D --> E[轮廓提取灯条]
    E --> F[长度、宽高比、填充率、倾斜角筛选<br/>过曝光晕恢复竖直亮芯]
    F --> G[左右灯条配对]
    G --> H[角度、长度、等高、间距、板宽比筛选]
    H --> I[选择当前跟踪目标]
    I --> J{当前帧是否检测到目标}
    J -->|检测到| K[更新瞄准框和目标中心]
    J -->|短暂漏检| L[继续使用上一帧目标框]
    K --> M[计算框内亮度是否突增]
    L --> O
    M -->|达到阈值| N[生成方块粒子、HIT、-25]
    M --> O[绘制瞄准框、中心十字、像素血条]
    N --> P[写入效果视频]
    O --> P
```

用一段比赛过程来理解：

1. 程序先读取一帧画面。
2. 蓝色灯条在蓝色通道里更亮，在红色通道里更暗，因此“蓝减红”能把灯条突出出来。
3. 二值化把画面变成黑白图，开闭运算清掉噪点并连起断开的灯条。
4. 程序找轮廓，按长度、宽高比、填充率和倾斜角筛出像灯条的区域。
5. 灯条过曝变成白色亮芯时，程序在蓝色光晕里重新找回细长竖直的白芯。
6. 两根平行、近似等高、长度接近、间距合理的灯条才允许配成装甲板。
7. 从候选中选出当前位置最可信的装甲板；已有目标时优先跟踪离上一帧最近的目标。
8. 目标短暂丢失时，程序最多保留前 20 帧的框，约 0.67 秒。
9. 框内亮度相对平滑基线突然增加至少 12 时，触发一次方块打击特效并扣血。
10. 最后把框、血条、特效和状态文字写进输出视频。

## 关键规则与参数

### 1. 为什么用蓝色通道减红色通道

灯条中心经常过曝变白，只剩边缘保留蓝色。如果直接转 HSV，过曝中心容易把一条灯条切成几块。使用颜色差时，蓝色区域在“蓝减红”后仍是强亮区，更稳定。

### 2. 为什么既要找灯条，又要恢复白色亮芯

单独一个蓝色区域可能是灯条，也可能是地板反光、灯管或屏幕。正常装甲板应该有两根形状合理的灯条。

近处正面灯条中心会过曝成白色，外围蓝色光晕经过形态学操作后可能变成接近方形的块，直接按长宽比会被丢掉。程序会在蓝色轮廓内寻找细长、竖直、明亮的白色亮芯，把它恢复成灯条，再参与配对。

### 3. 怎样避免两块侧板被拼成“假装甲板”

程序要求两根灯条：

- 倾斜角接近；
- 高度/纵向位置接近；
- 长度接近；
- 间距和板宽比例合理；
- 周围没有位置冲突的其他灯条；
- 搜索区域里没有面积异常大的反光区。

配对时把纵向差限制在平均灯条长度的 `0.45` 倍以内，最大间距比限制为 `2.8`，最大板宽比限制为 `4.2`，角度差限制为 `20°`。评分中加入间距和板宽比惩罚，优先选择紧凑、同高的一对灯条。

### 4. 怎样排除地板反光

使用两层约束：

- 装甲板中心只接受在画面高度 `10%～40%` 的位置，下半区地板反光直接排除；
- 已有目标后，下一帧中心位移和垂直跳变都不能超过 `60 px`，避免从机器人跳到侧板或地面。

没有历史目标时，优先选择可信区域里位置最高、面积合理的候选；连续跟踪时，选择离上一帧最近的候选。

### 5. 闪烁时为什么框不消失

某一帧没有找到候选时，程序不立刻清空目标，而是沿用上一帧的位置和框，最多保留 `20` 帧，约 `0.67` 秒。

超过 20 帧还没重新找到，才显示 `NO TARGET`。

### 6. 方块打击特效和扣血规则

当前演示规则：

```text
框内平均亮度 > 平滑基线 + 12
且距离上次触发超过 0.72 秒
→ 触发一次打击
```

触发后：

- 生成 22 个方块粒子向四周飞散；
- 前 0.15 秒有中心爆开方块；
- 显示 `HIT!` 和 `-25`；
- 前 0.18 秒轻微震屏；
- 血量每次减 25，减到 0 后重置为 100。

注意：这是**亮度突增触发的演示命中规则**，不是真实弹道或碰撞检测。

## 常用参数

| 参数 | 默认值 | 作用 |
|---|---|---|
| `--out 路径` | `video/output/target_effect.avi` | 输出视频路径 |
| `--snapshot 路径` | `video/output/preview.png` | 预览图路径 |
| `--snapshot-frame N` | `10` | 保存第几帧为预览图 |
| `--color red\|blue` | `blue` | 识别红方还是蓝方装甲板 |
| `--min-plate-ratio R` | `0.80` | 装甲板最小宽度比例，过大会漏掉小目标 |
| `--flash-delta D` | `12` | 亮度比基线高出多少算一次闪白命中 |
| `--classifier` | 关闭 | 打开数字分类器；本视频默认关闭 |
| `--max-frames N` | 全部帧 | 只处理前 N 帧，方便调试 |
| `--preview` | 关闭 | 运行时尝试打开桌面窗口预览 |

例如只处理前 60 帧：

```bash
./build/qidian_effect_demo video/target.mp4 --max-frames 60 --out video/output/test60.avi
```

## 已验证结果

在 GitHub Actions 的 Ubuntu 24.04 + OpenCV 环境中完成编译并跑完 272 帧：

```text
input: 720x1280, 30.000 fps, 272 frames
processed: 272 frames, tracked: 128, temp lost: 144, max lost streak: 12, triggered hits: 1
```

这里的 `tracked 128` 表示 128 帧有新的装甲板观测。其余 144 帧没有新的配对结果，由历史框补位。

## 当前限制

- 本作业视频目标是蓝色装甲板；红色目标需要传 `--color red`。
- 数字分类器默认关闭。本视频目标较小，数字模型会把正确灯条对判为低置信度；作业要求是装甲板识别，不要求识别具体数字。
- 亮度触发阈值针对当前视频照明调整，换场地需要重新测量。
- 当前命中特效是亮度启发式演示，不是实际弹道命中判断。
- 参数、模型和诊断脚本保留了上游内容，但运行本作业入口真正用到的是检测器、目标选择、历史框保留和方块特效。

## 开源来源与修改范围

上游项目：

- 仓库：[Kisketch/rm-autoaim](https://github.com/Kisketch/rm-autoaim)
- 固定提交：`c53910f02090571e16797a9e1e590782f2f7a646`
- 许可证：MIT License

本仓库保留上游的检测、角点细化、定位、跟踪、弹道和评估代码，用于复现和对比；本次作业新增或调整：

- 离线视频作业入口 `apps/qidian_effect_demo.cpp`；
- 过曝灯条白色亮芯恢复和防跨板误配对；
- 目标位置约束、跳变限制和 20 帧历史框保留；
- 亮度突增检测、像素血条和扣血规则；
- 方块粒子、`HIT!`、`-25` 和震屏特效；
- 中文运行说明书、结果视频和 GitHub Actions 自动验证。

完整许可证见 [LICENSE](LICENSE)，上游来源记录见 [UPSTREAM.md](UPSTREAM.md)。
