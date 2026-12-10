# Changelog

This log includes local development builds of Factory Mod Panel.

## 0.1.9

- Build the panel and optional example as Unreal modules using the SML starter project and Alpakit. The Windows release target includes separate Steam and Epic binaries.
- Use the public game interaction widget stack, Slate input and painting, and SML configuration widgets. Remove the standalone hook library, Steam binary profiles and runtime symbol lookups.
- Preserve the C API v1–v3 layouts and the public entry point. UBT consumers link the panel module. The example's version is 0.1.3.
- Include a source archive and SHA-256 receipt alongside verified release packages.
- Put one-shortcut access to the game’s standard mod settings at the center of the in-game description and documentation.

## 0.1.8

- Automatically list mods with standard SML settings under **Mod configurations** on the supported Steam Windows build of SML 3.12.1. Edit and reset the same values as in the game's **Mods** menu.
- Open the panel's **Display & input** settings from the bottom-left gear. **Back to mods** restores the previous page and scroll position.
- Adjust panel background transparency from 0% to 100% with a live preview and a saved value. World dimming has its own setting.
- Add API v3 with paired controls, numeric steppers, segmented selectors, and unit suffixes for sliders and steppers. Existing API v1 and v2 clients retain their entry points.
- Navigate panel controls with Tab, Shift+Tab, and the arrow keys. Use Enter to activate a control and Esc to dismiss an edit or go back.
- Update the example mod to 0.1.2 to demonstrate the new controls and refresh the English and Simplified Chinese screenshots.

## 0.1.7

- Add rows of two to four independently enabled buttons. Each button reports its own ID through the existing button event.
- Add the C++ `Form::ButtonRow` helper so consumers can fall back to individual buttons on older panels.

## 0.1.6

- Default new profiles to English and preserve the language selected in existing profiles. Show **Follow game** as selected when it is saved.
- Load the panel in `PostDefault` so dependent mods can register their pages at `PostEngineInit`. Update the example mod to 0.1.1 with a matching minimum dependency.
- Prepare the source for public distribution under MIT with English and Simplified Chinese READMEs, in-game screenshots, and separate MinHook license notices.

## 0.1.5

- Bundle 13 languages and add a language picker with **Follow game**. Load additional translations from UTF-8 files in `Localization/`.

## 0.1.4

- Reduce the panel width and add in-game sounds for navigation and toggle feedback.

## 0.1.3

- Align pointer input with the rendered controls at different DPI scales and sharpen the HUD text.
- Make **Alt** + `` ` `` the default shortcut and add a high-contrast hover option.

## 0.1.2

- Fix the F9 shortcut and keyboard focus by handling keyboard input through Slate.

## 0.1.1

- Refine the panel layout and control styling.
- Add API v2 with single-line input, progress indicators, and an API for suspending the panel while another mod owns the screen.

## 0.1.0

- Introduce the shared in-game sidebar for Steam Windows x64 on game build CL 523335 with SML 3.12.1.
- Add API v1 for page registration and controls including buttons, toggles, sliders, and dropdowns.
