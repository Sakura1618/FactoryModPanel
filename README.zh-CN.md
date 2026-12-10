# Factory Mod Panel

[English](README.md)

Factory Mod Panel 为《幸福工厂》的模组提供统一的游戏内侧栏。游玩时按 **Alt** + `` ` `` 即可打开，浏览已接入的模组页面。

![《幸福工厂》游戏中的共享模组面板，打开了示例模组的产线监控页面](docs/screenshots/example-page-en.png)

## 安装与使用

**适用环境** · Steam Windows x64 版《幸福工厂》**1.2.5.2（CL 523335）**，已使用 **SML 3.12.1** 测试。

1. 可通过 Satisfactory Mod Manager 安装已发布的版本。手动安装时，先装好 SML，再将 `FactoryModPanel-<版本>-Steam.zip` 解压到 `FactoryGame/Mods`。安装后应能找到 `FactoryGame/Mods/FactoryModPanel/FactoryModPanel.uplugin`。 [Satisfactory Mod Manager](https://smm.ficsit.app/)
2. 进入存档后按 **Alt** + `` ` ``。面板自带设置页，已接入的模组会添加自己的分类和页面。
3. 在 **Panel settings → Display & input** 中可以调整快捷键、语言、背景亮度和鼠标悬停描边。将 **Language** 设为 **简体中文** 后，该页面显示为 **面板设置 → 显示与操作**。

单人玩家和联机玩家在需要使用面板的 Steam 客户端安装即可。上图来自可选的示例模组，使用相同的手动安装步骤解压 `FactoryModPanelExample-<版本>-Steam.zip` 即可体验。

![游戏内的简体中文面板设置](docs/screenshots/panel-settings-zh-CN.png)

## 界面语言

新配置默认使用**英文**。可以在设置中选择 13 种内置语言，也可以选择 **跟随游戏**。内置设置和支持本地化的页面内容会立即更新。模组注册时提供的侧栏标签可在重启游戏后更新。

`Localization/` 下的翻译采用 UTF-8 `key=value` 格式。新增翻译时，将 `en.ini` 复制为 `<语言代码>.ini`，填写 `language.name` 并翻译各项值，下次启动会自动加载。缺少的文案会回退到英文。`FactoryModPanel.ini` 的 `[Panel] Language` 保存语言代码，`system` 表示跟随游戏。

## 模组接入

把公开头文件加入你的项目，并在 `.uplugin` 的 `Plugins` 数组中声明依赖。

```json
{ "Name": "FactoryModPanel", "SemVersion": "^0.1.7", "Enabled": true }
```

两个模组初始化后，可调用 `FmpClient::Find()` 或查找 `FactoryModPanel_GetApi` 导出。在游戏线程注册 `FmpPage`，通过构建回调中的 `FmpWriter` 添加控件，并在事件回调中处理操作。请用模组的 SML 引用名与稳定的页面 ID 标识页面。示例模组演示了两个页面的注册和卸载。 [示例源码](example/Module.cpp) · [API 头文件](include/FactoryModPanel.h)

| 接口 | 用途 |
| --- | --- |
| `register_page`、`unregister_page` | 注册或移除页面。 |
| `open_page`、`close_panel`、`is_open` | 控制面板开关。给 `open_page` 传两个空指针可回到上次打开的页面。 |
| `refresh_page` | 模组状态在面板外变化时重建页面。 |
| `FmpWriter.language`、`language()` | 获取当前有效语言代码。 |
| `set_blocked`（v2） | 模组的全屏界面接管操作时收起和锁定面板，用相同的模组 ID 解除锁定。 |

面板会复制注册数据和控件文本。模组应确保回调和 `user_data` 在注销前有效。`writer` 和 `event` 指针只在各自的回调期间有效。常用控件包括分区标题、文本、开关、按钮、可步进滑块与下拉菜单。API v2 增加文本输入和进度条。滑块在松开时提交，文本输入通过 `FmpEvent.text` 传递提交值。

`FmpClient::Form::ButtonRow` 可把两个到四个按钮排在同一行。每个按钮使用页面内唯一的 ID，点击时以该 ID 发送 `FMP_BUTTON` 事件。旧版面板会让此方法返回 `false`，调用方可改为逐个添加按钮。

## 从源码构建

需要 PowerShell 7、带 Windows SDK 的 Visual Studio 2022 x64 C++ Build Tools，以及 CL 523335 的 Steam 版游戏安装。脚本依据仓库中的构建配置校验游戏 DLL 的 SHA-256，模组在启动时也会校验对应模块的身份。

```powershell
pwsh -File .\build.ps1 -GameRoot '<幸福工厂安装目录>'
```

`dist/` 包含两个手动安装 ZIP 和面向 Satisfactory Mod Repository 的 Windows 上传包 `FactoryModPanel.zip`。游戏文件及 SML 使用本机的游戏安装。开发界面时，可运行 `tools\preview\build.cmd`，再用 `tools\preview\preview.exe <输出目录> [场景筛选词]` 离线渲染。

如果面板打不开，确认游戏构建号和 SML 版本，并在可以控制角色时测试快捷键。启动参数 `-FactoryModPanelLog="<路径>"` 可记录模块初始化与页面注册，`-FactoryModPanelConfig="<路径>"` 可使用独立的设置文件。

## 许可证与致谢

Factory Mod Panel 的源码与文档采用 MIT 许可证。随项目分发的 MinHook 1.3.4 及其反汇编组件保留各自的 BSD 许可声明。截图包含 Coffee Stain Studios 开发的《幸福工厂》游戏画面。 [MIT 许可证](LICENSE) · [MinHook 许可声明](vendor/minhook/LICENSE.txt)

共享页面注册的设计参考了 UXAssist 和 CheatEnabler。配色参考了 Deantendo 和 Treelo 制作的 SFUIKit，色板采用 CC BY-SA 4.0。 [UXAssist](https://github.com/soarqin/DSP_Mods/blob/master/UXAssist/UI/MyConfigWindow.cs) · [CheatEnabler](https://github.com/soarqin/DSP_Mods/blob/master/CheatEnabler/UIConfigWindow.cs) · [SFUIKit 色板](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/colourpicker.png) · [SFUIKit 许可证](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/LICENSE.md/LICENSE.md)
