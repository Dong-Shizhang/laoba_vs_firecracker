# 老八决战裤衩（laoba_vs_firecracker）Windows 修复版

原版：[nafangmianbuxing/laoba_vs_firecracker](https://github.com/nafangmianbuxing/laoba_vs_firecracker)（C++ / SFML + Box2D 的沙雕小游戏，Linux 版）

这个仓库是它的 **Windows 可编译、可玩版本**：修掉了原版在 Windows 上的问题，加了比分和键位设置，并附带安装包脚本。

![游戏截图](docs/screenshot-play.png)

## 这个版本做了什么

| # | 问题 / 需求 | 处理结果 |
| --- | --- | --- |
| 1 | 双击后弹出一个**黑色控制台窗口** | 改为 Windows GUI 子系统编译（`-mwindows`），控制台窗口消失；素材/字体加载失败改用系统对话框提示 |
| 2 | **没有比分** | 顶部 HUD 显示 `老8 x : y 裤衩`，先到 **7 分**获胜，有结算界面，`回车` 开新一局 |
| 3 | **没有设置，不能改键位** | `ESC` 打开设置面板，鼠标点键位行 + 按新键即可重绑双方 6 个键，支持恢复默认 / 清零比分 / 返回游戏，自动存 `settings.cfg` |

另外修掉的原版问题：

- 原版 `#include <unistd.h>` + `sleep(20)` 只能在 Linux/macOS 编译 → 改用 SFML 计时器；
- 原版命中后把 `boom_flag` 置真再 `sleep(20)`，而该标志永不复位，**第一次命中后窗口永久卡死**（每帧睡 20 秒）→ 现在爆炸/糊脸特效 1.5 秒后投掷物回出生点，游戏可以一直玩；
- 素材由「相对当前工作目录」改为「相对 exe 目录」加载，快捷方式在任意工作目录都能启动；
- 补充程序图标与版本信息（右键属性可见「老八决战裤衩 2.0」）。

玩法数值与素材完全保持原样：重力、弹性 0.95、移动速度 5 / 跳跃 10、判定框 ±75px。

## 玩法与操作

| 角色 | 左移 | 右移 | 跳跃 |
| --- | --- | --- | --- |
| 老8（左） | `←` | `→` | `↑` |
| 裤衩（右） | `A` | `D` | `W` |

- 鞭炮砸到裤衩 → 老8 得分；汉堡砸到老8 → 裤衩得分
- 先到 7 分获胜，`回车` 开新一局
- `ESC` 打开设置：

![设置界面](docs/screenshot-settings.png)

改过的键位写进 exe 同目录的 `settings.cfg`，下次启动自动读取。

## 目录

```
laoba_vs_firecracker/
├── laoba.exe             # 编译产物，不随仓库提供（见下方「构建」）
├── openal32.dll          # 音频后端，必须和 exe 同目录
├── pic/                  # 贴图素材（原仓库原样）
├── sound/                # 音效（原仓库原样）
├── font/game.ttf         # 界面字体（Noto Sans SC 子集，SIL Open Font License 1.1）
├── src/
│   ├── main.cpp          # 本仓库源码（Windows 适配 + 比分 + 设置）
│   ├── main_original.cpp # 原仓库源码，仅作对照
│   ├── setjmp_shim.c     # 给预编译 freetype 补 _setjmp 符号
│   ├── app.rc / app.ico  # 图标与版本信息
├── build.ps1             # 编译脚本
├── installer.iss         # Inno Setup 安装包脚本
└── docs/                 # 截图
```

## 构建

环境：MinGW-w64 GCC 13.2.0（UCRT）、SFML 2.6.1 静态库、Box2D 2.4.1、Inno Setup 7。

```powershell
# 1. 改 build.ps1 里的四个路径变量（gpp / SF / B2 / B2L）
# 2. 编译
.\build.ps1
# 3. 打安装包（需要 Inno Setup 的 ISCC.exe）
ISCC.exe installer.iss
```

### 关于 `src/setjmp_shim.c`

SFML 附带的预编译 `libfreetype.a` 是针对 msvcrt 构建的，引用了符号 `_setjmp`；而 MinGW-w64 的 UCRT 版本只提供 `__intrinsic_setjmp(setjmpex)`。

直接把 `libmsvcrt-os.a` 链进来虽然能补上这个符号，但会让 msvcrt 与 UCRT 两套运行时的堆管理混在一起，**实测写文件时直接崩溃（0xC0000374 堆损坏）**。所以这里自己补一个名为 `_setjmp` 的符号，内部调用 UCRT 的 `__intrinsic_setjmpex`，保证 setjmp / longjmp 全程同一套运行时。

## 致谢

- 原版作者：[nafangmianbuxing](https://github.com/nafangmianbuxing)
- 素材（贴图 / 音效）来自原仓库，版权归原作者
- 界面字体：[Noto Sans SC](https://github.com/notofonts/noto-cjk)（SIL Open Font License 1.1）

## 许可证

本仓库的**代码**以 MIT 许可证发布，见 [LICENSE](LICENSE)。
`pic/`、`sound/` 中的美术与音频素材版权归原作者，随仓库分发仅为保持游戏可运行。
