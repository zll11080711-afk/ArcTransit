# 人体电磁弹射装置 / Electromagnetic Human Launcher

[`v0.3.0`](https://github.com/zll11080711-afk/ArcTransit/tree/v0.3.0) · [与 v0.2.2 比较 / Compare](https://github.com/zll11080711-afk/ArcTransit/compare/v0.2.2...v0.3.0) · [插件清单 / Descriptor](ArcTransit.uplugin) · [MIT](LICENSE) · [FICSIT](https://ficsit.app/mod/ArcTransit)

在平台上打开地图，选好落点，沿高抛弧线飞往目的地。落地保护可以单独开关。

Pick a landing point on the map and travel in a high arc. Enable landing protection for the trip if needed.

## 自 v0.2.2 以来 / Since v0.2.2

房主和队友可以轮流使用同一座平台。乘员自己选落点，其他人能看到平台转向和起飞。  
Hosts and guests take turns on the same pad. The rider selects the destination while other players see the pad turn and launch.

取消、停机或乘员离开房间后，平台会释放占用。落地保护只免除本次着陆的坠落伤害。  
Cancelling, shutting down or leaving the session frees the pad. Landing protection covers fall damage on that landing only.

新版重做了蓄力和发射声。蓄力声跟随瞄准时长，取消时渐弱。录音文件单独分发。  
The revised charge cue follows aim duration and fades on cancellation. The charge and launch recordings are distributed separately.

## 版本与测试 / Version and testing

| 项目 / Item | 范围 / Scope |
| --- | --- |
| 源码 / Source | `ArcTransit` · `v0.3.0` |
| 清单声明 / Manifest | GameVersion `523335 \|\| 588266` · SML `>=3.12.1` |
| 原生编译 / Native builds | Windows x64 · Steam + Epic · Shipping |
| 实机范围 / Playtests | Steam 单机及本机双人联机。<br>Steam single-player and local two-player sessions. |

上述游戏测试使用 Steam CL 588266 和 SML 3.12.1。本次源码核对只编译 Windows 客户端，未在 Epic 客户端或专用服务器上实测。  
Gameplay checks used Steam CL 588266 and SML 3.12.1. Source verification covered Windows client builds. Epic gameplay and dedicated servers were outside that check.

FICSIT 页面与源码标签的版本可能不同。选用安装包时请核对版本号。  
The FICSIT listing may carry a different release. Check the version before installing.

## 源码导览 / Code map

- [`ArcPad.cpp`](Source/ArcTransit/Private/ArcPad.cpp) — 平台状态与发射 / Pad state and launch
- [`ArcDestination.cpp`](Source/ArcTransit/Private/ArcDestination.cpp) — 选择落点 / Destination selection
- [`ArcControl.cpp`](Source/ArcTransit/Private/ArcControl.cpp) — 乘员操作 / Rider controls
- [`ArcLandingProtection.cpp`](Source/ArcTransit/Private/ArcLandingProtection.cpp) — 落地保护 / Landing protection

编译规则 / Build rules  
[`ArcTransit.Build.cs`](Source/ArcTransit/ArcTransit.Build.cs)

## 编译 / Build

按[开发环境指南](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html)准备匹配游戏版本的 CSS Unreal Engine 和 SML 工程。将仓库放在 SML 工程之外，确保工程中没有同名插件。将 `CSS_ENGINE` 指向引擎的 `Engine` 目录，`SML_PROJECT` 指向 `FactoryGame.uproject` 文件。在仓库根目录运行以下 PowerShell 命令。

Follow the [setup guide](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html) for the matching CSS Unreal Engine and SML starter project. Keep this checkout outside the project and remove duplicate references to the same plugin from the build. Set `CSS_ENGINE` to the engine’s `Engine` directory and `SML_PROJECT` to the full path of `FactoryGame.uproject`. Run PowerShell in the repository root.

```powershell
$Engine = $env:CSS_ENGINE
$Project = $env:SML_PROJECT
$Plugin = (Resolve-Path -LiteralPath './ArcTransit.uplugin').Path
$Spec = Get-Content -LiteralPath $Plugin -Encoding UTF8 -Raw | ConvertFrom-Json
$Modules = @($Spec.Modules | ForEach-Object { "-Module=$($_.Name)" })
foreach ($Target in 'FactoryGameSteam', 'FactoryGameEGS') {
    & "$Engine/Build/BatchFiles/Build.bat" $Target Win64 Shipping "-Project=$Project" "-Plugin=$Plugin" @Modules -BuildPluginAsLocal -NoUBTMakefiles -NoHotReloadFromIDE -WaitMutex -NoUBA -MaxParallelActions=4
    if ($LASTEXITCODE) { throw "$Target failed ($LASTEXITCODE)" }
}
```

原生模块输出到 `Binaries/Win64/`。上述命令只编译代码。游玩请使用对应版本的完整安装包。  
Compiled modules appear in `Binaries/Win64/`. These commands build native code only. Use a complete, matching distribution to play.

## 许可与资源 / License and assets

Ritian Zhao 的原创源码采用 [MIT 许可](LICENSE)。游戏、引擎、外部依赖和美术、音频资源各自遵循原有许可。  
Original code by Ritian Zhao is available under the [MIT License](LICENSE). The game, engine, external dependencies, artwork and recordings retain their respective licenses.

资源文件单独分发，参见[资源路径清单](ASSETS.md)。  
Assets are distributed separately. See the [asset inventory](ASSETS.md).
