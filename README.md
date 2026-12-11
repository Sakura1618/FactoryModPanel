# Factory Mod Panel

[简体中文](README.zh-CN.md) · [Changelog](CHANGELOG.md)

Open a clean, customizable mod settings panel with one shortcut. Factory Mod Panel brings the standard configuration options from Satisfactory’s **Mods** menu into one place. Press **Alt** + `` ` `` in a save to open it.

![Smart! conveyor and pipe settings in Factory Mod Panel](docs/screenshots/smart-settings-en.png)

## Install and open

**Build target** · Satisfactory **CL 523335**, Windows x64 on Steam and Epic, with **SML 3.12.1**. The release includes both storefront builds. In-game verification used Steam.

1. Install SML with Satisfactory Mod Manager. For a local build, copy the contents of the release ZIP’s `Windows/` folder into `FactoryGame/Mods/FactoryModPanel/`. The descriptor should be at `FactoryGame/Mods/FactoryModPanel/FactoryModPanel.uplugin`. [Satisfactory Mod Manager](https://smm.ficsit.app/)
2. Load a save and press **Alt** + `` ` ``. Select a mod page in the sidebar. **Mod configurations** lists loaded mods that expose a standard settings page through SML.
3. Click the **gear at the bottom left** to change the shortcut, language, world dimming, hover contrast or panel background transparency. **Back to mods** returns to the page and scroll position you left.

The optional example adds two pages that demonstrate the panel’s controls and events. Build with `-WithExample` and install the contents of its ZIP’s `Windows/` folder under `FactoryGame/Mods/FactoryModPanelExample/`.

![The separate Display and input screen with a background transparency slider and a Back to mods control](docs/screenshots/panel-settings-en.png)

## Using the controls

- In **Panel settings → Panel shortcut**, click the binding or focus it and press **Enter**. Press a key or chord such as **Ctrl + Shift + K** to save it. **Esc** cancels capture. The footer shows your binding, including after a restart.
- Click a segment to select it, or use **− / +** to change a number by one step. Sliders preview as you drag and apply on release.
- On panel-built pages, **Tab / Shift+Tab** moves focus, **Enter** activates or submits, and **← / →** adjusts a focused slider, stepper or segmented selector. **Esc** cancels an edit, dismisses a dropdown, goes back from settings, or closes the panel.
- **Background transparency** ranges from **0%** (solid) to **100%** (clear). Text and controls stay legible. **Dim the world** controls the scene behind the panel independently. Both settings are saved on this computer.

### Standard mod configurations

Open **Mod configurations → Smart!** to edit its conveyor settings. The panel embeds SML’s own editor for each mod’s standard default configuration, including the original controls, nested sections, reset actions and editing restrictions. Changes go to the same live settings and save mechanism as **Mods → Smart!**. Mods that provide this standard configuration appear automatically. [SML configuration system](https://docs.ficsit.app/satisfactory-modding/latest/Development/ModLoader/Configuration.html)

The standard editor uses the game’s language and the translations supplied by the mod. The panel’s own language can be set independently.

In 0.2.0, standard configuration pages, custom controls and panel settings share a centered 840 × 640 layout that scales with the viewport. Factory Tick Warp 0.5.4 uses the panel’s key recorder for its own shortcut. [Layout notes (Chinese)](docs/UI设计参考.md)

## Language

New profiles start in **English**. You can choose from 13 bundled languages or select **Follow game**. The built-in settings and localized page content update immediately. Mods that translate their sidebar labels when they register can update those labels after restarting the game.

The panel reads UTF-8 `key=value` files from `Localization/`. For a new translation, copy `en.ini` to `<language-code>.ini`, set `language.name`, and translate the values. The panel discovers the file on the next launch. Its English text covers missing keys. The `[Panel] Language` value in `FactoryModPanel.ini` stores the language code or `system` for **Follow game**.

## Add a page from your mod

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

Find the SMR package at `dist/0.2.0/FactoryModPanel.zip`. The build checks the packaged description, each storefront’s module manifest and library, and the translations. It writes SHA-256 hashes for the release and its source snapshot to `build-receipt.json`. An independent checkout can run `tools/Verify-Release.ps1 -Archive <zip> -PluginRoot <plugin directory>`.

To check the controls offline, run `tools\preview\build.cmd`, then `tools\preview\preview.exe --check`. To render a scenario, run `tools\preview\preview.exe <output directory> [scenario filter]`. In game, search the normal game log for `LogFactoryModPanel`; use `-FactoryModPanelConfig="<path>"` to test a separate settings file.

## License and credits

Factory Mod Panel source and documentation are available under MIT. The screenshots include in-game artwork from Satisfactory by Coffee Stain Studios. [MIT license](LICENSE)

The page registration design draws on UXAssist and CheatEnabler. The colors were inspired by SFUIKit by Deantendo and Treelo, released under CC BY-SA 4.0. [UXAssist](https://github.com/soarqin/DSP_Mods/blob/master/UXAssist/UI/MyConfigWindow.cs) · [CheatEnabler](https://github.com/soarqin/DSP_Mods/blob/master/CheatEnabler/UIConfigWindow.cs) · [SFUIKit palette](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/colourpicker.png) · [SFUIKit license](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/LICENSE.md/LICENSE.md)
