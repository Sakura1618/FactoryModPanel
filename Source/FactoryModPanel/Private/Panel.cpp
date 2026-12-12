#include "Panel.h"

#include "PanelPlatform.h"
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

constexpr float PanelWidth = 840, PanelHeight = 640, Sidebar = 194, NavHeight = 29;
constexpr float HeaderHeight = 48, FooterHeight = 36, BodyInset = 10, PinWidth = 28;
constexpr float RowInset = 10, RowGap = 2, FieldHeight = 28;
constexpr float ButtonGap = 4, ControlGap = 12, CheckSize = 22, CheckGap = 8;
constexpr float LabelSize = 17, DetailSize = 15, LabelLine = 21, DetailLine = 19;
constexpr int MaxOptionsVisible = 7;
constexpr float OptionHeight = 28;
// Neutral game menu surfaces with the same orange on selections and shortcut caps.
constexpr uint32_t Shadow = 0x000000, Edge = 0x575757;
constexpr uint32_t Header = 0x3f3f3f, Side = 0x292929, Body = PanelBodyColor, Footer = 0x3f3f3f;
constexpr uint32_t Line = 0x515151, LineSoft = 0x363636;
constexpr uint32_t CardFocus = 0x4d4d4d, CardOff = 0x303030;
constexpr uint32_t Quiet = 0x303030, Field = 0x191919, FieldEdge = 0x858585;
constexpr uint32_t Hover = 0x575757, Selected = 0x694426, SearchGray = 0x666666;
constexpr uint32_t Orange = 0xe59344, OrangeHi = 0xffab56, OrangeLo = 0x99663b;
constexpr uint32_t Ink = 0xffffff, Muted = 0xcccccc, Faint = 0xb3b3b3, Disabled = 0x999999, Knob = 0xffffff;

enum class Align { Left, Center, Right };

void Wipe(std::wstring& value) {
    volatile wchar_t* data = value.data();
    for (size_t i = 0; i < value.size(); ++i) data[i] = 0;
}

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
    {"bench.title", L"Workbench"},
    {"bench.pages", L"Mod pages"},
    {"bench.pinPage", L"Pin page"},
    {"bench.pinned", L"Pinned"},
    {"bench.pin", L"Pin to workbench"},
    {"bench.remove", L"Remove from workbench"},
    {"bench.full", L"32 pins in use. Remove one to add another."},
    {"bench.guide", L"Keep your tools together"},
    {"bench.tip", L"Use the bookmark beside a control to run it here. Pin settings from search."},
    {"bench.links", L"Quick links"},
    {"bench.recent", L"Recently opened"},
    {"bench.browse", L"Explore pages"},
    {"bench.unavailable", L"Currently unavailable"},
    {"hint.select", L"Select"},
    {"hint.open", L"Open"},
    {"hint.pin", L"Pin"},
    {"hint.unpin", L"Unpin"},
    {"hint.back", L"Back"},
    {"hint.close", L"Close"},
    {"hint.all", L"Select all"},
    {"search.title", L"Search"},
    {"search.hint", L"Find a page, control or setting"},
    {"search.changed", L"Changed"},
    {"search.diff", L"SML settings off default"},
    {"search.none", L"No matches. Try another name or remove the filter."},
    {"search.defaults", L"No changes found in supported SML settings."},
    {"search.manual", L"Find on this page"},
    {"search.values", L"Default  →  Current"},
    {"settings.scale.label", L"Panel scale"},
    {"settings.scale.description", L"Resize the panel to fit your screen. Applies on release."},
    {"settings.home.label", L"Open on workbench"},
    {"settings.home.description", L"Always show the workbench when using the panel shortcut."},
    {"nav.categories", L"Categories"},
    {"sml.category", L"Mod configurations"},
    {"sml.description", L"Settings from the game's Mods menu."},
    {"footer.scroll", L"Scroll with the mouse wheel"},
    {"input.paste", L"Paste"},
    {"input.clear", L"Clear"},
    {"input.cancel", L"Cancel"},
    {"input.apply", L"Apply"},
    {"input.hint", L"Click to enter"},
    {"keybind.capture", L"Press a key…"},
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
    return Platform::FromUtf8(std::string_view(bytes).substr(offset));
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
    // Keep opposite edges distinct when Slate rounds their coordinates at fractional DPI.
    thickness = std::max(thickness, 1.0f / c.pixelsPerUnit);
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

void Box(const Canvas& c, Rect r, uint32_t fill, uint32_t border, float thickness = 1) {
    Fill(c, r, fill);
    Outline(c, r, border, thickness);
}

float TextWidth(const Canvas& c, std::wstring_view value, float size) {
    return c.measure(c.context, value, size).x;
}

size_t FittingPrefix(const Canvas& c, std::wstring_view value, float size, float available) {
    size_t low = 0, high = value.size();
    while (low < high) {
        const size_t next = (low + high + 1) / 2;
        if (TextWidth(c, value.substr(0, next), size) <= available) low = next;
        else high = next - 1;
    }
    if (low && value[low - 1] >= 0xd800 && value[low - 1] <= 0xdbff) --low;
    return low;
}

std::wstring Fit(const Canvas& c, std::wstring_view value, float size, float available) {
    if (value.empty() || available <= 0) return {};
    if (TextWidth(c, value, size) <= available) return std::wstring(value);
    const float remainder = available - TextWidth(c, L"…", size);
    if (remainder < 0) return {};
    return std::wstring(value.substr(0, FittingPrefix(c, value, size, remainder))) + L"…";
}

std::vector<std::wstring> Wrap(const Canvas& c, std::wstring_view value, float size, float width) {
    std::vector<std::wstring> lines;
    while (!value.empty()) {
        if (TextWidth(c, value, size) <= width) {
            lines.emplace_back(value);
            break;
        }
        size_t n = FittingPrefix(c, value, size, width);
        if (!n) n = value.front() >= 0xd800 && value.front() <= 0xdbff && value.size() > 1 ? 2 : 1;
        if (n < value.size() && value[n] != L' ') {
            const auto space = value.substr(0, n).find_last_of(L' ');
            if (space != std::wstring_view::npos && space > 0) n = space;
        }
        lines.emplace_back(value.substr(0, n));
        value.remove_prefix(n);
        while (!value.empty() && value.front() == L' ') value.remove_prefix(1);
    }
    return lines;
}

void Label(const Canvas& c, Rect box, std::wstring_view value, float size, uint32_t color,
           Align align = Align::Left) {
    const std::wstring text = Fit(c, value, size, box.w);
    if (text.empty()) return;
    const Point extent = c.measure(c.context, text, size);
    const float inset = align == Align::Center ? (box.w - extent.x) * 0.5f
                       : align == Align::Right ? box.w - extent.x : 0.0f;
    c.text(c.context, {box.x + inset, box.y + (box.h - extent.y) * 0.5f}, text, size, color);
}

void Chevron(const Canvas& c, Point p, bool down, uint32_t color, float thickness = 1.6f) {
    const float tip = down ? 2.0f : -2.0f;
    Segment(c, {p.x - 4, p.y - tip}, {p.x, p.y + tip}, color, thickness);
    Segment(c, {p.x, p.y + tip}, {p.x + 4, p.y - tip}, color, thickness);
}

void Bookmark(const Canvas& c, Point p, uint32_t ink, bool filled) {
    if (filled) {
        Fill(c, {p.x - 5, p.y - 7, 10, 10}, ink);
        for (int i = 0; i < 3; ++i) {
            Fill(c, {p.x - 5, p.y + 3 + i, 4.5f - i, 1}, ink);
            Fill(c, {p.x + 0.5f + i, p.y + 3 + i, 4.5f - i, 1}, ink);
        }
    }
    const Point corners[]{{-5,-7}, {5,-7}, {5,7}, {0,3}, {-5,7}, {-5,-7}};
    for (size_t i = 1; i < std::size(corners); ++i)
        Segment(c, {p.x + corners[i-1].x, p.y + corners[i-1].y}, {p.x + corners[i].x, p.y + corners[i].y}, ink);
}

