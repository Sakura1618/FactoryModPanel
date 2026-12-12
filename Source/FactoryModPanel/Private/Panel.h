#pragma once

#include "FactoryModPanel.h"
#include "FactoryModPanelKeys.h"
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
    void (*nextLayer)(void*){};
    float pixelsPerUnit = 1;
};
inline constexpr uint32_t PanelBodyColor = 0x202020;

enum class TextKey { Left, Right, Home, End, EraseBefore, EraseAfter, SelectAll, Paste };
enum class PanelKey { Next, Previous, Activate, Left, Right, Up, Down, Back, Home, Search, Pin };
enum class Sound { Move, SwitchOn, SwitchOff };

// A read-only snapshot. The native SML editor retains ownership and editing permissions.
struct NativeSetting {
    std::string mod, key;
    std::wstring caption, path;
    bool changed{};
    std::wstring before, now;
    bool boolean{};
};

class Panel {
public:
    void Configure(std::wstring path, std::wstring gameLanguage, std::wstring localization,
                   void (*playSound)(Sound) = nullptr);
    void SetLanguage(std::wstring gameLanguage);
    const wchar_t* Language() const { return language_.c_str(); }
    bool Dimmed() const { return dim_; }
    bool HighContrast() const { return highContrast_; }
    bool IsBuilding() const { return building_; }
    uint32_t OpenShortcut() const { return shortcut_; }
    bool IsCapturingKey() const { return capture_ >= 0; }
    bool HasOpenChoice() const { return picker_ >= 0; }
    bool CaptureKey(uint32_t chord);

    FmpResult Register(const FmpPage* page);
    FmpResult Unregister(const char* mod, const char* id);
    FmpResult Refresh(const char* mod, const char* id);
    FmpResult Select(const char* mod, const char* id);
    FmpResult Block(const char* mod, bool blocked);
    bool IsBlocked() const { return !blockers_.empty(); }
    void OnOpen();
    void OnShortcutOpen() { if (openWorkbench_) SelectIndex(HomePage); }
    void OnClose();
    void Clear();

    void Draw(const Canvas& canvas, float width, float height, Point mouse);
    // Returns false when the close button was clicked.
    bool Pointer(Point mouse, bool pressed = true);
    bool Key(PanelKey key); // False requests closing the panel.
    void SetStandardPages(const std::vector<std::pair<std::string, std::wstring>>& mods);
    std::string_view StandardMod() const;
    Rect EditorBounds() const;
    bool FocusOnEditor() const;
    void SetNativeReader(std::vector<NativeSetting> (*reader)()) { readNative_ = reader; }
    std::wstring_view NativeTarget() const { return nativeTarget_; }
    void NativeLocated(bool found) { nativeMiss_ = !found; }
    bool Searching() const { return current_ == SearchPage; }
    Rect SearchBounds() const;
    const wchar_t* SearchHint() const { return Text("search.hint"); }
    const std::wstring& Query() const { return query_; }
    void SetQuery(std::wstring text);
    float BackgroundAlpha() const;
    void SetEditorFailed(bool failed) { editorFailed_ = failed; }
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
    static constexpr int HomePage = -1, SearchPage = -2;
    static constexpr size_t PinLimit = 32;
    // A page, visible SML property, or typed control. No consumer pointers survive a page rebuild.
    struct Route {
        std::string mod, page, control;
        uint32_t type{};
        bool operator==(const Route&) const = default;
        bool From(const Page& p) const { return mod == p.mod && page == p.id; }
        bool Empty() const { return mod.empty(); }
        std::string Encode() const;
    };
    struct Entry {
        Route route;
        std::wstring title, source, keywords;
        bool changed{};
        std::wstring readout;
    };
    struct Row {
        uint32_t type{};
        std::string id;
        std::wstring label, description, button, text, unit;
        double value{}, minimum{}, maximum{}, step{};
        std::vector<std::wstring> choices;
        std::vector<Button> buttons;
        uint32_t textLimit{}, inputFlags{};
        bool disabled{};
        bool declaredPair{}, paired{}, pairStart{};
        std::vector<std::wstring> labelLines, detailLines;
        float height{}, primaryHeight{}, fieldX{}, fieldWidth{}, labelX{}, labelWidth{}, valueX{}, hitWidth{};
        bool inlineValue{}, stacked{};
        Route route;
        std::wstring source;
        bool link{}, changed{};
        void Measure(const Canvas& canvas, float width);
        Rect ControlBox(Rect box) const;
        bool Actionable() const;
    };
    struct NavItem {
        std::wstring label;
        std::string group;
        int page;  // -1 for a category.
    };
    enum class Target { Close, Settings, Nav, Editor, Row, Button, Step, Segment, Option,
                        ApplyInput, CancelInput, PasteInput, ClearInput, Home, Search, Changes, Pin, Link };
    struct Hit { Rect rect; Target target; int index; size_t button{}; };
    struct Focus {
        Target target;
        int index{};
        size_t button{};
        bool operator==(const Focus&) const = default;
    };

