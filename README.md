# Factory Mod Panel

[Install on Ficsit](https://ficsit.app/mod/FactoryModPanel) · [Releases](https://github.com/Sakura1618/FactoryModPanel/releases) · [简体中文](README.zh-CN.md) · [Changelog](CHANGELOG.md) · [Report an issue](https://github.com/Sakura1618/FactoryModPanel/issues)

**Pin controls from different mods to one workbench.** Load a save and press <kbd>Alt</kbd> + <kbd>&#96;</kbd> (grave accent). Search for a setting, check its current value and bookmark it for next time.

![Workbench with sampling controls, Factory Tick Warp presets and a shortcut to Smart!’s HUD](docs/screenshots/workbench-en.png)

*The example mod and Factory Tick Warp supply the controls shown here. Smart! supplies the HUD setting. These mods are optional.*

## Try it in a minute

1. Install **Factory Mod Panel** in [Satisfactory Mod Manager](https://smm.ficsit.app/) and load a save. Press **Alt + grave accent**. If you already use a custom shortcut, it stays in effect.
2. Press **Ctrl + F** and type part of a setting name. With Smart! installed, try `smart hud`. Use **↑ / ↓** to select a result and **Enter** to jump to its editor. Press **Ctrl + F** again to select the query.
3. Click a bookmark or press **Ctrl + P** on a result. **Ctrl + Home** returns to the Workbench. To go there every time, open the bottom-left gear and enable **Open on workbench**.

| Find a setting | See what changed |
| --- | --- |
| [![Five Smart! results for the query smart hud](docs/screenshots/search-en.png)](docs/screenshots/search-en.png) | [![Two settings with their default and current values](docs/screenshots/changes-en.png)](docs/screenshots/changes-en.png) |
| Search mod names, controls, visible settings and property keys. Combine words in any order. | Select **Changed** to compare current settings with the defaults supplied by each mod. |

## What can I pin?

- **Controls from integrated mods** work right on the Workbench. A switch, slider or button sends the same event to its original mod as it does on the source page. The title bar can also pin a whole page.
- **Standard SML settings** open the original editor, including its reset controls and in-game restrictions. The panel scrolls to a matching caption and highlights it. For ambiguous captions or custom layouts, the footer shows what to look for.
- **Up to 32 pins** are stored locally in `FactoryModPanel.ini`. A missing mod leaves an unavailable bookmark that can be removed or reused when the mod returns. The five most recent pages are kept for the current session.

**Changed** compares visible Boolean, integer, float and string properties in standard SML default configurations. Numbers and switches show **default → current**. Some enums use a numeric index. String contents stay private. Array elements, custom property types and mods’ own private settings are outside this comparison.

![A search result highlighted inside Smart!’s original editor](docs/screenshots/smart-settings-en.png)

## Controls and appearance

**New in 0.3.2.** Open the panel over the native build or dismantle overlay. Close other menus first. Close the panel to return to the active tool.

The action labels below the panel show which keys work on the current page. **0.3.1** handles panel shortcuts before gameplay, including held keys and releases. Searching with **Ctrl + F** no longer sends **F** to dismantle mode. Normal gameplay input resumes after closing the panel.

| Keys | Action |
| --- | --- |
| **Alt + grave accent** | Open or close the panel. Rebind this in **Panel settings → Panel shortcut**. |
| **Ctrl + F** / **Ctrl + P** / **Ctrl + Home** | Search, toggle a bookmark, return to the Workbench. |
| **Tab** / **Shift + Tab** | Focus the next or previous panel control. |
| **Enter** / **← →** | Activate or submit, or adjust a focused slider, stepper or segment. |
| **Esc** | Cancel recording or editing, dismiss a list, return from search or settings, or close the panel. |

Choose **Follow game** or one of 13 languages in the bottom-left gear. A new profile starts in English. The SML editor follows the game language and each mod’s translations. Some sidebar labels update when the supplying mod next loads.

The centered frame keeps a consistent height across pages. **Panel scale** ranges from 85% to 125% within the viewport. **Background transparency** affects panel surfaces, while **Dim the world** controls the scene behind them. Both sliders apply on release.

![Panel settings with the shortcut recorder and scale slider](docs/screenshots/panel-settings-en.png)

## Compatibility and manual installation

**Satisfactory 1.2.5.3 · CL 588266+ · SML 3.12.1 · Windows x64**. The package contains Steam and Epic Games Store modules. The tested build is Steam CL 588266. Later game updates still need verification. Install on the clients using the panel. The panel itself has no server requirement. Other mods keep their own requirements. [SML configuration system](https://docs.ficsit.app/satisfactory-modding/latest/Development/ModLoader/Configuration.html)

For manual installation, use [FactoryModPanel.zip](https://github.com/Sakura1618/FactoryModPanel/releases/download/v0.3.2/FactoryModPanel.zip) from the release. Close the game, move the old plugin folder outside `Mods`, and place the **contents** of `Windows/` under `FactoryGame/Mods/FactoryModPanel/`. The descriptor should be at `FactoryGame/Mods/FactoryModPanel/FactoryModPanel.uplugin`. The [optional example](https://github.com/Sakura1618/FactoryModPanel/releases/download/v0.3.2/FactoryModPanelExample.zip) goes in its own `FactoryModPanelExample/` folder.

For a new translation, copy `Localization/en.ini` to `<language-code>.ini`, set `language.name`, and translate the values. Files use UTF-8 and one `key=value` per line. Missing entries fall back to English. The `[Panel] Language` setting stores the language code or `system` for **Follow game**.

## Add a page from your mod

Search and the workbench can call page builders while the source page is off screen. A builder should read state and add controls. Keep writes and actions in event callbacks. A bookmark uses the mod, page, type and control ID. Button groups use the first button ID to identify the group. Masked inputs cannot be searched or pinned. Calling `refresh_page` also updates relevant workbench controls.

![The optional example’s Line monitoring page with paired controls, a numeric stepper and a report selector](docs/screenshots/example-page-en.png)

Add `"FactoryModPanel"` to `PrivateDependencyModuleNames` in your client module’s `.Build.cs`, and declare the plugin dependency in your `.uplugin`.

```json
{ "Name": "FactoryModPanel", "SemVersion": ">=0.2.0", "Enabled": true }
```

Include `FactoryModPanelClient.h` and call `FmpClient::Find()` on the game thread after the panel has initialized. UBT links the public C entry point for the current build target. Register an `FmpPage` with stable mod and page IDs. Its build callback adds rows through `FmpWriter`, and its event callback receives changes. The example registers two pages and unregisters them on shutdown. [Example module](example/Source/FactoryModPanelExample/Private/Module.cpp) · [API header](Source/FactoryModPanel/Public/FactoryModPanel.h)

| API | Use |
| --- | --- |
| `register_page`, `unregister_page` | Manage a page and its callbacks. |
| `open_page`, `close_panel`, `is_open` | Control panel visibility. Pass two null arguments to `open_page` to restore the last page. |
| `refresh_page` | Rebuild a page when its state changes outside the panel. |
| `FmpWriter.language`, `language()` | Read the effective language code for localized page content. |
| `set_blocked` (v2) | Suspend and close the panel while your mod’s full-screen UI has control. Release the block with the same mod ID. |
| `Form::Keybind`, `can_use_shortcut` (v4) | Record a key or chord. Mods that poll keys can check whether gameplay accepts the chord on the primary key’s down edge. |

`form.Keybind("shortcut", L"Shortcut", chord)` returns the new binding in the `FMP_KEYBIND` event’s `value`. Combine a Windows virtual key in the low byte with `FMP_KEY_CTRL`, `FMP_KEY_ALT`, `FMP_KEY_SHIFT` and `FMP_KEY_WIN`. Store the value in your mod or use `FmpKeys::Format/Parse` for readable config. Fall back to a preset list if an older panel declines the row.

The panel copies page registration data and row text. Keep callback functions and `user_data` valid until you unregister the page. Writer and event pointers are valid for the duration of their callbacks. Standard controls include sections, text, toggles, buttons, stepped sliders and dropdowns. API v2 adds text inputs and progress indicators. Sliders commit on release, and text inputs deliver the submitted value through `FmpEvent.text`.

Use `FmpClient::Form::ButtonRow` to put two to four actions side by side. Each button needs a unique page-wide ID and delivers a `FMP_BUTTON` event with that ID. The helper returns `false` on older panels so consumers can add individual buttons.

API **v3** adds two-column layouts, numeric steppers, segmented selectors and optional unit suffixes for sliders and steppers. Pair any two text, progress or individual control descriptors. Sections and button rows use the full width. The panel validates a pair together and copies both descriptors before returning.

```cpp
namespace C = FmpClient::Controls;
FmpClient::Form form(writer);
const wchar_t* modes[] = {L"Compact", L"Standard", L"Detailed"};
form.Pair(C::Stepper("batch", L"Samples per batch", batch, 1, 10, 1),
          C::Segmented("detail", L"Report detail", modes, 3, detail));
form.Slider("interval", L"Sample interval", interval, 5, 60, 5, L" s");
```

Handle each control by `event->row_id`. Steppers send the number and segmented selectors send the zero-based choice index in `event->value`. A segment list accepts two to four options. A C consumer requests `FMP_API_V3` and calls `writer->add_pair(writer->context, &left, &right)`. API v1 and v2 clients keep their original struct layouts and entry points. The C++ `Find()` helper can also connect to v2 hosts. Check `api->version` when supporting both, or handle `FMP_NOT_AVAILABLE` from `Form::Pair`. [C++ helpers](Source/FactoryModPanel/Public/FactoryModPanelClient.h)

## Build from source

Use PowerShell 7.2 or newer and the SML v3.12.1 starter project with Unreal Engine **5.6.1-css-87**, Visual Studio 2022 and Wwise **2025.1.6.9117** integrated. [SML v3.12.1](https://github.com/satisfactorymodding/SatisfactoryModLoader/releases/tag/v3.12.1) · [Development setup](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/dependencies.html)

```powershell
pwsh -File .\build.ps1 -Project 'D:\Modding\Starter\FactoryGame.uproject' -WithExample
```

The script builds the `FactoryEditor` target and invokes Alpakit’s `PackagePlugin -merge` for Windows. If the custom engine is installed in a portable directory, pass `-EngineRoot`. The panel uses the game’s interaction widget stack, Slate input and drawing, and SML’s configuration editor. [Release targets and packaging](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/ReleaseMod.html)

Find the standalone build at `dist/0.3.2/FactoryModPanel.zip`. The build checks the packaged description, each storefront’s module manifest and library, and the translations. It writes SHA-256 hashes for the release and its source snapshot to `build-receipt.json`. An independent checkout can run `tools/Verify-Release.ps1 -Archive <zip> -PluginRoot <plugin directory>`.

To check the controls offline, run `tools\preview\build.cmd`, then `tools\preview\preview.exe --check`. To render a scenario, run `tools\preview\preview.exe <output directory> [scenario filter]`. In game, search the normal game log for `LogFactoryModPanel`; use `-FactoryModPanelConfig="<path>"` to test a separate settings file.

## License and credits

Factory Mod Panel source and documentation are available under MIT. The screenshots include in-game artwork from Satisfactory by Coffee Stain Studios. [MIT license](LICENSE)

The page registration design draws on UXAssist and CheatEnabler. The colors were inspired by SFUIKit by Deantendo and Treelo, released under CC BY-SA 4.0. [UXAssist](https://github.com/soarqin/DSP_Mods/blob/master/UXAssist/UI/MyConfigWindow.cs) · [CheatEnabler](https://github.com/soarqin/DSP_Mods/blob/master/CheatEnabler/UIConfigWindow.cs) · [SFUIKit palette](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/colourpicker.png) · [SFUIKit license](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/LICENSE.md/LICENSE.md)
