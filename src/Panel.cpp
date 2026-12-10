#include "Panel.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <tuple>
#include <utility>

namespace Fmp {
namespace {

constexpr float Width = 920, Height = 680, Sidebar = 218, NavHeight = 34;
constexpr float BodyInset = 24, RailWidth = 250, RailInset = 16, FieldHeight = 34;
constexpr float ChoiceWidth = 184, InputWidth = 208, ButtonWidth = 144;
constexpr float ButtonGap = 8, GroupButtonWidth = 120;
constexpr int MaxOptionsVisible = 7;
// Warm neutrals with a single accent, following the SFUIKit orange-grey palette.
constexpr uint32_t Shadow = 0x0b0a09, Edge = 0x5b5146;
constexpr uint32_t Header = 0x2c2925, Side = 0x1d1b18, Body = PanelBodyColor, Footer = 0x1f1d1a;
constexpr uint32_t Line = 0x413b34, LineSoft = 0x332f2a;
constexpr uint32_t Card = 0x2f2b27, CardHover = 0x3a342d, CardFocus = 0x423b32, CardOff = 0x292623;
constexpr uint32_t Quiet = 0x211f1c, QuietBar = 0x4d463d, Field = 0x1b1917;
constexpr uint32_t Hover = 0x38322b, Selected = 0x4b3625;
constexpr uint32_t Orange = 0xe59445, OrangeHi = 0xf7b06a, OrangeLo = 0x91633c;
constexpr uint32_t Ink = 0xf2ede3, Muted = 0xbdb5a7, Faint = 0x8f867a, Disabled = 0x6d655b, Knob = 0xfff7ea;
constexpr const wchar_t* Shortcuts[] = {L"Alt + `", L"F6", L"F7", L"F9", L"F10"};

enum Corners : unsigned { TopLeft = 1, TopRight = 2, BottomRight = 4, BottomLeft = 8, All = 15 };
enum class Align { Left, Center, Right };

// Languages offered by the game UI. The selector also lists any extra
// Localization/*.ini file a user adds.
struct KnownLanguage { const char* code; const wchar_t* name; };
constexpr KnownLanguage KnownLanguages[] = {
    {"en", L"English"}, {"zh-Hans", L"简体中文"}, {"fr", L"Français"}, {"it", L"Italiano"},
    {"de", L"Deutsch"}, {"es", L"Español (España)"}, {"ja", L"日本語"}, {"ko", L"한국어"},
    {"pl", L"Polski"}, {"pt-BR", L"Português (Brasil)"}, {"ru", L"Русский"},
    {"zh-Hant", L"繁體中文"}, {"uk", L"Українська"}};

// English is built in so the panel still works without the Localization folder.
struct DefaultText { const char* key; const wchar_t* value; };
constexpr DefaultText Defaults[] = {
    {"panel.title", L"Mod Panel"},
    {"nav.categories", L"Categories"},
    {"sml.category", L"Mod configurations"},
    {"sml.description", L"Settings from the game's Mods menu."},
    {"footer.scroll", L"Scroll with the mouse wheel"},
    {"input.paste", L"Paste"},
    {"input.clear", L"Clear"},
    {"input.cancel", L"Cancel"},
    {"input.apply", L"Apply"},
    {"input.hint", L"Click to enter"},
    {"page.noPages", L"No pages available"},
    {"page.failed", L"This mod could not load its page."},
    {"page.empty", L"This page has no controls."},
    {"row.on", L"On"},
    {"row.off", L"Off"},
    {"row.run", L"Run"},
    {"settings.category", L"Panel settings"},
    {"settings.back", L"Back to mods"},
    {"settings.transparency.label", L"Background transparency"},
    {"settings.transparency.description", L"Let the world show through the panel."},
    {"settings.title", L"Display & input"},
    {"settings.description", L"Customize the shared panel on this computer."},
    {"settings.section.display", L"Display"},
    {"settings.dim.label", L"Dim the world"},
    {"settings.dim.description", L"Reduce background brightness while the panel is open."},
    {"settings.contrast.label", L"High-contrast hover"},
    {"settings.contrast.description", L"Outline the control under the mouse pointer."},
    {"settings.language.label", L"Language"},
    {"settings.language.description", L"Switch the panel language. Other mods update on restart."},
    {"settings.language.follow", L"Follow game"},
    {"settings.section.input", L"Input"},
    {"settings.hotkey.label", L"Panel shortcut"},
    {"settings.hotkey.description", L"Open or close the panel while playing."}};

std::string Lower(std::string value) {
    for (char& ch : value) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return value;
}

std::string Narrow(std::wstring_view value) {
    std::string narrow;
    narrow.reserve(value.size());
    for (const wchar_t ch : value) narrow.push_back(ch >= 0x20 && ch < 0x7f ? static_cast<char>(ch) : '?');
    return narrow;
}

std::wstring Trim(std::wstring_view value) {
    const auto space = [](wchar_t ch) { return ch == L' ' || ch == L'\t' || ch == L'\r'; };
    size_t first = 0, last = value.size();
    while (first < last && space(value[first])) ++first;
    while (last > first && space(value[last - 1])) --last;
    return std::wstring(value.substr(first, last - first));
}

int KnownIndex(std::string_view code) {
    for (int i = 0; i < static_cast<int>(std::size(KnownLanguages)); ++i) {
        if (_stricmp(std::string(code).c_str(), KnownLanguages[i].code) == 0) return i;
    }
    return -1;
}

const wchar_t* KnownName(std::string_view code) {
    const int index = KnownIndex(code);
    return index < 0 ? nullptr : KnownLanguages[index].name;
}

std::wstring DecodeBytes(const std::string& bytes) {
    if (bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xff &&
        static_cast<unsigned char>(bytes[1]) == 0xfe) {
        std::wstring text((bytes.size() - 2) / 2, L'\0');
        for (size_t i = 0; i < text.size(); ++i) {
            text[i] = static_cast<wchar_t>(static_cast<unsigned char>(bytes[2 + i * 2]) |
                                           (static_cast<unsigned char>(bytes[3 + i * 2]) << 8));
        }
        return text;
    }
    size_t offset = 0;
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xef &&
        static_cast<unsigned char>(bytes[1]) == 0xbb && static_cast<unsigned char>(bytes[2]) == 0xbf) {
        offset = 3;
    }
    if (bytes.size() == offset) return {};
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data() + offset,
                                           static_cast<int>(bytes.size() - offset), nullptr, 0);
    if (length <= 0) return {};
    std::wstring text(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data() + offset,
                        static_cast<int>(bytes.size() - offset), text.data(), length);
    return text;
}

bool ReadBytes(const std::filesystem::path& path, std::string& bytes) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size < 0 || size > 1 << 20) return false;
    bytes.resize(static_cast<size_t>(size));
    file.seekg(0);
    if (!bytes.empty()) file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return file.good() || file.eof();
}

void ParseLocale(const std::string& bytes, std::unordered_map<std::string, std::wstring>& text) {
    const std::wstring content = DecodeBytes(bytes);
    size_t start = 0;
    while (start < content.size()) {
        size_t end = content.find(L'\n', start);
        if (end == std::wstring::npos) end = content.size();
        const std::wstring line = Trim(std::wstring_view(content).substr(start, end - start));
        start = end + 1;
        if (line.empty() || line[0] == L'#' || line[0] == L';' || line[0] == L'[') continue;
        const size_t equals = line.find(L'=');
        if (equals == std::wstring::npos) continue;
        const std::string key = Narrow(Trim(std::wstring_view(line).substr(0, equals)));
        if (key.empty()) continue;
        text[key] = Trim(std::wstring_view(line).substr(equals + 1));
    }
}