void Magnifier(const Canvas& c, Point p, uint32_t ink) {
    // Slate antialiases line ends. Overlap joins so the lens stays continuous at 720p.
    constexpr float step = 6.2831853f / 10;
    for (int i = 0; i < 10; ++i) {
        const float a = (i - .24f) * step, b = (i + 1.24f) * step;
        Segment(c, {p.x + 6 * std::cos(a), p.y + 6 * std::sin(a)},
                   {p.x + 6 * std::cos(b), p.y + 6 * std::sin(b)}, ink, 1.8f);
    }
    Segment(c, {p.x + 4, p.y + 4}, {p.x + 10, p.y + 10}, ink, 2);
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
    Box(c, {at.x - 22, at.y, 44, 44}, Quiet, Line);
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

float Widest(const Canvas& canvas, const std::vector<std::wstring>& labels, float size) {
    float widest = 0;
    for (const auto& label : labels) widest = std::max(widest, TextWidth(canvas, label, size));
    return widest;
}

Rect Track(Rect rail) {
    return {rail.x, rail.y + rail.h * 0.5f - 3, rail.w - 86 - 16, 6};
}

void DrawButton(const Canvas& c, Rect button, std::wstring_view text, bool enabled, bool hover,
                bool highContrast = false) {
    const bool over = enabled && hover;
    Fill(c, button, over ? Orange : enabled ? Hover : CardOff);
    Outline(c, button, over && highContrast ? Ink : enabled ? FieldEdge : Line, over && highContrast ? 2.0f : 1.0f);
    if (enabled && !over) Fill(c, {button.x + 1, button.y + button.h - 2, button.w - 2, 1}, Line);
    Label(c, Inset(button, 4), text, 15, enabled ? Ink : Faint, Align::Center);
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
    static void NextLayer(void* context) {
        const auto& canvas = static_cast<Transform*>(context)->screen;
        if (canvas.nextLayer) canvas.nextLayer(canvas.context);
    }
};
}

bool Rect::Contains(Point p) const {
    return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
}

void Panel::Row::Measure(const Canvas& c, float width) {
    if (!route.Empty()) width -= PinWidth;
    if (link) {
        height = 41;
        hitWidth = width;
        return;
    }
    const float inner = width - 2 * RowInset;
    const bool check = type == FMP_TOGGLE;
    const bool readout = type == FMP_TEXT;
    const bool section = type == FMP_SECTION;
    const float caption = TextWidth(c, label, LabelSize);
    labelX = RowInset + (check ? CheckSize + CheckGap : 0);
    labelWidth = width - labelX - RowInset;
    fieldX = RowInset;
    fieldWidth = 0;
    stacked = false;
    inlineValue = readout && !description.empty() && TextWidth(c, description, DetailSize) <= inner * 0.48f &&
                  caption + ControlGap + TextWidth(c, description, DetailSize) <= inner;
    valueX = labelX + caption + ControlGap;

    switch (type) {
    case FMP_TOGGLE: fieldWidth = CheckSize; break;
    case FMP_SLIDER: fieldWidth = 238; break;
    case FMP_PROGRESS: fieldWidth = 184; break;
    case FMP_INPUT: fieldWidth = 176; break;
    case FMP_KEYBIND:
        fieldWidth = std::max({144.0f, TextWidth(c, text, 15) + 24, TextWidth(c, button, 15) + 24});
        break;
    case FMP_CHOICE: fieldWidth = std::clamp(Widest(c, choices, 15) + 38, 128.0f, 260.0f); break;
    case FMP_STEPPER:
        fieldWidth = std::max(126.0f, TextWidth(c, Number(maximum) + unit, 15) + 2 * FieldHeight + 16);
        break;
    case FMP_SEGMENTED:
        fieldWidth = static_cast<float>(choices.size()) * std::max(58.0f, Widest(c, choices, 15) + 20);
        break;
    case FMP_BUTTON: fieldWidth = std::max(86.0f, TextWidth(c, button, 15) + 26); break;
    case FMP_BUTTON_ROW: {
        float widest = 76;
        for (const auto& action : buttons) widest = std::max(widest, TextWidth(c, action.text, 15) + 24);
        fieldWidth = static_cast<float>(buttons.size()) * (widest + ButtonGap) - ButtonGap;
        break;
    }
    default: break;
    }
    if (fieldWidth > 0 && !check) {
        // Keep the control beside its own caption. A narrow pair can wrap into its own second line.
        fieldWidth = std::min(fieldWidth, inner);
        stacked = caption + ControlGap + fieldWidth > inner &&
                  (paired || inner - fieldWidth - ControlGap < 120 || caption > 2 * (inner - fieldWidth - ControlGap));
        if (!stacked) {
            labelWidth = std::min(caption + 1, inner - fieldWidth - ControlGap);
            fieldX = labelX + labelWidth + ControlGap;
        }
    }
    labelLines = Wrap(c, label, LabelSize, labelWidth);
    detailLines = inlineValue || section ? std::vector<std::wstring>{}
        : Wrap(c, description, DetailSize, width - labelX - RowInset);
    const float textEnd = labelX + std::max(Widest(c, labelLines, LabelSize), Widest(c, detailLines, DetailSize));
    hitWidth = std::min(width, std::max(textEnd, fieldX + fieldWidth) + RowInset);
    const float labelHeight = std::max(1.0f, static_cast<float>(labelLines.size())) * LabelLine;
    primaryHeight = labelHeight;
    if (check) primaryHeight = std::max(labelHeight, CheckSize);
    else if (fieldWidth > 0) primaryHeight = stacked ? labelHeight + 3 + FieldHeight : std::max(labelHeight, FieldHeight);
    const float padding = section ? 7.0f : 8.0f;
    height = primaryHeight + static_cast<float>(detailLines.size()) * DetailLine + padding + RowGap;
}

Rect Panel::Row::ControlBox(Rect box) const {
    const float content = primaryHeight + static_cast<float>(detailLines.size()) * DetailLine;
    const float top = box.y + (box.h - content) / 2;
    if (type == FMP_TOGGLE) return {box.x + fieldX, top, CheckSize, CheckSize};
    const float fieldY = stacked ? primaryHeight - FieldHeight : (primaryHeight - FieldHeight) / 2;
    return {box.x + fieldX, top + fieldY, fieldWidth, FieldHeight};
}

bool Panel::Row::Actionable() const {
    return !disabled && ((type >= FMP_TOGGLE && type <= FMP_INPUT) || type == FMP_STEPPER ||
                         type == FMP_SEGMENTED || type == FMP_KEYBIND);
}

void Panel::Configure(std::wstring path, std::wstring gameLanguage, std::wstring localization,
                      void (*playSound)(Sound)) {
    config_ = std::move(path);
    playSound_ = playSound;
    languageOverride_ = "en";
    shortcut_ = FmpKeys::DefaultPanel;
    LoadLocales(localization);
    if (!config_.empty()) {
        const auto settings = Platform::ReadSettings(config_);
        LoadPins(settings.pins);
        scalePercent_ = std::clamp(settings.scale, 85, 125);
        openWorkbench_ = settings.home != 0;
        dim_ = settings.dim != 0;
        highContrast_ = settings.contrast != 0;
        transparency_ = std::clamp(settings.transparency, 0, 100);
        if (const uint32_t chord = FmpKeys::Parse(settings.shortcut)) {
            shortcut_ = chord;
        } else if (settings.shortcut.empty()) {
            // The old default F9 migrates; choices that differed from it still work.
            constexpr uint32_t legacy[] = {0x75, 0x76, FmpKeys::DefaultPanel, 0x79};
            const int index = settings.legacyShortcut;
            if (index >= 0 && index < static_cast<int>(std::size(legacy))) shortcut_ = legacy[index];
        }
        const std::string code = Narrow(settings.language);
        if (Lower(code) == "system") languageOverride_.clear();
        else if (const Locale* locale = FindLocale(code)) languageOverride_ = locale->code;
    }
    shortcutLabel_ = FmpKeys::Format(shortcut_);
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
    InvalidateCatalog();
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
    row.id = "contrast";
    row.label = panel.Text("settings.contrast.label");
    row.description = panel.Text("settings.contrast.description");
    row.value = panel.HighContrast();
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
    writer->add_pair(writer->context, &transparency, &row);
    FmpRow scale = transparency;
    scale.id = "scale";
    scale.label = panel.Text("settings.scale.label");
    scale.description = panel.Text("settings.scale.description");
    scale.value = panel.scalePercent_;
    scale.minimum = 85;
    scale.maximum = 125;
    scale.step = 5;
    writer->add(writer->context, &scale);
    row.type = FMP_SECTION;
    row.id = nullptr;
    row.label = panel.Text("settings.section.input");
    row.description = nullptr;
    writer->add(writer->context, &row);
    row.type = FMP_KEYBIND;
    row.id = "hotkey";
    row.label = panel.Text("settings.hotkey.label");
    row.description = panel.Text("settings.hotkey.description");
    row.value = panel.shortcut_;
    writer->add(writer->context, &row);
    row.type = FMP_TOGGLE;
    row.id = "home";
    row.label = panel.Text("settings.home.label");
    row.description = panel.Text("settings.home.description");
    row.value = panel.openWorkbench_;
    writer->add(writer->context, &row);
}

