# Factory Mod Panel

[English](README.md) · [更新日志（英文）](CHANGELOG.md)

一键打开整洁易用的模组配置面板，在同一处查看和修改游戏「模组设置」中的标准配置项。进入存档后，按 **Alt** + `` ` `` 即可打开 Factory Mod Panel。

![在 Factory Mod Panel 中调整 Smart! 的传送带和管道设置](docs/screenshots/smart-settings-zh-CN.png)

## 安装与使用

**构建目标** · 《幸福工厂》**CL 523335**，Steam 和 Epic 的 Windows x64 客户端，使用 **SML 3.12.1**。发布包包含两个平台的版本，游戏内验证使用 Steam。

1. 使用 Satisfactory Mod Manager 安装 SML。手动安装本机构建时，把发布 ZIP 中 `Windows/` 下的内容复制到 `FactoryGame/Mods/FactoryModPanel/`。安装后应能找到 `FactoryGame/Mods/FactoryModPanel/FactoryModPanel.uplugin`。 [Satisfactory Mod Manager](https://smm.ficsit.app/)
2. 进入存档后按 **Alt** + `` ` ``，在侧栏选择模组页面。**模组配置**会列出已加载且通过 SML 提供标准设置的模组。
3. 点击**左下角齿轮**进入独立设置页，可调整快捷键、语言、游戏画面变暗、悬停描边和面板背景透明度。点击**返回模组**可回到刚才的页面和滚动位置。首次使用时，在 **Panel settings → Language** 中选择**简体中文**。

可选的示例模组提供两个页面，用于演示面板控件与事件。构建时传入 `-WithExample`，将示例 ZIP 中 `Windows/` 下的内容复制到 `FactoryGame/Mods/FactoryModPanelExample/` 即可体验。

![游戏内的简体中文面板设置](docs/screenshots/panel-settings-zh-CN.png)

## 操作

- 在**面板设置 → 面板快捷键**点击当前绑定，或聚焦后按 **Enter**，再按所需单键或组合键，例如 **Ctrl + Shift + K**。**Esc** 取消录入。当前绑定会显示在面板右下角，重启后仍然有效。
- 点击分段选项即可切换，点击 **− / +** 可按步长增减数值。滑块会在拖动时预览数值，松开后提交。
- 在使用面板控件的页面，**Tab / Shift+Tab** 切换焦点，**Enter** 激活控件或提交输入，**← / →** 调整滑块、步进器或分段选项。**Esc** 可取消输入、收起下拉列表、从设置返回，或关闭面板。
- **面板背景透明度**从 **0%**（不透明）到 **100%**（全透明），文字和控件保持清晰。**压暗游戏背景**单独控制面板后方的游戏画面。两项设置都保存在本机。

### 游戏「模组设置」中的配置

