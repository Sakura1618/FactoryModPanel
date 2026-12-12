#include "PanelPlatform.h"
#include "Containers/StringConv.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

namespace Fmp::Platform {
Settings ReadSettings(const std::wstring& path) {
    Settings settings;
    FConfigFile file;
    file.Read(path.c_str());
    file.GetInt(TEXT("Panel"), TEXT("DimBackground"), settings.dim);
    file.GetInt(TEXT("Panel"), TEXT("HighContrastFocus"), settings.contrast);
    file.GetInt(TEXT("Panel"), TEXT("BackgroundTransparency"), settings.transparency);
    file.GetInt(TEXT("Panel"), TEXT("HotkeyIndex"), settings.legacyShortcut);
    file.GetInt(TEXT("Panel"), TEXT("ScalePercent"), settings.scale);
    file.GetInt(TEXT("Panel"), TEXT("OpenWorkbench"), settings.home);
    FString value;
    if (file.GetString(TEXT("Panel"), TEXT("Shortcut"), value)) settings.shortcut = *value;
    if (file.GetString(TEXT("Panel"), TEXT("Language"), value)) settings.language = *value;
    if (file.GetString(TEXT("Panel"), TEXT("Pins"), value)) settings.pins = *value;
    return settings;
}

void WriteSettings(const std::wstring& path, const Settings& settings) {
    FConfigFile file;
    file.Read(path.c_str());
    file.SetString(TEXT("Panel"), TEXT("DimBackground"), settings.dim ? TEXT("1") : TEXT("0"));
    file.SetString(TEXT("Panel"), TEXT("HighContrastFocus"), settings.contrast ? TEXT("1") : TEXT("0"));
    file.SetString(TEXT("Panel"), TEXT("BackgroundTransparency"), *FString::FromInt(settings.transparency));
    file.SetString(TEXT("Panel"), TEXT("Shortcut"), settings.shortcut.c_str());
    file.SetString(TEXT("Panel"), TEXT("Language"), settings.language.c_str());
    file.SetString(TEXT("Panel"), TEXT("Pins"), settings.pins.c_str());
    file.SetString(TEXT("Panel"), TEXT("ScalePercent"), *FString::FromInt(settings.scale));
    file.SetString(TEXT("Panel"), TEXT("OpenWorkbench"), settings.home ? TEXT("1") : TEXT("0"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(path.c_str()), true);
    file.Write(path.c_str());
}

std::wstring FromUtf8(std::string_view bytes) {
    const FUTF8ToTCHAR text(bytes.data(), static_cast<int32>(bytes.size()));
    return {text.Get(), static_cast<size_t>(text.Length())};
}

std::wstring Fold(std::wstring_view value) {
    return *FString(static_cast<int32>(value.size()), value.data()).ToLower();
}

std::wstring ClipboardText() {
    FString value;
    FPlatformApplicationMisc::ClipboardPaste(value);
    return {*value, static_cast<size_t>(FMath::Min(value.Len(), 256))};
}
}
