# Dynasty Patches

Dynasty Patches 是一组面向汉堂经典游戏的补丁工具。当前包含《天地劫序传 幽城幻剑录》(Castle: The Forbidden Divines) 的 `CastlePatches`，以及《天地劫 神魔至尊传》的 `SwordmanPatches`。两个工具都只修改新建游戏进程的内存，不会修改原始游戏文件。

## 项目结构

- `src/CastlePatches/`：Castle 补丁工具及其运行时模块。
- `src/SwordmanPatches/`：Swordman 补丁工具及其运行时模块；当前只支持 `Sm_win2.exe` 的已校验版本。
- `analysis/`：逆向分析过程中整理的函数、调用关系和验证记录。
- `tools/`：IDA Pro 9.5 / idalib 辅助脚本。
- `ANALYSIS.md`：Castle 补丁位点和功能对应关系。

后续其他汉堂游戏的工具可继续放在 `src/` 下，与 `CastlePatches` 并列维护。

## 编译环境

- Windows
- CMake 3.20 或更高版本
- Visual Studio 生成器
- 支持 C11 的编译器

## 编译

在项目根目录执行：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32
cmake --build build --config Release
```

输出文件位于 `build/bin/Release/`（或对应配置目录）：

- `CastlePatches.exe`：Castle 补丁启动器。
- `CastleRuntime.dll` 是游戏进程内的 32 位运行时模块。窗口、窗口化全屏、独占全屏缩放、宽屏地图、GLSL 着色器、结算倍率和动态遇敌率都需要它。

- `SwordmanPatches.exe`：Swordman 补丁启动器。
- `SwordmanRuntime.dll`：目标游戏进程内的 32 位运行时模块。

所有 x86 汇编（runtime hook 和启动器内嵌的加载 stub）统一使用 [NASM](https://www.nasm.us/) 编译，可通过 `winget install nasm` 或 `scoop install nasm` 安装。仅支持 Visual Studio（MSVC）工具链；GNU/MinGW 构建不受支持（UCRT64 等 64 位工具链无法编译 32 位 runtime，MSYS2 的 32 位环境正在淘汰）。

也可以构建 64 位启动器：

```powershell
cmake -S . -B build-x64 -G "Visual Studio 18 2026" -A x64
cmake --build build-x64 --config Release
```

目标游戏为 32 位程序，因此 64 位启动器仍会同时生成兼容的 `CastleRuntime.dll`。

## 发布

CastlePatches 的版本由 `cmake/CastlePatchesVersion.cmake` 统一管理，并写入启动器和运行时 DLL 的 Windows 版本资源。变更记录位于 `src/CastlePatches/CHANGELOG.md`。

推送格式为 `castle-v<版本号>` 的标签会触发 CastlePatches 的发布工作流。工作流仅构建 Win32 版本，并将 `CastlePatches.exe`、`CastleRuntime.dll`、`README.md`、`LICENSE` 和该工具的 `CHANGELOG.md` 打包为 ZIP 附件。

SwordmanPatches 的版本由 `cmake/SwordmanPatchesVersion.cmake` 管理，变更记录位于 `src/SwordmanPatches/CHANGELOG.md`。推送 `swordman-v<版本号>` 标签会触发发布工作流。工作流校验标签版本，从变更日志提取发行说明，并生成 `SwordmanPatches-<版本号>-win32.zip`，其中包含 `SwordmanPatches.exe`、`SwordmanRuntime.dll`、`README.md`、`LICENSE` 和 `CHANGELOG.md`。

## 使用说明

两个启动器都可在左侧切换设置分类。「仅保存」将各页选项写入启动器同目录的 INI 文件。「恢复默认」会重置各页选项，点击「仅保存」或「启动游戏」后才写入文件。

窗口底部的「游戏路径」显示将要启动的程序。路径过长时，将鼠标悬停在这一行即可查看完整路径。点击「选择游戏」或「重新选择」可更换程序。选定后立即保存到启动器 INI 文件的 `[Game]` 节，取消选择或恢复默认都不会改动路径。

启动器优先使用已保存的有效路径，其次自动查找游戏程序。两者都不可用时，点击「启动游戏」会打开文件选择窗口。

在「画面设置」的「GLSL 着色器」中选择一个 `.glsl` 文件。Castle 的三种显示模式共用同一着色器，均支持宽屏地图。Swordman 在游戏自身的窗口模式下可使用着色器，适用于固定大小和可调整大小的窗口。点击「清除」可恢复原有缩放。更改在下次启动游戏时生效。

着色器采用 [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) 兼容格式，文件需包含由 `VERTEX` 和 `FRAGMENT` 区分的两段代码。使用 FSR 或 xBRZ 等双通道着色器时，保留同目录下的配套 `.glsl.pass1` 文件，在启动器中选择主 `.glsl` 文件。文件名以 `bilinear.glsl` 结尾时使用双线性纹理过滤。

着色器读取缩放前的游戏画面，按实际显示区域的尺寸输出。Castle 全屏时，画面外的黑边不参与着色。Swordman 的 Bink 影片沿用原有绘制路径。驱动或着色器加载失败时，游戏继续使用原有缩放，错误记录在启动器同目录的 `CastlePatches.shader.log` 或 `SwordmanPatches.shader.log`。

将 `CastlePatches.exe` 与 `CastleRuntime.dll` 放在同一目录，启动后选择需要的补丁并点击启动按钮。自动查找时，程序依次检查当前目录下的 `RPG.exe`、`exe/RPG.exe` 和 `Castle/exe/RPG.exe`。

Castle 的「基础补丁」依次列出「免 CD」「随时存档」「修复原版游戏 Bug」和战斗行动速度选项。点击「修复清单」可查看 13 项修复，按 Esc 或点击「关闭」返回。查看清单不会更改开关。

「修复原版游戏 Bug」默认关闭。在 `CastlePatches.ini` 的 `[Patches]` 节设置 `OriginalFixes=1` 可开启全部 13 项。原有的战后绝学和抗性修复已并入此项，旧键 `MingyuFix` 和 `ResistanceFix` 不再生效。

开启后，战后清除临时绝学时不再漏掉「冥杀狱阵」，退出菜单时六项抗性不再写错位置。在地图上成功施放「移形化法」后，游戏按咒法表扣除法力。客栈读档保留存档中的气血和法力，商店在确认购买时复核金额和数量。读档时完整恢复千年前冰璃的角色记录，「诸态」显示冰璃的姓名和头像。

战斗中使用道具时，游戏仍会把所选道具移到首格。补丁按确认时的道具编号和背包分类扣除一份，避免误扣原来排在前一格的物品，或重复扣除其他分类中的同名道具。选择一页的首格时，也不会误扣上一页末格的物品。

长枪普通攻击后排时，先计算前排掩护减伤，再按目标剩余气血限制伤害。敌方释放范围绝学或咒法时，按原主目标重新确定攻击范围内的存活队员。聚气期间复活且仍在范围内的队员也会参与命中判定。

各类限时状态生效或失效时，已打开的「诸态」会刷新对应图标。角色行动后进入待命，状态到期时也会刷新对应的战场特效。状态持续时间和实际效果沿用原版规则。各项修复的验证范围见[原版游戏 Bug 分析](analysis/castle_original_fixes.md)。

「雷引之术」命中但未破防时显示「0」，真正被闪避时仍显示「避」。命中率、伤害和附加状态沿用原版规则。

在多层地图上反复打开菜单后存档，地图名称不再被「新圖」加数字的占位名覆盖。新存档会在地图数据的空白区记录楼层，读档时需开启同一选项才能恢复楼层。旧存档没有楼层记录，仍按原版规则进入地图。

「基础补丁」中的「战斗行动速度按当前迅捷计算（降低难度）」独立控制我方行动速度。开启后，游戏按我方角色入战时的迅捷计算行动速度，敌方速度不变。若想保留原版战斗难度，可只开启「修复原版游戏 Bug」。

此开关对应 `CastlePatches.ini` 的 `[Patches]` 节，默认关闭。旧配置缺少 `BattleSpeedFix` 时也按关闭处理。若要沿用此前开启原版 Bug 修复时的行动速度，请勾选此项或设置 `BattleSpeedFix=1`。

将 `SwordmanPatches.exe` 与 `SwordmanRuntime.dll` 放在同一目录，选择 SHA-256 为 `2ad46144eaca95b92a7d28ad946687df09fb0c3155cf3ccafa8381fba53afbb2` 的 `Sm_win2.exe` 后点击启动。启动器会先校验完整文件，再创建挂起进程并注入运行时；不匹配的 `Swordman.exe`、`Sm_win1.exe` 和其他修改版会被拒绝。

「初始窗口分辨率」提供 `1x（640 × 400）`、`1.5x（960 × 600）`、`2x（1280 × 800）`、`2.5x（1600 × 1000）` 和 `3x（1920 × 1200）`，默认 `1x`。尺寸指客户区，仅在窗口创建时应用，画面由游戏自带功能缩放。该选项独立于「窗口模式」，保存在 `SwordmanPatches.ini` 的 `[Display] Scale2` 中，值 `2` 至 `6` 对应五档倍率；缺失或无效值按 `1x` 处理。

Swordman 选项还包括「移动后可施法」和「恢复召唤兽复制物品特性」。前者放宽移动后的施法条件，后者保留召唤兽复制物品时的源物品记录；两个选项默认关闭。

「随时中途存档」默认关闭。启用后，在我方回合中，角色行动后仍可通过原有系统菜单保存 `GAMEDATA.GCF`；读取中途存档时保留角色的行动状态和移动力，后续正常回合仍恢复行动力。读取这类存档时也需启用该选项。位点和验证说明见 [Swordman 中途存档分析](src/SwordmanPatches/SAVE_ANALYSIS.md)。

### 崩溃转储

运行时捕获未处理异常时，会尝试在游戏程序所在目录生成 `CastleRuntime-crash-<进程号>.dmp` 或 `SwordmanRuntime-crash-<进程号>.dmp`。两款游戏均使用 `MiniDumpNormal`，保留异常、线程调用栈和模块信息，不再写入完整进程内存。

### Castle 画面设置

在「画面设置」中点击「显示模式」，选择「独占全屏」「窗口」或「窗口化全屏」。三种模式都可以开关「宽屏地图」。

**窗口化全屏**使用无边框窗口覆盖整个屏幕，保持桌面分辨率不变。「分辨率倍率」显示「跟随屏幕」，无法调整。普通画面按 `4:3`、宽屏地图按 `16:9` 等比放大或缩小，居中显示，左右或上下留黑边。过场影片保持 `4:3`。

**窗口和独占全屏**共用以下六档倍率。从窗口化全屏切回这两种模式时，会恢复上次选择的倍率。窗口尺寸指客户区大小，不含标题栏和边框。

| 分辨率倍率 | 普通画面 | 宽屏地图 |
| --- | --- | --- |
| 1× | 640 × 480 | 864 × 480 |
| 1.5× | 960 × 720 | 1280 × 720 |
| 2× | 1280 × 960 | 1712 × 960 |
| 2.25× | 1440 × 1080 | 1920 × 1080 |
| 2.5× | 1600 × 1200 | 2144 × 1200 |
| 3× | 1920 × 1440 | 2560 × 1440 |

独占全屏优先切换到所选分辨率。若显示器不支持，游戏使用桌面分辨率，按窗口化全屏的规则等比居中显示。普通 1× 独占全屏未选择着色器时，沿用游戏原有的 `640 × 480` 显示方式。

「锁定鼠标在窗口内」适用于窗口和窗口化全屏。开启后，鼠标只能在游戏画面内移动。

独占全屏和窗口化全屏下，在黑边或宽屏两侧的填充区域单击左键，也能翻过战利品结算和升级页面。其他界面仍不响应这些区域的点击。

窗口化全屏，以及使用倍率缩放、宽屏地图或 GLSL 的独占全屏，都需在启动器中切换显示模式，游戏内的 `Alt+Enter` 不生效。

要开启独占全屏垂直同步，在 `CastlePatches.ini` 的 `[Display]` 下设置 `FullscreenVSync=1`。普通 1× 独占全屏也支持此设置。使用 OpenGL 子窗口直接显示 GLSL 画面时，垂直同步需要显卡驱动支持 `WGL_EXT_swap_control`。

Windows 7 下，窗口化全屏以及使用缩放、宽屏地图或 GLSL 的独占全屏默认启用 GDI 兼容绘制。未加载着色器时，补丁用最近邻算法缩放画面。启用 GLSL 后，补丁会读回着色器处理后的画面，再绘制到游戏窗口或独占全屏的后备缓冲区。高分辨率下读回画面可能降低帧率。

若独占全屏有声无画面或窗口化全屏截图全黑，可在 `CastlePatches.ini` 的 `[Display]` 下设置 `GdiScaling=1` 强制启用兼容绘制，设置 `GdiScaling=0` 可改回原来的显示方式。删除该项即可恢复自动选择。

排查时可在 `[Display]` 下设置 `DisplayLog=1` 并重新启动游戏。启动器同目录的 `CastlePatches.display.log` 会记录绘制方式、画面尺寸和返回码。兼容绘制完成 60 帧后还会记录各阶段的平均耗时（毫秒），不计过场影片。若着色器未生效，另查 `CastlePatches.shader.log`。

排查全屏闪屏时，请记下闪屏发生的时间。窗口化全屏和由补丁接管显示的独占全屏会在上述日志中记录应用激活状态、显示模式变化和已拦截的背景擦除请求。时间为本机时间，背景擦除请求每秒最多记录一次。

开启「宽屏地图」后，地图显示完整横向视野。菜单、战斗和结算按 `4:3` 等比缩放并居中显示。以 `2.25×` 为例，中央画面为 `1440 × 1080`，左右各占 `240` 像素。两侧显示进入界面前的地图，并叠加灰度和 50% 暗化效果。地图缓存尚不可用或绘图表面不可写时，两侧使用黑边。

地图进入菜单或商店时，画面逐渐过渡为灰度暗化地图；关闭菜单时保留界面元素向两侧展开的动画及菜单背景，动画结束后从灰度地图直接恢复彩色。战斗使用游戏原有过渡特效；地图之间切换、读档和视频继续使用原有切换效果。没有原生淡入淡出的菜单路径使用 200 毫秒渐变。

### Castle 动态遇敌率

启动器只修改新建游戏进程的内存，不会写回磁盘上的原始 `RPG.exe`。启用「动态调整遇敌率」后，可在游戏中使用以下组合键调整随机遇敌：

- `Ctrl+F10`：恢复 `100%`。
- `Ctrl+F11`：降低一档。
- `Ctrl+F12`：提高一档。

遇敌率档位为 `0%`、`50%`、`75%`、`100%`、`150%`、`200%` 和 `300%`。`0%` 只关闭随机遇敌，不影响剧情战和固定战。窗口模式下会短暂显示当前档位，独占全屏和窗口化全屏下播放提示音。调整只对当前游戏进程有效。

全屏模式下的热键接收取决于游戏窗口是否转发键盘消息；该行为需要在目标游戏版本上实机确认。

## 许可

本项目采用 MIT License，详见 `LICENSE`。

## 第三方组件

- [MinHook](https://github.com/TsudaKageyu/minhook)：v1.3.4，通过其原生 CMake target 和 `MH_CreateHook`、`MH_CreateHookApi` 及 trampoline 提供运行时函数和 API hook。MinHook 采用 BSD 2-Clause License。
- [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake)：v0.40.2，用于获取和配置第三方依赖。CPM.cmake 采用 MIT License。
