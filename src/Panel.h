#pragma once

#include "FactoryModPanel.h"
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Fmp {

// One Localization/<code>.ini file. The code comes from the file name.
struct Locale {
    std::string code;
    std::wstring name;
    std::unordered_map<std::string, std::wstring> text;
};

struct Point { float x{}, y{}; };
struct Rect {
    float x{}, y{}, w{}, h{};
    bool Contains(Point p) const;
};

struct Canvas {
    void* context;
    void (*rect)(void*, Rect, uint32_t rgb, float opacity);
    void (*line)(void*, Point, Point, uint32_t rgb, float thickness);
    void (*text)(void*, Point, std::wstring_view, float size, uint32_t rgb);
    Point (*measure)(void*, std::wstring_view, float size);
};

enum class Shortcut { AltGrave, F6, F7, F9, F10 };
enum class TextKey { Left, Right, Home, End, EraseBefore, EraseAfter, SelectAll, Paste };
enum class Sound { Move, SwitchOn, SwitchOff };

class Panel {
public:
    void Configure(std::wstring path, std::wstring gameLanguage, std::wstring localization,
                   void (*playSound)(Sound) = nullptr);
    void SetLanguage(std::wstring gameLanguage);
    const wchar_t* Language() const { return language_.c_str(); }
    bool Dimmed() const { return dim_; }
    bool HighContrast() const { return highContrast_; }
    bool IsBuilding() const { return building_; }
    Shortcut OpenShortcut() const { return shortcut_; }

    FmpResult Register(const FmpPage* page);
    FmpResult Unregister(const char* mod, const char* id);
    FmpResult Refresh(const char* mod, const char* id);
    FmpResult Select(const char* mod, const char* id);
    FmpResult Block(const char* mod, bool blocked);
    bool IsBlocked() const { return !blockers_.empty(); }
    void OnOpen();
    void OnClose();
    void Clear();

    void Draw(const Canvas& canvas, float width, float height, Point mouse);
    // Returns false when the close button was clicked.
    bool Pointer(Point mouse, bool pressed = true);
    void Wheel(Point mouse, int direction);
    void CancelDrag() { drag_ = -1; }
    void Character(wchar_t character);
    void EditInput(TextKey key);
    bool IsEditing() const { return edit_ >= 0; }

private:
    struct Page {
        std::string mod, id, group;
        std::wstring category, title, description;
        int groupOrder{}, pageOrder{};
        void* data{};
        void (*build)(void*, const FmpWriter*){};
        void (*event)(void*, const FmpEvent*){};
    };
    struct Button {
        std::string id;
        std::wstring text;
        bool disabled;
    };
    struct Row {
        uint32_t type{};
        std::string id;
        std::wstring label, description, button, text;
        double value{}, minimum{}, maximum{}, step{};
        std::vector<std::wstring> choices;
        std::vector<Button> buttons;
        uint32_t textLimit{}, inputFlags{};
        bool disabled{};
        float Height() const;
        bool Actionable() const;
    };
    struct NavItem {
        std::wstring label;
        std::string group;
        int page;  // -1 for a category.
    };
    enum class Target { Close, Nav, Row, Button, Option, ApplyInput, CancelInput, PasteInput, ClearInput };
    struct Hit { Rect rect; Target target; int index; size_t button{}; };

    static void BuildSettings(void* data, const FmpWriter* writer);
    static void ChangeSetting(void* data, const FmpEvent* event);
    static FmpResult AddRow(void* context, const FmpRow* row);
    void SaveSettings() const;
    void LoadLocales(const std::wstring& directory);
    void ApplyLanguage();
    void UpdateSettingsPage();
    const Locale* FindLocale(std::string_view code) const;
    std::string MatchLanguage(std::wstring_view game) const;
    std::string ResolveLanguage(std::string_view code) const;
    const wchar_t* Text(const char* key) const;
    int Find(const char* mod, const char* id) const;
    bool HasControlId(std::string_view id) const;
    void SelectIndex(int index);
    void RebuildNav();
    void RebuildRows();
    void DrawNavigation(const Canvas& c, Point mouse);
    void DrawPage(const Canvas& c, Point mouse);
    void DrawRow(const Canvas& c, const Row& row, Rect box, int index, Point mouse);
    void DrawInput(const Canvas& c, const Row& row, Rect box, bool active);
    void DrawChoices(const Canvas& c, Rect anchor, Point mouse);
    void DrawFooter(const Canvas& c, Point mouse);
    const Hit* HitAt(Point mouse) const;
    void UpdateHover(Point mouse);
    void Play(Sound sound) const;
    void ActivateNav(int index);
    void ActivateRow(int index);
    void Dispatch(int index, double value, const wchar_t* text = nullptr);
    void Dispatch(uint32_t type, std::string id, double value, const wchar_t* text);
    void BeginInput(int index);
    void FinishInput(bool submit);
    void InsertText(std::wstring_view value);
    void RevealNav(int index);
    double SliderValue(const Row& row, float x) const;
    int LastFirstRow() const;

    std::wstring config_, gameLanguage_ = L"en", language_ = L"en";
    std::string localeCode_ = "en", languageOverride_;
    std::vector<Locale> locales_;
    std::vector<Page> pages_;
    std::vector<NavItem> nav_;
    std::vector<Row> rows_;
    std::unordered_set<std::string> folded_, blockers_;
    std::vector<Hit> hits_;
    std::optional<Point> lastPointer_;
    std::optional<std::tuple<Target, int, size_t>> hovered_;
    void (*playSound_)(Sound){};
    Rect frame_{}, navArea_{}, bodyArea_{}, sliderTrack_{};
    float scale_ = 1.0f;
    int current_ = -1, navFirst_ = 0, rowFirst_ = 0;
    int picker_ = -1, optionFirst_ = 0, drag_ = -1;
    int edit_ = -1;
    size_t caret_{};
    bool selection_ = false;
    std::wstring edited_;
    Shortcut shortcut_ = Shortcut::AltGrave;
    double dragValue_{};
    bool navDirty_ = true, dirty_ = true, building_ = false;
    bool dim_ = true, highContrast_ = false, failed_ = false;
};
}
