# Changelog

## 0.3.2

- Support Satisfactory 1.2.5.3 (CL 588266) and set this build as the minimum for the Windows client and optional example 0.1.5. SML 3.12.1 is supported.

- Allow the panel to open over a single native construction or dismantle overlay while the matching build gun state is active. Menus, additional interactive widgets, text entry, popups, pause and photo mode still block the shortcut. No public API or key binding changes.

## 0.3.1

This is the first public release of the Workbench, cross-mod search and the Changed view. It includes all the features from the 0.3.0 preview below.

- Handle panel shortcuts before gameplay input. Ctrl + F can open search immediately and no longer passes F to dismantle mode. Repeated key presses and matching releases stay with the panel until the key is released.
- Press Ctrl + F in search to select the existing query.
- Use neutral gray surfaces, white text and factory orange for selected pages, bookmarks and values. Show the current actions and their bindings on two-level prompts below the panel. The prompts adapt to search, editing, key recording, and the available screen space.

## 0.3.0 (local preview)

- Pin up to 32 controls and links on a shared workbench. Operate controls from multiple mods in place, revisit recent pages and keep unavailable bookmarks for later.
- Search contributed controls and visible SML settings with **Ctrl + F**. Open a result with **Enter**, pin with **Ctrl + P**, or return to the workbench with **Ctrl + Home**.
- Filter supported SML settings by differences from their defaults. Compare Boolean and numeric values without exposing string values. Use the original editor to make changes.
- Scale the fixed-height panel from 85% to 125%, opt into opening the workbench on every shortcut, and use the new navigation and focus cues in 13 languages.
- Keep the v1–v4 API layouts. Page builders can now be called for search and pinned controls. They should only describe the page and read current state.

## 0.2.0

- Open the panel with the default **Alt + grave accent**, or record a single key or modifier chord in **Panel settings**. Existing bindings carry over.
- Switch between mod pages, native SML configurations and panel settings in the same centered 840 × 640 layout. Controls sit beside their captions, long checkbox labels wrap, and long pages scroll inside the window.
- Keep all four sidebar selection edges visible at fractional scales. Dropdowns have an opaque background even at maximum panel transparency.
- API v4 adds keyboard binding rows and a gameplay input check. Existing v1–v3 integrations remain supported. The optional example is version 0.1.4.

The following UI builds were local previews of 0.2.0.

## 0.1.9+ui.3

- Keep native configuration, mod and settings pages in the same centered frame. Draw a continuous sidebar selection border and place choice menus on an opaque layer above page text.
- Record a keyboard shortcut directly in panel settings. API v4 exposes the same key recorder and a gameplay input check to contributing mods. Existing shortcuts carry over.

## 0.1.9+ui.2

- Keep the window centered at a shared height of 640 layout units on every page. Short forms start at the top, and long forms scroll inside the same frame.
- Let long SML checkbox captions use the space recovered from the value column and wrap before they reach the checkbox. This fixes the overlapping inventory option on the AutoSort page.

## 0.1.9+ui.1

- Fit the window to its page. Navigation and the current page share one title bar. Keep checkboxes, values and actions next to their captions. Neighboring switches share a line where space permits, and longer descriptions wrap.
- Use the game's multilingual description font, square controls and orange selection. Fit standard SML checkbox rows to their captions while keeping their native controls and reset actions. The editor can use the full content column and scroll to the focused field.
- Use build metadata for this local revision so clients with an exact 0.1.9 dependency, including FactoryTickWarp 0.5.2, can load it.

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