bool ValidId(const char* id) {
    const size_t length = id ? strnlen_s(id, 97) : 0;
    if (!length || length > 96) return false;
    return std::string_view(id, length).find_first_not_of(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") == std::string_view::npos;
}

std::wstring CopyText(const wchar_t* text, size_t limit) {
    if (!text) return {};
    size_t length = wcsnlen_s(text, limit);
    if (length && text[length - 1] >= 0xd800 && text[length - 1] <= 0xdbff) --length;
    std::wstring copy(text, length);
    for (auto& c : copy) if (c == L'\n' || c == L'\r' || c == L'\t') c = L' ';
    return copy;
}

std::wstring Widen(std::string_view value) {
    std::wstring result;
    result.reserve(value.size());
    for (const char ch : value) result.push_back(static_cast<unsigned char>(ch));
    return result;
}

Rect Inset(Rect r, float amount) {
    return {r.x + amount, r.y + amount, r.w - 2 * amount, r.h - 2 * amount};
}

void Fill(const Canvas& c, Rect r, uint32_t color, float opacity = 1) {
    c.rect(c.context, r, color, opacity);
}

void Outline(const Canvas& c, Rect r, uint32_t color, float thickness = 1) {
    Fill(c, {r.x, r.y, r.w, thickness}, color);
    Fill(c, {r.x, r.y + r.h - thickness, r.w, thickness}, color);
    Fill(c, {r.x, r.y, thickness, r.h}, color);
    Fill(c, {r.x + r.w - thickness, r.y, thickness, r.h}, color);
}

void Segment(const Canvas& c, Point a, Point b, uint32_t color, float thickness = 1.5f) {
    c.line(c.context, a, b, color, thickness);
}

// Rounded fill. The corners are stepped one pixel row at a time so the shape
// stays identical in the game canvas and in the offline preview.
void Round(const Canvas& c, Rect r, float radius, uint32_t color, float opacity = 1) {
    if (r.w <= 0 || r.h <= 0) return;
    const float rad = std::max(0.0f, std::min({radius, r.w * 0.5f, r.h * 0.5f}));
    const int steps = static_cast<int>(std::ceil(rad));
    if (steps <= 0) {
        Fill(c, r, color, opacity);
        return;
    }
    for (int i = 0; i < steps; ++i) {
        const float dy = rad - (i + 0.5f);
        const float inset = rad - std::sqrt(std::max(0.0f, rad * rad - dy * dy));
        Fill(c, {r.x + inset, r.y + i, r.w - 2 * inset, 1}, color, opacity);
        const float bottom = r.y + r.h - 1 - i;
        if (bottom >= r.y + steps) Fill(c, {r.x + inset, bottom, r.w - 2 * inset, 1}, color, opacity);
    }
    if (r.h - 2 * steps > 0) Fill(c, {r.x, r.y + steps, r.w, r.h - 2 * steps}, color, opacity);
}

// Chamfered fill. The listed corners are cut at 45 degrees.
void Cut(const Canvas& c, Rect r, float size, uint32_t color, float opacity = 1, unsigned corners = All) {
    if (r.w <= 0 || r.h <= 0) return;
    const int steps = static_cast<int>(std::max(0.0f, std::min({size, r.w * 0.5f, r.h * 0.5f})));
    if (steps <= 0) {
        Fill(c, r, color, opacity);
        return;
    }
    for (int i = 0; i < steps; ++i) {
        const float inset = static_cast<float>(steps - i);
        const float left = (corners & TopLeft) ? inset : 0.0f;
        const float right = (corners & TopRight) ? inset : 0.0f;
        Fill(c, {r.x + left, r.y + i, r.w - left - right, 1}, color, opacity);
        const float bottom = r.y + r.h - 1 - i;
        if (bottom < r.y + steps) continue;
        const float lowLeft = (corners & BottomLeft) ? inset : 0.0f;
        const float lowRight = (corners & BottomRight) ? inset : 0.0f;
        Fill(c, {r.x + lowLeft, bottom, r.w - lowLeft - lowRight, 1}, color, opacity);
    }
    if (r.h - 2 * steps > 0) Fill(c, {r.x, r.y + steps, r.w, r.h - 2 * steps}, color, opacity);
}

// A chamfered shape with a border of the given thickness.
void Box(const Canvas& c, Rect r, float cut, uint32_t fill, uint32_t border, float borderWidth = 1,
         unsigned corners = All) {
    Cut(c, r, cut, border, 1, corners);
    Cut(c, Inset(r, borderWidth), std::max(0.0f, cut - borderWidth), fill, 1, corners);
}

float TextWidth(const Canvas& c, std::wstring_view value, float size) {
    return c.measure(c.context, value, size).x;
}

std::wstring Fit(const Canvas& c, std::wstring_view value, float size, float available) {
    if (value.empty() || available <= 0) return {};
    if (TextWidth(c, value, size) <= available) return std::wstring(value);

    size_t low = 0, high = value.size();
    while (low < high) {
        const size_t next = (low + high + 1) / 2;
        const std::wstring trial = std::wstring(value.substr(0, next)) + L"…";
        if (TextWidth(c, trial, size) <= available) low = next;
        else high = next - 1;
    }
    if (low && value[low - 1] >= 0xd800 && value[low - 1] <= 0xdbff) --low;
    return std::wstring(value.substr(0, low)) + L"…";
}

void Label(const Canvas& c, Rect box, std::wstring_view value, float size, uint32_t color,
           Align align = Align::Left) {
    const std::wstring text = Fit(c, value, size, box.w);
    if (text.empty()) return;
    const float width = TextWidth(c, text, size);
    const float inset = align == Align::Center ? (box.w - width) * 0.5f
                       : align == Align::Right ? box.w - width : 0.0f;
    c.text(c.context, {box.x + inset, box.y + (box.h - size) * 0.5f}, text, size, color);
}

void Chevron(const Canvas& c, Point p, bool down, uint32_t color, float thickness = 1.6f) {
    const float tip = down ? 2.0f : -2.0f;
    Segment(c, {p.x - 4, p.y - tip}, {p.x, p.y + tip}, color, thickness);
    Segment(c, {p.x, p.y + tip}, {p.x + 4, p.y - tip}, color, thickness);
}

void Gear(const Canvas& c, Point center, uint32_t color) {
    constexpr float tau = 6.2831853f;
    Point first{}, previous{};
    for (int i = 0; i < 32; ++i) {
        const float angle = (i + 0.5f) * tau / 32;
        const float radius = i % 4 < 2 ? 10.0f : 7.5f;
        const Point point{center.x + radius * std::cos(angle), center.y + radius * std::sin(angle)};
        if (i) Segment(c, previous, point, color, 1.7f);
        else first = point;
        previous = point;
    }
    Segment(c, previous, first, color, 1.7f);
    Round(c, {center.x - 3, center.y - 3, 6, 6}, 3, color);
}

void Check(const Canvas& c, Point p, float size, uint32_t color, float thickness = 2) {
    Segment(c, {p.x - size, p.y}, {p.x - size * 0.3f, p.y + size * 0.7f}, color, thickness);
    Segment(c, {p.x - size * 0.3f, p.y + size * 0.7f}, {p.x + size, p.y - size * 0.7f}, color, thickness);
}

// A quiet placeholder glyph for pages without content.
void EmptyGlyph(const Canvas& c, Point at, uint32_t accent) {
    Box(c, {at.x - 22, at.y, 44, 44}, 6, Quiet, Line);
    Fill(c, {at.x - 11, at.y + 15, 22, 2}, accent);
    Fill(c, {at.x - 11, at.y + 21, 16, 2}, Faint);
    Fill(c, {at.x - 11, at.y + 27, 19, 2}, Faint);
}

void Scrollbar(const Canvas& c, Rect area, int first, int last, int total) {
    if (total <= 0 || last - first >= total) return;
    const float height = std::max(18.0f, area.h * (last - first) / total);
    const int remaining = std::max(1, total - (last - first));
    Round(c, area, area.w * 0.5f, Line);
    Round(c, {area.x, area.y + (area.h - height) * first / remaining, area.w, height}, area.w * 0.5f, Faint);
}

Rect Rail(Rect row, bool paired, uint32_t type) {
    if (paired) return {row.x + 12, row.y + row.h - FieldHeight - 8, row.w - 24, FieldHeight};
    const float width = type == FMP_SEGMENTED ? 320.0f : RailWidth;
    return {row.x + row.w - RailInset - width, row.y, width, row.h};
}

Rect Track(Rect rail) {
    return {rail.x, rail.y + rail.h * 0.5f - 3, rail.w - 86 - 16, 6};
}

Rect RightField(Rect rail, float width) {
    return {rail.x + rail.w - width, rail.y + (rail.h - FieldHeight) / 2, width, FieldHeight};
}

void DrawButton(const Canvas& c, Rect button, std::wstring_view text, bool enabled, bool hover,
                bool highContrast = false) {
    const bool outline = highContrast && hover;
    Box(c, button, 5, enabled ? (hover ? 0x6b4a2c : 0x57402b) : 0x2c2825,
        outline ? Ink : enabled ? (hover ? OrangeHi : OrangeLo) : Line, outline ? 2.0f : 1.0f);
    if (enabled && !outline) Fill(c, {button.x + 7, button.y + 1, button.w - 14, 1}, 0x80603f);
    Label(c, Inset(button, 6), text, 15, enabled ? Ink : Muted, Align::Center);
}

std::wstring Number(double value) {
    wchar_t number[48]{};
    swprintf_s(number, L"%.6g", value);
    return number;
}

double Snap(double value, double min, double max, double step) {
    value = std::clamp(value, min, max);
    if (value == max) return max;
    return std::clamp(min + std::round((value - min) / step) * step, min, max);
}

struct Transform {
    const Canvas& screen;
    float x, y, scale;
    Point ToScreen(Point p) const { return {x + p.x * scale, y + p.y * scale}; }
    static void DrawRect(void* context, Rect rect, uint32_t rgb, float opacity) {
        const auto& t = *static_cast<Transform*>(context);
        const Point p = t.ToScreen({rect.x, rect.y});
        t.screen.rect(t.screen.context, {p.x, p.y, rect.w * t.scale, rect.h * t.scale}, rgb, opacity);
    }
    static void DrawLine(void* context, Point a, Point b, uint32_t rgb, float thickness) {
        const auto& t = *static_cast<Transform*>(context);
        t.screen.line(t.screen.context, t.ToScreen(a), t.ToScreen(b), rgb, thickness * t.scale);
    }
    static void DrawText(void* context, Point p, std::wstring_view text, float size, uint32_t rgb) {
        const auto& t = *static_cast<Transform*>(context);
        t.screen.text(t.screen.context, t.ToScreen(p), text, size * t.scale, rgb);
    }
    static Point Measure(void* context, std::wstring_view text, float size) {
        const auto& t = *static_cast<Transform*>(context);
        const Point p = t.screen.measure(t.screen.context, text, size * t.scale);
        return {p.x / t.scale, p.y / t.scale};
    }
};
}

bool Rect::Contains(Point p) const {
    return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
}

float Panel::Row::Height() const {
    if (type == FMP_SECTION) return 40;
    if (paired) return description.empty() ? 86.0f : 108.0f;
    return description.empty() ? 52.0f : 68.0f;
}

bool Panel::Row::Actionable() const {
    return !disabled && ((type >= FMP_TOGGLE && type <= FMP_INPUT) || type == FMP_STEPPER || type == FMP_SEGMENTED);
}

void Panel::Configure(std::wstring path, std::wstring gameLanguage, std::wstring localization,
                      void (*playSound)(Sound)) {
    config_ = std::move(path);
    playSound_ = playSound;
    languageOverride_ = "en";
    LoadLocales(localization);
    if (!config_.empty()) {
        dim_ = GetPrivateProfileIntW(L"Panel", L"DimBackground", 1, config_.c_str()) != 0;
        highContrast_ = GetPrivateProfileIntW(L"Panel", L"HighContrastFocus", 0, config_.c_str()) != 0;
        transparency_ = std::clamp(static_cast<int>(GetPrivateProfileIntW(
            L"Panel", L"BackgroundTransparency", 0, config_.c_str())), 0, 100);
        wchar_t value[32]{};
        GetPrivateProfileStringW(L"Panel", L"Shortcut", L"", value, static_cast<DWORD>(std::size(value)), config_.c_str());
        const auto shortcut = std::find_if(std::begin(Shortcuts), std::end(Shortcuts), [&](const wchar_t* label) {
            return std::wstring_view(value) == label;
        });
        if (shortcut != std::end(Shortcuts)) {
            shortcut_ = static_cast<Shortcut>(shortcut - std::begin(Shortcuts));
        } else if (!*value) {
            // The old default F9 migrates; choices that differed from it still work.
            constexpr Shortcut legacy[] = {Shortcut::F6, Shortcut::F7, Shortcut::AltGrave, Shortcut::F10};
            const auto index = GetPrivateProfileIntW(L"Panel", L"HotkeyIndex", 2, config_.c_str());
            if (index < std::size(legacy)) shortcut_ = legacy[index];
        }
        wchar_t language[64]{};
        GetPrivateProfileStringW(L"Panel", L"Language", L"en", language, static_cast<DWORD>(std::size(language)),
                                 config_.c_str());
        const std::string code = Narrow(language);
        if (Lower(code) == "system") languageOverride_.clear();
        else if (const Locale* locale = FindLocale(code)) languageOverride_ = locale->code;
    }
    SetLanguage(std::move(gameLanguage));
    FmpPage page{};
    page.size = sizeof(page);
    page.mod_id = "FactoryModPanel";
    page.page_id = "display";
    page.category_id = "FactoryModPanel.settings";
    page.category = Text("settings.category");
    page.title = Text("settings.title");
    page.description = Text("settings.description");
    page.category_order = -1000;
    page.user_data = this;
    page.build = BuildSettings;
    page.on_event = ChangeSetting;
    Register(&page);
}

void Panel::SetLanguage(std::wstring gameLanguage) {
    if (!gameLanguage.empty()) gameLanguage_ = std::move(gameLanguage);
    ApplyLanguage();
}

void Panel::ApplyLanguage() {
    const std::string requested = languageOverride_.empty() ? MatchLanguage(gameLanguage_) : languageOverride_;
    const std::string code = ResolveLanguage(requested);
    if (code == localeCode_ && Widen(code) == language_) return;
    localeCode_ = code;
    language_ = Widen(code);
    UpdateSettingsPage();
    navDirty_ = dirty_ = true;
}

