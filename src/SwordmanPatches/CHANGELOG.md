# SwordmanPatches 变更日志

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

[0.2.0]: https://github.com/soarqin/DynastyPatches/compare/swordman-v0.1.0...swordman-v0.2.0
[0.1.0]: https://github.com/soarqin/DynastyPatches/releases/tag/swordman-v0.1.0
