# DesktopPet · 蓝发小女仆桌面小助手

![banner](docs/banner.png)

<p>
  <img alt="platform" src="https://img.shields.io/badge/platform-Windows-4c7dff?style=flat-square" />
  <img alt="c++" src="https://img.shields.io/badge/C%2B%2B-17-00599c?style=flat-square&logo=cplusplus&logoColor=white" />
  <img alt="deps" src="https://img.shields.io/badge/dependencies-none-34c77b?style=flat-square" />
  <img alt="license" src="https://img.shields.io/badge/license-MIT-f2a65a?style=flat-square" />
  <a href="../../releases/latest"><img alt="release" src="https://img.shields.io/github/v/release/SqzyProMax/DesktopPet?style=flat-square&color=4c7dff" /></a>
  <a href="../../stargazers"><img alt="stars" src="https://img.shields.io/github/stars/SqzyProMax/DesktopPet?style=flat-square&color=f2a65a" /></a>
</p>

一只住在 Windows 桌面上的蓝发小女仆，也是你的**桌面效率助手**：透明无边框、始终置顶、可拖到任意位置。**点她一下**会弹出一个专业版效率面板——左侧导航栏 + 五个页面：概览、今日任务、专注提醒、每日一词、快捷工具。任务清单里每一条都能绑定动作并点「去做」直达（启动专注计时、打开微信、搜索资料、背单词……），也能在面板里直接新建、点文字编辑、加 `|daily` 每天重置或 `|at=18:30` 到点提醒；专注时长、喝水 / 久坐间隔、提醒提示音和快捷入口也都能自己改。平时她只安静地呼吸、眨眼、视线跟着鼠标走。右键会挥手告别并缩小消失，全程不弹系统通知。界面在 125% / 150% / 200% 等系统缩放下按物理像素原生渲染，文字清晰不糊。

![preview](docs/preview.gif)

> 预览动图由程序自身的离屏渲染导出（`tools/preview_dump.cpp` + `tools/make_gif.py`），和实际运行效果一致。

## ✨ 特性

**专业版效率面板**（560px 宽设计尺寸：深靛蓝渐变侧栏 + 亮色内容区，线性图标 + 多彩语义色，正文 14px / `Microsoft YaHei UI` / `AntiAliasGridFit`）：

- **概览**：今日待办 / 专注计时 / 每日一词三张统计卡（带进度条）、今日待办可直接「去做」（超出可视行数时可滚轮翻看，右上角「共 N 条 · 滚轮翻看 ›」一键进清单）、四个快捷入口（微信 / 浏览器 / 记事本 / 计算器）
- **今日任务 · 直达动作**：每条任务带动作标签与「去做 →」按钮——点「去做」立即切到专注计时、打开微信、跳到单词页、调用浏览器搜索任务文本、设好休息/作息提醒或弹出喝水提醒；点圆圈打勾自动保存，全部完成会冒爱心庆祝；行尾用 `|water` `|focus` `|word` `|wechat` `|browse` `|break` `|sleep` `|note` 指定动作，`|daily` 每天自动重置完成状态，`|at=18:30` 每天到点让桌宠冒气泡提醒；省略动作标签时按关键词自动推断。**面板内直接管理**：底部「新建任务」/ 点任务文字编辑（清空后确定即删除），任务条数不限，滚轮翻看 + 右侧细滚动条
- **专注提醒**：环形倒计时 + 开始/结束专注；专注时长可选 15 / 25 / 45 / 60 分钟或自定义（1–180 分钟）；喝水（默认每 45 分钟）与久坐（默认每 60 分钟）提醒可单独开关，点间隔文字即可改成 5–240 分钟；「提醒提示音」开关默认关闭，打开后到点响一声轻提示音；5 / 15 / 30 / 60 分钟临时提醒；全部只用气泡 + 爱心提醒，不弹系统通知
- **每日一词**：单词卡（音标 / 释义 / 例句 / 已掌握标记）、换一个、标记已掌握（可撤销）、复制到剪贴板、用有道词典在线查词、词库进度条；已掌握单词持久化
- **快捷工具**：微信、浏览器、记事本、计算器、资源管理器、终端、系统设置、任务管理器、画图、回收站、开始专注、每日一词、快捷截图，共 13 个内置入口；底部「添加入口」可自定义程序 / 文件夹 / 网址（最多 12 个，入口右上角 × 移除），点击即打开；底部显示内存占用与 C 盘可用空间
- **面板自动避让桌宠**：打开时优先摆在桌宠**左侧或右侧**（竖向对齐身体中心），左右放不下再试上方 / 下方，确保面板不会盖住桌宠本体和它的气泡台词；四个方向都放不下（屏幕比面板还小）时退而选重叠最少的位置
- **面板可拖动换位**：按住面板空白处 / 页头拖动即可移到任意位置（光标会变成移动样式），位置记在 `%LOCALAPPDATA%\DesktopPet\panel_pos.txt`，下次打开仍在原地；若你拖过桌宠导致原位置被压住，会自动重新避让
- **面板常驻、与桌宠互不干扰**：左键点一下桌宠打开面板后，它会一直留在桌面上——点别处、按 Esc、拖动或点击桌宠都不会让它消失，只点面板右上角 **×** 或退出程序才收起；`WS_EX_NOACTIVATE` 不抢焦点，切换页面底边固定不跳动，每 0.9 秒刷新时钟、倒计时与系统状态
- **点击反馈动画**：按钮 / 任务行按下时高亮加深，松手在点击处画一圈 300ms 的涟漪，面板打开时淡入并自下向上滑入 9px——克制、不浮夸
- **高 DPI 原生清晰**：进程启用 Per-Monitor V2 DPI 感知，按主屏 DPI（1.0 / 1.25 / 1.5 / 2.0）把所有界面放大到物理像素重新绘制；桌宠画布、气泡台词、面板文字与图标都是原生像素渲染，不再被系统当作位图拉伸而发糊
- **多彩语义配色**：深靛蓝渐变侧栏配白色文字；待办靛蓝 / 专注紫 / 单词翠绿三张统计卡，8 种任务动作各自彩色标签，13 个内置工具各有专属色，自定义入口与图标带浅色徽章
- **安静有质感的桌宠**：呼吸、眨眼点头、轻微摆动、视线与身体微微朝向鼠标（Live2D 风格程序化绑定）、地面柔和投影、待机时偶尔闪烁的几颗小星光、白色圆角气泡台词（气泡尾巴紧贴头顶，就近弹出）
- **原生 Win32，零第三方依赖**：只用 Windows SDK 自带的 `user32` / `gdi32` / `gdiplus` / `shell32` / `advapi32` / `winhttp`，单个 exe 约 620 KB
- **真·透明窗口**：`WS_EX_LAYERED` + `UpdateLayeredWindow(AC_SRC_ALPHA)` + 预乘 Alpha 32 位 DIB 画布，边缘平滑不发黑
- **始终置顶、不抢焦点**：`WS_EX_TOPMOST` + `WS_EX_TOOLWINDOW` + `WS_EX_NOACTIVATE`，不出现在任务栏，点击不打断正在用的软件
- **无弹窗的告别**：右键直接播放「挥手 + 小跳 → 轻轻缩小消失 → 飘着爱心说再见」的退出动画
- **系统托盘菜单**：左键点一下「说句话」，右键菜单含暂停/继续动画、说句话、生活小助手（子菜单）、回到右下角、挥手告别并退出
- **换图即换装**：把喜欢的 PNG 丢进 `assets/pet.png` 即可（支持帧序列），白底图自动抠底，**热重载**无需重启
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
| **左键单击** | 打开**效率面板**（已打开时保持不动，不会收起；收起请点面板右上角 ×） |
| 左键按住拖动 | 移到屏幕任意位置（自动限制在虚拟桌面内），拖动时身体随速度微微倾斜 |
| 双击 | 打开快捷助手面板 |
| 移动鼠标 | 宠物的视线与身体会微微转向光标方向（Live2D 风格跟随） |
| 右键 | 说出拜拜台词 → 挥手告别 → 缩小消失，自动退出（没有任何弹窗） |
| 托盘图标左键 | 随机说一句台词 |
| 托盘图标右键 | 菜单：暂停/继续动画 · 说句话 · **生活小助手**（喝水提醒（每 N 分钟）/ 久坐提醒（每 N 分钟）/ 开始专注 N 分钟，括号里显示当前设置） · 回到右下角 · 挥手告别并退出 |
| 暂停动画后 | 动作定格但气泡照常淡出；戳一下宠物、双击或右键告别都会自动解除暂停 |

