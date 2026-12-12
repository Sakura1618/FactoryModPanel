#pragma once
#include "PanelPlatform.h"

namespace Fmp::Platform {
Settings ReadSettings(const std::wstring& path) {
    Settings settings;
    const auto integer = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(L"Panel", key, fallback, path.c_str()));
    };
    settings.dim = integer(L"DimBackground", 1);
    settings.contrast = integer(L"HighContrastFocus", 0);
    settings.transparency = integer(L"BackgroundTransparency", 0);
    settings.legacyShortcut = integer(L"HotkeyIndex", 2);
    settings.scale = integer(L"ScalePercent", 100);
    settings.home = integer(L"OpenWorkbench", 0);
    wchar_t value[64];
    GetPrivateProfileStringW(L"Panel", L"Shortcut", L"", value, 64, path.c_str());
    settings.shortcut = value;
    GetPrivateProfileStringW(L"Panel", L"Language", L"en", value, 64, path.c_str());
    settings.language = value;
    wchar_t pins[12288];
    GetPrivateProfileStringW(L"Panel", L"Pins", L"", pins, 12288, path.c_str());
    settings.pins = pins;
    return settings;
}

void WriteSettings(const std::wstring& path, const Settings& s) {
    WritePrivateProfileStringW(L"Panel", L"DimBackground", s.dim ? L"1" : L"0", path.c_str());
    WritePrivateProfileStringW(L"Panel", L"HighContrastFocus", s.contrast ? L"1" : L"0", path.c_str());
    WritePrivateProfileStringW(L"Panel", L"BackgroundTransparency", std::to_wstring(s.transparency).c_str(), path.c_str());
    WritePrivateProfileStringW(L"Panel", L"Shortcut", s.shortcut.c_str(), path.c_str());
    WritePrivateProfileStringW(L"Panel", L"Language", s.language.c_str(), path.c_str());
    WritePrivateProfileStringW(L"Panel", L"Pins", s.pins.c_str(), path.c_str());
    WritePrivateProfileStringW(L"Panel", L"ScalePercent", std::to_wstring(s.scale).c_str(), path.c_str());
    WritePrivateProfileStringW(L"Panel", L"OpenWorkbench", s.home ? L"1" : L"0", path.c_str());
}

std::wstring FromUtf8(std::string_view bytes) {
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
    std::wstring text(n, L'\0');
    if (n) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), text.data(), n);
    return text;
}

std::wstring Fold(std::wstring_view value) {
    std::wstring text(value);
    CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
    return text;
}

std::wstring ClipboardText() {
    std::wstring text;
    if (OpenClipboard(nullptr)) {
        if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
            if (const auto* value = static_cast<const wchar_t*>(GlobalLock(data))) {
                text.assign(value, wcsnlen_s(value, std::min<size_t>(256, GlobalSize(data) / sizeof(wchar_t))));
                GlobalUnlock(data);
            }
        }
        CloseClipboard();
    }
    return text;
}
}