void Panel::UpdateSettingsPage() {
    for (auto& item : pages_) {
        if (!item.build) {
            item.category = Text("sml.category");
            item.description = Text("sml.description");
        }
    }
    const int settings = Find("FactoryModPanel", "display");
    if (settings < 0) return;
    Page& page = pages_[settings];
    page.category = Text("settings.category");
    page.title = Text("settings.title");
    page.description = Text("settings.description");
}

void Panel::LoadLocales(const std::wstring& directory) {
    locales_.clear();
    Locale english;
    english.code = "en";
    english.name = L"English";
    for (const DefaultText& entry : Defaults) english.text[entry.key] = entry.value;
    locales_.push_back(std::move(english));

    if (!directory.empty()) {
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(directory, error)) {
            if (error) break;
            if (!entry.is_regular_file(error)) continue;
            if (Lower(Narrow(entry.path().extension().wstring())) != ".ini") continue;
            const std::string code = Narrow(entry.path().stem().wstring());
            if (code.empty() || code.size() > 32) continue;
            std::string bytes;
            if (!ReadBytes(entry.path(), bytes)) continue;
            std::unordered_map<std::string, std::wstring> text;
            ParseLocale(bytes, text);
            if (text.empty()) continue;
            if (Lower(code) == "en") {
                for (auto& [key, value] : text) locales_[0].text[key] = std::move(value);
                if (const auto name = locales_[0].text.find("language.name");
                    name != locales_[0].text.end() && !name->second.empty()) {
                    locales_[0].name = name->second;
                }
                continue;
            }
            Locale locale;
            locale.code = code;
            locale.text = std::move(text);
            if (const auto name = locale.text.find("language.name");
                name != locale.text.end() && !name->second.empty()) {
                locale.name = name->second;
            } else if (const wchar_t* known = KnownName(code)) {
                locale.name = known;
            } else {
                locale.name = Widen(code);
            }
            locales_.push_back(std::move(locale));
        }
    }
    std::stable_sort(locales_.begin(), locales_.end(), [](const Locale& a, const Locale& b) {
        const int left = KnownIndex(a.code), right = KnownIndex(b.code);
        const int leftRank = left < 0 ? static_cast<int>(std::size(KnownLanguages)) : left;
        const int rightRank = right < 0 ? static_cast<int>(std::size(KnownLanguages)) : right;
        return leftRank != rightRank ? leftRank < rightRank : _stricmp(a.code.c_str(), b.code.c_str()) < 0;
    });
    localeCode_ = "en";
    language_ = L"en";
}

const Locale* Panel::FindLocale(std::string_view code) const {
    for (const Locale& locale : locales_) {
        if (locale.code == code) return &locale;
    }
    const std::string lower = Lower(std::string(code));
    for (const Locale& locale : locales_) {
        if (Lower(locale.code) == lower) return &locale;
    }
    return nullptr;
}

std::string Panel::MatchLanguage(std::wstring_view game) const {
    const std::string key = Lower(Narrow(game));
    if (key.empty()) return ResolveLanguage("en");
    // Unreal reports Chinese and Portuguese with several regional spellings.
    if (key == "zh-tw" || key == "zh-hk" || key.rfind("zh-hant", 0) == 0) return ResolveLanguage("zh-Hant");
    if (key.rfind("zh", 0) == 0) return ResolveLanguage("zh-Hans");
    if (key.rfind("pt", 0) == 0) return ResolveLanguage("pt-BR");
    if (key.rfind("es", 0) == 0) return ResolveLanguage("es");
    for (const Locale& locale : locales_) {
        const std::string code = Lower(locale.code);
        if (key == code) return locale.code;
        if (key.rfind(code + '-', 0) == 0) return locale.code;
        const size_t dash = code.find('-');
        if (dash != std::string::npos && key == code.substr(0, dash)) return locale.code;
    }
    return ResolveLanguage("en");
}

std::string Panel::ResolveLanguage(std::string_view code) const {
    if (const Locale* locale = FindLocale(code)) return locale->code;
    if (const Locale* english = FindLocale("en")) return english->code;
    return "en";
}

const wchar_t* Panel::Text(const char* key) const {
    if (const Locale* locale = FindLocale(localeCode_)) {
        const auto found = locale->text.find(key);
        if (found != locale->text.end()) return found->second.c_str();
    }
    for (const DefaultText& entry : Defaults) {
        if (std::strcmp(entry.key, key) == 0) return entry.value;
    }
    return L"";
}

void Panel::BuildSettings(void* data, const FmpWriter* writer) {
    const auto& panel = *static_cast<Panel*>(data);
    FmpRow row{};
    row.size = sizeof(row);
    row.type = FMP_SECTION;
    row.label = panel.Text("settings.section.display");
    writer->add(writer->context, &row);
    row.type = FMP_TOGGLE;
    row.id = "dim";
    row.label = panel.Text("settings.dim.label");
    row.description = panel.Text("settings.dim.description");
    row.value = panel.Dimmed();
    writer->add(writer->context, &row);
    FmpRow transparency{};
    transparency.size = sizeof(transparency);
    transparency.type = FMP_SLIDER;
    transparency.id = "transparency";
    transparency.label = panel.Text("settings.transparency.label");
    transparency.description = panel.Text("settings.transparency.description");
    transparency.maximum = 100;
    transparency.step = 1;
    transparency.value = panel.transparency_;
    transparency.unit = L"%";
    writer->add(writer->context, &transparency);
    row.id = "contrast";
    row.label = panel.Text("settings.contrast.label");
    row.description = panel.Text("settings.contrast.description");
    row.value = panel.HighContrast();
    writer->add(writer->context, &row);
    row.type = FMP_CHOICE;
    row.id = "language";
    row.label = panel.Text("settings.language.label");
    row.description = panel.Text("settings.language.description");
    std::vector<const wchar_t*> languages;
    languages.push_back(panel.Text("settings.language.follow"));
    int selected = 0;
    for (size_t i = 0; i < panel.locales_.size(); ++i) {
        languages.push_back(panel.locales_[i].name.c_str());
        if (panel.locales_[i].code == panel.languageOverride_) selected = static_cast<int>(i) + 1;
    }
    row.choices = languages.data();
    row.choice_count = static_cast<uint32_t>(languages.size());
    row.value = selected;
    writer->add(writer->context, &row);
    row.type = FMP_SECTION;
    row.id = nullptr;
    row.label = panel.Text("settings.section.input");
    row.description = nullptr;
    writer->add(writer->context, &row);
    row.type = FMP_CHOICE;
    row.id = "hotkey";
    row.label = panel.Text("settings.hotkey.label");
    row.description = panel.Text("settings.hotkey.description");
    row.value = static_cast<int>(panel.shortcut_);
    row.choices = Shortcuts;
    row.choice_count = static_cast<uint32_t>(std::size(Shortcuts));
    writer->add(writer->context, &row);
}

void Panel::ChangeSetting(void* data, const FmpEvent* event) {
    auto& panel = *static_cast<Panel*>(data);
    const std::string_view id(event->row_id);
    if (id == "dim") panel.dim_ = event->value != 0;
    if (id == "transparency") panel.transparency_ = static_cast<int>(event->value);
    if (id == "contrast") panel.highContrast_ = event->value != 0;
    if (id == "language") {
        const int option = static_cast<int>(event->value);
        panel.languageOverride_.clear();
        if (option > 0 && option <= static_cast<int>(panel.locales_.size())) {
            panel.languageOverride_ = panel.locales_[option - 1].code;
        }
        panel.SetLanguage({});
    }
    if (id == "hotkey") panel.shortcut_ = static_cast<Shortcut>(event->value);
    panel.SaveSettings();
}

void Panel::SaveSettings() const {
    if (config_.empty()) return;
    WritePrivateProfileStringW(L"Panel", L"DimBackground", dim_ ? L"1" : L"0", config_.c_str());
    WritePrivateProfileStringW(L"Panel", L"BackgroundTransparency", std::to_wstring(transparency_).c_str(), config_.c_str());
    WritePrivateProfileStringW(L"Panel", L"HighContrastFocus", highContrast_ ? L"1" : L"0", config_.c_str());
    WritePrivateProfileStringW(L"Panel", L"Shortcut", Shortcuts[static_cast<int>(shortcut_)], config_.c_str());
    const std::wstring language = languageOverride_.empty() ? L"system" : Widen(languageOverride_);
    WritePrivateProfileStringW(L"Panel", L"Language", language.c_str(), config_.c_str());
}

int Panel::Find(const char* mod, const char* id) const {
    const auto found = std::find_if(pages_.begin(), pages_.end(), [=](const Page& page) {
        return page.mod == mod && page.id == id;
    });
    return found == pages_.end() ? -1 : static_cast<int>(found - pages_.begin());
}

FmpResult Panel::Register(const FmpPage* page) {
    if (building_) return FMP_BUSY;
    if (!page || page->size < sizeof(FmpPage) || !ValidId(page->mod_id) || !ValidId(page->page_id) ||
        !ValidId(page->category_id) || !page->category || !*page->category || !page->title || !*page->title ||
        !page->build) return FMP_INVALID_ARGUMENT;
    if (Find(page->mod_id, page->page_id) >= 0) return FMP_ALREADY_REGISTERED;
    if (std::strcmp(page->mod_id, "FactoryModPanel.SML") == 0) return FMP_INVALID_ARGUMENT;
    const auto title = CopyText(page->title, 100);
    const auto category = CopyText(page->category, 85);
    for (const Page& existing : pages_) {
        if (existing.group == page->category_id &&
            (existing.category != category || existing.groupOrder != page->category_order)) return FMP_INVALID_ARGUMENT;
    }
    pages_.push_back({page->mod_id, page->page_id, page->category_id, category, title,
                      CopyText(page->description, 320), page->category_order, page->page_order,
                      page->user_data, page->build, page->on_event});
    navDirty_ = true;
    return FMP_OK;
}

FmpResult Panel::Unregister(const char* mod, const char* id) {
    if (building_) return FMP_BUSY;
    if (!ValidId(mod) || !ValidId(id) || std::strcmp(mod, "FactoryModPanel") == 0) return FMP_INVALID_ARGUMENT;
    const int index = Find(mod, id);
    if (index < 0) return FMP_NOT_FOUND;
    const std::string group = pages_[index].group;
    pages_.erase(pages_.begin() + index);
    if (std::none_of(pages_.begin(), pages_.end(), [&](const Page& page) { return page.group == group; })) {
        folded_.erase(group);
    }
    if (index == returnPage_) {
        returnPage_ = -1;
        returnRow_ = returnNav_ = 0;
    } else if (index < returnPage_) --returnPage_;
    if (index == current_) SelectIndex(-1);
    else if (index < current_) --current_;
    navDirty_ = true;
    hits_.clear();
    return FMP_OK;
}

FmpResult Panel::Refresh(const char* mod, const char* id) {
    if (building_) return FMP_BUSY;
    if (!ValidId(mod) || !ValidId(id)) return FMP_INVALID_ARGUMENT;
    const int index = Find(mod, id);
    if (index < 0) return FMP_NOT_FOUND;
    if (index == current_) dirty_ = true;
    return FMP_OK;
}

