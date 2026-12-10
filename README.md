# Factory Mod Panel

[简体中文](README.zh-CN.md)

Factory Mod Panel gives Satisfactory mods a shared in-game sidebar. Press **Alt** + `` ` `` while playing to open it and browse pages from mods that use the panel.

![The English panel open in Satisfactory, showing the example mod’s Line monitoring page with a toggle, slider, dropdown and button](docs/screenshots/example-page-en.png)

## Install and open

**Supported setup** · Satisfactory **1.2.5.2 (CL 523335)** on Steam for Windows x64, tested with **SML 3.12.1**.

1. Use Satisfactory Mod Manager to install the published mod. For a manual install, install SML and extract `FactoryModPanel-<version>-Steam.zip` into `FactoryGame/Mods`. The descriptor should be at `FactoryGame/Mods/FactoryModPanel/FactoryModPanel.uplugin`. [Satisfactory Mod Manager](https://smm.ficsit.app/)
2. Load a save and press **Alt** + `` ` ``. The panel has a built-in settings page. Mods that integrate with it add their own categories and pages.
3. Open **Panel settings → Display & input** to change the shortcut, language, background dimming or hover contrast.

Install the panel on each Steam client that wants to use it. The example page above comes from the optional `FactoryModPanelExample-<version>-Steam.zip`, which you can install using the same manual steps.

![Display and input settings with English selected and the default Alt plus grave accent shortcut](docs/screenshots/panel-settings-en.png)

## Language

New profiles start in **English**. You can choose from 13 bundled languages or select **Follow game**. The built-in settings and localized page content update immediately. Mods that translate their sidebar labels when they register can update those labels after restarting the game.

The panel reads UTF-8 `key=value` files from `Localization/`. For a new translation, copy `en.ini` to `<language-code>.ini`, set `language.name`, and translate the values. The panel discovers the file on the next launch. Its English text covers missing keys. The `[Panel] Language` value in `FactoryModPanel.ini` stores the language code or `system` for **Follow game**.

## Add a page from your mod

Add the public headers to your project and declare the panel dependency in the `Plugins` array of your `.uplugin`.

```json
{ "Name": "FactoryModPanel", "SemVersion": "^0.1.7", "Enabled": true }
```

Once both mods have initialized, call `FmpClient::Find()` or resolve `FactoryModPanel_GetApi` directly. Register an `FmpPage` on the game thread. Its build callback adds rows through `FmpWriter`, and its event callback receives changes for your mod to apply. Use your SML mod reference and a stable page ID to identify the page. The working example registers two pages and unregisters them on shutdown. [Example module](example/Module.cpp) · [API header](include/FactoryModPanel.h)

| API | Use |
| --- | --- |
| `register_page`, `unregister_page` | Manage a page and its callbacks. |
| `open_page`, `close_panel`, `is_open` | Control panel visibility. Pass two null arguments to `open_page` to restore the last page. |
| `refresh_page` | Rebuild a page when its state changes outside the panel. |
| `FmpWriter.language`, `language()` | Read the effective language code for localized page content. |
| `set_blocked` (v2) | Suspend and close the panel while your mod’s full-screen UI has control. Release the block with the same mod ID. |

The panel copies page registration data and row text. Keep callback functions and `user_data` valid until you unregister the page. Writer and event pointers are valid for the duration of their callbacks. Standard controls include sections, text, toggles, buttons, stepped sliders and dropdowns. API v2 adds text inputs and progress indicators. Sliders commit on release, and text inputs deliver the submitted value through `FmpEvent.text`.

Use `FmpClient::Form::ButtonRow` to put two to four actions side by side. Each button needs a unique page-wide ID and delivers a `FMP_BUTTON` event with that ID. The helper returns `false` on older panels so consumers can add individual buttons.

## Build from source

Use PowerShell 7, Visual Studio 2022 x64 C++ Build Tools with a Windows SDK, and a Steam install of game build CL 523335. The build checks the game DLLs against the SHA-256 values in the checked-in profile. The mod also verifies their identities at startup.

```powershell
pwsh -File .\build.ps1 -GameRoot '<Satisfactory install directory>'
```

`dist/` contains the two manual-install ZIPs and `FactoryModPanel.zip`, the Windows-target archive for Satisfactory Mod Repository. Game files and SML come from your own installation. For UI development, run `tools\preview\build.cmd` and then `tools\preview\preview.exe <output-directory> [scenario-filter]` to render the panel offline.

If the panel does not open, confirm the game build and SML version, then test the shortcut while controlling your pioneer. Restart with `-FactoryModPanelLog="<path>"` to log module initialization and page registration. Use `-FactoryModPanelConfig="<path>"` to test with a separate settings file.

## License and credits

Factory Mod Panel source and documentation are available under MIT. The vendored MinHook 1.3.4 sources and bundled disassembler carry their own BSD notices. The screenshots include in-game artwork from Satisfactory by Coffee Stain Studios. [MIT License](LICENSE) · [MinHook notices](vendor/minhook/LICENSE.txt)

The page registration design draws on UXAssist and CheatEnabler. The colors were inspired by SFUIKit by Deantendo and Treelo, released under CC BY-SA 4.0. [UXAssist](https://github.com/soarqin/DSP_Mods/blob/master/UXAssist/UI/MyConfigWindow.cs) · [CheatEnabler](https://github.com/soarqin/DSP_Mods/blob/master/CheatEnabler/UIConfigWindow.cs) · [SFUIKit palette](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/colourpicker.png) · [SFUIKit license](https://github.com/deantendo/sfuikit/blob/e374ed1ee05ecda5834bb9fa38adb928ebe56b4f/LICENSE.md/LICENSE.md)