void Panel::ChangeSetting(void* data, const FmpEvent* event) {
    auto& panel = *static_cast<Panel*>(data);
    const std::string_view id(event->row_id);
    if (id == "dim") panel.dim_ = event->value != 0;
    if (id == "scale") panel.scalePercent_ = static_cast<int>(event->value);
    if (id == "home") panel.openWorkbench_ = event->value != 0;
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
    if (id == "hotkey") {
        panel.shortcut_ = static_cast<uint32_t>(event->value);
        panel.shortcutLabel_ = FmpKeys::Format(panel.shortcut_);
    }
    panel.SaveSettings();
}

void Panel::SaveSettings() const {
    if (config_.empty()) return;
    Platform::Settings settings;
    settings.dim = dim_;
    settings.home = openWorkbench_;
    settings.scale = scalePercent_;
    settings.contrast = highContrast_;
    settings.transparency = transparency_;
    settings.shortcut = shortcutLabel_;
    settings.language = languageOverride_.empty() ? L"system" : Widen(languageOverride_);
    for (const auto& pin : pins_) {
        if (!settings.pins.empty()) settings.pins += L',';
        settings.pins += Widen(pin.Encode());
    }
    Platform::WriteSettings(config_, settings);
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
    InvalidateCatalog();
    return FMP_OK;
}

FmpResult Panel::Unregister(const char* mod, const char* id) {
    if (building_) return FMP_BUSY;
    if (!ValidId(mod) || !ValidId(id) || std::strcmp(mod, "FactoryModPanel") == 0) return FMP_INVALID_ARGUMENT;
    const int index = Find(mod, id);
    if (index < 0) return FMP_NOT_FOUND;
    const std::string group = pages_[index].group;
    if (current_ == HomePage) {
        FinishInput(false);
        capture_ = picker_ = drag_ = -1;
    }
    if (index == searchReturn_) searchReturn_ = HomePage;
    else if (index < searchReturn_) --searchReturn_;
    pages_.erase(pages_.begin() + index);
    InvalidateCatalog();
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
    if (index == current_ || (current_ == HomePage && std::any_of(pins_.begin(), pins_.end(),
            [&](const Route& pin) { return !pin.control.empty() && pin.From(pages_[index]); }))) dirty_ = true;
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
    capture_ = -1;
    if (IsSettings(index) && !IsSettings(current_)) {
        returnPage_ = current_;
        returnRow_ = rowFirst_;
        returnNav_ = navFirst_;
    }
    current_ = index;
    nativeTarget_.clear();
    pending_ = {};
    nativeMiss_ = pinLimitReached_ = false;
    if (current_ < 0) InvalidateCatalog();
    if (index >= 0 && !IsSettings(index)) {
        const auto key = PageRoute(index);
        std::erase(recent_, key);
        recent_.insert(recent_.begin(), key);
        if (recent_.size() > 5) recent_.pop_back();
    }
    editorFailed_ = false;
    if (current_ >= 0) folded_.erase(pages_[current_].group);
    rowFirst_ = 0;
    picker_ = drag_ = -1;
    focus_.reset();
    hits_.clear();
    navDirty_ = dirty_ = true;
}

void Panel::SetStandardPages(const std::vector<std::pair<std::string, std::wstring>>& mods) {
    InvalidateCatalog();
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
    InvalidateCatalog();
    if (current_ >= 0) folded_.erase(pages_[current_].group);
    navDirty_ = dirty_ = true;
}

void Panel::OnClose() {
    if (Searching()) {
        SelectIndex(searchReturn_);
        rowFirst_ = searchReturnRow_;
        navFirst_ = searchReturnNav_;
    }
    InvalidateCatalog();
    FinishInput(false);
    capture_ = picker_ = drag_ = -1;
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
    pins_.clear();
    recent_.clear();
    native_.clear();
    searchReturn_ = HomePage;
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
    return std::any_of(collecting_->begin(), collecting_->end(), [&](const Row& row) {
        return row.id == id || std::any_of(row.buttons.begin(), row.buttons.end(), [&](const Button& button) {
            return button.id == id;
        });
    });
}