FmpResult Panel::Select(const char* mod, const char* id) {
    if (building_) return FMP_BUSY;
    if (!mod && !id) return FMP_OK;
    if (!ValidId(mod) || !ValidId(id)) return FMP_INVALID_ARGUMENT;
    const int index = Find(mod, id);
    if (index < 0) return FMP_NOT_FOUND;
    SelectIndex(index);
    return FMP_OK;
}

FmpResult Panel::Block(const char* mod, bool blocked) {
    if (building_) return FMP_BUSY;
    if (!ValidId(mod)) return FMP_INVALID_ARGUMENT;
    if (blocked) blockers_.insert(mod);
    else blockers_.erase(mod);
    return FMP_OK;
}

void Panel::SelectIndex(int index) {
    FinishInput(false);
    if (IsSettings(index) && !IsSettings(current_)) {
        returnPage_ = current_;
        returnRow_ = rowFirst_;
        returnNav_ = navFirst_;
    }
    current_ = index;
    editorFailed_ = false;
    if (current_ >= 0) folded_.erase(pages_[current_].group);
    rowFirst_ = 0;
    picker_ = drag_ = -1;
    focus_.reset();
    hits_.clear();
    navDirty_ = dirty_ = true;
}

void Panel::SetStandardPages(const std::vector<std::pair<std::string, std::wstring>>& mods) {
    constexpr const char* owner = "FactoryModPanel.SML";
    for (int i = static_cast<int>(pages_.size()) - 1; i >= 0; --i) {
        if (!pages_[i].build && std::none_of(mods.begin(), mods.end(),
            [&](const auto& mod) { return mod.first == pages_[i].id; })) {
            const auto id = pages_[i].id;
            Unregister(owner, id.c_str());
        }
    }
    for (const auto& [id, name] : mods) {
        const int existing = Find(owner, id.c_str());
        if (existing >= 0) {
            if (pages_[existing].title != name) {
                pages_[existing].title = name;
                navDirty_ = true;
            }
        } else if (ValidId(id.c_str())) {
            pages_.push_back({owner, id, "FactoryModPanel.standard", Text("sml.category"), name,
                              Text("sml.description"), 10000, 0, nullptr, nullptr, nullptr});
            navDirty_ = true;
        }
    }
}

std::string_view Panel::StandardMod() const {
    if (current_ < 0 || pages_[current_].build) return {};
    return pages_[current_].id;
}

Rect Panel::EditorBounds() const {
    return {frame_.x + bodyArea_.x * scale_, frame_.y + bodyArea_.y * scale_,
            bodyArea_.w * scale_, bodyArea_.h * scale_};
}

bool Panel::IsSettings(int index) const {
    return index >= 0 && index < static_cast<int>(pages_.size()) &&
           pages_[index].mod == "FactoryModPanel" && pages_[index].id == "display";
}

void Panel::ToggleSettings() {
    Play(Sound::Move);
    if (IsSettings(current_)) {
        SelectIndex(returnPage_);
        rowFirst_ = returnRow_;
        navFirst_ = returnNav_;
        focus_ = Focus{Target::Settings};
    } else {
        SelectIndex(Find("FactoryModPanel", "display"));
    }
}

float Panel::BackgroundAlpha() const {
    const bool preview = IsSettings(current_) && drag_ >= 0 && rows_[drag_].id == "transparency";
    return 1.0f - static_cast<float>(preview ? dragValue_ : transparency_) / 100.0f;
}

void Panel::OnOpen() {
    if (current_ >= 0) folded_.erase(pages_[current_].group);
    navDirty_ = dirty_ = true;
}

void Panel::OnClose() {
    FinishInput(false);
    picker_ = drag_ = -1;
    hits_.clear();
    hovered_.reset();
    lastPointer_.reset();
    keyboardFocus_ = false;
    frame_ = {};
}

void Panel::Clear() {
    OnClose();
    pages_.clear();
    nav_.clear();
    rows_.clear();
    folded_.clear();
    blockers_.clear();
    current_ = returnPage_ = -1;
    returnRow_ = returnNav_ = rowFirst_ = navFirst_ = 0;
    focus_.reset();
}

void Panel::RebuildNav() {
    navDirty_ = false;
    std::vector<int> order;
    for (int i = 0; i < static_cast<int>(pages_.size()); ++i) {
        if (!IsSettings(i)) order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        const Page& first = pages_[a];
        const Page& second = pages_[b];
        return std::tie(first.groupOrder, first.category, first.group, first.pageOrder, first.title, first.mod, first.id) <
               std::tie(second.groupOrder, second.category, second.group, second.pageOrder, second.title, second.mod, second.id);
    });
    if (current_ < 0 && !order.empty()) {
        current_ = order.front();
        folded_.erase(pages_[current_].group);
        dirty_ = true;
    }
    if (focus_ && focus_->target == Target::Nav) focus_.reset();
    nav_.clear();
    int selected = -1;
    std::string previous;
    for (const int index : order) {
        const Page& page = pages_[index];
        if (page.group != previous) {
            if (current_ >= 0 && pages_[current_].group == page.group) selected = static_cast<int>(nav_.size());
            nav_.push_back({page.category, page.group, -1});
            previous = page.group;
        }
        if (folded_.contains(page.group)) continue;
        if (index == current_) selected = static_cast<int>(nav_.size());
        nav_.push_back({page.title, page.group, index});
    }
    RevealNav(selected);
}

bool Panel::HasControlId(std::string_view id) const {
    return std::any_of(rows_.begin(), rows_.end(), [&](const Row& row) {
        return row.id == id || std::any_of(row.buttons.begin(), row.buttons.end(), [&](const Button& button) {
            return button.id == id;
        });
    });
}

FmpResult Panel::AddRow(void* context, const FmpRow* row) {
    if (!context) return FMP_INVALID_ARGUMENT;
    auto& panel = *static_cast<Panel*>(context);
    if (!panel.building_) return FMP_BUSY;
    if (!row || row->size < offsetof(FmpRow, text) || row->type > FMP_SEGMENTED ||
        (row->type >= FMP_INPUT && row->size < offsetof(FmpRow, buttons)) || !row->label || !*row->label ||
        panel.rows_.size() >= 512) return FMP_INVALID_ARGUMENT;

    Row next;
    next.type = row->type;
    next.label = CopyText(row->label, 192);
    next.description = CopyText(row->description, 320);
    next.disabled = row->disabled != 0;
    const bool hasEvent = panel.pages_[panel.current_].event != nullptr;
    if (next.type == FMP_STEPPER || next.type == FMP_SEGMENTED ||
        (row->type >= FMP_TOGGLE && row->type <= FMP_INPUT)) {
        if (!ValidId(row->id) || panel.HasControlId(row->id)) return FMP_INVALID_ARGUMENT;
        next.id = row->id;
        next.disabled |= !hasEvent;
    }
    switch (row->type) {
    case FMP_BUTTON:
        next.button = CopyText(row->button_text, 80);
        break;
    case FMP_BUTTON_ROW:
        if (row->size < offsetof(FmpRow, unit) || !row->buttons || row->button_count < 2 || row->button_count > 4) {
            return FMP_INVALID_ARGUMENT;
        }
        next.disabled |= !hasEvent;
        for (uint32_t i = 0; i < row->button_count; ++i) {
            const auto& button = row->buttons[i];
            if (!ValidId(button.id) || !button.text || !*button.text || panel.HasControlId(button.id) ||
                std::any_of(next.buttons.begin(), next.buttons.end(), [&](const Button& existing) {
                    return existing.id == button.id;
                })) return FMP_INVALID_ARGUMENT;
            next.buttons.push_back({button.id, CopyText(button.text, 80), next.disabled || button.disabled != 0});
        }
        break;
    case FMP_TOGGLE:
        next.value = std::isfinite(row->value) && row->value != 0.0;
        break;
    case FMP_SLIDER:
    case FMP_STEPPER:
        if (!std::isfinite(row->minimum) || !std::isfinite(row->maximum) || !std::isfinite(row->step) ||
            !std::isfinite(row->value) || row->minimum >= row->maximum || row->step <= 0.0 ||
            !std::isfinite((row->maximum - row->minimum) / row->step)) return FMP_INVALID_ARGUMENT;
        next.minimum = row->minimum;
        next.maximum = row->maximum;
        next.step = row->step;
        next.value = std::clamp(row->value, row->minimum, row->maximum);
        if (row->size >= offsetof(FmpRow, unit) + sizeof(row->unit)) next.unit = CopyText(row->unit, 16);
        break;
    case FMP_CHOICE:
    case FMP_SEGMENTED:
        if (row->type == FMP_SEGMENTED && (row->choice_count < 2 || row->choice_count > 4)) return FMP_INVALID_ARGUMENT;
        if (!row->choices || !row->choice_count || row->choice_count > 64 || !std::isfinite(row->value)) {
            return FMP_INVALID_ARGUMENT;
        }
        for (uint32_t i = 0; i < row->choice_count; ++i) {
            if (!row->choices[i] || !*row->choices[i]) return FMP_INVALID_ARGUMENT;
            next.choices.push_back(CopyText(row->choices[i], 100));
        }
        next.value = std::floor(std::clamp(row->value, 0.0, static_cast<double>(row->choice_count - 1)));
        break;
    case FMP_INPUT:
        next.textLimit = row->text_limit ? std::min(row->text_limit, 256u) : 64u;
        next.text = CopyText(row->text, next.textLimit);
        next.inputFlags = row->input_flags;
        break;
    case FMP_PROGRESS:
        if (!std::isfinite(row->value)) return FMP_INVALID_ARGUMENT;
        next.value = std::clamp(row->value, 0.0, 1.0);
        next.text = CopyText(row->text, 80);
        break;
    default:
        break;
    }
    panel.rows_.push_back(std::move(next));
    return FMP_OK;
}

FmpResult Panel::AddPair(void* context, const FmpRow* left, const FmpRow* right) {
    if (!context) return FMP_INVALID_ARGUMENT;
    auto& panel = *static_cast<Panel*>(context);
    if (!panel.building_) return FMP_BUSY;
    for (const auto* row : {left, right}) {
        if (!row || row->size < offsetof(FmpRow, text) || row->type == FMP_SECTION || row->type == FMP_BUTTON_ROW) {
            return FMP_INVALID_ARGUMENT;
        }
    }
    const size_t first = panel.rows_.size();
    auto result = AddRow(context, left);
    if (result != FMP_OK) return result;
    result = AddRow(context, right);
    if (result != FMP_OK) {
        panel.rows_.pop_back();
        return result;
    }
    panel.rows_[first].paired = panel.rows_[first].pairStart = true;
    panel.rows_[first + 1].paired = true;
    return FMP_OK;
}