事件日志通过 `OutputDebugStringW` 输出，可用 Visual Studio「输出」窗口或 Sysinternals DebugView 查看。

## 🪟 效率面板（专业版）

![panel](docs/panel.png)

实机截图（150% DPI 缩放、PrintWindow 直接抓取运行中的面板）：

![screenshot](docs/screenshot.png)

面板是独立的 `WS_EX_NOACTIVATE` 圆角分层窗口：深靛蓝侧栏 + 右侧内容区，五个页面切换时**底边固定**、不会上下跳动；打开后常驻桌面（右上角 × 收起），自动避让桌宠摆在它的侧面，也可以按住空白处拖动换位置。面板以 560px 设计宽度绘制并按系统 DPI 放大（150% 屏幕上为 882px 物理宽度）；点击有按下态与涟漪，打开时淡入上滑，全程原生像素渲染。

| 页面 | 内容 |
|---|---|
| **概览** | 三张统计卡：今日待办（已完成 / 总数 + 进度条）、专注计时（进行中显示倒计时与进度，未开始显示「每轮 N 分钟」）、每日一词（已记 / 总数）；下方「今日待办」直接列出并「去做」（超出可视行数时显示「共 N 条 · 滚轮翻看 ›」，可滚轮或点它进清单），再下面四个快捷入口：微信 / 浏览器 / 记事本 / 计算器 |
| **今日任务** | 顶部进度卡（已完成 x / y + 百分比），任务行：勾选框 · 任务文字（点击编辑）· 动作标签 · 每日 / 定时标签 · 「去做 →」按钮；底部虚线框「新建任务」；右上角「编辑清单」用记事本打开 `tasks.txt`；任务多于可视行数时右侧出现滚动条，可用滚轮翻看；全部完成时进度条变绿并触发桌宠庆祝 |
| **专注提醒** | 左侧环形倒计时，开始 / 结束专注按钮；右侧专注时长 15 / 25 / 45 / 60 / 自定义（1–180 分钟）；喝水提醒 / 久坐提醒两行（点「每 N 分钟」改间隔，右侧圆钮开关），以及「提醒提示音」开关；下方临时提醒 5 / 15 / 30 / 60 分钟按钮（已设置时实时显示剩余时间）与今日打卡 |
| **每日一词** | 单词卡（WORD OF THE DAY、音标、释义、例句、已掌握标签），按钮：换一个 / 标记已掌握（可撤销）/ 复制 / 在线查词；底部词库进度条 |
| **快捷工具** | 4 列网格：13 个内置入口（微信、浏览器、记事本、计算器、资源管理器、终端、系统设置、任务管理器、画图、回收站、开始专注、每日一词、快捷截图）+ 自定义入口（右上角 × 移除）+ 末尾「添加入口」；底部显示「内存占用 & C 盘可用空间」 |