    static void BuildSettings(void* data, const FmpWriter* writer);
    static void ChangeSetting(void* data, const FmpEvent* event);
    static FmpResult AddRow(void* context, const FmpRow* row);
    static FmpResult AddPair(void* context, const FmpRow* left, const FmpRow* right);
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
    bool IsSettings(int index) const;
    void ToggleSettings();
    void RebuildNav();
    void RebuildRows();
    std::vector<Row> BuildPage(int index, bool& failed);
    void RebuildWorkbench();
    void RebuildSearch();
    void IndexPages();
    std::wstring Readout(const NativeSetting& entry) const;
    void OpenSearch(bool changes);
    void Follow(const Route& route);
    void SetFocus(Focus item);
    void InvalidateCatalog();
    void LoadPins(const std::wstring& encoded);
    Route PageRoute(int index) const;
    bool IsPinned(const Route& route) const;
    void TogglePin(Route route);
    void AddLink(const Entry& entry, bool missing = false);
    void DrawTools(const Canvas& c, Point mouse);
    void DrawPin(const Canvas& c, Rect box, int index, Point mouse);
    void DrawNavigation(const Canvas& c, Point mouse);
    void DrawPage(const Canvas& c, Point mouse);
    void DrawRow(const Canvas& c, const Row& row, Rect box, int index, Point mouse);
    void DrawInput(const Canvas& c, const Row& row, Rect box, bool active);
    void DrawChoices(const Canvas& c, Rect anchor, Point mouse);
    void DrawFooter(const Canvas& c, Point mouse);
    void DrawPrompts(const Canvas& c) const;
    const Hit* HitAt(Point mouse) const;
    void UpdateHover(Point mouse);
    void Play(Sound sound) const;
    void ActivateNav(int index);
    void ActivateRow(int index);
    void Adjust(int index, int direction);
    std::vector<Focus> FocusOrder() const;
    void MoveFocus(int direction);
    bool Focused(Target target, int index = 0, size_t button = 0) const;
    void Dispatch(int index, double value, const wchar_t* text = nullptr);
    void Dispatch(int index, uint32_t type, std::string id, double value, const wchar_t* text);
    void BeginInput(int index);
    void FinishInput(bool submit);
    void InsertText(std::wstring_view value);
    void RevealNav(int index);
    double SliderValue(const Row& row, float x) const;
    int LastFirstRow() const;
    int PreviousLine(int index) const;
    int NextLine(int index) const;
    float LineHeight(int index) const;

    std::wstring config_, gameLanguage_ = L"en", language_ = L"en";
    std::string localeCode_ = "en", languageOverride_;
    std::vector<Locale> locales_;
    std::vector<Page> pages_;
    std::vector<NavItem> nav_;
    std::vector<Row> rows_;
    std::vector<Row>* collecting_ = nullptr;
    int buildingPage_ = -1;
    std::vector<Route> pins_, recent_;
    std::vector<Entry> index_;
    std::vector<NativeSetting> (*readNative_)() = nullptr;
    std::vector<NativeSetting> native_;
    std::wstring query_, nativeTarget_;
    Route pending_;
    bool changesOnly_{}, catalogDirty_ = true, nativeMiss_{}, pinLimitReached_{};
    int changedCount_{}, searchReturn_ = HomePage, searchReturnRow_{}, searchReturnNav_{};
    Rect searchBox_{};
    std::vector<std::wstring> pageDescription_;
    std::unordered_set<std::string> folded_, blockers_;
    std::vector<Hit> hits_;
    std::optional<Point> lastPointer_;
    std::optional<std::tuple<Target, int, size_t>> hovered_;
    std::optional<Focus> focus_;
    bool keyboardFocus_{};
    void (*playSound_)(Sound){};
    Rect frame_{}, navArea_{}, bodyArea_{}, sliderTrack_{};
    float scale_ = 1.0f, panelWidth_{};
    float measuredWidth_{}, measuredScale_{}, rowsHeight_{};
    int current_ = -1, navFirst_ = 0, rowFirst_ = 0;
    int returnPage_ = -1, returnRow_ = 0, returnNav_ = 0;
    int picker_ = -1, optionFirst_ = 0, optionCursor_ = 0, visibleOptions_ = 0, drag_ = -1;
    int edit_ = -1, capture_ = -1;
    size_t caret_{};
    bool selection_ = false;
    std::wstring edited_;
    uint32_t shortcut_ = FmpKeys::DefaultPanel;
    std::wstring shortcutLabel_ = FmpKeys::Format(FmpKeys::DefaultPanel);
    int transparency_ = 0, scalePercent_ = 100;
    bool openWorkbench_{};
    double dragValue_{};
    bool navDirty_ = true, dirty_ = true, building_ = false;
    bool dim_ = true, highContrast_ = false, failed_ = false, editorFailed_ = false;
};
}