void Panel::RebuildRows() {
    dirty_ = false;
    failed_ = false;
    hits_.clear();
    std::string focusId;
    if (focus_ && (focus_->target == Target::Row || focus_->target == Target::Button)) {
        const Row& row = rows_[focus_->index];
        focusId = focus_->target == Target::Button ? row.buttons[focus_->button].id : row.id;
        focus_.reset();
    }
    rows_.clear();
    if (current_ < 0 || !pages_[current_].build) { rowFirst_ = 0; return; }

    const Page& page = pages_[current_];
    const FmpWriter writer{sizeof(FmpWriter), this, AddRow, language_.c_str(), AddPair};
    building_ = true;
    try {
        page.build(page.data, &writer);
    } catch (...) {
        rows_.clear();
        failed_ = true;
    }
    building_ = false;

    rowFirst_ = std::clamp(rowFirst_, 0, LastFirstRow());
    if (rowFirst_ > 0 && rows_[rowFirst_ - 1].pairStart) --rowFirst_;
    if (!focusId.empty()) {
        for (const auto item : FocusOrder()) {
            if ((item.target == Target::Row && rows_[item.index].id == focusId) ||
                (item.target == Target::Button && rows_[item.index].buttons[item.button].id == focusId)) {
                focus_ = item;
                break;
            }
        }
    }
}

void Panel::Draw(const Canvas& screen, float width, float height, Point mouse) {
    hits_.clear();
    if (width < 320 || height < 240) { frame_ = {}; return; }
    scale_ = std::min({width / 1440.0f, height / 900.0f, 2.4f});
    frame_ = {(width - Width * scale_) / 2, (height - Height * scale_) / 2, Width * scale_, Height * scale_};
    navArea_ = {14, 122, Sidebar - 28, 500};
    if (navDirty_) RebuildNav();
    const bool settings = IsSettings(current_);
    bodyArea_ = settings ? Rect{56, 159, Width - 112, 463}
                         : Rect{Sidebar + BodyInset, 184, Width - Sidebar - 2 * BodyInset, 438};
    if (dirty_ && !IsEditing() && picker_ < 0 && drag_ < 0) RebuildRows();
    if (dim_) Fill(screen, {0, 0, width, height}, 0x0b0a09, 0.61f);

    Transform transform{screen, frame_.x, frame_.y, scale_};
    const Canvas c{&transform, Transform::DrawRect, Transform::DrawLine, Transform::DrawText, Transform::Measure};
    mouse = {(mouse.x - frame_.x) / scale_, (mouse.y - frame_.y) / scale_};
    if (drag_ >= 0 && drag_ < static_cast<int>(rows_.size()) && std::isfinite(mouse.x)) {
        dragValue_ = SliderValue(rows_[drag_], mouse.x);
    }

    const float alpha = BackgroundAlpha();
    Fill(c, {Width, 10, 7, Height - 10}, Shadow, 0.28f * alpha);
    Fill(c, {9, Height, Width - 13, 7}, Shadow, 0.28f * alpha);
    Cut(c, {1, 1, Width - 2, 65}, 13, Header, alpha, TopLeft);
    if (settings) {
        Fill(c, {1, 66, Width - 2, 570}, Body, alpha);
    } else {
        Fill(c, {1, 66, Sidebar - 1, 570}, Side, alpha);
        if (StandardMod().empty() || editorFailed_) {
            Fill(c, {Sidebar, 66, Width - Sidebar - 1, 570}, Body, alpha);
        } else {
            // Slate paints the editor background above the game's reticle at the same opacity.
            const float bottom = bodyArea_.y + bodyArea_.h;
            const float right = bodyArea_.x + bodyArea_.w;
            Fill(c, {Sidebar, 66, Width - Sidebar - 1, bodyArea_.y - 66}, Body, alpha);
            Fill(c, {Sidebar, bottom, Width - Sidebar - 1, 636 - bottom}, Body, alpha);
            Fill(c, {Sidebar, bodyArea_.y, bodyArea_.x - Sidebar, bodyArea_.h}, Body, alpha);
            Fill(c, {right, bodyArea_.y, Width - right - 1, bodyArea_.h}, Body, alpha);
        }
        Fill(c, {Sidebar - 1, 66, 1, 570}, Line);
    }
    Cut(c, {1, 636, Width - 2, 43}, 13, Footer, alpha, BottomRight);
    Fill(c, {0, 14, 1, Height - 14}, Edge);
    Fill(c, {Width - 1, 0, 1, Height - 14}, Edge);
    Fill(c, {0, Height - 1, Width - 14, 1}, Edge);
    Segment(c, {0, 14}, {14, 0}, Edge, 1);
    Segment(c, {Width - 14, Height - 1}, {Width - 1, Height - 14}, Edge, 1);
    Fill(c, {1, 66, Width - 2, 1}, Line);
    Fill(c, {1, 636, Width - 2, 1}, Line);
    Fill(c, {15, 0, Width - 16, 3}, Orange);
    Fill(c, {15, 3, Width - 16, 1}, OrangeLo);

    Fill(c, {24, 21, 5, 26}, Orange);
    Label(c, {42, 14, Width - 288, 40}, Text(settings ? "settings.category" : "panel.title"), 27, Ink);
    for (int i = 0; i < 10; ++i) {
        const float x = Width - 238 + i * 11.0f;
        Segment(c, {x, 46}, {x + 12, 22}, i < 6 ? 0x6b5038 : Orange, 3.0f);
    }
    const Rect close{Width - 58, 14, 40, 40};
    const bool closeHover = close.Contains(mouse);
    Box(c, close, 6, closeHover ? 0x5b3d27 : 0x2f2b27, closeHover ? Orange : Line);
    const Point centre{close.x + close.w / 2, close.y + close.h / 2};
    Segment(c, {centre.x - 6, centre.y - 6}, {centre.x + 6, centre.y + 6}, closeHover ? Knob : Ink, 2);
    Segment(c, {centre.x + 6, centre.y - 6}, {centre.x - 6, centre.y + 6}, closeHover ? Knob : Ink, 2);
    hits_.push_back({close, Target::Close, 0});
    if (Focused(Target::Close)) Outline(c, close, OrangeHi, 2);

    if (!settings) DrawNavigation(c, mouse);
    DrawPage(c, mouse);
    DrawFooter(c, mouse);
    UpdateHover(mouse);
}

void Panel::DrawFooter(const Canvas& c, Point mouse) {
    const bool settings = IsSettings(current_);
    const Rect action{12, 639, Sidebar - 24, 37};
    const bool hover = action.Contains(mouse);
    if (hover) Fill(c, action, Hover);
    if ((hover && highContrast_) || Focused(Target::Settings)) Outline(c, action, Ink, 2);
    const Point icon{action.x + 21, action.y + action.h / 2};
    if (settings) {
        Segment(c, {icon.x - 7, icon.y}, {icon.x + 9, icon.y}, OrangeHi, 2);
        Segment(c, {icon.x - 7, icon.y}, {icon.x, icon.y - 7}, OrangeHi, 2);
        Segment(c, {icon.x - 7, icon.y}, {icon.x, icon.y + 7}, OrangeHi, 2);
    } else Gear(c, icon, OrangeHi);
    Label(c, {action.x + 41, action.y, action.w - 47, action.h},
          Text(settings ? "settings.back" : "settings.category"), 15, hover ? OrangeHi : Ink);
    hits_.push_back({action, Target::Settings, 0});
    if (IsEditing()) {
        const auto button = [&](float x, const wchar_t* label, Target target) {
            const Rect rect{x, 644, 76, 28};
            const bool hover = rect.Contains(mouse);
            const bool primary = target == Target::ApplyInput;
            Box(c, rect, 5, hover ? (primary ? 0x6b4a2c : Hover) : primary ? Selected : Quiet,
                highContrast_ && hover ? Ink : hover ? OrangeHi : primary ? OrangeLo : Line);
            Label(c, rect, label, 15, primary ? OrangeHi : Ink, Align::Center);
            hits_.push_back({rect, target, edit_});
        };
        Label(c, {Sidebar + 12, 644, Width - Sidebar - 380, 28}, rows_[edit_].label, 14, Muted);
        button(Width - 346, Text("input.paste"), Target::PasteInput);
        button(Width - 264, Text("input.clear"), Target::ClearInput);
        button(Width - 182, Text("input.cancel"), Target::CancelInput);
        button(Width - 100, Text("input.apply"), Target::ApplyInput);
        return;
    }
    if ((!settings && nav_.size() > static_cast<size_t>(navArea_.h / NavHeight)) || LastFirstRow() > 0) {
        Label(c, {Sidebar + 12, 644, 460, 28}, Text("footer.scroll"), 14, Muted);
    }
    const auto label = Shortcuts[static_cast<int>(shortcut_)];
    const float width = std::max(48.0f, TextWidth(c, label, 15) + 22);
    const Rect key{Width - 22 - width, 646, width, 26};
    Cut(c, {key.x, key.y + 2, key.w, key.h}, 5, 0x141210);
    Box(c, {key.x, key.y, key.w, key.h - 1}, 5, 0x35291e, OrangeLo);
    Label(c, {key.x, key.y, key.w, key.h - 1}, label, 15, OrangeHi, Align::Center);
}

const Panel::Hit* Panel::HitAt(Point mouse) const {
    const auto it = std::find_if(hits_.rbegin(), hits_.rend(), [&](const Hit& hit) {
        return hit.rect.Contains(mouse);
    });
    return it == hits_.rend() ? nullptr : &*it;
}

void Panel::UpdateHover(Point mouse) {
    const Hit* hit = drag_ < 0 ? HitAt(mouse) : nullptr;
    if (hit && picker_ >= 0 && hit->target != Target::Option && hit->target != Target::Close) hit = nullptr;
    if (hit && IsEditing() && (hit->target == Target::Nav || hit->target == Target::Button ||
        (hit->target == Target::Row && hit->index != edit_))) hit = nullptr;

    std::optional<std::tuple<Target, int, size_t>> target;
    if (hit) target.emplace(hit->target, hit->index, hit->button);
    // A refresh or scroll can change the item under a stationary pointer.
    const bool moved = lastPointer_ && (lastPointer_->x != mouse.x || lastPointer_->y != mouse.y);
    if (moved && target && target != hovered_) Play(Sound::Move);
    hovered_ = target;
    lastPointer_ = mouse;
}

void Panel::Play(Sound sound) const {
    if (playSound_) playSound_(sound);
}