### 任务的「去做」直达动作

任务清单保存在 `%LOCALAPPDATA%\DesktopPet\tasks.txt`，每行一条：`[x]` 表示已完成，行尾用 `|tag` 指定「去做」要执行的动作；不写 tag 时会按关键词自动推断（含「水」→ water、「专注/番茄」→ focus、「睡/上床」→ sleep……）。

| 行尾标签 | 点「去做」后发生什么 |
|---|---|
| `\|water` | 桌宠提醒你起身喝水（气泡 + 爱心），面板保持打开 |
| `\|focus` | 切到「专注提醒」页，若未开始则立即按当前设定的专注时长启动专注计时（默认 25 分钟） |
| `\|word` | 切到「每日一词」页，抽一个单词来记 |
| `\|wechat` | 启动微信（自动探测 `Weixin.exe` / `WeChat.exe` 常见路径与注册表） |
| `\|browse` | 用默认浏览器搜索该任务文本（Bing 搜索） |
| `\|break` | 设置 5 分钟后的临时提醒：起身活动一下 |
| `\|sleep` | 设置 30 分钟后的临时提醒：准备休息 |
| `\|note` | 用记事本打开任务清单 |
| `\|daily`（或 `\|每日` `\|每天`） | 这条是每日任务：第二天第一次打开时自动取消完成勾选；「去做」动作不受影响，可与动作标签组合 |
| `\|at=18:30` | 每天到这个时间（24 小时制，也认全角冒号），如果还没打勾，桌宠冒气泡「任务提醒：…」并响一声提示音（若开启）；同一条任务一天只提醒一次 |

默认示例清单：

```text
喝够 8 杯水 |water |daily
专注工作 2 小时 |focus |daily
背 10 个英文单词 |word
回复微信消息 |wechat
23:00 前上床休息 |sleep
```

- **新建 / 编辑 / 删除**：今日任务页底部「新建任务」弹出输入框，写内容并可带任意标签；点某条任务的文字弹出编辑框（原样带出已有标签），清空后点确定 = 删除这条任务；点右上角「编辑清单」仍可用记事本直接改 `tasks.txt`
- **条数不限 + 滚轮**：任务超出可视行数时右侧出现细滚动条，鼠标滚轮上下翻看；新建的任务会自动滚到能看见的位置
- 打勾 / 取消打勾会立刻写回 `tasks.txt`（保留 `|tag`、`|daily`、`|at=HH:MM`）；旧的写法（没有新标签）完全兼容
- `tasks.txt` 写回时统一成 `[x] 任务内容 |动作 |daily |at=HH:MM` 的顺序，`|动作` 会按内容自动推断后补全
- 每日任务的重置日期记在 `daily_day.txt`；想手动全部重置，删掉它即可
- 已掌握单词存于 `%LOCALAPPDATA%\DesktopPet\words_known.txt`，优先抽取没掌握的词
- 重置任务 / 单词记录：删除这两个文件即可
- **面板常驻**：打开后一直留在桌面，与桌宠互不干扰（点空白处、按 `Esc`、拖动/点击桌宠、启动工具都不会收起它）；
  只有点面板右上角 **×** 手动收起，或右键桌宠告别 / 托盘退出结束程序时才消失
- 面板关闭后，单击桌宠（或双击）即可重新打开
- 面板打开位置：默认自动避开桌宠摆在侧面（不遮挡）；想换位置就**按住面板空白处拖动**，松手后位置会被记住
- 想恢复自动避让：删除 `%LOCALAPPDATA%\DesktopPet\panel_pos.txt` 即可
- 面板打开时不会抢走键盘焦点，可以一边看面板一边在别的软件里打字

## 🧩 程序组成

```text
DesktopPet/
├── main.cpp                 程序入口：启动 GDI+ → 选渲染器 → 注册事件回调 → 开窗口
├── DesktopPet (核心)        平台无关状态机：Idle / Dragging / Feedback(庆祝) / Exiting
│   ├── PetTypes.h           状态、事件、帧参数 PetFrame（含 look/sparkle/bubble）
│   └── DesktopPet.cpp       动作编排（呼吸/眨眼/轻摆/爱心庆祝/告别）与平滑过渡
├── IPetRenderer (渲染接口)
│   ├── ImagePetRenderer     读你的 PNG：抠白底、裁剪、投影、Live2D 风格变换、热重载
│   ├── VectorPetRenderer    内置矢量小团子（没放图片时的兜底）
│   ├── PetEffects.h         星光、爱心、气泡台词（两套渲染器共用）
│   └── PetPhrases.h         气泡台词表（想换词只改这里）
├── QuickPanel (效率面板 · 专业版)
│   ├── QuickPanelUi.h/.cpp  纯绘制层：深色侧栏 + 五页面、线性图标、多彩配色、涟漪
│   ├── QuickPanel.h/.cpp    面板窗口：数据读写、任务解析与新建/编辑、任务动作分发、自定义入口、按压/涟漪/入场动画
│   └── PetWords.h           每日一词词库
├── PetSettings.h/.cpp       用户设置读写（专注时长、喝水/久坐间隔、提醒提示音 → settings.txt）
├── InputBox.h/.cpp          通用输入框（新建/编辑任务、自定义时长、添加快捷入口；置顶、按 DPI 缩放）
├── UiScale.h/.cpp           高 DPI：开启 DPI 感知 + 设计像素到物理像素的换算
└── Win32LayeredWindow       平台层：透明置顶窗、定时器、拖动、托盘、生活小助手计时/今日小结、弹出面板
```

