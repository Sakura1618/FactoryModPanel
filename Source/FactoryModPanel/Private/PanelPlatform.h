#pragma once

#include <string>
#include <string_view>

// Only the file format, text conversion and clipboard service differ in the offline preview.
namespace Fmp::Platform {
struct Settings {
    int dim = 1, contrast = 0, transparency = 0, legacyShortcut = 2;
    int scale = 100, home = 0;
    std::wstring shortcut, language = L"en", pins;
};
Settings ReadSettings(const std::wstring& path);
void WriteSettings(const std::wstring& path, const Settings& settings);
std::wstring FromUtf8(std::string_view bytes);
std::wstring ClipboardText();
std::wstring Fold(std::wstring_view value);
}