void Panel::DrawNavigation(const Canvas& c, Point mouse) {
    const int limit = static_cast<int>(nav_.size());
    Label(c, {24, 80, Sidebar - 96, 28}, Text("nav.categories"), 15, Muted);
    const std::wstring total = std::to_wstring(pages_.size() - (Find("FactoryModPanel", "display") >= 0 ? 1 : 0));
    const float badge = std::max(24.0f, TextWidth(c, total, 12) + 14.0f);
    Box(c, {Sidebar - 24 - badge, 84, badge, 20}, 4, Quiet, Line);
    Label(c, {Sidebar - 24 - badge, 84, badge, 20}, total, 12, Faint, Align::Center);
    Fill(c, {24, 112, Sidebar - 48, 1}, Line);

    const int last = std::min(limit, navFirst_ + static_cast<int>(navArea_.h / NavHeight));
    for (int index = navFirst_; index < last; ++index) {
        const NavItem& item = nav_[index];
        const Rect box{navArea_.x, navArea_.y + (index - navFirst_) * NavHeight, navArea_.w - 10, NavHeight - 4};
        const bool group = item.page < 0;
        const bool active = !group && item.page == current_;
        const bool hover = box.Contains(mouse) && picker_ < 0;
        const bool parent = group && current_ >= 0 && pages_[current_].group == item.group;
        const float center = box.y + box.h / 2;
        if (active) {
            Fill(c, box, Selected);
            Fill(c, {box.x, box.y, 3, box.h}, Orange);
        } else if (hover) {
            Fill(c, box, Hover);
        }
        if ((hover && highContrast_) || Focused(Target::Nav, index)) Outline(c, box, Ink, 2);
        if (group) {
            int members = 0;
            for (const Page& page : pages_) {
                if (page.group == item.group) ++members;
            }
            Chevron(c, {box.x + 16, center}, !folded_.contains(item.group), parent ? OrangeHi : Muted);
            const float countWidth = TextWidth(c, std::to_wstring(members), 12);
            Label(c, {box.x + 32, box.y, box.w - 48 - countWidth, box.h}, item.label, 15, parent ? Ink : Muted);
            Label(c, {box.x + box.w - 44, box.y, 34, box.h}, std::to_wstring(members), 12,
                  parent ? OrangeHi : Faint, Align::Right);
        } else {
            const bool tail = index + 1 >= limit || nav_[index + 1].group != item.group;
            Fill(c, {box.x + 16, box.y, 1, tail ? box.h / 2 : box.h}, Line);
            Fill(c, {box.x + 16, center - 1, 9, 1}, active ? Orange : Line);
            Label(c, {box.x + 34, box.y, box.w - 44, box.h}, item.label, 15, active ? OrangeHi : Muted);
        }
        hits_.push_back({box, Target::Nav, index});
    }
    Scrollbar(c, {navArea_.x + navArea_.w - 4, navArea_.y + 2, 4, navArea_.h - 4}, navFirst_, last, limit);
}

void Panel::DrawPage(const Canvas& c, Point mouse) {
    const float left = bodyArea_.x;
    const float right = bodyArea_.x + bodyArea_.w;
    const float center = left + bodyArea_.w / 2;
    if (current_ < 0 || current_ >= static_cast<int>(pages_.size())) {
        EmptyGlyph(c, {center, bodyArea_.y + 44}, Faint);
        Label(c, {left, bodyArea_.y + 104, bodyArea_.w, 30},
              Text("page.noPages"), 18, Muted, Align::Center);
        return;
    }
    const Page& page = pages_[current_];
    const bool settings = IsSettings(current_);
    if (!settings) {
        const std::wstring owner = Widen(page.build ? page.mod : page.id);
        Fill(c, {left, 93, 4, 4}, Orange);
        const float chip = std::min(TextWidth(c, owner, 12) + 22, bodyArea_.w * 0.4f);
        Label(c, {left + 12, 82, bodyArea_.w - chip - 24, 26}, page.category, 14, Muted);
        Box(c, {right - chip, 84, chip, 22}, 4, Quiet, Line);
        Label(c, {right - chip, 84, chip, 22}, owner, 12, Faint, Align::Center);
    }
    Label(c, {left, bodyArea_.y - 80, bodyArea_.w, 42}, page.title, 27, Ink);
    Label(c, {left, bodyArea_.y - 36, bodyArea_.w, 24}, page.description, 15, Muted);
    Fill(c, {left, bodyArea_.y - 8, bodyArea_.w, 1}, Line);
    Fill(c, {left, bodyArea_.y - 9, 64, 2}, Orange);
    if (!page.build && !editorFailed_) return;
    if (rows_.empty()) {
        const wchar_t* message = Text(failed_ || editorFailed_ ? "page.failed" : "page.empty");
        EmptyGlyph(c, {center, bodyArea_.y + 56}, failed_ ? Orange : Faint);
        Label(c, {left, bodyArea_.y + 116, bodyArea_.w, 30}, message, 17, Muted, Align::Center);
        return;
    }

    Rect anchor{};
    float y = bodyArea_.y;
    int last = rowFirst_;
    for (; last < static_cast<int>(rows_.size()); last = NextLine(last)) {
        const float h = LineHeight(last);
        if (y + h > bodyArea_.y + bodyArea_.h) break;
        Rect box{bodyArea_.x, y, bodyArea_.w - 12, h - 6};
        if (rows_[last].pairStart) box.w = (box.w - ButtonGap) / 2;
        for (int i = last; i < NextLine(last); ++i) {
            DrawRow(c, rows_[i], box, i, mouse);
            if (picker_ == i) anchor = box;
            box.x += box.w + ButtonGap;
        }
        y += h;
    }
    Scrollbar(c, {bodyArea_.x + bodyArea_.w - 4, bodyArea_.y + 3, 4, bodyArea_.h - 6},
              rowFirst_, last, static_cast<int>(rows_.size()));
    if (anchor.w > 0) DrawChoices(c, anchor, mouse);
    else picker_ = -1;
}

void Panel::DrawRow(const Canvas& c, const Row& row, Rect box, int index, Point mouse) {
    if (row.type == FMP_SECTION) {
        const float width = std::min(TextWidth(c, row.label, 16), box.w - 36);
        Fill(c, {box.x, box.y + 12, 3, 16}, Orange);
        Label(c, {box.x + 12, box.y + 6, width + 6, 28}, row.label, 16, Orange);
        Fill(c, {box.x + 26 + width, box.y + 19, box.w - 36 - width, 1}, LineSoft);
        return;
    }
    const bool interactive = row.Actionable();
    const bool active = edit_ == index || drag_ == index || picker_ == index;
    const bool hover = interactive && box.Contains(mouse) && picker_ < 0;
    if (row.type == FMP_TEXT) {
        Fill(c, box, Quiet, BackgroundAlpha());
        Fill(c, {box.x, box.y, 3, box.h}, QuietBar);
    } else {
        const bool highlight = (hover && highContrast_) || Focused(Target::Row, index);
        const uint32_t border = highlight ? Ink : active ? Orange : hover ? Line : LineSoft;
        const uint32_t fill = active ? CardFocus : row.disabled ? CardOff : hover ? CardHover : Card;
        Fill(c, box, fill, BackgroundAlpha());
        Outline(c, box, border, active || highlight ? 2.0f : 1.0f);
        if (active) Fill(c, {box.x, box.y, 3, box.h}, Orange);
    }
    if (interactive) hits_.push_back({box, Target::Row, index});
    Rect rail = Rail(box, row.paired, row.type);
    const float buttonCount = static_cast<float>(row.buttons.size());
    if (row.type == FMP_BUTTON_ROW) {
        const float width = std::clamp(buttonCount * (GroupButtonWidth + ButtonGap) - ButtonGap, rail.w, box.w - 160);
        rail.x += rail.w - width;
        rail.w = width;
    }
    const float left = box.x + (row.paired ? 12 : 18);
    const float labelWidth = (row.type >= FMP_TOGGLE && !row.paired ? rail.x : box.x + box.w) - left - 14;
    const float center = rail.y + rail.h / 2;
    const uint32_t title = row.disabled ? Muted : Ink;
    if (row.description.empty() && !row.paired) {
        Label(c, {left, box.y, labelWidth, box.h}, row.label, 17, title);
    } else {
        Label(c, {left, box.y + 8, labelWidth, 24}, row.label, 17, title);
        if (!row.description.empty()) Label(c, {left, box.y + 32, labelWidth, 22}, row.description, 14, Muted);
    }

    switch (row.type) {
    case FMP_TOGGLE: {
        const bool on = row.value != 0;
        const Rect control{rail.x + rail.w - 54, center - 12, 54, 24};
        if (on && !row.disabled) {
            Round(c, {control.x - 3, control.y - 3, control.w + 6, control.h + 6}, 15, Orange, 0.16f);
        }
        Round(c, control, 12, on ? OrangeHi : hover ? Faint : Line);
        Round(c, Inset(control, 1), 11, on ? (row.disabled ? OrangeLo : Orange) : Field);
        Round(c, {on ? control.x + control.w - 21 : control.x + 3, control.y + 3, 18, 18}, 9,
              on ? Knob : row.disabled ? Disabled : Muted);
        Label(c, {control.x - 72, center - 15, 60, 30},
              Text(on ? "row.on" : "row.off"),
              14, row.disabled ? Disabled : on ? OrangeHi : Muted, Align::Right);
        break;
    }
    case FMP_BUTTON:
        DrawButton(c, RightField(rail, row.paired ? rail.w : ButtonWidth),
                   row.button.empty() ? Text("row.run") : row.button, !row.disabled, hover);
        break;
    case FMP_BUTTON_ROW: {
        const float width = (rail.w + ButtonGap) / buttonCount - ButtonGap;
        Rect field{rail.x, center - FieldHeight * 0.5f, width, FieldHeight};
        for (size_t i = 0; i < row.buttons.size(); ++i) {
            const Button& button = row.buttons[i];
            const bool over = !button.disabled && picker_ < 0 && field.Contains(mouse);
            DrawButton(c, field, button.text, !button.disabled, over, highContrast_);
            if (Focused(Target::Button, index, i)) Outline(c, field, Ink, 2);
            if (!button.disabled) hits_.push_back({field, Target::Button, index, i});
            field.x += width + ButtonGap;
        }
        break;
    }
    case FMP_SLIDER: {
        const Rect track = Track(rail);
        const double value = drag_ == index ? dragValue_ : row.value;
        const float fraction = static_cast<float>(
            std::clamp((value - row.minimum) / (row.maximum - row.minimum), 0.0, 1.0));
        const bool dragging = drag_ == index;
        for (int i = 0; i <= 4; ++i) {
            Fill(c, {std::round(track.x + track.w * i / 4.0f) - 0.5f, track.y + track.h + 5, 1, 4}, LineSoft);
        }
        Round(c, track, 3, Field);
        if (fraction > 0) {
            Round(c, {track.x, track.y, std::max(track.h, track.w * fraction), track.h}, 3,
                  row.disabled ? OrangeLo : Orange);
        }
        const float knob = track.x + fraction * track.w;
        if (dragging) Round(c, {knob - 12, center - 12, 24, 24}, 12, Orange, 0.24f);
        Round(c, {knob - 8, center - 8, 16, 16}, 8, row.disabled ? Faint : dragging ? Knob : OrangeHi);
        const Rect readout{rail.x + rail.w - 86, center - 15, 86, 30};
        Box(c, readout, 4, Field, dragging ? Orange : Line);
        Label(c, Inset(readout, 4), Number(value) + row.unit, 15, row.disabled ? Disabled : Ink, Align::Center);
        if (dragging) sliderTrack_ = track;
        break;
    }
    case FMP_CHOICE: {
        const bool open = picker_ == index;
        const Rect field = RightField(rail, row.paired ? rail.w : ChoiceWidth);
        Box(c, field, 5, Field, open ? Orange : hover ? Faint : Line);
        Label(c, {field.x + 12, field.y, field.w - 40, field.h},
              row.choices[static_cast<size_t>(row.value)], 15, row.disabled ? Disabled : Ink);
        Chevron(c, {field.x + field.w - 18, center}, !open, row.disabled ? Disabled : open ? OrangeHi : Orange);
        break;
    }
    case FMP_INPUT:
        DrawInput(c, row, RightField(rail, row.paired ? rail.w : InputWidth), edit_ == index);
        break;
    case FMP_STEPPER: {
        const Rect field = RightField(rail, row.paired ? rail.w : ChoiceWidth);
        const Rect minus{field.x, field.y, FieldHeight, FieldHeight};
        const Rect plus{field.x + field.w - FieldHeight, field.y, FieldHeight, FieldHeight};
        Box(c, field, 5, Field, Line);
        Label(c, {minus.x + minus.w + 3, field.y, field.w - 2 * FieldHeight - 6, field.h},
              Number(row.value) + row.unit, 15, row.disabled ? Disabled : Ink, Align::Center);
        for (size_t i = 0; i < 2; ++i) {
            const Rect part = i ? plus : minus;
            const bool enabled = interactive && (i ? row.value < row.maximum : row.value > row.minimum);
            DrawButton(c, part, i ? L"+" : L"−", enabled, enabled && part.Contains(mouse) && picker_ < 0, highContrast_);
            if (enabled) hits_.push_back({part, Target::Step, index, i});
        }
        break;
    }
    case FMP_SEGMENTED: {
        const Rect field = RightField(rail, rail.w);
        const float width = (field.w + 3) / static_cast<float>(row.choices.size()) - 3;
        for (size_t i = 0; i < row.choices.size(); ++i) {
            const Rect part{field.x + static_cast<float>(i) * (width + 3), field.y, width, field.h};
            const bool selected = i == static_cast<size_t>(row.value);
            const bool over = interactive && part.Contains(mouse) && picker_ < 0;
            Box(c, part, 4, selected ? Selected : over ? Hover : Field,
                over && highContrast_ ? Ink : selected ? Orange : Line);
            if (selected) Fill(c, {part.x + 5, part.y + part.h - 3, part.w - 10, 2}, OrangeHi);
            Label(c, Inset(part, 4), row.choices[i], 14, row.disabled ? Disabled : selected ? OrangeHi : Ink, Align::Center);
            if (interactive) hits_.push_back({part, Target::Segment, index, i});
        }
        break;
    }
    case FMP_PROGRESS: {
        const float width = row.paired ? rail.w : InputWidth;
        const Rect meter{rail.x + rail.w - width, center + 4, width, 8};
        Round(c, meter, 4, Field);
        if (row.value > 0) {
            Round(c, {meter.x, meter.y, std::max(8.0f, static_cast<float>(meter.w * row.value)), meter.h}, 4, Orange);
        }
        for (int i = 1; i < 4; ++i) {
            Fill(c, {std::round(meter.x + meter.w * i / 4.0f) - 0.5f, meter.y, 1, meter.h}, Body, 0.7f);
        }
        Label(c, {meter.x, center - 20, meter.w, 20}, row.text, 14, OrangeHi, Align::Right);
        break;
    }
    default:
        break;
    }
}