| 模块 | 文件 | 职责 | 依赖 |
|---|---|---|---|
| **入口装配** | `src/main.cpp` | 启动 GDI+ 守卫、优先选图片渲染器、注册交互事件回调（气泡台词、右键告别） | 全部 |
| **核心状态机** | `include/DesktopPet.h` `src/DesktopPet.cpp` | 纯逻辑，不碰 Win32：状态切换、动作参数、指数缓动平滑、爱心庆祝、退出计时、气泡计时 | `PetTypes.h` `IPetRenderer.h` |
| **数据协议** | `include/PetTypes.h` | `PetState` / `EventType` / `PetFrame`（breath、squash、tilt、scale、hearts、lookX/Y、bubble、sparkle…） | 无 |
| **渲染接口** | `include/IPetRenderer.h` | `drawFrame(Graphics&, PetFrame)` + `hitTest`，换渲染方式只实现它 | GDI+ |
| **图片渲染器** | `include/ImagePetRenderer.h` `src/ImagePetRenderer.cpp` | 加载单图/帧序列、flood fill 抠底、裁剪缩放、地面投影、Live2D 风格变换、热重载、Alpha 命中 | GDI+ |
| **矢量渲染器** | `include/VectorPetRenderer.h` `src/VectorPetRenderer.cpp` | 用 GDI+ 图形绘制的兜底小猫（按虚拟坐标整体缩放） | GDI+ |
| **特效** | `include/PetEffects.h` | 待机星光、头顶爱心、白色圆角气泡台词（画在画布坐标系） | GDI+ |
| **台词表** | `include/PetPhrases.h` | 日常台词、拖动台词、喝水/久坐提醒与时段问候 | 无 |
| **词库** | `include/PetWords.h` | 24 个英文单词（单词/音标/释义/例句） | 无 |
| **面板绘制层** | `include/QuickPanelUi.h` `src/QuickPanelUi.cpp` | 纯函数 `renderQuickPanel()`：侧栏 + 五页面、线性图标、开关/按钮/进度条，把 `PanelModel` 画成面板并输出命中区域，可离屏预览 | GDI+ |
| **面板窗口** | `include/QuickPanel.h` `src/QuickPanel.cpp` | 面板分层窗口、悬停/点击分发、任务解析（动作 / `|daily` / `|at`）与保存、新建/编辑/删除任务、滚轮翻页、执行直达动作、13 个内置快捷工具 + 自定义入口、剪贴板复制、查词 URL 编码、内存/磁盘状态、到点任务提醒、按压态 / 300ms 涟漪 / 180ms 入场淡入上滑 | `QuickPanelUi` `InputBox` `PetSettings` `advapi32` |
| **用户设置** | `include/PetSettings.h` `src/PetSettings.cpp` | `focus_min` / `water_min` / `sit_min` / `chime` 四个设置项读写 `settings.txt` 并钳制到合法范围（1–180 / 5–240 / 5–240） | `FileUtil` |
| **输入框** | `include/InputBox.h` `src/InputBox.cpp` | 置顶模态输入框：多行说明 + 单行编辑框 + 确定/取消，支持初始文本、最大长度、Enter/Esc，按所在显示器 DPI 等比缩放 | `user32` `gdi32` |
| **高 DPI 缩放** | `include/UiScale.h` `src/UiScale.cpp` | `enableDpiAwareness()`（动态调用 `SetProcessDpiAwarenessContext`，旧系统退化 `SetProcessDPIAware`）、`detectUiScale()`、`uiScale()`、`uiPx()` | `user32` `gdi32` |
| **窗口平台层** | `include/Win32LayeredWindow.h` `src/Win32LayeredWindow.cpp` | `WS_EX_LAYERED` 透明置顶窗、约 30 FPS 定时器、拖动/点击/右键、退出、托盘图标与菜单、视线跟随、生活小助手计时（间隔读自设置）、提示音、今日统计与 21:30 今日小结 | `user32` `gdi32` `gdiplus` `shell32` `advapi32` |
| **素材与图标** | `assets/pet.png` `resources/app.ico` `resources/DesktopPet.rc` | 宠物立绘、应用图标（7 种尺寸嵌进 exe） | — |
| **部署与发布** | `scripts/` `.github/workflows/` | 桌面部署、便携 zip 打包、GitHub Actions（构建 + 标签自动发布） | — |
| **文档与预览** | `README.md` `docs/` `tools/` | 说明、演示 GIF/封面/面板展示图、离屏导帧与面板渲染脚本 | Pillow（仅生成文档图） |

**一次点击的完整链路**：`Win32LayeredWindow` 收到 `WM_LBUTTONUP`（位移 ≤ 5px）→ `QuickPanel::showNear()` 读取任务/单词数据、计算位置并绘制圆角面板 → `UpdateLayeredWindow` 推送到独立的 `WS_EX_NOACTIVATE` 分层窗口；面板内点击由 `QuickPanel::handleClick()` 分发到微信启动、任务打勾、提醒开关或单词操作，并通过 `host_->pet_` 让桌宠说气泡、冒爱心。桌宠自身的动画则由 30 FPS 定时器 → `DesktopPet::tick()` 产出 `PetFrame` → 渲染器绘制 → `UpdateLayeredWindow` 提交。

## 🏗️ 架构

