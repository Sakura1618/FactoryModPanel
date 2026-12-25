# Factory Mod Panel on FICSIT

Pin controls from different mods to one workbench. Search SML settings, jump to the right option and see what changed.

## Full description

```markdown
<div class="fmp31">
<style>
.fmp31{--fmp-orange:#e59344;font-size:16px;line-height:1.55;margin:0 0 20px;color:#f7f7f7;background:#242424}
.fmp31 .fmp-head{padding:20px 22px 17px;border-left:5px solid var(--fmp-orange);background:#353535}
.fmp31 h2,.fmp31 h3{color:white;font-weight:650;line-height:1.2;margin:0 0 9px;padding:0;border:none}
.fmp31 h2{font-size:clamp(22px,3vw,30px)}
.fmp31 h3{font-size:19px;color:#ffb361}
.fmp31 p{margin:0;color:#e7e7e7}
.fmp31 img{display:block;width:100%;height:auto;margin:0}
.fmp31 .fmp-keys,.fmp31 .fmp-pair{display:flex;flex-wrap:wrap;gap:2px;background:#191919}
.fmp31 .fmp-key{flex:1 1 112px;display:flex;align-items:center;flex-direction:column;padding:10px 6px 12px;background:#303030;gap:5px;text-align:center;font-size:14px}
.fmp31 kbd{display:inline-block;background:var(--fmp-orange);color:#20180f;box-shadow:none;border:none;border-radius:0;font:600 14px/1.6 sans-serif;padding:1px 9px;white-space:nowrap}
.fmp31 .fmp-pane{background:#282828;flex:1 1 255px;min-width:0}
.fmp31 .fmp-copy{padding:18px 20px}
.fmp31 .fmp-copy p{font-size:15px}
</style>
<div class="fmp-head">
<h2>Pin the controls you use most</h2>
<p>Load a save and press <kbd>Alt + &#96;</kbd> (grave accent). Keep a switch from one mod, buttons from another and a shortcut to a buried setting on the same page.</p>
</div>
<a href="https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/workbench-en.png"><img src="https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/workbench-en.png" alt="Workbench with Factory Tick Warp presets, example controls and a Smart! HUD setting"></a>
<div class="fmp-keys">
<div class="fmp-key">Search <kbd>Ctrl + F</kbd></div>
<div class="fmp-key">Pin or unpin <kbd>Ctrl + P</kbd></div>
<div class="fmp-key">Workbench <kbd>Ctrl + Home</kbd></div>
<div class="fmp-key">Back or close <kbd>Esc</kbd></div>
</div>
<div class="fmp-pair">
<div class="fmp-pane">
<div class="fmp-copy"><h3>Find a setting</h3><p>Try <strong>smart hud</strong> with Smart! installed. Choose a result and press Enter to jump to its editor. Press Ctrl + F again to replace your search.</p></div>
<a href="https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/search-en.png"><img src="https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/search-en.png" alt="Five Smart! HUD search results with their current values"></a>
</div>
<div class="fmp-pane">
<div class="fmp-copy"><h3>See what changed</h3><p>Open <strong>Changed</strong> to compare SML settings with their defaults. Switches and numbers show both values. String contents stay private.</p></div>
<a href="https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/changes-en.png"><img src="https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/changes-en.png" alt="Changed settings in Infinite Zoop and Smart! with default and current values"></a>
</div>
</div>
</div>

## Make it yours

- **Click a bookmark** to save up to 32 controls, settings or pages on this computer. Click a filled bookmark to remove it. The Workbench also remembers your last five pages for the session.
- **Integrated mods** let you use their controls directly. **Standard SML settings** open in the [original editor](https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/smart-settings-en.png), with the mod’s own reset buttons and restrictions. Look for the highlighted label or the name in the footer.
- **Open the gear** to change the shortcut, start on the Workbench, scale the panel from 85% to 125%, or choose one of 13 languages. [View panel settings](https://raw.githubusercontent.com/Sakura1618/FactoryModPanel/v0.3.2/docs/screenshots/panel-settings-en.png)

The first screenshot uses [Factory Tick Warp](https://ficsit.app/mod/FactoryTickWarp), [Smart!](https://ficsit.app/mod/SmartFoundations) and the [optional example](https://github.com/Sakura1618/FactoryModPanel/releases/download/v0.3.2/FactoryModPanelExample.zip). Install only the mods you want. The Changed view covers visible Boolean, numeric and string properties in standard SML configurations.

## Compatibility

**Windows x64 · Steam and Epic · CL 588266+ · SML 3.12.1**

Install on the clients that use the panel. Other mods keep their own requirements. Version 0.3.2 supports Satisfactory 1.2.5.3 (CL 588266). You can open the panel while building or dismantling and close it to resume. **Ctrl + F** opens search without triggering dismantle mode, even if you release Ctrl first.

**Mod authors** can register pages with API v1–v4. [Integration guide](https://github.com/Sakura1618/FactoryModPanel/blob/v0.3.2/README.md#add-a-page-from-your-mod) · [Example source](https://github.com/Sakura1618/FactoryModPanel/tree/v0.3.2/example)

[简体中文指南](https://github.com/Sakura1618/FactoryModPanel/blob/v0.3.2/README.zh-CN.md) · [Release notes](https://github.com/Sakura1618/FactoryModPanel/releases/tag/v0.3.2) · [Report an issue](https://github.com/Sakura1618/FactoryModPanel/issues)
```