void Panel::DrawInput(const Canvas& c, const Row& row, Rect box, bool active) {
    Box(c, box, 5, Field, active ? Orange : 0x5a5148, active ? 2.0f : 1.0f);
    const bool masked = (row.inputFlags & FMP_INPUT_MASKED) != 0;
    const auto& value = active ? edited_ : row.text;
    const std::wstring display = masked ? std::wstring(value.size(), L'•') : value;
    constexpr float FontSize = 15;
    const Rect inner = Inset(box, 11);
    if (display.empty() && !active) {
        Label(c, inner, Text("input.hint"), FontSize, Faint);
        return;
    }

    size_t first = 0;
    float caretX = 0;
    if (active) {
        size_t high = caret_;
        while (first < high) {
            const size_t mid = (first + high) / 2;
            if (TextWidth(c, display.substr(mid, caret_ - mid), FontSize) > inner.w - 3) first = mid + 1;
            else high = mid;
        }
        if (caret_ > first) caretX = TextWidth(c, display.substr(first, caret_ - first), FontSize);
        if (selection_ && !display.empty()) {
            Fill(c, {inner.x - 2, box.y + 6, std::min(inner.w, TextWidth(c, display.substr(first), FontSize) + 4),
                     box.h - 12}, Selected);
        }
    }
    Label(c, inner, display.substr(first), FontSize, row.disabled ? Disabled : Ink);
    if (active && !selection_) Fill(c, {inner.x + caretX, box.y + 9, 1, box.h - 18}, OrangeHi);
}

void Panel::DrawChoices(const Canvas& c, Rect anchor, Point mouse) {
    const Row& row = rows_[picker_];
    const int length = static_cast<int>(row.choices.size());
    const int last = std::min(length, optionFirst_ + MaxOptionsVisible);
    constexpr float itemHeight = 32;
    const Rect rail = Rail(anchor, row.paired, row.type);
    const Rect field = RightField(rail, row.paired ? rail.w : ChoiceWidth);
    const float height = (last - optionFirst_) * itemHeight + 10;
    float y = field.y + field.h + 4;
    if (y + height > bodyArea_.y + bodyArea_.h) y = field.y - height - 4;
    y = std::max(y, bodyArea_.y);
    const Rect menu{field.x, y, field.w, height};
    Fill(c, {menu.x - 3, menu.y + 5, menu.w + 6, menu.h}, Shadow, 0.4f);
    Box(c, menu, 6, Side, Orange);
    for (int i = optionFirst_; i < last; ++i) {
        const Rect option{menu.x + 5, menu.y + 5 + (i - optionFirst_) * itemHeight, menu.w - 10, itemHeight};
        const bool current = i == static_cast<int>(row.value);
        const bool hover = option.Contains(mouse);
        if (current || hover) Fill(c, option, current ? Selected : Hover);
        if (hover && highContrast_) Outline(c, option, Ink, 2);
        if (keyboardFocus_ && optionCursor_ == i) Outline(c, option, OrangeHi, 2);
        if (current) {
            Fill(c, {option.x, option.y, 3, option.h}, Orange);
            Check(c, {option.x + option.w - 16, option.y + option.h / 2}, 5, OrangeHi);
        }
        Label(c, {option.x + 12, option.y, option.w - 38, option.h}, row.choices[i], 15,
              hover || current ? OrangeHi : Ink);
        hits_.push_back({option, Target::Option, i});
    }
    Scrollbar(c, {menu.x + menu.w - 6, menu.y + 6, 2, menu.h - 12}, optionFirst_, last, length);
}

void Panel::ActivateNav(int index) {
    if (index < 0 || index >= static_cast<int>(nav_.size())) return;
    Play(Sound::Move);
    const NavItem item = nav_[index];
    if (item.page >= 0) {
        SelectIndex(item.page);
        return;
    }
    if (folded_.contains(item.group)) folded_.erase(item.group);
    else folded_.insert(item.group);
    RebuildNav();
    const auto group = std::find_if(nav_.begin(), nav_.end(), [&](const NavItem& candidate) {
        return candidate.page < 0 && candidate.group == item.group;
    });
    RevealNav(static_cast<int>(group - nav_.begin()));
    if (keyboardFocus_ && group != nav_.end()) focus_ = Focus{Target::Nav, static_cast<int>(group - nav_.begin())};
    hits_.clear();
}

void Panel::Dispatch(int index, double value, const wchar_t* text) {
    if (current_ < 0 || index < 0 || index >= static_cast<int>(rows_.size()) || !rows_[index].Actionable()) return;
    const auto& row = rows_[index];
    Dispatch(row.type, row.id, value, text);
}

void Panel::Dispatch(uint32_t type, std::string id, double value, const wchar_t* text) {
    const auto callback = pages_[current_].event;
    const auto data = pages_[current_].data;
    const FmpEvent event{sizeof(FmpEvent), type, id.c_str(), value, text};
    if (type == FMP_TOGGLE) Play(value == 0 ? Sound::SwitchOff : Sound::SwitchOn);
    else Play(Sound::Move);
    dirty_ = true;
    try {
        callback(data, &event);
    } catch (...) {
        OutputDebugStringW(L"FactoryModPanel: a consumer event callback threw an exception.\n");
    }
}

void Panel::ActivateRow(int index) {
    if (index < 0 || index >= static_cast<int>(rows_.size())) return;
    const Row& row = rows_[index];
    if (!row.Actionable()) return;
    switch (row.type) {
    case FMP_TOGGLE:
        Dispatch(index, row.value == 0);
        break;
    case FMP_BUTTON:
        Dispatch(index, 0);
        break;
    case FMP_CHOICE:
        Play(Sound::Move);
        picker_ = index;
        optionCursor_ = static_cast<int>(row.value);
        optionFirst_ = std::clamp(optionCursor_, 0, std::max(0, static_cast<int>(row.choices.size()) - MaxOptionsVisible));
        break;
    case FMP_INPUT:
        Play(Sound::Move);
        BeginInput(index);
        break;
    default:
        break;
    }
}

void Panel::Adjust(int index, int direction) {
    const Row& row = rows_[index];
    if (!row.Actionable()) return;
    double value = row.value;
    if (row.type == FMP_SEGMENTED) {
        value = std::clamp(value + direction, 0.0, static_cast<double>(row.choices.size() - 1));
    } else if (row.type == FMP_SLIDER || row.type == FMP_STEPPER) {
        double position = (value - row.minimum) / row.step;
        const double rounded = std::round(position);
        if (std::abs(position - rounded) < 1e-9) position = rounded;
        const double next = direction > 0 ? std::floor(position) + 1 : std::ceil(position) - 1;
        value = std::clamp(row.minimum + next * row.step, row.minimum, row.maximum);
    }
    if (value != row.value) Dispatch(index, value);
}

bool Panel::Focused(Target target, int index, size_t button) const {
    return keyboardFocus_ && focus_ == Focus{target, index, button};
}

std::vector<Panel::Focus> Panel::FocusOrder() const {
    std::vector<Focus> order;
    if (!IsSettings(current_)) {
        for (int i = 0; i < static_cast<int>(nav_.size()); ++i) order.push_back({Target::Nav, i});
    }
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const Row& row = rows_[i];
        if (row.Actionable()) order.push_back({Target::Row, i});
        for (size_t b = 0; b < row.buttons.size(); ++b) {
            if (!row.buttons[b].disabled) order.push_back({Target::Button, i, b});
        }
    }
    order.push_back({Target::Settings});
    order.push_back({Target::Close});
    return order;
}

