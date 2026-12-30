# DesktopPet · 蓝发小女仆桌面宠物

![banner](docs/banner.png)

<p>
  <img alt="platform" src="https://img.shields.io/badge/platform-Windows-4c7dff?style=flat-square" />
  <img alt="c++" src="https://img.shields.io/badge/C%2B%2B-17-00599c?style=flat-square&logo=cplusplus&logoColor=white" />
  <img alt="deps" src="https://img.shields.io/badge/dependencies-none-34c77b?style=flat-square" />
  <img alt="license" src="https://img.shields.io/badge/license-MIT-f2a65a?style=flat-square" />
</p>

一只住在 Windows 桌面上的蓝发女仆小可爱：**透明无边框、始终置顶、可拖到任意位置**，会呼吸眨眼、视线跟着鼠标走、被戳了会跳/摇头/冒爱心并冒出气泡台词，还是你的**生活小助手**（喝水/久坐提醒、专注计时、时段问候），系统托盘有菜单，右键会挥手告别并缩小消失——全程不弹一个对话框。

![preview](docs/preview.gif)

> 预览动图由程序自身的离屏渲染导出（`tools/preview_dump.cpp` + `tools/make_gif.py`），和实际运行效果一致。

## ✨ 特性

- **原生 Win32，零第三方依赖**：只用 Windows SDK 自带的 `user32` / `gdi32` / `gdiplus` / `shell32`，单个 exe 约 380 KB，内存占用极低
- **真·透明窗口**：`WS_EX_LAYERED` + `UpdateLayeredWindow(AC_SRC_ALPHA)` + 预乘 Alpha 的 32 位 DIB 画布，边缘平滑不发黑
- **始终置顶、不抢焦点**：`WS_EX_TOPMOST` + `WS_EX_TOOLWINDOW` + `WS_EX_NOACTIVATE`，不出现在任务栏，点击宠物不会打断你正在用的软件
- **顺滑的动作**：约 30 FPS 定时器 + 动作参数指数缓动过渡 + 缓动曲线（预蹲蓄力→腾空→落地回弹、带衰减的摇摆、柔和的缩放淡出），打断动作也不会跳变；待机 2.6 秒一轮呼吸、约 3.7 秒眨眼并带轻微点头、每 8~15 秒自己卖个萌
- **3 种点击互动**：单击随机播放「跳一下 / 摇头晃脑 / 头顶冒爱心」，双击固定给冒爱心的热烈反馈
- **无弹窗的告别**：右键直接播放「挥手 + 小跳 → 轻轻缩小消失 → 飘着爱心说再见」，约 0.9 秒后自动退出
- **气泡台词**：被戳、被拖动、待机卖萌、托盘点「说句话」时头顶都会冒出白色圆角气泡，台词表集中在 `include/PetPhrases.h`
- **Live2D 风格动态立绘**：呼吸、眨眼点头、身体随拖动倾斜、视线与身体微微转向鼠标位置，单张立绘就有「活的」感觉；不引入闭源 Live2D SDK，`IPetRenderer` 接口保留给将来替换真正的 Live2D 引擎
- **系统托盘菜单**：托盘图标左键点一下「说句话」，右键弹出菜单——暂停/继续动画、说句话、生活小助手（子菜单）、回到右下角、挥手告别并退出
- **生活小助手**：启动时按时段问候；每 45 分钟提醒喝水、每 60 分钟提醒起身活动、可开启 25 分钟专注计时；提醒时用气泡台词 + 冒爱心动作呈现，安静不打扰
- **换图即换装**：把喜欢的 PNG 丢进 `assets/pet.png` 即可，还支持 `idle_00.png…` 帧序列；白底图会自动抠底，替换文件**热重载**无需重启
- **可扩展的事件接口**：`DesktopPet::setEventCallback(std::function<void(const PetEvent&)>)`，后续加气泡台词、音效、点击统计只需在 `main.cpp` 加几个 `case`
- **一键部署**：`scripts/deploy.ps1` 自动复制到 `%LOCALAPPDATA%\DesktopPet` 并创建带图标的桌面快捷方式