打开**模组配置 → Smart!** 即可调整传送带设置。面板直接加载 SML 为模组默认配置生成的编辑器，兼容其中的标准配置项，保留原有控件、分组、重置按钮和存档内编辑限制。修改使用与游戏**模组设置 → Smart!** 相同的运行时配置和保存机制。提供标准配置的模组会自动显示。 [SML 配置系统](https://docs.ficsit.app/satisfactory-modding/latest/Development/ModLoader/Configuration.html)

标准配置编辑器跟随游戏语言，翻译由对应模组提供。面板本身的语言可以单独选择。

0.2.0 中，原生配置、模组页面和面板设置共用 840 × 640 布局单位的居中窗口，并随视口缩放。Factory Tick Warp 0.5.4 使用面板的按键录入控件修改快进快捷键。 [界面设计参考](docs/UI设计参考.md)

## 界面语言

新配置默认使用**英文**。可以在设置中选择 13 种内置语言，也可以选择 **跟随游戏**。内置设置和支持本地化的页面内容会立即更新。模组注册时提供的侧栏标签可在重启游戏后更新。

`Localization/` 下的翻译采用 UTF-8 `key=value` 格式。新增翻译时，将 `en.ini` 复制为 `<语言代码>.ini`，填写 `language.name` 并翻译各项值，下次启动会自动加载。缺少的文案会回退到英文。`FactoryModPanel.ini` 的 `[Panel] Language` 保存语言代码，`system` 表示跟随游戏。

## 模组接入

![可选示例的产线监控页面，含双列控件、步进器和分段选项](docs/screenshots/example-page-zh-CN.png)

在客户端模块的 `.Build.cs` 中将 `"FactoryModPanel"` 加入 `PrivateDependencyModuleNames`，并在 `.uplugin` 中声明插件依赖。

```json
{ "Name": "FactoryModPanel", "SemVersion": ">=0.2.0", "Enabled": true }
```

包含 `FactoryModPanelClient.h`，在面板初始化后的游戏线程调用 `FmpClient::Find()`。UBT 会为当前构建目标链接公开的 C 接口。注册 `FmpPage` 时使用稳定的模组 ID 和页面 ID。构建回调通过 `FmpWriter` 添加控件，事件回调接收用户操作。示例模组会注册两个页面，卸载时逐一注销。 [示例模块](example/Source/FactoryModPanelExample/Private/Module.cpp) · [API 头文件](Source/FactoryModPanel/Public/FactoryModPanel.h)

| 接口 | 用途 |
| --- | --- |
| `register_page`、`unregister_page` | 注册或移除页面。 |
| `open_page`、`close_panel`、`is_open` | 控制面板开关。给 `open_page` 传两个空指针可回到上次打开的页面。 |
| `refresh_page` | 模组状态在面板外变化时重建页面。 |
| `FmpWriter.language`、`language()` | 获取当前有效语言代码。 |
| `set_blocked`（v2） | 模组的全屏界面接管操作时收起和锁定面板，用相同的模组 ID 解除锁定。 |
| `Form::Keybind`、`can_use_shortcut`（v4） | 录入单键或组合键。使用轮询的模组可在按下主键时查询游戏是否接受此快捷键。 |

`form.Keybind("shortcut", L"快捷键", chord)` 通过 `FMP_KEYBIND` 事件的 `value` 返回新绑定。低八位为 Windows 键码，可与 `FMP_KEY_CTRL`、`FMP_KEY_ALT`、`FMP_KEY_SHIFT`、`FMP_KEY_WIN` 组合。调用方保存该值，也可用 `FmpKeys::Format/Parse` 写入可读配置。旧面板拒绝该行时可以回退到预设列表。

面板会复制注册数据和控件文本。模组应确保回调和 `user_data` 在注销前有效。`writer` 和 `event` 指针只在各自的回调期间有效。常用控件包括分区标题、文本、开关、按钮、可步进滑块与下拉菜单。API v2 增加文本输入和进度条。滑块在松开时提交，文本输入通过 `FmpEvent.text` 传递提交值。

`FmpClient::Form::ButtonRow` 可把两个到四个按钮排在同一行。每个按钮使用页面内唯一的 ID，点击时以该 ID 发送 `FMP_BUTTON` 事件。旧版面板会让此方法返回 `false`，调用方可改为逐个添加按钮。

API **v3** 增加双列排版、数值步进器、分段选择，以及滑块和步进器的单位后缀。双列可自由搭配文本、进度条和单个交互控件，分区标题与按钮组占整行。面板会一起校验左右两项，成功后复制数据。

```cpp
namespace C = FmpClient::Controls;
FmpClient::Form form(writer);
const wchar_t* modes[] = {L"精简", L"标准", L"详细"};
form.Pair(C::Stepper("batch", L"每批采样数", batch, 1, 10, 1),
          C::Segmented("detail", L"记录详细度", modes, 3, detail));
form.Slider("interval", L"采样间隔", interval, 5, 60, 5, L" 秒");
```

通过 `event->row_id` 区分控件。`event->value` 对步进器是新数值，对分段选择是从零开始的选项索引。分段选择支持二至四项。C 调用方可请求 `FMP_API_V3` 并使用 `writer->add_pair(writer->context, &left, &right)`。API v1 和 v2 客户端保留原有结构布局与入口。C++ 的 `Find()` 也能连接到 v2 面板。需要兼容旧面板时，可以检查 `api->version`，或处理 `Form::Pair` 返回的 `FMP_NOT_AVAILABLE`。 [C++ 接口](Source/FactoryModPanel/Public/FactoryModPanelClient.h)

## 从源码构建

使用 PowerShell 7.2 或更新版本、SML v3.12.1 Starter Project、Coffee Stain 定制引擎 **5.6.1-css-87** 与 Visual Studio 2022。先在 Starter Project 中集成 Wwise **2025.1.6.9117**。 [SML v3.12.1](https://github.com/satisfactorymodding/SatisfactoryModLoader/releases/tag/v3.12.1) · [模组开发环境说明](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/dependencies.html)

```powershell
pwsh -File .\build.ps1 -Project 'D:\Modding\Starter\FactoryGame.uproject' -WithExample
```

脚本先编译 `FactoryEditor`，再调用 Alpakit 的 `PackagePlugin -merge` 生成 Windows 发布包。使用便携引擎时可以传入 `-EngineRoot` 指定目录。面板通过游戏的交互窗口栈打开，用 Slate 绘制和接收输入，通过 SML 创建标准配置编辑器。 [发布目标与打包说明](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/ReleaseMod.html)

SMR 发布包位于 `dist/0.2.0/FactoryModPanel.zip`。构建脚本会核对包内简介、Steam 和 Epic 各自的模块清单与 DLL，以及翻译文件。`build-receipt.json` 记录本次源码快照、发布 ZIP 与 DLL 的 SHA-256。独立检出源码后，可运行 `tools/Verify-Release.ps1 -Archive <发布包> -PluginRoot <插件目录>` 复核。

运行 `tools\preview\build.cmd` 和 `tools\preview\preview.exe --check` 可离线验证控件。需要渲染界面时，运行 `tools\preview\preview.exe <输出目录> [场景筛选词]`。调试游戏内面板时，可在游戏日志中查找 `LogFactoryModPanel`，也可通过 `-FactoryModPanelConfig="<路径>"` 指定独立设置文件。

## 许可证与致谢

Factory Mod Panel 的源码与文档采用 MIT 许可证。截图包含 Coffee Stain Studios 开发的《幸福工厂》游戏画面。 [MIT 许可证](LICENSE)

共享页面注册的设计参考了 UXAssist 和 CheatEnabler。配色参考了 Deantendo 和 Treelo 制作的 SFUIKit，色板采用 CC BY-SA 4.0。 [UXAssist](https://github.com/soarqin/DSP_Mods/blob/master/UXAssist/UI/MyConfigWindow.cs) · [CheatEnabler](https://github.com/soarqin/DSP_Mods/blob/master/CheatEnabler/UIConfigWindow.cs) · [SFUIKit 色板](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/colourpicker.png) · [SFUIKit 许可证](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/LICENSE.md/LICENSE.md)