```text
                 ┌──────────────────────────────────────────────┐
                 │                 main.cpp                     │
                 │  GdiplusLifetime → 选渲染器 → 事件回调        │
                 └───────────────┬──────────────────────────────┘
                                 │ 组装
          ┌──────────────────────▼──────────────────────┐
          │            Win32LayeredWindow               │  ← 平台层（Win32）
          │  透明置顶窗 · 30FPS 定时器 · 托盘菜单        │
          │  鼠标拖动/点击/右键 · 生活小助手计时          │
          └───────┬────────────────┬──────────────┬─────┘
                  │ tick()/输入     │ drawFrame    │ showNear()/动作回调
          ┌───────▼────────┐ ┌─────▼──────────┐ ┌─▼────────────────────────┐
          │  DesktopPet    │ │  IPetRenderer  │ │  QuickPanel（独立圆角弹窗）│
          │ 纯逻辑状态机    │ │ Image/Vector   │ │ Overview/Tasks/Focus/Word │
          │ 产出 PetFrame  │ │ + PetEffects   │ │ Tools · 任务直达动作      │
          └───────┬────────┘ └────────────────┘ └─┬────────────────────────┘
                  │ PetEvent 回调                  │ 读写 %LOCALAPPDATA%\DesktopPet
          ┌───────▼────────┐                       ▼
          │ 气泡/音效/统计  │            tasks.txt · words_known.txt
          └────────────────┘
```

- **状态机与窗口层解耦**：`DesktopPet` 只产出 `PetFrame` 与 `PetEvent`，可以原样搬到 Qt / macOS / Linux。
- **面板绘制与数据分离**：`QuickPanelUi` 是纯绘制函数，`tools/panel_preview.cpp` 可以脱离窗口直接把五页渲染成 PNG（即上面的展示图）。
- **渲染可替换**：`ImagePetRenderer` 和 `VectorPetRenderer` 都实现 `IPetRenderer`，`main.cpp` 里换一行就能换渲染方式。
- **GDI+ 生命周期**：`WinMain` 第一行的 `GdiplusLifetime` 保证任何 `Bitmap/Graphics` 都在 GDI+ 启动后才创建、关闭后才析构。

## 🎨 换成你自己的外观

`main.cpp` 启动时优先读取 **exe 同目录** 下的 `assets/`，找不到图片才回退到内置矢量小团子：

| 方式 | 文件 | 效果 |
|---|---|---|
| **单图模式（推荐）** | `assets/pet.png`（也支持 `.jpg` / `.jpeg` / `.bmp` / `.gif`） | 一张立绘，叠加呼吸、倾斜、投影、缩小淡出等程序动画；面板头像也会自动同步 |
| **帧序列模式** | `assets/idle_00.png`、`idle_01.png`、… | 按 `frame.idleFrame`（0~23 循环）映射到序列帧逐帧播放 |

`ImagePetRenderer` 已处理好的细节：

- **透明底最理想**；若是白底 / 纯色底且四角同色，会从四边向内 flood fill 抠掉外围背景（带 24 级羽化），白色围裙、头饰、眼高光等内部白色不会被误抠
- 自动裁掉四周透明空白，再等比缩放居中（最大 220×162），并贴上柔和的地面投影
- **热重载**：替换 `assets/pet.png` 后下一帧自动生效，不用重启
- `hitTest()` 按缓存好的 Alpha 掩码判断，透明区域不挡桌面点击

想继续自定义：改 `src/ImagePetRenderer.cpp` 里的 `kMaxDrawW` / `kMaxDrawH` / `kColorKeyTolerance` / `buildTransform()`；换渲染方式则实现 `IPetRenderer` 并在 `main.cpp` 替换一行。

## 🔨 编译

只依赖 **Windows SDK**（`gdiplus.lib`、`user32.lib`、`gdi32.lib`、`shell32.lib`、`advapi32.lib`、`winhttp.lib`），零第三方库。

### MSVC（Visual Studio Developer Command Prompt）

```bat
rc /nologo /I resources /fo build\DesktopPet.res resources\DesktopPet.rc
cl /std:c++17 /EHsc /O2 /utf-8 ^
   /I include ^
   src\main.cpp src\UiScale.cpp src\DesktopPet.cpp src\Win32LayeredWindow.cpp ^
   src\VectorPetRenderer.cpp src\ImagePetRenderer.cpp ^
   src\QuickPanelUi.cpp src\QuickPanel.cpp ^
   src\PetProfile.cpp src\PetSettings.cpp src\InputBox.cpp ^
   src\PluginHost.cpp src\Plugins.cpp ^
   build\DesktopPet.res ^
   /Fe:DesktopPet.exe ^
   /link /SUBSYSTEM:WINDOWS gdiplus.lib user32.lib gdi32.lib shell32.lib advapi32.lib winhttp.lib
```

> `rc` 那步是为了把应用图标嵌进 exe；不跑也能编译，只是 exe 会用默认图标。

### MinGW-w64

```bash
windres -I resources resources/DesktopPet.rc -O coff -o build/DesktopPet.res.o   # 可选：嵌入图标
g++ -std=c++17 -O2 -mwindows -Iinclude \
    src/main.cpp src/UiScale.cpp src/DesktopPet.cpp src/Win32LayeredWindow.cpp \
    src/VectorPetRenderer.cpp src/ImagePetRenderer.cpp \
    src/QuickPanelUi.cpp src/QuickPanel.cpp \
    src/PetProfile.cpp src/PetSettings.cpp src/InputBox.cpp \
    src/PluginHost.cpp src/Plugins.cpp \
    build/DesktopPet.res.o \
    -o DesktopPet.exe -lgdiplus -luser32 -lgdi32 -lshell32 -ladvapi32 -lwinhttp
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
git tag v3.1.0
git push origin v3.1.0
```