FmpResult Panel::AddRow(void* context, const FmpRow* row) {
    if (!context) return FMP_INVALID_ARGUMENT;
    auto& panel = *static_cast<Panel*>(context);
    if (!panel.building_) return FMP_BUSY;
    if (!row || row->size < offsetof(FmpRow, text) || row->type > FMP_KEYBIND ||
        (row->type >= FMP_INPUT && row->size < offsetof(FmpRow, buttons)) || !row->label || !*row->label ||
        panel.collecting_->size() >= 512) return FMP_INVALID_ARGUMENT;

    Row next;
    next.type = row->type;
    next.label = CopyText(row->label, 192);
    next.description = CopyText(row->description, 320);
    next.disabled = row->disabled != 0;
    const bool hasEvent = panel.pages_[panel.buildingPage_].event != nullptr;
    if (next.type == FMP_STEPPER || next.type == FMP_SEGMENTED || next.type == FMP_KEYBIND ||
        (row->type >= FMP_TOGGLE && row->type <= FMP_INPUT)) {
        if (!ValidId(row->id) || panel.HasControlId(row->id)) return FMP_INVALID_ARGUMENT;
        next.id = row->id;
        next.disabled |= !hasEvent;
    }
    switch (row->type) {
    case FMP_KEYBIND:
        if (!std::isfinite(row->value) || row->value < 0 || row->value > 0xfff ||
            std::floor(row->value) != row->value) return FMP_INVALID_ARGUMENT;
        next.value = row->value;
        next.text = FmpKeys::Format(static_cast<uint32_t>(row->value));
        if (next.text.empty()) return FMP_INVALID_ARGUMENT;
        next.button = panel.Text("keybind.capture");
        break;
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
    if (!panel.IsSettings(panel.buildingPage_) && !(next.inputFlags & FMP_INPUT_MASKED) &&
        (!next.id.empty() || !next.buttons.empty())) {
        next.route = panel.PageRoute(panel.buildingPage_);
        next.route.type = next.type;
        next.route.control = next.buttons.empty() ? next.id : next.buttons.front().id;
    }
    panel.collecting_->push_back(std::move(next));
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
    const size_t first = panel.collecting_->size();
    auto result = AddRow(context, left);
    if (result != FMP_OK) return result;
    result = AddRow(context, right);
    if (result != FMP_OK) {
        panel.collecting_->pop_back();
        return result;
    }
    (*panel.collecting_)[first].declaredPair = (*panel.collecting_)[first].paired = (*panel.collecting_)[first].pairStart = true;
    (*panel.collecting_)[first + 1].paired = true;
    return FMP_OK;
}

std::vector<Panel::Row> Panel::BuildPage(int index, bool& failed) {
    std::vector<Row> result;
    const auto& page = pages_[index];
    const FmpWriter writer{sizeof(FmpWriter), this, AddRow, language_.c_str(), AddPair};
    collecting_ = &result;
    buildingPage_ = index;
    building_ = true;
    try {
        page.build(page.data, &writer);
    } catch (...) {
        result.clear();
        failed = true;
    }
    building_ = false;
    buildingPage_ = -1;
    collecting_ = nullptr;
    return result;
}

void Panel::RebuildRows() {
    dirty_ = false;
    measuredWidth_ = 0;
    failed_ = false;
    hits_.clear();
    Route previous;
    std::string focusId;
    if (focus_ && (focus_->target == Target::Row || focus_->target == Target::Link || focus_->target == Target::Button)) {
        const Row& row = rows_[focus_->index];
        previous = row.route;
        focusId = focus_->target == Target::Button ? row.buttons[focus_->button].id : row.id;
        focus_.reset();
    }
    rows_.clear();
    if (current_ < 0) {
        if (catalogDirty_) {
            if (readNative_) native_ = readNative_();
            changedCount_ = static_cast<int>(std::count_if(native_.begin(), native_.end(),
                [](const NativeSetting& entry) { return entry.changed; }));
            if (Searching()) IndexPages();
            catalogDirty_ = false;
        }
        if (Searching()) {
            RebuildSearch();
            return;
        }
        RebuildWorkbench();
    } else if (pages_[current_].build) {
        rows_ = BuildPage(current_, failed_);
    }
    if (!previous.Empty() || !focusId.empty()) {
        for (const auto item : FocusOrder()) {
            if (item.target != Target::Button && item.target != Target::Row && item.target != Target::Link) continue;
            const auto& row = rows_[item.index];
            if (row.route == previous && (item.target == Target::Button ? row.buttons[item.button].id : row.id) == focusId) {
                focus_ = item;
                break;
            }
        }
    }
}

void Panel::Draw(const Canvas& screen, float width, float height, Point mouse) {
    hits_.clear();
    if (width < 320 || height < 240) { frame_ = bodyArea_ = {}; return; }
    const float baseScale = std::min({width / 760.0f, height / 900.0f, 2.4f});
    scale_ = std::min({baseScale * (scalePercent_ / 100.0f), width / 760.0f, height / (PanelHeight + 32)});
    const bool navChanged = navDirty_;
    if (navDirty_) RebuildNav();
    if (dirty_ && !IsEditing() && !IsCapturingKey() && picker_ < 0 && drag_ < 0) RebuildRows();
    const bool settings = IsSettings(current_);
    const bool native = !StandardMod().empty();
    panelWidth_ = std::min(PanelWidth, width / scale_ - 32);
    const float frameWidth = panelWidth_ * scale_, frameHeight = PanelHeight * scale_;
    frame_ = {(width - frameWidth) / 2, (height - frameHeight) / 2, frameWidth, frameHeight};
    Transform transform{screen, frame_.x, frame_.y, scale_};
    const Canvas c{&transform, Transform::DrawRect, Transform::DrawLine, Transform::DrawText, Transform::Measure,
                   Transform::NextLayer, screen.pixelsPerUnit * scale_};
    const float inset = native ? 4.0f : BodyInset;
    const float left = (settings ? 0.0f : Sidebar) + inset;
    const float contentWidth = panelWidth_ - left - inset;
    const float tools = Searching() ? 58.0f : current_ == HomePage ? 80.0f : 0.0f;
    if (measuredWidth_ != contentWidth || measuredScale_ != scale_) {
        measuredWidth_ = contentWidth;
        measuredScale_ = scale_;
        pageDescription_.clear();
        if (current_ >= 0 && !settings && !native)
            pageDescription_ = Wrap(c, pages_[current_].description, DetailSize, contentWidth);
        // Keep both the controls and the frame accessible with very long translations.
        const float available = PanelHeight - FooterHeight - HeaderHeight - 12 - tools -
                                static_cast<float>(pageDescription_.size()) * DetailLine;
        rowsHeight_ = 0;
        for (int first = 0; first < static_cast<int>(rows_.size()); first = NextLine(first)) {
            auto& row = rows_[first];
            const bool adjacentChecks = contentWidth >= 580 && row.type == FMP_TOGGLE &&
                first + 1 < static_cast<int>(rows_.size()) && !rows_[first + 1].declaredPair && rows_[first + 1].type == FMP_TOGGLE;
            row.pairStart = row.paired = row.declaredPair || adjacentChecks;
            if (row.pairStart) {
                rows_[first + 1].paired = true;
                rows_[first + 1].pairStart = false;
            }
            const float w = row.pairStart ? (contentWidth - ButtonGap) / 2 : contentWidth;
            for (int i = first; i < NextLine(first); ++i) rows_[i].Measure(c, w);
            if (row.pairStart && LineHeight(first) > available) {
                row.pairStart = row.paired = rows_[first + 1].paired = false;
                row.Measure(c, contentWidth);
            }
            if (!row.link && row.height > available && !row.detailLines.empty()) {
                while (row.height > available && !row.detailLines.empty()) {
                    row.detailLines.pop_back();
                    row.height -= DetailLine;
                }
                if (!row.detailLines.empty()) row.detailLines.back() += L"…";
            }
            rowsHeight_ += LineHeight(first);
        }
    }
    const float bodyTop = HeaderHeight + (native ? 4 : 6) + tools + static_cast<float>(pageDescription_.size()) * DetailLine;
    const float navTop = HeaderHeight + 88;
    const float foot = PanelHeight - FooterHeight;
    bodyArea_ = {left, bodyTop, contentWidth, foot - bodyTop - 6};
    navArea_ = {4, navTop, Sidebar - 8, foot - navTop - 4};
    rowFirst_ = std::clamp(rowFirst_, 0, LastFirstRow());
    if (rowFirst_ > 0 && rows_[rowFirst_ - 1].pairStart) --rowFirst_;
    if (!pending_.Empty()) {
        const auto match = std::find_if(rows_.begin(), rows_.end(), [&](const Row& row) { return row.route == pending_; });
        if (match != rows_.end()) {
            const int index = static_cast<int>(match - rows_.begin());
            keyboardFocus_ = true;
            SetFocus({match->buttons.empty() ? Target::Row : Target::Button, index});
        }
        pending_ = {};
    }
    RevealNav(-1);
    if (navChanged && current_ >= 0) { // Negative page indices are the workbench and search.
        const auto selected = std::find_if(nav_.begin(), nav_.end(), [&](const NavItem& item) { return item.page == current_; });
        if (selected != nav_.end()) RevealNav(static_cast<int>(selected - nav_.begin()));
    }
    if (dim_) Fill(screen, {0, 0, width, height}, Shadow, 0.61f);
    mouse = {(mouse.x - frame_.x) / scale_, (mouse.y - frame_.y) / scale_};
    if (drag_ >= 0 && drag_ < static_cast<int>(rows_.size()) && std::isfinite(mouse.x))
        dragValue_ = SliderValue(rows_[drag_], mouse.x);

    const float alpha = BackgroundAlpha();
    if (alpha > 0) {
        Fill(c, {-5, 4, 5, PanelHeight - 4}, Shadow, alpha * .26f);
        Fill(c, {panelWidth_, 4, 5, PanelHeight - 4}, Shadow, alpha * .26f);
        Fill(c, {-5, PanelHeight, panelWidth_ + 10, 8}, Shadow, alpha * .26f);
    }
    Fill(c, {0, 0, panelWidth_, HeaderHeight}, Header, alpha);
    Fill(c, {0, foot, panelWidth_, FooterHeight}, Footer, alpha);
    const float split = settings ? 0.0f : Sidebar;
    if (!settings) Fill(c, {0, HeaderHeight, Sidebar, foot - HeaderHeight}, Side, alpha);
    Fill(c, {split, HeaderHeight, panelWidth_ - split, foot - HeaderHeight}, Body, alpha);
    Outline(c, {0, 0, panelWidth_, PanelHeight}, Edge);
    if (!settings) Fill(c, {1, 4, Sidebar - 2, HeaderHeight - 5}, Hover, alpha);
    Fill(c, {1, HeaderHeight - 1, panelWidth_ - 2, 1}, Line);
    Fill(c, {1, foot, panelWidth_ - 2, 1}, Line);
    if (!settings) {
        Fill(c, {Sidebar - 1, 2, 1, foot - 2}, Line);
        // Three angled bars form the panel mark and stay crisp at fractional DPI.
        for (int i = 0; i < 3; ++i) {
            const float x = 16.0f + i * 7;
            Segment(c, {x, 33}, {x + 6, 17}, i == 2 ? Ink : Orange, 4);
        }
        Label(c, {46, 2, Sidebar - 53, HeaderHeight - 3}, Text("panel.title"), 19, Ink);
    }
    const float titleLeft = split + BodyInset;
    std::wstring title = current_ >= 0 ? pages_[current_].title : Text(Searching() ? "search.title" : "bench.title");
    if (Searching()) title += L"   /   " + std::to_wstring(rows_.size());
    float titleRight = panelWidth_ - 54;
    if (Searching() && changesOnly_) {
        Label(c, {titleRight - 230, 2, 230, HeaderHeight - 3}, Text("search.values"), 15, OrangeHi, Align::Right);
        titleRight -= 230;
    }
    if (!settings && current_ >= 0) {
        const auto* label = Text(IsPinned(PageRoute(current_)) ? "bench.pinned" : "bench.pinPage");
        const float w = std::min(174.0f, TextWidth(c, label, 14) + 39);
        titleRight -= w;
        DrawPin(c, {titleRight, 10, w, 30}, -1, mouse);
    }
    Label(c, {titleLeft + 4, 2, titleRight - titleLeft - 12, HeaderHeight - 3}, title, 22, Ink);
    const Rect close{panelWidth_ - 49, 1, 48, HeaderHeight - 2};
    const bool closeHover = close.Contains(mouse);
    Fill(c, close, closeHover ? Orange : Hover, closeHover ? 1 : alpha);
    const Point centre{close.x + close.w / 2, close.y + close.h / 2};
    Segment(c, {centre.x - 6, centre.y - 6}, {centre.x + 6, centre.y + 6}, Ink, 2);
    Segment(c, {centre.x + 6, centre.y - 6}, {centre.x - 6, centre.y + 6}, Ink, 2);
    hits_.push_back({close, Target::Close, 0});
    if (Focused(Target::Close)) Outline(c, close, OrangeHi, 2);

    if (!settings) {
        DrawTools(c, mouse);
        DrawNavigation(c, mouse);
    }
    DrawPage(c, mouse);
    DrawFooter(c, mouse);
    DrawPrompts(c);
    UpdateHover(mouse);
}

Rect Panel::SearchBounds() const {
    if (!Searching()) return {};
    return {frame_.x + searchBox_.x * scale_, frame_.y + searchBox_.y * scale_,
            searchBox_.w * scale_, searchBox_.h * scale_};
}

void Panel::DrawPin(const Canvas& c, Rect box, int index, Point mouse) {
    const bool pinned = IsPinned(index < 0 ? PageRoute(current_) : rows_[index].route);
    const bool over = box.Contains(mouse) && picker_ < 0;
    const bool page = index < 0;
    const auto color = pinned || over ? OrangeHi : page ? Muted : Faint;
    if (over || page) Box(c, box, over ? Hover : Field, over && highContrast_ ? Ink : pinned ? OrangeLo : Line);
    Bookmark(c, {box.x + (page ? 16 : box.w / 2), box.y + box.h / 2}, color, pinned);
    if (page) Label(c, {box.x + 30, box.y, box.w - 34, box.h}, Text(pinned ? "bench.pinned" : "bench.pinPage"), 14, color);
    hits_.push_back({box, Target::Pin, index});
}

void Panel::DrawTools(const Canvas& c, Point mouse) {
    const Rect home{8, HeaderHeight + 8, Sidebar - 16, 34};
    const Rect search{8, home.y + 40, home.w, 32};
    const bool here = current_ == HomePage;
    const bool homeOver = home.Contains(mouse) && picker_ < 0;
    Fill(c, home, here ? Orange : homeOver ? Hover : Header, here ? 1 : BackgroundAlpha());
    const auto ink = Ink;
    for (int i = 0; i < 4; ++i)
        Fill(c, {home.x + 11 + (i % 2) * 9, home.y + 9 + (i / 2) * 9, 6, 6}, ink);
    Label(c, {home.x + 36, home.y, home.w - 70, home.h}, Text("bench.title"), 17, ink);
    Label(c, {home.x + home.w - 34, home.y, 24, home.h}, std::to_wstring(pins_.size()), 15, ink, Align::Right);
    if (Focused(Target::Home) || (homeOver && highContrast_)) Outline(c, home, Ink, 2);
    hits_.push_back({home, Target::Home, 0});

    const bool over = search.Contains(mouse) && picker_ < 0;
    Fill(c, search, Searching() ? Orange : over ? FieldEdge : SearchGray);
    Magnifier(c, {search.x + search.w - 20, search.y + 14}, Ink);
    Label(c, {search.x + 10, search.y, search.w - 46, search.h}, Text("search.title"), 16, Ink);
    if (Focused(Target::Search) || (over && highContrast_)) Outline(c, search, Ink, 2);
    hits_.push_back({search, Target::Search, 0});
    if (current_ >= 0) return;

    const float left = bodyArea_.x, width = bodyArea_.w;
    const auto changed = std::to_wstring(changedCount_);
    if (Searching()) {
        const float filter = std::clamp(TextWidth(c, Text("search.changed"), 15) + 55, 130.0f, width * .43f);
        const Rect input{left, HeaderHeight + 12, width - filter - 8, 38};
        Fill(c, input, SearchGray);
        Magnifier(c, {left + input.w - 22, input.y + 17}, Ink);
        searchBox_ = {left + 10, input.y + 1, input.w - 46, input.h - 2};
        hits_.push_back({input, Target::Search, 0});
        const Rect toggle{left + width - filter, input.y, filter, input.h};
        const bool hot = toggle.Contains(mouse);
        Fill(c, toggle, changesOnly_ ? Orange : hot ? SearchGray : Hover);
        if (changesOnly_) Check(c, {toggle.x + 16, toggle.y + toggle.h / 2}, 6, Ink);
        Label(c, {toggle.x + 8, toggle.y, toggle.w - 12, toggle.h}, Text("search.changed"), 15,
              Ink, Align::Center);
        if (Focused(Target::Changes) || (hot && highContrast_)) Outline(c, toggle, Ink, 2);
        hits_.push_back({toggle, Target::Changes, 0});
        return;
    }

    // A quick path even on a first run with only SML-based mods installed.
    const auto tile = [&](Rect box, Target target, const std::wstring& count, const wchar_t* label,
                          const std::wstring& detail, uint32_t color) {
        const bool hot = box.Contains(mouse) && picker_ < 0;
        Fill(c, box, hot ? Hover : Header, hot ? 1 : BackgroundAlpha());
        Fill(c, {box.x, box.y, 3, box.h}, color);
        const float size = std::max(50.0f, TextWidth(c, count, 29) + 21);
        Label(c, {box.x + 4, box.y, size, box.h}, count, 29, color, Align::Center);
        const float x = box.x + size + 10;
        Label(c, {x, box.y + 9, box.w - size - 29, 24}, label, 18, Ink);
        Label(c, {x, box.y + 34, box.w - size - 24, 20}, detail, 14, Muted);
        if (Focused(target, 1) || (hot && highContrast_)) Outline(c, box, Ink, 2);
        hits_.push_back({box, target, 1});
    };
    const float w = (width - 8) / 2;
    tile({left, HeaderHeight + 10, w, 64}, Target::Search, std::to_wstring(pages_.size() - 1),
         Text("bench.pages"), Text("search.hint"), OrangeHi);
    tile({left + w + 8, HeaderHeight + 10, w, 64}, Target::Changes, changed,
         Text("search.changed"), Text("search.diff"), OrangeHi);
}

void Panel::DrawPrompts(const Canvas& c) const {
    // Match the game's action strip without moving the frame or reducing the editor viewport.
    // At 125% scale there are still 40 design units below the frame.
    const float room = frame_.y / scale_;
    const bool compact = room < 58;
    const float captionSize = compact ? 14.0f : 17.0f;
    const float keySize = compact ? 14.0f : 16.0f;
    const float gap = compact ? 10.0f : 16.0f;
    const float capHeight = compact ? 18.0f : 23.0f;
    const float keyOffset = compact ? 18.0f : 29.0f;
    const float y = PanelHeight + std::clamp(room - keyOffset - capHeight - 3, 1.0f, 14.0f);
    struct Hint {
        std::wstring_view label, keys;
        float width, cap;
    };
    Hint hints[6]{};
    int count = 0;
    float total = 0;
    const auto add = [&](const char* action, std::wstring_view keys) {
        const auto* caption = Text(action);
        const float cap = std::max(34.0f, TextWidth(c, keys, keySize) + 18);
        const float width = std::max({88.0f, cap + 18, TextWidth(c, caption, captionSize) + 26});
        total += width + (count ? gap : 0);
        hints[count++] = {caption, keys, width, cap};
    };
    const bool settings = IsSettings(current_);
    const Route* selected = nullptr;
    if (focus_ && (focus_->target == Target::Row || focus_->target == Target::Link || focus_->target == Target::Button))
        selected = &rows_[focus_->index].route;
    const auto pin = [&] {
        if (selected && selected->Empty()) return;
        if (!selected && current_ < 0) return;
        const bool pinned = selected ? IsPinned(*selected) : IsPinned(PageRoute(current_));
        add(pinned ? "hint.unpin" : "hint.pin", L"Ctrl + P");
    };

    std::wstring close;
    if (IsCapturingKey() || drag_ >= 0) {
        add("input.cancel", L"Esc");
    } else if (IsEditing()) {
        add("hint.all", L"Ctrl + A");
        add("input.paste", L"Ctrl + V");
        add("input.apply", L"Enter");
        add("input.cancel", L"Esc");
    } else if (picker_ >= 0) {
        add("hint.select", L"↑ / ↓");
        add("input.apply", L"Enter");
        add("input.cancel", L"Esc");
    } else if (Searching()) {
        if (!rows_.empty()) {
            add("hint.select", L"↑ / ↓");
            add("hint.open", L"Enter");
            pin();
        }
        add("bench.title", L"Ctrl + Home");
        add("hint.back", L"Esc");
    } else if (settings) {
        add("hint.select", L"Tab");
        add("input.apply", L"Enter");
        add("hint.back", L"Esc");
        add("hint.close", shortcutLabel_);
    } else {
        if (shortcut_ != (FMP_KEY_CTRL | 'F')) add("search.title", L"Ctrl + F");
        if (current_ == HomePage || StandardMod().empty()) add("hint.select", L"Tab");
        if (shortcut_ != (FMP_KEY_CTRL | 'P')) pin();
        if (current_ != HomePage && shortcut_ != (FMP_KEY_CTRL | 0x24)) add("bench.title", L"Ctrl + Home");
        close = shortcutLabel_ + L" / Esc";
        add("hint.close", close);
    }

    // Fit translated action names and long recorded chords as a group. Reserve the key width first.
    const float spacing = (count - 1) * gap;
    const float fit = std::min(1.0f, (panelWidth_ - spacing) / (total - spacing));
    float x = (panelWidth_ - spacing - (total - spacing) * fit) * .5f;
    for (int i = 0; i < count; ++i) {
        const auto& hint = hints[i];
        const float w = hint.width * fit;
        const float cap = std::min(hint.cap, w - 6);
        Fill(c, {x, y, w, keyOffset + (compact ? 3 : 6)}, Shadow, .70f);
        Label(c, {x + 3, y, w - 6, keyOffset}, hint.label, captionSize, Ink, Align::Center);
        const Rect key{x + (w - cap) * .5f, y + keyOffset, cap, capHeight};
        Fill(c, key, Orange);
        Label(c, key, hint.keys, keySize * fit, Ink, Align::Center);
        x += w + gap;
    }
}

void Panel::DrawFooter(const Canvas& c, Point mouse) {
    const bool settings = IsSettings(current_);
    const float y = PanelHeight - FooterHeight + 1;
    const Rect action{1, y, Sidebar - 2, FooterHeight - 2};
    const bool hover = action.Contains(mouse);
    if (hover) Fill(c, action, Hover);
    if ((hover && highContrast_) || Focused(Target::Settings)) Outline(c, action, Ink, 2);
    const Point icon{action.x + 18, action.y + action.h / 2};
    if (settings) {
        Segment(c, {icon.x - 6, icon.y}, {icon.x + 6, icon.y}, OrangeHi, 2);
        Segment(c, {icon.x - 6, icon.y}, {icon.x, icon.y - 6}, OrangeHi, 2);
        Segment(c, {icon.x - 6, icon.y}, {icon.x, icon.y + 6}, OrangeHi, 2);
    } else Gear(c, icon, OrangeHi);
    Label(c, {action.x + 34, y, action.w - 40, action.h},
          Text(settings ? "settings.back" : "settings.category"), 15, Ink);
    hits_.push_back({action, Target::Settings, 0});
    if (IsEditing()) {
        const auto button = [&](float x, const wchar_t* label, Target target) {
            const Rect box{x, y + 2, 76, FooterHeight - 6};
            DrawButton(c, box, label, true, box.Contains(mouse), highContrast_);
            hits_.push_back({box, target, edit_});
        };
        Label(c, {Sidebar + BodyInset, y, panelWidth_ - Sidebar - 350, action.h}, rows_[edit_].label, 14, Muted);
        button(panelWidth_ - 326, Text("input.paste"), Target::PasteInput);
        button(panelWidth_ - 246, Text("input.clear"), Target::ClearInput);
        button(panelWidth_ - 166, Text("input.cancel"), Target::CancelInput);
        button(panelWidth_ - 86, Text("input.apply"), Target::ApplyInput);
        return;
    }
    const Rect hint{Sidebar + BodyInset, y, panelWidth_ - Sidebar - 2 * BodyInset, action.h};
    if (pinLimitReached_) Label(c, hint, Text("bench.full"), 15, OrangeHi);
    else if (const auto* hit = HitAt(mouse); hit && hit->target == Target::Pin) {
        const auto route = hit->index < 0 ? PageRoute(current_) : rows_[hit->index].route;
        Label(c, hint, Text(IsPinned(route) ? "bench.remove" : "bench.pin"), 15, OrangeHi);
    } else if (!nativeTarget_.empty())
        Label(c, hint, nativeMiss_ ? std::wstring(Text("search.manual")) + L"  " + nativeTarget_ : nativeTarget_,
              15, OrangeHi);
    else if (rowsHeight_ > bodyArea_.h + 0.5f) Label(c, hint, Text("footer.scroll"), 14, Muted, Align::Right);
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
    const int last = std::min(limit, navFirst_ + static_cast<int>(navArea_.h / NavHeight));
    const bool scroll = last - navFirst_ < limit;
    for (int index = navFirst_; index < last; ++index) {
        const NavItem& item = nav_[index];
        const Rect box{navArea_.x, navArea_.y + (index - navFirst_) * NavHeight,
                       navArea_.w - (scroll ? 5 : 0), NavHeight - 1};
        const bool group = item.page < 0;
        const bool active = !group && item.page == current_;
        const bool hover = box.Contains(mouse) && picker_ < 0;
        const bool parent = group && current_ >= 0 && pages_[current_].group == item.group;
        const float center = box.y + box.h / 2;
        if (active || hover) Fill(c, box, active ? Orange : Hover);
        if (group) {
            Chevron(c, {box.x + 10, center}, !folded_.contains(item.group), parent ? OrangeHi : Muted);
            Label(c, {box.x + 22, box.y, box.w - 27, box.h}, item.label, 15, parent ? OrangeHi : Faint);
        } else {
            const bool pinned = IsPinned(PageRoute(item.page));
            Label(c, {box.x + 24, box.y, box.w - (pinned ? 48 : 30), box.h}, item.label, 16, Ink);
            if (pinned) Bookmark(c, {box.x + box.w - 13, center}, active ? Ink : OrangeHi, true);
        }
        const bool outline = (hover && highContrast_) || Focused(Target::Nav, index);
        if (outline) Outline(c, box, Ink, 2);
        hits_.push_back({box, Target::Nav, index});
    }
    if (scroll) Scrollbar(c, {navArea_.x + navArea_.w - 3, navArea_.y, 3, navArea_.h}, navFirst_, last, limit);
}

void Panel::DrawPage(const Canvas& c, Point mouse) {
    const float left = bodyArea_.x;
    const float center = left + bodyArea_.w / 2;
    float descriptionY = HeaderHeight + 3;
    for (const auto& line : pageDescription_) {
        Label(c, {left, descriptionY, bodyArea_.w, DetailLine}, line, DetailSize, Muted);
        descriptionY += DetailLine;
    }
    if (current_ >= 0 && !pages_[current_].build && !editorFailed_) return;
    if (rows_.empty()) {
        const auto* message = Text(Searching() ? changesOnly_ && query_.empty() ? "search.defaults" : "search.none" : failed_ || editorFailed_ ? "page.failed" : "page.empty");
        EmptyGlyph(c, {center, bodyArea_.y + 4}, failed_ || editorFailed_ ? Orange : Faint);
        Label(c, {left, bodyArea_.y + 52, bodyArea_.w, 28}, message, 17, Muted, Align::Center);
        return;
    }

    Rect anchor{};
    float y = bodyArea_.y;
    int last = rowFirst_;
    for (; last < static_cast<int>(rows_.size()); last = NextLine(last)) {
        const float h = LineHeight(last);
        if (y + h > bodyArea_.y + bodyArea_.h + 0.01f) break;
        Rect box{bodyArea_.x, y, bodyArea_.w, h - RowGap};
        if (rows_[last].pairStart) box.w = (box.w - ButtonGap) / 2;
        for (int i = last; i < NextLine(last); ++i) {
            DrawRow(c, rows_[i], box, i, mouse);
            if (picker_ == i) anchor = box;
            box.x += box.w + ButtonGap;
        }
        y += h;
    }
    Scrollbar(c, {bodyArea_.x + bodyArea_.w + 3, bodyArea_.y, 3, bodyArea_.h},
              rowFirst_, last, static_cast<int>(rows_.size()));
    if (anchor.w > 0) DrawChoices(c, anchor, mouse);
    else picker_ = -1;
}

void Panel::DrawRow(const Canvas& c, const Row& row, Rect box, int index, Point mouse) {
    if (!row.route.Empty()) {
        box.w -= PinWidth;
        DrawPin(c, {box.x + box.w + 1, box.y + (box.h - 26) / 2, PinWidth - 2, 26}, index, mouse);
    }
    if (row.link) {
        const bool over = !row.disabled && box.Contains(mouse) && picker_ < 0;
        const bool focused = Focused(Target::Link, index);
        const float mid = box.y + box.h / 2;
        if (over || focused) Fill(c, box, over ? Hover : CardFocus);
        if (focused || (over && highContrast_)) Outline(c, box, focused ? OrangeHi : Ink, 2);
        if (row.changed) Fill(c, {box.x + 2, mid - 9, 3, 18}, OrangeHi);
        const float source = std::min(box.w * .32f, TextWidth(c, row.source, 14) + 2);
        const float readout = row.text.empty() ? 0 : std::min(box.w * .34f, TextWidth(c, row.text, 15) + 26);
        const float right = box.x + box.w - 28;
        Label(c, {box.x + 11, box.y, box.w - source - readout - 56, box.h}, row.label, 17, row.disabled ? Faint : Ink);
        Label(c, {right - readout - source, box.y, source, box.h}, row.source, 14, Muted, Align::Right);
        if (readout > 0) Label(c, {right - readout + 16, box.y, readout - 16, box.h},
                               row.text, 15, row.changed ? OrangeHi : Ink, Align::Right);
        if (!row.disabled) {
            const float x = box.x + box.w - 15;
            Segment(c, {x,mid - 4}, {x + 4,mid}, OrangeHi);
            Segment(c, {x + 4,mid}, {x,mid + 4}, OrangeHi);
            hits_.push_back({box, Target::Link, index});
        }
        Fill(c, {box.x + 8, box.y + box.h, box.w - 8, 1}, LineSoft, BackgroundAlpha());
        return;
    }
    const bool section = row.type == FMP_SECTION;
    const bool text = row.type == FMP_TEXT;
    const bool interactive = row.Actionable();
    const bool active = edit_ == index || drag_ == index || picker_ == index || capture_ == index;
    const Rect target{box.x, box.y, row.hitWidth, box.h};
    const bool hover = interactive && target.Contains(mouse) && picker_ < 0;
    const bool lit = hover && !active;
    if (section) Fill(c, box, Header, BackgroundAlpha());
    if (row.paired && !row.pairStart)
        Fill(c, {box.x - ButtonGap / 2, box.y + 4, 1, box.h - 8}, Line);
    if (lit || active) Fill(c, target, lit ? Hover : CardFocus);
    if (section) Fill(c, {box.x, box.y + 5, 2, box.h - 10}, Orange);
    else if (active || Focused(Target::Row, index) || (hover && highContrast_))
        Outline(c, target, active ? OrangeHi : Ink, 2);
    if (interactive) hits_.push_back({target, Target::Row, index});

    const Rect rail = row.ControlBox(box);
    const float left = box.x + row.labelX;
    const float textHeight = static_cast<float>(row.labelLines.size()) * LabelLine;
    const float top = box.y + (box.h - row.primaryHeight - static_cast<float>(row.detailLines.size()) * DetailLine) / 2;
    float y = top + (row.stacked ? 0 : (row.primaryHeight - textHeight) / 2);
    const uint32_t title = row.disabled || row.inlineValue ? Muted : section ? OrangeHi : Ink;
    for (const auto& line : row.labelLines) {
        Label(c, {left, y, row.labelWidth, LabelLine}, line, LabelSize, title);
        y += LabelLine;
    }
    y = top + row.primaryHeight;
    for (const auto& line : row.detailLines) {
        Label(c, {left, y, box.w - row.labelX - RowInset, DetailLine}, line, DetailSize, Muted);
        y += DetailLine;
    }
    if (row.inlineValue)
        Label(c, {box.x + row.valueX, box.y, box.w - row.valueX - RowInset, box.h}, row.description, DetailSize, OrangeHi);
    if (section || text) return;

    const float center = rail.y + rail.h / 2;
    switch (row.type) {
    case FMP_TOGGLE: {
        const bool on = row.value != 0;
        const Rect control = rail;
        Fill(c, control, on && !row.disabled ? Orange : Field);
        Outline(c, control, row.disabled ? Line : on ? OrangeHi : FieldEdge);
        if (on) Check(c, {control.x + CheckSize / 2, center}, 7, row.disabled ? Faint : Ink);
        break;
    }
    case FMP_BUTTON:
        DrawButton(c, rail,
                   row.button.empty() ? Text("row.run") : row.button, !row.disabled, hover, highContrast_);
        break;
    case FMP_BUTTON_ROW: {
        const float width = (rail.w + ButtonGap) / static_cast<float>(row.buttons.size()) - ButtonGap;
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
        Box(c, readout, Field, dragging ? Orange : FieldEdge);
        Label(c, Inset(readout, 4), Number(value) + row.unit, 15, row.disabled ? Disabled : Ink, Align::Center);
        if (dragging) sliderTrack_ = track;
        break;
    }
    case FMP_CHOICE: {
        const bool open = picker_ == index;
        const Rect field = rail;
        Box(c, field, Field, open ? Orange : FieldEdge);
        Label(c, {field.x + 12, field.y, field.w - 40, field.h},
              row.choices[static_cast<size_t>(row.value)], 15, row.disabled ? Disabled : Ink);
        Chevron(c, {field.x + field.w - 14, center}, !open, row.disabled ? Disabled : Ink);
        break;
    }
    case FMP_INPUT:
        DrawInput(c, row, rail, edit_ == index);
        break;
    case FMP_KEYBIND:
        Fill(c, rail, row.disabled ? CardOff : active ? Field : Orange);
        if (active) Outline(c, rail, Orange, 2);
        Label(c, Inset(rail, 4), active ? row.button : row.text,
              15, row.disabled ? Disabled : active ? OrangeHi : Ink, Align::Center);
        break;
    case FMP_STEPPER: {
        const Rect field = rail;
        const Rect minus{field.x, field.y, FieldHeight, FieldHeight};
        const Rect plus{field.x + field.w - FieldHeight, field.y, FieldHeight, FieldHeight};
        Box(c, field, Field, FieldEdge);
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
        const Rect field = rail;
        const float width = (field.w + 3) / static_cast<float>(row.choices.size()) - 3;
        for (size_t i = 0; i < row.choices.size(); ++i) {
            const Rect part{field.x + static_cast<float>(i) * (width + 3), field.y, width, field.h};
            const bool selected = i == static_cast<size_t>(row.value);
            const bool over = interactive && part.Contains(mouse) && picker_ < 0;
            Box(c, part, selected ? Selected : over ? Hover : Field,
                over && highContrast_ ? Ink : selected ? Orange : FieldEdge);
            if (selected) Fill(c, {part.x + 1, part.y + part.h - 3, part.w - 2, 2}, Orange);
            Label(c, Inset(part, 3), row.choices[i], 15, row.disabled ? Faint : selected ? OrangeHi : Ink, Align::Center);
            if (interactive) hits_.push_back({part, Target::Segment, index, i});
        }
        break;
    }
    case FMP_PROGRESS: {
        const float width = rail.w;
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
    Box(c, box, Field, active ? Orange : FieldEdge, active ? 2.0f : 1.0f);
    const bool masked = (row.inputFlags & FMP_INPUT_MASKED) != 0;
    const auto& value = active ? edited_ : row.text;
    const std::wstring display = masked ? std::wstring(value.size(), L'•') : value;
    constexpr float FontSize = 15;
    const Rect inner{box.x + 8, box.y, box.w - 16, box.h};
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
    const Rect field = row.ControlBox(anchor);
    const float above = field.y - bodyArea_.y - 1;
    const float below = bodyArea_.y + bodyArea_.h - field.y - field.h - 1;
    const int preferred = std::min(length, MaxOptionsVisible);
    const bool down = below >= preferred * OptionHeight + 4 || below >= above;
    const int capacity = std::max(1, static_cast<int>(((down ? below : above) - 4) / OptionHeight));
    const int visible = std::min(preferred, capacity);
    if (visible != visibleOptions_) {
        optionFirst_ = std::clamp(optionFirst_, std::max(0, optionCursor_ - visible + 1), optionCursor_);
        visibleOptions_ = visible;
    }
    optionFirst_ = std::min(optionFirst_, length - visible);
    const int last = optionFirst_ + visible;
    const float height = visible * OptionHeight + 4;
    const float y = down ? field.y + field.h + 1 : field.y - height - 1;
    const Rect menu{field.x, y, field.w, height};
    // Slate batches glyphs and boxes separately within one layer.
    c.nextLayer(c.context);
    Fill(c, {menu.x - 3, menu.y + 5, menu.w + 6, menu.h}, Shadow, 0.4f);
    Box(c, menu, Side, FieldEdge);
    c.nextLayer(c.context);
    for (int i = optionFirst_; i < last; ++i) {
        const Rect option{menu.x + 2, menu.y + 2 + (i - optionFirst_) * OptionHeight, menu.w - 4, OptionHeight};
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
    if (index < 0 || index >= static_cast<int>(rows_.size()) || !rows_[index].Actionable()) return;
    const auto& row = rows_[index];
    Dispatch(index, row.type, row.id, value, text);
}

void Panel::Dispatch(int index, uint32_t type, std::string id, double value, const wchar_t* text) {
    const auto& route = rows_[index].route;
    const int owner = current_ == HomePage ? Find(route.mod.c_str(), route.page.c_str()) : current_;
    if (owner < 0 || !pages_[owner].event) return;
    const auto callback = pages_[owner].event;
    const auto data = pages_[owner].data;
    const FmpEvent event{sizeof(FmpEvent), type, id.c_str(), value, text};
    if (type == FMP_TOGGLE) Play(value == 0 ? Sound::SwitchOff : Sound::SwitchOn);
    else Play(Sound::Move);
    dirty_ = true;
    hits_.clear();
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
    case FMP_KEYBIND:
        Play(Sound::Move);
        capture_ = index;
        break;
    case FMP_BUTTON:
        Dispatch(index, 0);
        break;
    case FMP_CHOICE:
        Play(Sound::Move);
        picker_ = index;
        optionCursor_ = static_cast<int>(row.value);
        visibleOptions_ = 0;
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

bool Panel::FocusOnEditor() const {
    return Focused(Target::Editor);
}

std::vector<Panel::Focus> Panel::FocusOrder() const {
    std::vector<Focus> order;
    if (!IsSettings(current_)) {
        for (int i = 0; i < static_cast<int>(nav_.size()); ++i) order.push_back({Target::Nav, i});
    }
    if (!StandardMod().empty() && !editorFailed_) order.push_back({Target::Editor});
    if (current_ == HomePage) {
        order.push_back({Target::Search, 1});
        order.push_back({Target::Changes, 1});
    }
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const Row& row = rows_[i];
        if (row.link) order.push_back({Target::Link, i});
        if (row.Actionable()) order.push_back({Target::Row, i});
        for (size_t b = 0; b < row.buttons.size(); ++b) {
            if (!row.buttons[b].disabled) order.push_back({Target::Button, i, b});
        }
    }
    if (!IsSettings(current_)) {
        order.push_back({Target::Home});
        order.push_back({Target::Search});
        if (Searching()) order.push_back({Target::Changes});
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
    SetFocus(*next);
}

void Panel::SetFocus(Focus item) {
    focus_ = item;
    if (item.target == Target::Nav) RevealNav(item.index);
    if (item.target == Target::Row || item.target == Target::Link || item.target == Target::Button) {
        const int line = item.index > 0 && rows_[item.index - 1].pairStart ? item.index - 1 : item.index;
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
    // A shortcut can follow the opening key in the same frame, before the first paint.
    if (frame_.w <= 0 && key != PanelKey::Search && key != PanelKey::Home) return key != PanelKey::Back;
    if ((key == PanelKey::Search || key == PanelKey::Home || key == PanelKey::Pin) &&
        (IsEditing() || IsCapturingKey() || picker_ >= 0 || drag_ >= 0 || IsSettings(current_))) return true;
    keyboardFocus_ = true;
    if (IsCapturingKey()) {
        if (key == PanelKey::Back) capture_ = -1;
        return true;
    }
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
            optionFirst_ = std::clamp(optionFirst_, std::max(0, optionCursor_ - std::max(1, visibleOptions_) + 1), optionCursor_);
        }
        return true;
    }
    if (key == PanelKey::Back) {
        if (drag_ >= 0) CancelDrag();
        else if (IsSettings(current_)) ToggleSettings();
        else if (Searching()) {
            SelectIndex(searchReturn_);
            rowFirst_ = searchReturnRow_;
            navFirst_ = searchReturnNav_;
        } else return false;
        return true;
    }
    if (drag_ >= 0) return true;
    if (key == PanelKey::Home) { SelectIndex(HomePage); return true; }
    if (key == PanelKey::Search) { OpenSearch(false); return true; }
    if (navDirty_) RebuildNav();
    if (dirty_) RebuildRows();
    if (key == PanelKey::Pin) {
        if (focus_ && (focus_->target == Target::Row || focus_->target == Target::Button || focus_->target == Target::Link))
            TogglePin(rows_[focus_->index].route);
        else TogglePin(PageRoute(current_));
        return true;
    }
    if (Searching() && key == PanelKey::Activate && !focus_) return true;
    if (Searching() && (key == PanelKey::Down || key == PanelKey::Up) && !rows_.empty()) {
        const int index = focus_ && focus_->target == Target::Link ? focus_->index : 0;
        SetFocus({Target::Link, std::clamp(index + (key == PanelKey::Down ? 1 : -1), 0, static_cast<int>(rows_.size()) - 1)});
        return true;
    }
    if (key == PanelKey::Previous || key == PanelKey::Up) MoveFocus(-1);
    else if (key == PanelKey::Next || key == PanelKey::Down || !focus_) MoveFocus(1);
    else if (key == PanelKey::Activate) {
        const Focus item = *focus_;
        switch (item.target) {
        case Target::Close: return false;
        case Target::Settings: ToggleSettings(); break;
        case Target::Nav: ActivateNav(item.index); break;
        case Target::Home: SelectIndex(HomePage); break;
        case Target::Search: OpenSearch(false); break;
        case Target::Changes: OpenSearch(!Searching() || !changesOnly_); break;
        case Target::Link: if (!rows_[item.index].disabled) Follow(rows_[item.index].route); break;
        case Target::Button: {
            const auto& button = rows_[item.index].buttons[item.button];
            if (!button.disabled) Dispatch(item.index, FMP_BUTTON, button.id, 0, nullptr);
            break;
        }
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

bool Panel::CaptureKey(uint32_t chord) {
    if (!IsCapturingKey()) return false;
    const auto label = FmpKeys::Format(chord);
    if (label.empty()) return false;
    Dispatch(std::exchange(capture_, -1), chord, label.c_str());
    return true;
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
    if (!value.empty()) Wipe(value);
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
        Wipe(edited_);
        edited_.clear();
        caret_ = 0;
        selection_ = false;
    }
    const size_t inserted = std::min(limit - edited_.size(), printable.size());
    edited_.insert(caret_, printable, 0, inserted);
    caret_ += inserted;
    Wipe(printable);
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
            Wipe(edited_);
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
        InsertText(Platform::ClipboardText());
        break;
    default:
        break;
    }
}

void Panel::RevealNav(int index) {
    if (navArea_.h <= 0) return;
    const int shown = std::max(1, static_cast<int>(navArea_.h / NavHeight));
    if (index >= 0) navFirst_ = std::clamp(navFirst_, std::max(0, index - shown + 1), index);
    navFirst_ = std::min(navFirst_, std::max(0, static_cast<int>(nav_.size()) - shown));
    if (shown > 1 && navFirst_ == index && index > 0 && nav_[index].page >= 0 && nav_[index - 1].page < 0)
        --navFirst_;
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
    return row.pairStart ? std::max(row.height, rows_[index + 1].height) : row.height;
}

void Panel::Wheel(Point mouse, int direction) {
    if (!frame_.Contains(mouse) || IsEditing() || IsCapturingKey() || drag_ >= 0) return;
    mouse = {(mouse.x - frame_.x) / scale_, (mouse.y - frame_.y) / scale_};
    hits_.clear();
    if (picker_ >= 0) {
        const int count = static_cast<int>(rows_[picker_].choices.size());
        optionFirst_ = std::clamp(optionFirst_ + direction, 0, std::max(0, count - std::max(1, visibleOptions_)));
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

    if (IsCapturingKey()) {
        capture_ = -1;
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
    if (hit->target == Target::Pin) {
        TogglePin(index < 0 ? PageRoute(current_) : rows_[index].route);
        return true;
    }
    if (hit->target == Target::Home) { SelectIndex(HomePage); return true; }
    if (hit->target == Target::Search) {
        if (!Searching()) OpenSearch(false);
        return true;
    }
    if (hit->target == Target::Changes) { OpenSearch(!Searching() || !changesOnly_); return true; }
    if (hit->target == Target::Link) { Follow(rows_[index].route); return true; }
    focus_ = Focus{hit->target == Target::Step || hit->target == Target::Segment ? Target::Row : hit->target,
                   index, hit->target == Target::Button ? hit->button : 0};
    if (hit->target == Target::Nav) ActivateNav(index);
    else if (hit->target == Target::Button) {
        Dispatch(index, FMP_BUTTON, rows_[index].buttons[hit->button].id, 0, nullptr);
    } else if (hit->target == Target::Step) {
        Adjust(index, hit->button == 0 ? -1 : 1);
    } else if (hit->target == Target::Segment) {
        const double option = static_cast<double>(hit->button);
        if (rows_[index].value != option) Dispatch(index, option);
    } else if (hit->target == Target::Row) {
        const auto& row = rows_[index];
        const Rect rail = row.ControlBox(hit->rect);
        const Rect track = Track(rail);
        if (row.type == FMP_SLIDER && mouse.x >= track.x - 10 && mouse.x <= track.x + track.w + 10 &&
            mouse.y >= rail.y - 2 && mouse.y <= rail.y + rail.h + 2) {
            drag_ = index;
            sliderTrack_ = track;
            dragValue_ = SliderValue(rows_[index], mouse.x);
        } else ActivateRow(index);
    }
    return true;
}
}