## 🚀 快速开始

### 方式一：下载即用（推荐）

到 [Releases](../../releases) 下载 `DesktopPet-*-win-x64.zip`，解压后直接双击 `DesktopPet.exe` 即可。也可以执行：

```powershell
# 部署到 %LOCALAPPDATA%\DesktopPet 并在桌面创建「小女仆桌宠」快捷方式
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\deploy.ps1
# 卸载（删除快捷方式和安装目录）
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\deploy.ps1 -Uninstall
```

### 方式二：从源码构建

依赖只有 **Visual Studio（MSVC）+ Windows SDK**，不需要装任何第三方库。见下文「🔨 编译」。

## 🕹️ 操作方式

| 操作 | 效果 |
|---|---|
| 左键按住拖动 | 移到屏幕任意位置（自动限制在虚拟桌面内），拖动时身体随速度微微倾斜 |
| 单击 | 随机：跳一下 / 摇头晃脑 / 冒爱心 |
| 双击 | 冒爱心 |
| 待机 | 呼吸、眨眼，每 7~13 秒自己卖个萌 |
| 右键 | 说出拜拜台词 → 挥手告别 → 缩小消失，自动退出（没有任何弹窗） |
| 移动鼠标 | 宠物的视线与身体会微微转向光标方向（Live2D 风格跟随） |
| 暂停动画后 | 动作定格但气泡照常淡出；戳一下宠物、双击或右键告别都会自动解除暂停 |
| 托盘图标左键 | 随机说一句台词 |
| 托盘图标右键 | 菜单：暂停/继续动画 · 说句话 · **生活小助手**（喝水提醒 / 久坐提醒 / 专注 25 分钟） · 回到右下角 · 挥手告别并退出 |

事件日志通过 `OutputDebugStringW` 输出，可用 Visual Studio「输出」窗口或 Sysinternals DebugView 查看。

## 🧩 程序组成

