# Factory Mod Panel

[Ficsit 安装页](https://ficsit.app/mod/FactoryModPanel) · [版本下载](https://github.com/Sakura1618/FactoryModPanel/releases) · [English](README.md) · [更新日志](CHANGELOG.md) · [反馈问题](https://github.com/Sakura1618/FactoryModPanel/issues)

**把不同模组的常用操作放在同一个工作台。** 进入存档后，按 <kbd>Alt</kbd> + <kbd>&#96;</kbd>（反引号）打开面板。搜索设置、查看当前值，点一下书签就能留到下次使用。

![工作台中的采样控件、工厂快进预设和 Smart! 设置入口](docs/screenshots/workbench-zh-CN.png)

*图中采样控件来自示例模组，快进预设来自 Factory Tick Warp，HUD 设置来自 Smart!。这三个模组都可以按需安装。*

## 一分钟上手

1. 用 [Satisfactory Mod Manager](https://smm.ficsit.app/) 安装 **Factory Mod Panel**。进入存档后按 **Alt + 反引号**。已经改过快捷键的玩家继续使用原来的绑定。首次打开为英文，点左下角齿轮，在 **Language** 中选「简体中文」。
2. 按 **Ctrl + F**，输入设置名称的一部分。装有 Smart! 时可以试试 `smart hud` 或「管道」。按 **↑ / ↓** 选择，按 **Enter** 跳到对应设置。再次按 **Ctrl + F** 可全选当前搜索词。
3. 点结果旁的书签，或按 **Ctrl + P** 固定。用 **Ctrl + Home** 回工作台。希望下次直接打开工作台，可以在「面板设置」中开启「快捷键直达工作台」。

| 找到想改的设置 | 检查哪些设置改过 |
| --- | --- |
| [![搜索 Smart! 的 HUD 设置](docs/screenshots/search-zh-CN.png)](docs/screenshots/search-zh-CN.png) | [![默认值和当前值对照](docs/screenshots/changes-zh-CN.png)](docs/screenshots/changes-zh-CN.png) |
| 支持模组名、控件名、可见设置和属性键，多个关键词用空格分隔。 | 点「已更改」即可集中查看当前值偏离默认值的设置。 |

## 工作台能固定什么

- **接入面板的模组控件**可以在工作台直接使用。开关、按钮组和滑块的操作仍交给原模组执行。点击标题栏「固定页面」可保留整页入口。
- **SML 标准设置**会打开原生编辑器，保留原有的分组、重置按钮和存档内编辑限制。能识别唯一标题时会自动滚动并高亮。遇到同名标题或特殊布局，可以按页脚提示在原页查找。
- **最多 32 个固定项**保存在本机 `FactoryModPanel.ini`。模组暂时缺失时会标记不可用，重新安装后相同 ID 和类型的控件可以恢复。最近打开的五个页面只在本次游戏中保留。

「已更改」比较 SML 默认配置里可见的布尔、整数、浮点和字符串属性。开关和数值显示「默认值 → 当前值」，部分枚举显示数字。字符串只标记有无差异，不展示内容。数组元素、自定义复杂类型和模组私有配置不参与比较。

![从搜索结果跳到 Smart! 的原生 HUD 选项](docs/screenshots/smart-settings-zh-CN.png)

## 操作与外观

**0.3.2** 支持在原版建造和拆除操作界面打开面板。请先关闭其他菜单。关闭面板会返回原来的操作界面。

面板下方的深色标签显示当前操作，橙色键帽显示对应按键。**0.3.1** 会在游戏操作之前处理面板组合键。按 **Ctrl + F** 搜索时，即使先松开 Ctrl，F 的重复和松开事件也不会触发拆除。关掉面板后重新按 F 即可正常拆除。

| 按键 | 用途 |
| --- | --- |
| **Alt + 反引号** | 打开或关闭面板，可在「面板设置 → 面板快捷键」录入单键或组合键。 |
| **Ctrl + F** / **Ctrl + P** / **Ctrl + Home** | 搜索、切换固定状态、回到工作台。 |
| **Tab** / **Shift + Tab** | 切换到下一个或上一个控件。 |
| **Enter** / **← →** | 激活控件或提交输入，调整滑块、步进器或分段选项。 |
| **Esc** | 取消录入、收起列表、退出搜索、从设置返回或关闭面板。 |

面板内置 13 种语言，也可以选择「跟随游戏」。SML 原生编辑器使用游戏语言和相应模组的翻译。部分模组在注册时生成侧栏标签，重启后才会更新。

窗口保持固定高度，切页时位置不变。缩放范围为 85%–125%，松开滑块后生效，实际大小受视口限制。「面板背景透明度」仅调整面板底色，「压暗游戏背景」单独控制后面的游戏画面。[界面和接入说明](docs/UI设计参考.md)

![面板缩放、快捷键和工作台启动选项](docs/screenshots/panel-settings-zh-CN.png)

## 兼容性与手动安装

**《幸福工厂》1.2.5.3 · CL 588266+ · SML 3.12.1 · Windows x64**。发布包包含 Steam 和 Epic 两个平台的模块，本次核验基于 Steam CL 588266。后续游戏构建仍需单独验证。只需在使用面板的客户端安装，其他模组的联机依赖仍按各自要求处理。[SML 配置系统](https://docs.ficsit.app/satisfactory-modding/latest/Development/ModLoader/Configuration.html)

手动安装请下载 [FactoryModPanel.zip](https://github.com/Sakura1618/FactoryModPanel/releases/download/v0.3.2/FactoryModPanel.zip)。关闭游戏，将旧版目录移到 `Mods` 之外备份，再把压缩包中 `Windows/` 下的**内容**复制到 `FactoryGame/Mods/FactoryModPanel/`。安装后应能找到 `FactoryGame/Mods/FactoryModPanel/FactoryModPanel.uplugin`。[可选示例](https://github.com/Sakura1618/FactoryModPanel/releases/download/v0.3.2/FactoryModPanelExample.zip) 请另装到 `FactoryModPanelExample/` 目录。

新增翻译时将 `Localization/en.ini` 复制为 `<语言代码>.ini`，填写 `language.name` 并翻译各行。文件采用 UTF-8 的 `key=value` 格式，缺少的文案会回退到英文。`[Panel] Language` 保存语言代码，`system` 表示跟随游戏。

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

打开搜索或工作台也可能调用页面构建回调。请在构建时只读取状态、添加控件，将写入和操作放到事件回调中。工作台按来源、页面、控件类型和 ID 恢复固定项，按钮组用首个按钮的 ID 识别整组。掩码输入不会被索引或固定。模组主动调用 `refresh_page` 时工作台也会更新。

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

独立构建的 0.3.2 包位于 `dist/0.3.2/FactoryModPanel.zip`。构建脚本会核对包内简介、Steam 和 Epic 各自的模块清单与 DLL，以及翻译文件。`build-receipt.json` 记录本次源码快照、发布 ZIP 与 DLL 的 SHA-256。独立检出源码后，可运行 `tools/Verify-Release.ps1 -Archive <发布包> -PluginRoot <插件目录>` 复核。

运行 `tools\preview\build.cmd` 和 `tools\preview\preview.exe --check` 可离线验证控件。需要渲染界面时，运行 `tools\preview\preview.exe <输出目录> [场景筛选词]`。调试游戏内面板时，可在游戏日志中查找 `LogFactoryModPanel`，也可通过 `-FactoryModPanelConfig="<路径>"` 指定独立设置文件。

## 许可证与致谢

Factory Mod Panel 的源码与文档采用 MIT 许可证。截图包含 Coffee Stain Studios 开发的《幸福工厂》游戏画面。 [MIT 许可证](LICENSE)

共享页面注册的设计参考了 UXAssist 和 CheatEnabler。配色参考了 Deantendo 和 Treelo 制作的 SFUIKit，色板采用 CC BY-SA 4.0。 [UXAssist](https://github.com/soarqin/DSP_Mods/blob/master/UXAssist/UI/MyConfigWindow.cs) · [CheatEnabler](https://github.com/soarqin/DSP_Mods/blob/master/CheatEnabler/UIConfigWindow.cs) · [SFUIKit 色板](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/colourpicker.png) · [SFUIKit 许可证](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/LICENSE.md/LICENSE.md)