void Panel::MoveFocus(int direction) {
    const auto order = FocusOrder();
    auto next = focus_ ? std::find(order.begin(), order.end(), *focus_) : order.end();
    if (next == order.end()) {
        next = std::find_if(order.begin(), order.end(), [direction](Focus item) {
            return item.target == Target::Settings || (direction > 0 && item.target != Target::Nav);
        });
    } else if (direction > 0) {
        if (++next == order.end()) next = order.begin();
    } else {
        if (next == order.begin()) next = order.end();
        --next;
    }
    focus_ = *next;
    if (next->target == Target::Nav) RevealNav(next->index);
    if (next->target == Target::Row || next->target == Target::Button) {
        const int line = next->index > 0 && rows_[next->index - 1].pairStart ? next->index - 1 : next->index;
        if (line < rowFirst_) rowFirst_ = line;
        float height = 0;
        for (int i = rowFirst_; i <= line; i = NextLine(i)) height += LineHeight(i);
        while (height > bodyArea_.h && rowFirst_ < line) {
            height -= LineHeight(rowFirst_);
            rowFirst_ = NextLine(rowFirst_);
        }
    }
}

bool Panel::Key(PanelKey key) {
    if (frame_.w <= 0) return key != PanelKey::Back;
    keyboardFocus_ = true;
    if (IsEditing()) {
        if (key == PanelKey::Activate) FinishInput(true);
        else if (key == PanelKey::Back) FinishInput(false);
        return true;
    }
    if (picker_ >= 0) {
        if (key == PanelKey::Back) picker_ = -1;
        else if (key == PanelKey::Activate) Dispatch(std::exchange(picker_, -1), optionCursor_);
        else {
            const bool forward = key == PanelKey::Next || key == PanelKey::Right || key == PanelKey::Down;
            optionCursor_ = std::clamp(optionCursor_ + (forward ? 1 : -1), 0,
                                       static_cast<int>(rows_[picker_].choices.size()) - 1);
            optionFirst_ = std::clamp(optionFirst_, std::max(0, optionCursor_ - MaxOptionsVisible + 1), optionCursor_);
        }
        return true;
    }
    if (key == PanelKey::Back) {
        if (drag_ >= 0) CancelDrag();
        else if (IsSettings(current_)) ToggleSettings();
        else return false;
        return true;
    }
    if (drag_ >= 0) return true;
    if (navDirty_) RebuildNav();
    if (dirty_) RebuildRows();
    if (key == PanelKey::Previous || key == PanelKey::Up) MoveFocus(-1);
    else if (key == PanelKey::Next || key == PanelKey::Down || !focus_) MoveFocus(1);
    else if (key == PanelKey::Activate) {
        const Focus item = *focus_;
        switch (item.target) {
        case Target::Close: return false;
        case Target::Settings: ToggleSettings(); break;
        case Target::Nav: ActivateNav(item.index); break;
        case Target::Button: Dispatch(FMP_BUTTON, rows_[item.index].buttons[item.button].id, 0, nullptr); break;
        case Target::Row: ActivateRow(item.index); break;
        default: break;
        }
    } else if (focus_->target == Target::Row) Adjust(focus_->index, key == PanelKey::Right ? 1 : -1);
    return true;
}

void Panel::BeginInput(int index) {
    edit_ = index;
    edited_ = rows_[index].text;
    caret_ = edited_.size();
    selection_ = !edited_.empty();
}

void Panel::FinishInput(bool submit) {
    if (!IsEditing()) return;
    const int index = std::exchange(edit_, -1);
    std::wstring value;
    value.swap(edited_);
    caret_ = 0;
    selection_ = false;
    if (submit && index < static_cast<int>(rows_.size())) {
        Dispatch(index, 0, value.c_str());
    }
    if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t));
}

void Panel::InsertText(std::wstring_view value) {
    if (!IsEditing()) return;
    const size_t limit = rows_[edit_].textLimit;
    std::wstring printable;
    for (const wchar_t ch : value) {
        if (ch >= L' ' && ch != 0x7f && (ch < 0xd800 || ch > 0xdfff)) printable.push_back(ch);
        if (printable.size() >= limit) break;
    }
    if (printable.empty()) return;
    if (selection_) {
        SecureZeroMemory(edited_.data(), edited_.size() * sizeof(wchar_t));
        edited_.clear();
        caret_ = 0;
        selection_ = false;
    }
    const size_t inserted = std::min(limit - edited_.size(), printable.size());
    edited_.insert(caret_, printable, 0, inserted);
    caret_ += inserted;
    SecureZeroMemory(printable.data(), printable.size() * sizeof(wchar_t));
}

void Panel::Character(wchar_t character) { InsertText(std::wstring_view(&character, 1)); }

void Panel::EditInput(TextKey key) {
    if (!IsEditing()) return;
    switch (key) {
    case TextKey::SelectAll:
        selection_ = !edited_.empty();
        break;
    case TextKey::Left:
        caret_ = selection_ || !caret_ ? 0 : caret_ - 1;
        selection_ = false;
        break;
    case TextKey::Right:
        caret_ = selection_ ? edited_.size() : std::min(edited_.size(), caret_ + 1);
        selection_ = false;
        break;
    case TextKey::Home:
    case TextKey::End:
        caret_ = key == TextKey::Home ? 0 : edited_.size();
        selection_ = false;
        break;
    case TextKey::EraseBefore:
    case TextKey::EraseAfter:
        if (selection_) {
            SecureZeroMemory(edited_.data(), edited_.size() * sizeof(wchar_t));
            edited_.clear();
            selection_ = false;
            caret_ = 0;
        } else if (key == TextKey::EraseBefore && caret_) {
            edited_.erase(--caret_, 1);
        } else if (key == TextKey::EraseAfter && caret_ < edited_.size()) {
            edited_.erase(caret_, 1);
        }
        break;
    case TextKey::Paste:
        if (OpenClipboard(nullptr)) {
            if (const HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
                if (const auto* text = static_cast<const wchar_t*>(GlobalLock(data))) {
                    const size_t length = wcsnlen_s(text, std::min<size_t>(GlobalSize(data) / sizeof(wchar_t), 256));
                    InsertText(std::wstring_view(text, length));
                    GlobalUnlock(data);
                }
            }
            CloseClipboard();
        }
        break;
    default:
        break;
    }
}

void Panel::RevealNav(int index) {
    const int shown = std::max(1, static_cast<int>(navArea_.h / NavHeight));
    if (index >= 0) navFirst_ = std::clamp(navFirst_, std::max(0, index - shown + 1), index);
    navFirst_ = std::min(navFirst_, std::max(0, static_cast<int>(nav_.size()) - shown));
}

int Panel::LastFirstRow() const {
    int first = static_cast<int>(rows_.size());
    float height = bodyArea_.h;
    while (first > 0) {
        const int prev = PreviousLine(first);
        if (LineHeight(prev) > height) break;
        height -= LineHeight(prev);
        first = prev;
    }
    return std::min(first, PreviousLine(static_cast<int>(rows_.size())));
}

int Panel::PreviousLine(int index) const { return index < 2 ? 0 : index - (rows_[index - 2].pairStart ? 2 : 1); }
int Panel::NextLine(int index) const { return index + (rows_[index].pairStart ? 2 : 1); }
float Panel::LineHeight(int index) const {
    const Row& row = rows_[index];
    return row.pairStart ? std::max(row.Height(), rows_[index + 1].Height()) : row.Height();
}

void Panel::Wheel(Point mouse, int direction) {
    if (!frame_.Contains(mouse) || IsEditing() || drag_ >= 0) return;
    mouse = {(mouse.x - frame_.x) / scale_, (mouse.y - frame_.y) / scale_};
    if (picker_ >= 0) {
        const int count = static_cast<int>(rows_[picker_].choices.size());
        optionFirst_ = std::clamp(optionFirst_ + direction, 0, std::max(0, count - MaxOptionsVisible));
    } else if (!IsSettings(current_) && navArea_.Contains(mouse)) {
        const int shown = static_cast<int>(navArea_.h / NavHeight);
        navFirst_ = std::clamp(navFirst_ + direction, 0, std::max(0, static_cast<int>(nav_.size()) - shown));
    } else if (bodyArea_.Contains(mouse)) {
        const int last = LastFirstRow();
        while (direction > 0 && rowFirst_ < last) { rowFirst_ = NextLine(rowFirst_); --direction; }
        while (direction < 0 && rowFirst_ > 0) { rowFirst_ = PreviousLine(rowFirst_); ++direction; }
    }
}

double Panel::SliderValue(const Row& row, float x) const {
    const float ratio = std::clamp((x - sliderTrack_.x) / sliderTrack_.w, 0.0f, 1.0f);
    return Snap(row.minimum + ratio * (row.maximum - row.minimum), row.minimum, row.maximum, row.step);
}

bool Panel::Pointer(Point mouse, bool pressed) {
    if (frame_.w <= 0) return true;
    mouse = {(mouse.x - frame_.x) / scale_, (mouse.y - frame_.y) / scale_};
    if (!pressed) {
        if (drag_ >= 0 && drag_ < static_cast<int>(rows_.size())) {
            const int index = std::exchange(drag_, -1);
            const Row& row = rows_[index];
            const double value = std::isfinite(mouse.x) ? SliderValue(row, mouse.x) : dragValue_;
            if (value != row.value) Dispatch(index, value);
        }
        return true;
    }

    const Hit* hit = HitAt(mouse);
    keyboardFocus_ = false;
    if (hit && hit->target == Target::Close) {
        Play(Sound::Move);
        return false;
    }
    if (hit && hit->target == Target::Settings) {
        ToggleSettings();
        return true;
    }

    if (IsEditing()) {
        if (!hit) {
            FinishInput(true);
        } else if (hit->target == Target::PasteInput) {
            Play(Sound::Move);
            EditInput(TextKey::Paste);
        } else if (hit->target == Target::ClearInput) {
            Play(Sound::Move);
            selection_ = true;
            EditInput(TextKey::EraseBefore);
        } else if (hit->target == Target::CancelInput) {
            Play(Sound::Move);
            FinishInput(false);
        } else if (hit->target != Target::Row || hit->index != edit_) {
            FinishInput(true);
        }
        return true;
    }

    if (picker_ >= 0) {
        const int row = std::exchange(picker_, -1);
        if (hit && hit->target == Target::Option) Dispatch(row, hit->index);
        else Play(Sound::Move);
        return true;
    }

    if (!hit) return true;
    const int index = hit->index;
    focus_ = Focus{hit->target == Target::Step || hit->target == Target::Segment ? Target::Row : hit->target,
                   index, hit->target == Target::Button ? hit->button : 0};
    if (hit->target == Target::Nav) ActivateNav(index);
    else if (hit->target == Target::Button) {
        Dispatch(FMP_BUTTON, rows_[index].buttons[hit->button].id, 0, nullptr);
    } else if (hit->target == Target::Step) {
        Adjust(index, hit->button == 0 ? -1 : 1);
    } else if (hit->target == Target::Segment) {
        const double option = static_cast<double>(hit->button);
        if (rows_[index].value != option) Dispatch(index, option);
    } else if (hit->target == Target::Row) {
        const auto& row = rows_[index];
        const Rect rail = Rail(hit->rect, row.paired, row.type);
        const Rect track = Track(rail);
        if (row.type == FMP_SLIDER && mouse.x >= track.x - 10 && (!row.paired || mouse.y >= rail.y - 2)) {
            drag_ = index;
            sliderTrack_ = track;
            dragValue_ = SliderValue(rows_[index], mouse.x);
        } else ActivateRow(index);
    }
    return true;
}
}