一张图看懂这只小宠物是怎么跑起来的（详细说明见下文 [🏗️ 架构](#️-架构)）：

```text
DesktopPet/
├── main.cpp                 程序入口：启动 GDI+ → 选渲染器 → 注册事件回调 → 开窗口
├── DesktopPet (核心)        平台无关状态机：Idle / Dragging / Feedback / Exiting
│   ├── PetTypes.h           状态、事件、帧参数 PetFrame
│   └── DesktopPet.cpp       动作编排（跳/摇头/爱心/告别/待机卖萌）
├── IPetRenderer (渲染接口)
│   ├── ImagePetRenderer     读你的 PNG：抠白底、裁剪、缩放、热重载、Alpha 命中、Live2D 风格变换
│   ├── VectorPetRenderer    内置矢量小团子（没放图片时的兜底）
│   ├── PetEffects.h         爱心飘起 + 气泡台词（两套渲染器共用）
│   └── PetPhrases.h         气泡台词表（想换词只改这里）
└── Win32LayeredWindow       平台层：透明置顶窗口、定时器、拖动、鼠标消息、托盘图标与菜单、视线跟随
```

| 模块 | 文件 | 职责 | 依赖 |
|---|---|---|---|
| **入口装配** | `src/main.cpp` | 启动 GDI+ 守卫、优先选图片渲染器、注册交互事件回调（气泡台词、右键告别） | 全部 |
| **核心状态机** | `include/DesktopPet.h` `src/DesktopPet.cpp` | 纯逻辑，不碰任何 Win32：状态切换、动作参数、平滑过渡、随机互动、退出计时、气泡计时 | `PetTypes.h` `IPetRenderer.h` |
| **数据协议** | `include/PetTypes.h` | `PetState` / `EventType`（含 `IdleAction`）/ `PetFrame`（breath、squash、tilt、spin、scale、hearts、lookX/Y、bubble…） | 无 |
| **渲染接口** | `include/IPetRenderer.h` | `drawFrame(Graphics&, PetFrame)` + `hitTest`，换渲染方式只实现它 | GDI+ |
| **图片渲染器** | `include/ImagePetRenderer.h` `src/ImagePetRenderer.cpp` | 加载单图/帧序列、flood fill 抠底、裁剪缩放、套用帧变换、热重载、Alpha 命中 | GDI+ |
| **矢量渲染器** | `include/VectorPetRenderer.h` `src/VectorPetRenderer.cpp` | 用 GDI+ 图形绘制的兜底小猫 | GDI+ |
| **特效** | `include/PetEffects.h` | 头顶飘起的爱心、白色圆角气泡台词（画在画布坐标系，不随宠物旋转） | GDI+ |
| **台词表** | `include/PetPhrases.h` | 日常台词、拖动台词表与随机挑选函数 | 无 |
| **窗口平台层** | `include/Win32LayeredWindow.h` `src/Win32LayeredWindow.cpp` | `WS_EX_LAYERED` 透明置顶窗、约 30 FPS 定时器、`UpdateLayeredWindow`、拖动/点击/双击/右键、退出销毁、托盘图标与右键菜单、视线跟随、生活小助手计时 | `user32` `gdi32` `gdiplus` `shell32` |
| **素材与图标** | `assets/pet.png` `resources/app.ico` `resources/DesktopPet.rc` | 宠物立绘（透明 PNG）、应用图标（7 种尺寸嵌进 exe） | — |
| **部署与发布** | `scripts/deploy.ps1` `scripts/package.ps1` `.github/workflows/build.yml` | 桌面部署、便携 zip 打包、GitHub Actions 自动构建 | — |
| **文档与预览** | `README.md` `docs/` `tools/` | 说明、演示 GIF/封面、离屏导帧与 GIF 生成脚本 | Pillow（仅生成文档图） |

**一条点击的完整链路**：`Win32LayeredWindow` 收到 `WM_LBUTTONDOWN` → `DesktopPet::hitTest` 用 Alpha 掩码判断点到身体 → `beginDrag` + `SetCapture`；如果松开时位移 ≤ 5px → `tap()` 抽一个 `Reaction` → 定时器每 33ms 调 `tick()` 推进 `PetFrame` → 渲染器按 `PetFrame` 画到 32bpp PARGB 离屏画布 → `UpdateLayeredWindow` 提交整帧。

## 🏗️ 架构

```text
                 ┌──────────────────────────────────────────────┐
                 │                 main.cpp                     │
                 │  GdiplusLifetime → 选渲染器 → 事件回调示例    │
                 └───────────────┬──────────────────────────────┘
                                 │ 组装
          ┌──────────────────────▼──────────────────────┐
          │            Win32LayeredWindow               │  ← 平台层（只跟 Win32 打交道）
          │  WS_EX_LAYERED / TOPMOST / NOACTIVATE        │
          │  SetTimer(33ms) · UpdateLayeredWindow        │
          │  WM_LBUTTONDOWN/MOUSEMOVE/UP · RBUTTONUP     │
          └───────┬──────────────────────────────┬──────┘
                  │ tick() / 输入事件            │ drawFrame(Graphics&, frame)
          ┌───────▼──────────────┐       ┌──────▼─────────────────────┐
          │      DesktopPet      │       │       IPetRenderer         │
          │  纯逻辑状态机（无 Win32）│       ├────────────┬───────────────┤
          │  Idle→Feedback→…     │       │ ImagePet-  │ VectorPet-    │
          │  Exiting / Dragging  │       │ Renderer   │ Renderer      │
          │  产出 PetFrame       │       │ (你的 PNG)  │ (内置兜底)     │
          └───────┬──────────────┘       └────────────┴───────────────┘
                  │ PetEvent 回调
          ┌───────▼──────────────┐
          │ 用户扩展：气泡/音效/统计 │
          └──────────────────────┘
```

- **状态机与窗口层解耦**：`DesktopPet` 只产出 `PetFrame` 与 `PetEvent`，可以原样搬到 Qt / macOS / Linux。
- **渲染可替换**：`ImagePetRenderer` 和 `VectorPetRenderer` 都实现 `IPetRenderer`，`main.cpp` 里换一行就能换渲染方式。
- **GDI+ 生命周期**：`WinMain` 第一行的 `GdiplusLifetime` 保证任何 `Bitmap/Graphics` 都在 GDI+ 启动后才创建、关闭后才析构。

## 🎨 换成你自己的外观

`main.cpp` 启动时优先读取 **exe 同目录** 下的 `assets/`，找不到图片才回退到内置矢量小团子：

| 方式 | 文件 | 效果 |
|---|---|---|
| **单图模式（推荐）** | `assets/pet.png`（也支持 `.jpg` / `.jpeg` / `.bmp` / `.gif`） | 一张立绘，叠加呼吸、跳跃、倾斜、缩小淡出等程序动画 |
| **帧序列模式** | `assets/idle_00.png`、`idle_01.png`、… | 按 `frame.idleFrame`（0~23 循环）映射到序列帧逐帧播放，同时保留跳跃与倾斜 |

`ImagePetRenderer` 已处理好的细节：

- **透明底最理想**；若是白底 / 纯色底且四角同色，会从四边向内 flood fill 抠掉外围背景（带 24 级羽化），白色围裙、头饰、眼高光等内部白色不会被误抠
- 自动裁掉四周透明空白，再等比缩放居中（最大 124×108，顶部给跳跃留 36px 余量）
- **热重载**：替换 `assets/pet.png` 后下一帧自动生效，不用重启
- `hitTest()` 按缓存好的 Alpha 掩码判断，透明区域不挡桌面点击

想继续自定义：改 `src/ImagePetRenderer.cpp` 里的 `kMaxDrawW` / `kMaxDrawH` / `kColorKeyTolerance` / `buildTransform()`；想换渲染方式则实现 `IPetRenderer` 并在 `main.cpp` 替换一行。

## 🔨 编译

只依赖 **Windows SDK**（`gdiplus.lib`、`user32.lib`、`gdi32.lib`、`shell32.lib`），零第三方库。

### MSVC（Visual Studio Developer Command Prompt）

```bat
rc /nologo /I resources /fo build\DesktopPet.res resources\DesktopPet.rc
cl /std:c++17 /EHsc /O2 /utf-8 ^
   /I include ^
   src\main.cpp src\DesktopPet.cpp src\Win32LayeredWindow.cpp ^
   src\VectorPetRenderer.cpp src\ImagePetRenderer.cpp ^
   build\DesktopPet.res ^
   /Fe:DesktopPet.exe ^
   /link /SUBSYSTEM:WINDOWS gdiplus.lib user32.lib gdi32.lib shell32.lib
```

> `rc` 那步是为了把应用图标嵌进 exe；不跑也能编译，只是 exe 会用默认图标。

### MinGW-w64

```bash
windres -I resources resources/DesktopPet.rc -O coff -o build/DesktopPet.res.o   # 可选：嵌入图标
g++ -std=c++17 -O2 -mwindows -Iinclude \
    src/main.cpp src/DesktopPet.cpp src/Win32LayeredWindow.cpp \
    src/VectorPetRenderer.cpp src/ImagePetRenderer.cpp \
    build/DesktopPet.res.o \
    -o DesktopPet.exe -lgdiplus -luser32 -lgdi32 -lshell32
```

### CMake（或直接用 VS 打开文件夹）

```bash
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

在 Visual Studio 里选「文件 → 打开 → 文件夹」指向本项目根目录，它会自动识别 `CMakeLists.txt`，按 F5 / Ctrl+F5 即可运行；构建后会自动把 `assets/` 复制到 exe 旁边。CI 配置在 `.github/workflows/build.yml`。

> 两个 MSVC 专属小坑（代码里已处理）：包含 `gdiplus.h` 前**不能**定义 `WIN32_LEAN_AND_MEAN`（会裁掉 COM/OLE 头导致 `IStream` 未定义）；`PixelFormat32bppPARGB` 是宏，**不能**写成 `Gdiplus::PixelFormat32bppPARGB`。

## 📦 打包与发布

仓库地址：<https://github.com/SqzyProMax/DesktopPet>

**自动发布**：推送 `v*` 标签即可，`.github/workflows/release.yml` 会用 MSVC + CMake 自动构建，并把 `DesktopPet-<version>-win-x64.zip` 上传到 GitHub Releases：

```bash
git tag v1.0.0
git push origin v1.0.0
```

**本地手动打包**（可选）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package.ps1 -Version 1.0.0
# 产物：dist/DesktopPet-1.0.0-win-x64.zip
```

- `.gitignore` 已忽略 `build/`、`dist/`、`DesktopPet.exe`，二进制通过 **Releases** 分发
- 每次 push / PR 都会触发 `.github/workflows/build.yml`，用 MSVC + CMake 验证能否编译
- **素材说明**：角色立绘 `assets/pet.png` 由项目作者提供，仅供本项目展示，发布或再分发前请确认素材授权

## 🔭 同类项目参考

做这个项目前参考了 GitHub 上一些同类型作品，感谢这些开源项目提供思路：

| 项目 | 技术栈 | 我们借鉴了什么 |
|---|---|---|
| [ayangweb/BongoCat](https://github.com/ayangweb/BongoCat)（⭐25k+） | Tauri / Rust / Live2D | 桌宠的互动设计：让宠物对鼠标、键盘操作做出活泼反馈，强化「陪伴感」 |
| [MURAD135/TinyPaws](https://github.com/MURAD135/TinyPaws) | C++20 / Win32 / GDI+ | 最接近本项目的形态：透明 Win32 小窗、点击/拖动/甩动反馈；本项目取其「单实例轻量原生」的定位 |
| [pixelomer/Shijima-Qt](https://github.com/pixelomer/Shijima-Qt) | C++ / Qt6 | Shimeji 桌宠引擎：用逐帧序列驱动动作状态机；本项目的 `PetFrame::idleFrame` 即为此预留 |
| [Kritzkingvoid/Desktop_Gremlin](https://github.com/Kritzkingvoid/Desktop_Gremlin) | C# / WPF | 强调「有性格的互动反馈」而不是只会站着，启发了随机点击动作的设计 |

本项目为独立实现，未复制上述项目的源码或美术资源；仅借鉴了产品思路。

## 🧋 生活小助手

不用装任何额外软件，桌宠顺便帮你记着几件小事，所有提醒都只通过**气泡台词 + 冒爱心动作**出现，不弹任何通知窗口：

| 功能 | 默认 | 说明 |
|---|---|---|
| 时段问候 | 启动时说一句 | 早安 / 上午好 / 记得吃午饭 / 下午茶时间 / 晚上好 / 夜深了早点休息 |
| 喝水提醒 | 开启，每 45 分钟 | 说一句「主人，该喝口水啦～」并开心地冒爱心 |
| 久坐提醒 | 开启，每 60 分钟 | 提醒你起身活动、看看远处 |
| 专注计时 | 按需开启，25 分钟 | 托盘菜单开启后开始专注，结束时提醒休息；可随时停止 |

- 开关入口：**托盘图标右键 → 生活小助手**
- 自定义间隔：改 `src/Win32LayeredWindow.cpp` 顶部的 `kWaterIntervalMs` / `kSitIntervalMs` / `kFocusMs`
- 自定义提醒台词：改 `include/PetPhrases.h` 的 `pickWaterPhrase` / `pickSitPhrase` / `greetingForHour`
- 即使选择「暂停动画」，生活小助手的计时和提醒依然有效（此时只冒气泡、不做动作，气泡也会正常淡出）

## 💬 气泡台词与 Live2D 动态立绘

**换台词**：打开 `include/PetPhrases.h`，改 `kLines` 数组即可；想调每句的显示时长，改 `main.cpp` 里 `say(..., 毫秒)` 的第二个参数。台词用 GDI+ 以系统「微软雅黑 UI」字体画在白色圆角气泡里，气泡尾巴自动指向宠物头顶。

**Live2D 风格动态立绘**：官方 Live2D Cubism SDK 是闭源且需要授权的，不适合这个零依赖项目，所以这里用「单图程序化绑定」实现类似效果：

- 窗口层每约 33ms 读取一次鼠标位置，经 `DesktopPet::setLook()` 平滑成 `PetFrame::lookX/lookY`（-1..1）
- 渲染器据此让立绘轻微平移（±5px）、倾斜（±4°），眨眼时叠一点下压「点头」
- 配合原有的呼吸起伏、拖动倾斜、爱心与气泡，单张静态立绘也会显得很灵动

如果以后想接入真正的 Live2D 模型（`.moc3` + 网格变形 + 物理），只需写一个实现 `IPetRenderer` 的 `Live2DRenderer`（在 `drawFrame` 里用 Cubism SDK 渲染透明帧），再在 `main.cpp` 把渲染器换掉即可，状态机、托盘、气泡与窗口层都不用动。

## 🌍 常见平台渲染方案差异

| 平台 / 方案 | 透明无边框 + 置顶 | 动画与绘制 | 差异与坑点 |
|---|---|---|---|
| **Windows 原生（本项目）** | `WS_EX_LAYERED` + `WS_EX_TOPMOST` + `WS_EX_NOACTIVATE`，`UpdateLayeredWindow` + `AC_SRC_ALPHA` | `SetTimer` + GDI+ 32bpp PARGB 离屏画布 | 必须用预乘 Alpha 位图；透明矩形区域仍会收到（但不处理）鼠标消息，不会自动穿透到下层窗口 |
| **Qt 6** | `WA_TranslucentBackground`、`FramelessWindowHint`、`WindowStaysOnTopHint`、`WindowDoesNotAcceptFocus` | `QTimer` + `QPainter` + `QPixmap` | 一套代码跨三端；拖动需自己记录 `globalPosition()` 差值并 `move()`；高 DPI 由 Qt 处理 |
| **macOS / AppKit** | `.borderless`、`isOpaque = false`、`backgroundColor = .clear`、`level = .floating` | `Timer` / `CADisplayLink` + Core Graphics 或 `CALayer` | 沙盒与辅助功能权限可能影响层级；需要 `NSTrackingArea` 才能跟踪鼠标 |
| **Linux X11** | 32 位 ARGB visual + `override-redirect` + `_NET_WM_STATE_ABOVE` | XRender / Cairo / OpenGL，`poll` + `timerfd` | 不同窗口管理器对置顶和 dock 窗口的尊重程度不一 |
| **Linux Wayland** | **没有通用接口**允许普通应用自行置顶并放到任意屏幕坐标 | 同 X11，但合成器决定一切 | 需要合成器私有协议（如 `wlr-layer-shell`）或退回 XWayland；无法只靠应用自身保证 |

## ⚠️ 已知限制

- 透明矩形区域虽不响应宠物拖动（按 Alpha 判定），但窗口仍会接收鼠标消息，不能自动穿透到底层桌面图标；若要穿透，可在鼠标离开身体时临时加上 `WS_EX_TRANSPARENT`
- 初始位置按主显示器 `SM_CXSCREEN` / `SM_CYSCREEN` 计算，暂未做多显示器与高 DPI 缩放适配（画布固定 340×320 像素：下方约 165px 是宠物，顶部约 100px 留给气泡台词）
- 双击会先收到一次单击，因此双击前会先触发一次 `Tap` 再触发 `DoubleTap`；视觉上会先随机动作再切到冒爱心
- 背景抠除按「四角同色」判断，复杂的透明渐变背景或照片类图片建议自己先抠好透明 PNG
- Live2D 风格效果是对单张图的整体变换（平移/倾斜/缩放/点头），不是 Live2D 的网格变形与物理摇摆；需要真 Live2D 请按上文说明通过 `IPetRenderer` 接入 Cubism SDK
- 托盘图标可能被 Windows 收进右下角的「显示隐藏的图标」折叠区，拖出来即可常驻显示

## 📄 许可证

代码以 [MIT License](LICENSE) 开源。角色立绘 `assets/pet.png` 由项目作者提供，发布时请确认素材授权。

如果这只小家伙让你的桌面变得更可爱了一点，欢迎点个 Star ⭐
