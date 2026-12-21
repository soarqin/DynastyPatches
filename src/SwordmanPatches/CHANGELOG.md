# SwordmanPatches 变更日志

## [未发布]

### 新增

- 启动器底部显示游戏路径，点击可重选 `Sm_win2.exe`。选定后立即保存，取消时保留原路径。

### 修复

- 崩溃转储恢复为 `MiniDumpNormal`，不再写入完整进程内存。

## [0.2.1] - 2026-12-08

### 新增

- 固定大小和可调整大小的游戏窗口均支持 FSR、xBRZ 等与 cnc-ddraw 兼容的双通道 GLSL 着色器。在启动器中选择主 `.glsl` 文件，并将配套的 `.glsl.pass1` 文件放在同一目录。

### 修复

- 改善 GLSL 着色器与部分 OpenGL 驱动的兼容性。
- 文件名以 `bilinear.glsl` 结尾的着色器使用双线性纹理过滤。

## [0.2.0] - 2026-12-06

### 新增

- 固定大小和可调整大小的游戏窗口均支持与 cnc-ddraw 兼容的单通道 GLSL 着色器，可在「画面设置」中选择 `.glsl` 文件。着色器加载失败时恢复原有缩放。Bink 影片沿用原有绘制方式。

### 修复

- 修复运行时加载失败时启动器可能误报成功的问题。
- 修复通过文件选择对话框选择游戏时，启动器的工作目录可能被改变的问题。

## [0.1.0]

### 新增

- 提供《天地劫：神魔至尊传》补丁启动器和配套的 32 位运行时模块，支持已校验的 `Sm_win2.exe` 版本。
- 支持窗口模式、初始窗口分辨率设置、移动后可施法、恢复召唤兽复制物品特性和随时中途存档。

[0.2.1]: https://github.com/soarqin/DynastyPatches/compare/swordman-v0.2.0...swordman-v0.2.1
[0.2.0]: https://github.com/soarqin/DynastyPatches/compare/swordman-v0.1.0...swordman-v0.2.0
[0.1.0]: https://github.com/soarqin/DynastyPatches/releases/tag/swordman-v0.1.0
