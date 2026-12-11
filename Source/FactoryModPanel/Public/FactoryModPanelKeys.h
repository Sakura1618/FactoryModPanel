#pragma once

#include "FactoryModPanel.h"
#include <string>
#include <string_view>

// Stable INI names shared by the panel and Windows consumers. Display names never
// depend on the current UI language, so a saved shortcut survives a language change.
namespace FmpKeys {
inline constexpr uint32_t DefaultPanel = FMP_KEY_ALT | 0xc0;
inline constexpr uint32_t Modifiers = FMP_KEY_CTRL | FMP_KEY_ALT | FMP_KEY_SHIFT | FMP_KEY_WIN;

inline std::wstring KeyName(uint32_t key) {
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) return std::wstring(1, static_cast<wchar_t>(key));
    if (key >= 0x70 && key <= 0x87) return L"F" + std::to_wstring(key - 0x70 + 1);
    if (key >= 0x60 && key <= 0x69) return L"Num" + std::to_wstring(key - 0x60);
    static constexpr struct { uint32_t key; const wchar_t* name; } names[] = {
        {0x08,L"Backspace"},{0x09,L"Tab"},{0x0c,L"Clear"},{0x0d,L"Enter"},
        {0x13,L"Pause"},{0x14,L"CapsLock"},{0x20,L"Space"},{0x21,L"PageUp"},
        {0x22,L"PageDown"},{0x23,L"End"},{0x24,L"Home"},{0x25,L"Left"},{0x26,L"Up"},
        {0x27,L"Right"},{0x28,L"Down"},{0x2c,L"PrintScreen"},{0x2d,L"Insert"},{0x2e,L"Delete"},
        {0x5d,L"Menu"},{0x6a,L"NumMultiply"},{0x6b,L"NumAdd"},{0x6c,L"NumSeparator"},
        {0x6d,L"NumSubtract"},{0x6e,L"NumDecimal"},{0x6f,L"NumDivide"},{0x90,L"NumLock"},
        {0x91,L"ScrollLock"},{0xba,L"Semicolon"},{0xbb,L"Equals"},{0xbc,L"Comma"},{0xbd,L"Minus"},
        {0xbe,L"Period"},{0xbf,L"Slash"},{0xc0,L"`"},{0xdb,L"LeftBracket"},{0xdc,L"Backslash"},
        {0xdd,L"RightBracket"},{0xde,L"Quote"},{0xdf,L"OEM8"},{0xe2,L"OEM102"}
    };
    for (const auto& entry : names) if (entry.key == key) return entry.name;
    return {};
}

inline std::wstring Format(uint32_t chord) {
    if (chord & ~(Modifiers | 0xffu)) return {};
    const auto name = KeyName(chord & 0xff);
    if (name.empty()) return {};
    std::wstring result;
    if (chord & FMP_KEY_CTRL) result += L"Ctrl + ";
    if (chord & FMP_KEY_ALT) result += L"Alt + ";
    if (chord & FMP_KEY_SHIFT) result += L"Shift + ";
    if (chord & FMP_KEY_WIN) result += L"Win + ";
    return result + name;
}

inline bool Equals(std::wstring_view a, std::wstring_view b) {
    if (a.size() != b.size()) return false;
    const auto lower = [](wchar_t c) { return c >= L'A' && c <= L'Z' ? c + (L'a' - L'A') : c; };
    for (size_t i = 0; i < a.size(); ++i) if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

inline uint32_t Parse(std::wstring_view text) {
    uint32_t modifiers = 0;
    while (!text.empty()) {
        const auto separator = text.find(L'+');
        auto token = text.substr(0, separator);
        while (!token.empty() && token.front() == L' ') token.remove_prefix(1);
        while (!token.empty() && token.back() == L' ') token.remove_suffix(1);
        if (token.empty()) return 0;
        if (separator == text.npos) {
            for (uint32_t key = 8; key < 255; ++key) if (Equals(token, KeyName(key))) return modifiers | key;
            return 0;
        }
        uint32_t flag = 0;
        if (Equals(token,L"Ctrl")) flag = FMP_KEY_CTRL;
        else if (Equals(token,L"Alt")) flag = FMP_KEY_ALT;
        else if (Equals(token,L"Shift")) flag = FMP_KEY_SHIFT;
        else if (Equals(token,L"Win")) flag = FMP_KEY_WIN;
        if (!flag || (flag & modifiers)) return 0;
        modifiers |= flag;
        text.remove_prefix(separator + 1);
    }
    return 0;
}
}