**本地手动打包**（可选）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package.ps1 -Version 3.6.0
# 产物：dist/DesktopPet-3.6.0-win-x64.zip
```

- `.gitignore` 已忽略 `build/`、`dist/`、`DesktopPet.exe`，二进制通过 **Releases** 分发
- 每次 push / PR 都会触发 `.github/workflows/build.yml`，用 MSVC + CMake 验证能否编译
- **素材说明**：角色立绘 `assets/pet.png` 由项目作者提供，仅供本项目展示，发布或再分发前请确认素材授权

## 🔭 同类项目参考

做这个项目前参考了 GitHub 上一些同类型作品，感谢这些开源项目提供思路：

| 项目 | 技术栈 | 我们借鉴了什么 |
|---|---|---|
| [LorisYounger/VPet-Simulator](https://github.com/LorisYounger/VPet-Simulator) | C# / WPF | 开源桌宠的完成度标杆：动画状态机与可扩展的内容组织方式 |
| [MURAD135/TinyPaws](https://github.com/MURAD135/TinyPaws) | C++20 / Win32 / GDI+ | 最接近本项目的形态：透明 Win32 小窗、原生轻量、托盘设置 |
| [ayangweb/BongoCat](https://github.com/ayangweb/BongoCat) | Tauri / Rust / Live2D | 强调陪伴感与低打扰的交互设计；提醒我们「不要为了动而动」 |
| [ddldydd/kun-desktop-pet](https://github.com/ddldydd/kun-desktop-pet) | PowerShell / WPF | 把桌宠做成**操作入口**（桌宠内嵌按钮/审批），启发了快捷面板的交互方向 |
| [pixelomer/Shijima-Qt](https://github.com/pixelomer/Shijima-Qt) | C++ / Qt6 | Shimeji 桌宠引擎：逐帧序列驱动动作状态机，`PetFrame::idleFrame` 即为此预留 |
| [StaryMoon/awesome-desktop-pets](https://github.com/StaryMoon/awesome-desktop-pets) | 资源索引 | 其中 DailyDesk、Ripple-Next 等「桌宠 + 效率小组件」方向给了我们「个人小助手」的产品灵感；也提醒了「待机动画比功能数量更重要」 |

本项目为独立实现，未复制上述项目的源码或美术资源；仅借鉴了产品思路。

## 🧋 生活小助手

不用装任何额外软件，桌宠顺便帮你记着几件小事。所有提醒都只通过**气泡台词 + 冒爱心动作**出现，不弹任何通知窗口：

| 功能 | 默认 | 说明 |
|---|---|---|
| 时段问候 | 启动时说一句 | 早安 / 上午好 / 记得吃午饭 / 下午茶时间 / 晚上好 / 夜深了早点休息 |
| 喝水提醒 | 开启，每 45 分钟（面板可改 5–240） | 「主人，该喝口水啦～」+ 开心地冒爱心 |
| 久坐提醒 | 开启，每 60 分钟（面板可改 5–240） | 提醒你起身活动、看看远处 |
| 专注计时 | 按需开启，默认 25 分钟（可选 15/25/45/60 或自定义 1–180） | 开始后安静陪你专注，结束时提醒休息，可随时停止；托盘菜单里的名称会同步显示当前时长 |
| 临时提醒 | 按需 | 面板里点 5 / 15 / 30 / 60 分钟，到点气泡提醒 |
| 待办到点提醒 | 按任务设置 | 任务行尾加 `|at=18:30`，每天到点气泡提醒一次（见上文任务标签表） |
| 今日小结 | 每天 21:30 后第一次 | 气泡播报：待办完成 x/y、专注几轮共几分钟、喝水提醒几次；当天什么都没做时改为一句鼓励 |
| 提醒提示音 | 关闭 | 面板「专注提醒」页的开关；打开后喝水 / 久坐 / 专注结束 / 临时提醒 / 任务提醒 / 今日小结到点会响一声轻提示音（`MessageBeep`） |

- 入口：**点击桌宠 → 效率面板 → 专注提醒**，或 **托盘图标右键 → 生活小助手**（菜单文字会显示当前间隔与专注时长）
- 自定义间隔与时长：直接在面板里点着改，会自动存进 `%LOCALAPPDATA%\DesktopPet\settings.txt`（`focus_min=` `water_min=` `sit_min=` `chime=1/0`）；也可以手动改这个文件后重启生效
- 自定义提醒台词：改 `include/PetPhrases.h` 的 `pickWaterPhrase` / `pickSitPhrase` / `greetingForHour`
- 即使选择「暂停动画」，计时和提醒依然有效（此时只冒气泡、不做动作，气泡也会正常淡出）

## 💬 气泡台词与 Live2D 动态立绘

**换台词**：打开 `include/PetPhrases.h`，改 `kLines` 数组即可；想调每句显示时长，改 `main.cpp` 里 `say(..., 毫秒)` 的第二个参数。台词用 GDI+ 以系统「微软雅黑 UI」字体画在白色圆角气泡里，气泡尾巴自动指向宠物头顶。

**Live2D 风格动态立绘**：官方 Live2D Cubism SDK 是闭源且需要授权的，不适合这个零依赖项目，所以这里用「单图程序化绑定」实现类似效果：

- 窗口层每约 33ms 读取一次鼠标位置，经 `DesktopPet::setLook()` 平滑成 `PetFrame::lookX/lookY`（-1..1）
- 渲染器据此让立绘轻微平移（±6.5px）、倾斜（±4.5°），眨眼时叠一点下压「点头」
- 配合呼吸起伏、待机轻摆、地面投影与星光，单张静态立绘也会显得很灵动
- 桌宠的开心动作（爱心）只用于庆祝：完成一项任务、记住一个单词、提醒到点等

如果以后想接入真正的 Live2D 模型（`.moc3` + 网格变形 + 物理），只需写一个实现 `IPetRenderer` 的 `Live2DRenderer`（在 `drawFrame` 里用 Cubism SDK 渲染透明帧），再在 `main.cpp` 把渲染器换掉即可，状态机、面板、托盘与窗口层都不用动。

## 🌍 常见平台渲染方案差异

| 平台 / 方案 | 透明无边框 + 置顶 | 动画与绘制 | 差异与坑点 |
|---|---|---|---|
| **Windows 原生（本项目）** | `WS_EX_LAYERED` + `WS_EX_TOPMOST` + `WS_EX_NOACTIVATE`，`UpdateLayeredWindow` + `AC_SRC_ALPHA` | `SetTimer` + GDI+ 32bpp PARGB 离屏画布 | 必须用预乘 Alpha 位图；透明矩形区域仍会收到（但不处理）鼠标消息，不会自动穿透到下层窗口 |
| **Qt 6** | `WA_TranslucentBackground`、`FramelessWindowHint`、`WindowStaysOnTopHint`、`WindowDoesNotAcceptFocus` | `QTimer` + `QPainter` + `QPixmap` | 一套代码跨三端；拖动需自己记录 `globalPosition()` 差值并 `move()`；高 DPI 由 Qt 处理 |
| **macOS / AppKit** | `.borderless`、`isOpaque = false`、`backgroundColor = .clear`、`level = .floating` | `Timer` / `CADisplayLink` + Core Graphics 或 `CALayer` | 沙盒与辅助功能权限可能影响层级；需要 `NSTrackingArea` 才能跟踪鼠标 |
| **Linux X11** | 32 位 ARGB visual + `override-redirect` + `_NET_WM_STATE_ABOVE` | XRender / Cairo / OpenGL，`poll` + `timerfd` | 不同窗口管理器对置顶和 dock 窗口的尊重程度不一 |
| **Linux Wayland** | **没有通用接口**允许普通应用自行置顶并放到任意屏幕坐标 | 同 X11，但合成器决定一切 | 需要合成器私有协议（如 `wlr-layer-shell`）或退回 XWayland；无法只靠应用自身保证 |

## ⚠️ 已知限制

- **任务清单**：任务条数不限（面板内滚轮翻看，右侧有滚动条）；`|daily` / `|at=HH:MM` 按**本地时间**判断，`|at` 只在程序运行期间生效，同一条任务每天提醒一次；任务文字里如果出现 `|` 且后面不是可识别的标签，会被原样当成文字保留
- **快捷工具**：调用系统自带程序（`notepad.exe`、`calc.exe`、`explorer.exe`、`cmd.exe`、`taskmgr.exe`、`mspaint.exe`、`ms-settings:`）与默认浏览器，若系统被精简或改名可能启动失败（会用气泡提示）；自定义入口保存的是**程序 / 文件夹 / 网址原文**，网址以 `http://` `https://` 开头，支持 `%USERPROFILE%` 这类环境变量
- **微信聊天**：只负责启动微信客户端，不会自动打开某个聊天窗口；若你的微信装在非常规路径且未写注册表，可能探测不到（会气泡提示）
- **数据位置**：任务、已记单词、设置与自定义入口保存在 `%LOCALAPPDATA%\DesktopPet\`（`tasks.txt` / `words_known.txt` / `settings.txt` / `shortcuts.txt` / `daily_day.txt` / `panel_pos.txt` …），卸载时可一并删除
- 输入框窗口（新建 / 编辑任务等）是独立的置顶小窗，会短暂抢走键盘焦点，确定 / 取消 / 回车 / Esc 后焦点还给原窗口；暂不支持 Tab 在控件间切换
- 透明矩形区域虽不响应宠物拖动（按 Alpha 判定），但窗口仍会接收鼠标消息，不能自动穿透到底层桌面图标；若要穿透，可在鼠标离开身体时临时加上 `WS_EX_TRANSPARENT`
- 初始位置与缩放按主显示器计算：已适配系统 DPI（按主屏 DPI 原生像素渲染，桌宠画布设计尺寸 340×320、面板设计宽度 560），但未做跨显示器的 per-monitor 动态切换（拖到不同 DPI 的屏幕不会重新按新 DPI 渲染；输入框会按所在显示器 DPI 缩放）
- 计划中但尚未做：开机自启 / 单实例 / 记住桌宠位置等「常驻软件」功能（暂按需求不做）、剪贴板历史与全局热键记事等第二批工具
- 背景抠除按「四角同色」判断，复杂的透明渐变背景或照片类图片建议自己先抠好透明 PNG
- Live2D 风格效果是对单张图的整体变换（平移/倾斜/缩放/点头），不是 Live2D 的网格变形与物理摇摆；需要真 Live2D 请按上文说明通过 `IPetRenderer` 接入 Cubism SDK
- 托盘图标可能被 Windows 收进右下角的「显示隐藏的图标」折叠区，拖出来即可常驻显示

## 🧩 插件与开关（v3.3 精简版）

v3.3 把面板收敛为 **5 页**（概览 / 今日任务 / 专注提醒 / 每日一词 / 快捷工具），插件从 7 个砍到 **3 个真正有用的开关**：点侧栏左下角的小齿轮展开「插件开关」小弹层，点开关立即生效，状态持久化在 `%LOCALAPPDATA%\DesktopPet\plugins_state.txt`。

### 3 个可开关插件

| 插件 | 功能 | 默认 |
|---|---|---|
| 键盘反应 | 打字时桌宠跟着敲键盘，偶尔点评手速（低级键盘钩子） | 关 |
| 剪贴板翻译 | 复制英文自动翻译成气泡（MyMemory 免费接口，无需 API Key） | 关 |
| 系统监控 | 侧栏底部实时显示 CPU / 内存 | 开 |

**固化内容（无需开关，始终在线）**：概览页的节日倒计时横幅、专注页的每日习惯打卡（喝水/达标 → 连续天数）。

### 第三方 DLL 插件

程序启动时自动扫描 `plugins/` 目录下的 `*.dll`。写一个自己的插件只需三步：

1. 包含 `include/plugin_sdk.h`，实现 `petplugin_def()` 导出函数，填好 `PetPluginDefV1`（id/name/desc 与 on_enable / on_tick / on_disable 回调）
2. 编译成 DLL 丢进 `plugins/` 文件夹（与安装目录同级或程序目录）
3. 重启程序，在齿轮弹层里开启

完整示例见 `plugins/ExamplePlugin.cpp`（每 90 秒冒泡讲一条冷知识的「冷知识广播」插件）。SDK 走 C ABI + 版本号，主程序升级不破坏旧插件。


## 🆕 v3.6 实用增强 · 面板里就能改一切

| 功能 | 说明 |
|------|------|
| 任务 2.0 · 每日重置 | 行尾加 `|daily`（或 `|每日` `|每天`），每天第一次打开自动取消完成勾选，喝水 / 专注这类习惯任务不用天天手点 |
| 任务 2.0 · 到点提醒 | 行尾加 `|at=18:30`，每天到这个时间若还没完成，桌宠冒气泡「任务提醒：…」（可同时响提示音），一天只提醒一次 |
| 任务 2.0 · 面板内管理 | 底部「新建任务」弹出输入框；点任务文字编辑（原样带出标签，清空后确定 = 删除）；任务条数不限，滚轮翻看 + 右侧细滚动条；旧的 `tasks.txt` 直接兼容 |
| 专注时长可配 | 专注页可选 15 / 25 / 45 / 60 分钟或自定义 1–180 分钟；专注进行中改时长会提示「下一轮用 N 分钟」 |
| 喝水 / 久坐间隔可配 | 点「每 N 分钟」弹出输入框改成 5–240 分钟，立即按新间隔重新计时并写盘 |
| 提醒提示音 | 新增开关（默认关），打开后喝水 / 久坐 / 专注结束 / 临时提醒 / 任务提醒 / 今日小结到点响一声 `MessageBeep` 轻提示音，开启时会试听一声 |
| 今日小结 | 每天 21:30 后第一次冒泡播报今天待办完成数、专注轮数与分钟数、喝水提醒次数 |
| 自定义快捷入口 | 快捷工具页末尾「添加入口」：名字 + 目标（程序 / 文件夹 / 网址）两步输入，最多 12 个；入口右上角 × 移除，保存于 `shortcuts.txt` |
| 输入框 | 新建 / 编辑任务、自定义时长、添加入口共用统一输入框：置顶显示（不会被面板挡住）、按 DPI 缩放、回车确定 / Esc 取消、内容过长自动限长 |

设置与数据文件（`%LOCALAPPDATA%\DesktopPet\`）：

| 文件 | 内容 |
|------|------|
| `settings.txt` | `focus_min=25` `water_min=45` `sit_min=60` `chime=0`（面板改动后自动保存，也可手改后重启） |
| `shortcuts.txt` | 每行一个自定义入口：`名称<Tab>目标` |
| `daily_day.txt` | 记录每日任务上次重置的日期（`YYYYMMDD`），删掉它相当于第二天再打开一次，每日任务全部重置 |
| `tasks.txt` | 每行 `[x] 任务内容 |动作 |daily |at=HH:MM`（`[x]` 表示已完成；标签都可省略、顺序不限） |

> 本版按需求**没有**加入开机自启、单实例互斥、记住桌宠位置等常驻驻留类功能；多显示器跨屏 DPI 动态切换仍待后续版本。

## 🌸 v3.5 情感版 · 让她更像「住在桌面上」的小家伙

| 功能 | 说明 |
|------|------|
| 摸头杀 | 按住头顶左右轻移 → 闭眼蹭蹭 + 呼噜呼噜 + 好感 +1（纵向大位移仍可拎起，单击头顶照常开面板） |
| 作息 | 深夜眼皮耷拉、冒 Zzz、动作放缓；清晨伸懒腰问早 |
| 相伴天数 | 侧栏「♥ 相伴 N 天」；7/30/100/365 天有特别问候（first_met.txt） |
| 记得你 | 托盘「关于我」：设置称呼（台词自动替换「主人」）与生日（当天生日帽 + 小蛋糕彩蛋） |
| 天气感知 | 免 Key 拉取 wttr.in（每 2 小时）：下雨提醒带伞、下雪开心庆祝、极温关怀（失败静默） |
| 节日装扮 | 圣诞帽（12/22~26）、冬日围巾（12~2 月）、兔耳（4/1）、生日帽（矢量形象；PNG 立绘不叠加） |
| 待机小动作 | 安静 18~45 秒随机伸懒腰 / 打盹点头 / 仰望 / 小跳 / 摇摆 |

### 自定义表情包（两种玩法）

1. **PNG 立绘模式**（assets/ 有图时）：把同一角色的表情立绘放进 `assets/faces/`，
   命名为 `sleepy.png`（犯困）/ `happy.png` / `angry.png` / `eat.png` / `shy.png`（摸头害羞）。
   对应情绪出现时整张替换立绘；没放的回退原立绘。
2. **矢量团子模式**（无立绘）：同目录同名表情贴在脸上（圆形裁剪）；没有图则用内置矢量表情
   （笑眼 / 生气眉 / 打哈欠 / O 嘴 / 波浪嘴）。

### 数据文件（%LOCALAPPDATA%\DesktopPet\）

`first_met.txt` 相遇日期 · `profile.txt` 称呼/生日/好感 · `settings.txt` / `shortcuts.txt` / `daily_day.txt` 见上文 v3.6 一节 · 其余同 v3.3。
「关于我 → 忘记我」输入「确定」可清空全部记忆。

## 📄 许可证

代码以 [MIT License](LICENSE) 开源。角色立绘 `assets/pet.png` 由项目作者提供，发布时请确认素材授权。

如果这只小家伙让你的桌面既可爱又好用了一点，欢迎点个 Star ⭐
