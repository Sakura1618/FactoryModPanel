#include "Panel.h"
#include "SmlSettings.h"
#include "UnrealModule.h"
#include "GameBindings.h"
#include <MinHook.h>
#include <shellapi.h>
#include <share.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <utility>

namespace {
using Fmp::Point;

using LinearColor = SmlSettings::Color;
struct Vector2 { double x{}, y{}; };
struct FStringLayout { const wchar_t* data; int32_t num, capacity; };
struct WideView { const wchar_t* data; int32_t count; };
static_assert(sizeof(FStringLayout) == 16);
static_assert(sizeof(WideView) == 16);
static_assert(sizeof(wchar_t) == 2);

using HudRender = void (*)(void*);
using InputKey = bool (*)(void*, const void*);
using InputChar = bool (*)(void*, void*, int32_t, wchar_t);
using SlateKey = bool (*)(void*, int32_t, uint32_t, bool);
using SlateChar = bool (*)(void*, wchar_t, bool);
using SlateMouseDown = bool (*)(void*, const void*, int32_t, const Vector2&);
using SlateMouseUp = bool (*)(void*, int32_t, const Vector2&);
using SlateMouseWheel = bool (*)(void*, float, const Vector2&);
using SlateActivation = bool (*)(void*, bool);
using EndPlay = void (*)(void*, uint8_t);

struct Engine {
    HudRender render{};
    InputKey input{};
    InputKey axis{};
    InputChar character{};
    SlateKey keyDown{}, keyUp{};
    SlateChar keyChar{};
    SlateMouseDown mouseDown{}, mouseDoubleClick{};
    SlateMouseUp mouseUp{};
    SlateMouseWheel mouseWheel{};
    SlateActivation activation{};
    const void* slateApplication{};
    void (*focusGameViewport)(void*, uint32_t, uint8_t){};
    EndPlay endPlay{};
    void (*drawRect)(void*, LinearColor, float, float, float, float){};
    void (*drawLine)(void*, float, float, float, float, LinearColor, float){};
    void* (*makeText)(void*, WideView){};
    void* (*makeFontInfo)(void*, const void*, float, const void*, const void*){};
    void (*destroyFontInfo)(void*){};
    void* (*makeTextItem)(void*, const Vector2&, const void*, const void*, const LinearColor&){};
    void (*destroyTextItem)(void*){};
    void (*drawTextItem)(void*, void*){};
    Vector2* (*measureTextItem)(const void*, Vector2*, float){};
    void (*setCanvas)(void*, void*, void*){};
    void* (*font)(){};
    void* (*world)(const void*){};
    bool (*isGameWorld)(const void*){};
    bool (*localController)(const void*){};
    bool (*showCursor)(const void*){};
    bool (*pauseMenu)(const void*){};
    bool (*photoMode)(const void*){};
    bool (*intro)(const void*){};
    bool (*mouse)(const void*, float&, float&){};
    void (*viewportSize)(const void*, Vector2&){};
    void (*setCursor)(void*, bool){};
    void (*setUiMode)(void*, void*, uint8_t, bool, bool){};
    void (*setGameMode)(void*, bool){};
    void (*getLanguage)(FStringLayout*){};
    void (*getConfigDir)(FStringLayout*){};
} ue;

constexpr uint32_t Pressed = 0, Released = 1, Repeat = 2, DoubleClick = 3;
constexpr uint8_t FocusSetDirectly = 2;
constexpr int32_t LeftMouse = 0;
constexpr int32_t ShortcutKeys[] = {VK_OEM_3, VK_F6, VK_F7, VK_F9, VK_F10};
const void* leftMouseKey{};
const void* wheelUpKey{};
const void* wheelDownKey{};

struct UiAudio {
    bool (*initialized)(){};
    void* (*eventClass)(){};
    void* (*find)(void*, void*, const wchar_t*, bool){};
    void* (*load)(void*, void*, const wchar_t*, const wchar_t*, uint32_t, void*, bool, const void*){};
    uint32_t (*post)(void*, const void*, void*, void*, uint32_t, void*, uint8_t){};
    bool bound{};
} uiAudio;

// References to events that are already shipped with the game.
constexpr const wchar_t* UiSoundPaths[] = {
    L"/Game/WwiseAudio/Events/Interface/BuildMenu/Play_UI_BuildMenu_Hover_Category.Play_UI_BuildMenu_Hover_Category",
    L"/Game/WwiseAudio/Events/Interface/StandbyButton/Play_UI_StandBy_Ticked.Play_UI_StandBy_Ticked",
    L"/Game/WwiseAudio/Events/Interface/StandbyButton/Play_UI_StandBy_UnTicked.Play_UI_StandBy_UnTicked"
};

Fmp::Panel panel;
DWORD gameThread{};
bool ready{}, opened{}, hooksStarted{};
FILE* diagnostics{};
void* currentController{};
void* currentViewport{};
void* currentHud{};
Point mouseScale{1, 1};
std::array<uint8_t, 3> mouseSettings{};
std::array<void*, 13> hooks{};
uint32_t altKeys{}, capturedMouse{};
uint32_t editorMouse{};
bool editorFocus{};
int32_t capturedShortcut{};
float wheelRemainder{};

template <class T>
T Read(const void* object, size_t offset) {
    T value;
    std::memcpy(&value, static_cast<const uint8_t*>(object) + offset, sizeof(value));
    return value;
}

void WriteByte(void* object, size_t offset, uint8_t value) {
    static_cast<uint8_t*>(object)[offset] = value;
}

void Log(const wchar_t* message) {
    OutputDebugStringW(message);
    if (!diagnostics) return;
    std::fwprintf(diagnostics, L"%ls\n", message);
    std::fflush(diagnostics);
}

std::wstring Argument(const wchar_t* prefix) {
    int count = 0;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    std::wstring value;
    for (int i = 1; arguments && i < count; ++i) {
        if (_wcsnicmp(arguments[i], prefix, std::wcslen(prefix)) != 0) continue;
        value = arguments[i] + std::wcslen(prefix);
        break;
    }
    if (arguments) LocalFree(arguments);
    return value;
}

std::wstring TakeString(void (*getter)(FStringLayout*)) {
    FStringLayout value{};
    getter(&value);
    std::wstring result;
    if (value.data && value.num > 0) result.assign(value.data, static_cast<size_t>(value.num - 1));
    if (value.data) Unreal::Free(const_cast<wchar_t*>(value.data));
    return result;
}

std::wstring ConfigPath() {
    std::wstring override = Argument(L"-FactoryModPanelConfig=");
    std::filesystem::path dir = TakeString(ue.getConfigDir);
    if (override.empty() && dir.empty()) return {};
    std::error_code error;
    auto path = std::filesystem::absolute(override.empty() ? dir / L"FactoryModPanel.ini" :
                                         std::filesystem::path(override), error);
    if (error) return {};
    std::filesystem::create_directories(path.parent_path(), error);
    return error ? std::wstring{} : path.wstring();
}

std::wstring LocalizationPath() {
    const std::wstring override = Argument(L"-FactoryModPanelLocalization=");
    if (!override.empty()) return override;
    HMODULE self{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&LocalizationPath), &self)) {
        return {};
    }
    wchar_t path[MAX_PATH]{};
    if (!GetModuleFileNameW(self, path, static_cast<DWORD>(std::size(path)))) return {};
    return (std::filesystem::path(path).parent_path().parent_path().parent_path() / L"Localization").wstring();
}

bool IdentityMatches(HMODULE module, const char* expected) {
    if (!module) return false;
    const auto* base = reinterpret_cast<const uint8_t*>(module);
    const auto dos = Read<IMAGE_DOS_HEADER>(base, 0);
    if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < sizeof(IMAGE_DOS_HEADER) || dos.e_lfanew > 0x1000) return false;
    const auto nt = Read<IMAGE_NT_HEADERS64>(base, dos.e_lfanew);
    if (nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
    const auto directory = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    const unsigned size = nt.OptionalHeader.SizeOfImage;
    if (!directory.VirtualAddress || directory.VirtualAddress >= size || directory.Size > size - directory.VirtualAddress) return false;
    for (unsigned i = 0; i < directory.Size / sizeof(IMAGE_DEBUG_DIRECTORY); ++i) {
        const auto entry = Read<IMAGE_DEBUG_DIRECTORY>(base, directory.VirtualAddress + i * sizeof(IMAGE_DEBUG_DIRECTORY));
        if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW || entry.SizeOfData < 24 || !entry.AddressOfRawData ||
            entry.AddressOfRawData > size - 24) continue;
        const auto* record = base + entry.AddressOfRawData;
        if (std::memcmp(record, "RSDS", 4) != 0) continue;
        constexpr char hex[] = "0123456789abcdef";
        char id[41]{};
        for (size_t j = 0; j < 20; ++j) {
            id[j * 2] = hex[record[j + 4] >> 4];
            id[j * 2 + 1] = hex[record[j + 4] & 15];
        }
        return std::strcmp(id, expected) == 0;
    }
    return false;
}

template <class T>
bool Bind(T& target, HMODULE module, const char* name) {
    target = Unreal::Symbol<T>(module, name);
    if (!target) {
        wchar_t message[256]{};
        swprintf_s(message, L"FactoryModPanel missing export %hs", name);
        Log(message);
    }
    return target != nullptr;
}

void BindUiAudio() {
    const auto ak = Unreal::Module(L"AkAudio"), object = Unreal::Module(L"CoreUObject");
    if (!IdentityMatches(ak, Game::AkAudioIdentity) || !IdentityMatches(object, Game::CoreUObjectIdentity)) return;
    uiAudio.bound = Bind(uiAudio.initialized, ak, "?IsInitialized@FAkAudioDevice@@SA_NXZ") &&
        Bind(uiAudio.eventClass, ak, "?GetPrivateStaticClass@UAkAudioEvent@@CAPEAVUClass@@XZ") &&
        Bind(uiAudio.find, object, "?StaticFindObject@@YAPEAVUObject@@PEAVUClass@@PEAV1@PEB_W_N@Z") &&
        Bind(uiAudio.load, object, "?StaticLoadObject@@YAPEAVUObject@@PEAVUClass@@PEAV1@PEB_W2IPEAVUPackageMap@@_NPEBVFLinkerInstancingContext@@@Z") &&
        Bind(uiAudio.post, ak, "?PostAmbient@UAkAudioEvent@@QEAAIPEBVFOnAkPostEventCallback@@P6AXW4AkCallbackType@@PEAUAkEventCallbackInfo@@PEAX3@Z3W43@PEAVFWaitEndOfEventAction@@W4EAkAudioContext@@@Z");
}

void* FindUiSound(const wchar_t* path) {
    void* type = uiAudio.eventClass();
    if (!type) return nullptr;
    // Resolve at use so the mod never retains a UObject through garbage collection.
    if (void* event = uiAudio.find(type, nullptr, path, true)) return event;
    return uiAudio.load(type, nullptr, path, nullptr, 0, nullptr, true, nullptr);
}

void PrepareUiAudio() {
    if (!uiAudio.bound) BindUiAudio();
    if (!uiAudio.bound || !uiAudio.initialized()) return;
    for (const auto* path : UiSoundPaths) FindUiSound(path);
}

void PlayUiSound(Fmp::Sound sound) {
    if (!uiAudio.bound || !uiAudio.initialized()) return;
    if (void* event = FindUiSound(UiSoundPaths[static_cast<int>(sound)])) {
        // Wwise posts these interface events through the gameplay mix as non-spatial sounds.
        constexpr uint8_t GameplayAudio = 1;
        uiAudio.post(event, nullptr, nullptr, nullptr, 0, nullptr, GameplayAudio);
    }
}

Point MissingMouse() {
    constexpr float missing = std::numeric_limits<float>::quiet_NaN();
    return {missing, missing};
}

Point Mouse() {
    Point position;
    if (!currentController || !ue.mouse(currentController, position.x, position.y)) return MissingMouse();
    return {position.x * mouseScale.x, position.y * mouseScale.y};
}

bool HasGameModal() {
    if (ue.pauseMenu(currentController) || ue.photoMode(currentController) || ue.intro(currentController) ||
        Read<uint8_t>(currentHud, Game::HudPartialHide)) return true;
    const void* gameUi = Read<void*>(currentHud, Game::HudGameUI);
    return !gameUi || Read<int32_t>(gameUi, Game::GameUIInteractWidgetCount) > 0;
}

bool CanOpen() {
    return !panel.IsBlocked() && currentController && currentViewport && currentHud &&
           Read<void*>(currentController, Game::ControllerPawn) &&
           !ue.showCursor(currentController) && !HasGameModal();
}

void CapturePanelInput() {
    ue.setCursor(currentController, true);
    ue.setUiMode(currentController, nullptr, 0, false, true);
    if (void* application = Read<void*>(ue.slateApplication, 0)) {
        ue.focusGameViewport(application, 0, FocusSetDirectly);
    }
}

void Open() {
    mouseSettings = {Read<uint8_t>(currentViewport, Game::ViewportCaptureMode),
                     Read<uint8_t>(currentViewport, Game::ViewportHideCursorOnCapture),
                     Read<uint8_t>(currentViewport, Game::ViewportLockMode)};
    panel.SetLanguage(TakeString(ue.getLanguage));
    panel.SetStandardPages(SmlSettings::List(currentController));
    PrepareUiAudio();
    panel.OnOpen();
    opened = true;
    wheelRemainder = 0;
    CapturePanelInput();
    Log(L"FactoryModPanel opened; game input captured.");
}

void Close(bool restoreMode = true) {
    if (!opened) return;
    if (SmlSettings::PopupActive(currentController)) restoreMode = false;
    opened = false;
    SmlSettings::Hide();
    editorFocus = false;
    editorMouse = 0;
    panel.OnClose();
    if (restoreMode && currentController && currentViewport) {
        ue.setCursor(currentController, false);
        ue.setGameMode(currentController, true);
        WriteByte(currentViewport, Game::ViewportCaptureMode, mouseSettings[0]);
        WriteByte(currentViewport, Game::ViewportHideCursorOnCapture, mouseSettings[1]);
        WriteByte(currentViewport, Game::ViewportLockMode, mouseSettings[2]);
    }
    Log(restoreMode ? L"FactoryModPanel closed; game input restored." : L"FactoryModPanel closed with its world.");
}

uint32_t AltKey(int32_t code) {
    switch (code) {
    case VK_MENU: return 1;
    case VK_LMENU: return 2;
    case VK_RMENU: return 4;
    default: return 0;
    }
}

bool AltDown() {
    return altKeys != 0 || (GetKeyState(VK_MENU) & 0x8000);
}

bool HandleWindowKey(int32_t code, uint32_t event) {
    if (!ready) return false;
    if (opened && SmlSettings::PopupActive(currentController)) return false;
    const auto alt = AltKey(code);
    if (event == Released) {
        altKeys &= ~alt;
        if (capturedShortcut == code) {
            capturedShortcut = 0;
            return true;
        }
        return opened && !(editorFocus && SmlSettings::Active());
    }
    altKeys |= alt;

    const auto shortcut = panel.OpenShortcut();
    if (code == ShortcutKeys[static_cast<int>(shortcut)] &&
        (shortcut != Fmp::Shortcut::AltGrave || AltDown()) && (opened || CanOpen())) {
        if (event == Pressed && capturedShortcut != code) {
            capturedShortcut = code;
            if (opened) Close();
            else Open();
            PlayUiSound(Fmp::Sound::Move);
        }
        return true;
    }
    if (capturedShortcut == code) return true;
    if (!opened) return false;

    if (editorFocus && SmlSettings::Active() && (code != VK_ESCAPE ||
        SmlSettings::MenuOpen(Read<void*>(ue.slateApplication, 0)))) return false;
    using Fmp::PanelKey;
    if (code == VK_ESCAPE || code == VK_RETURN) {
        if (event == Pressed && !panel.Key(code == VK_ESCAPE ? PanelKey::Back : PanelKey::Activate)) {
            capturedShortcut = code;
            Close();
        }
        return true;
    }
    if (panel.IsEditing() && !AltDown()) {
        using Fmp::TextKey;
        const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        switch (code) {
        case VK_LEFT: panel.EditInput(TextKey::Left); break;
        case VK_RIGHT: panel.EditInput(TextKey::Right); break;
        case VK_HOME: panel.EditInput(TextKey::Home); break;
        case VK_END: panel.EditInput(TextKey::End); break;
        case VK_BACK: panel.EditInput(TextKey::EraseBefore); break;
        case VK_DELETE: panel.EditInput(TextKey::EraseAfter); break;
        case 'A': if (control && event == Pressed) panel.EditInput(TextKey::SelectAll); break;
        case 'V': if (control && event == Pressed) panel.EditInput(TextKey::Paste); break;
        default: break;
        }
    } else if (!AltDown()) {
        switch (code) {
        case VK_TAB: panel.Key(GetKeyState(VK_SHIFT) & 0x8000 ? PanelKey::Previous : PanelKey::Next); break;
        case VK_LEFT: panel.Key(PanelKey::Left); break;
        case VK_RIGHT: panel.Key(PanelKey::Right); break;
        case VK_UP: panel.Key(PanelKey::Up); break;
        case VK_DOWN: panel.Key(PanelKey::Down); break;
        default: break;
        }
    }
    return true;
}

// Slate receives the Windows events before the viewport or another widget can consume them.
bool HandleKeyDown(void* slate, int32_t code, uint32_t character, bool repeat) {
    return HandleWindowKey(code, repeat ? Repeat : Pressed) || ue.keyDown(slate, code, character, repeat);
}

bool HandleKeyUp(void* slate, int32_t code, uint32_t character, bool repeat) {
    return HandleWindowKey(code, Released) || ue.keyUp(slate, code, character, repeat);
}

bool HandleKeyChar(void* slate, wchar_t character, bool repeat) {
    if (!ready || !opened || (editorFocus && SmlSettings::Active())) return ue.keyChar(slate, character, repeat);
    if (!AltDown() && !capturedShortcut) panel.Character(character);
    return true;
}

bool HandleActivation(void* slate, bool active) {
    if (!active) {
        altKeys = capturedMouse = 0;
        editorMouse = 0;
        capturedShortcut = 0;
        if (opened) panel.CancelDrag();
    }
    return ue.activation(slate, active);
}

bool PointerButton(int32_t button, bool down, Point location) {
    const uint32_t mask = button >= 0 && button < 5 ? 1u << button : 0;
    if (!down) {
        const bool consumed = (capturedMouse & mask) != 0;
        capturedMouse &= ~mask;
        if (opened && button == LeftMouse) panel.Pointer(location, false);
        return opened || consumed;
    }
    if (!opened) return false;
    const bool alreadyDown = (capturedMouse & mask) != 0;
    capturedMouse |= mask;
    if (!alreadyDown && button == LeftMouse && !panel.Pointer(location)) Close();
    return true;
}

bool EditorPress(void* slate, int32_t button, Point cursor) {
    editorFocus = SmlSettings::Contains(cursor) || SmlSettings::MenuOpen(slate) || SmlSettings::PopupActive(currentController);
    if (editorFocus && button >= 0 && button < 5) editorMouse |= 1u << button;
    return editorFocus;
}

bool HandleMouseDown(void* slate, const void* window, int32_t button, const Vector2& screen) {
    // Hover, clicks and drags all use the viewport's cursor in pixels. The Slate event
    // position can be in desktop DPI units, which do not match the HUD draw coordinates.
    const Point cursor = ready && opened ? Mouse() : Point{};
    return (ready && opened && !EditorPress(slate, button, cursor) && PointerButton(button, true, cursor)) ||
           ue.mouseDown(slate, window, button, screen);
}

bool HandleMouseDoubleClick(void* slate, const void* window, int32_t button, const Vector2& screen) {
    const Point cursor = ready && opened ? Mouse() : Point{};
    return (ready && opened && !EditorPress(slate, button, cursor) && PointerButton(button, true, cursor)) ||
           ue.mouseDoubleClick(slate, window, button, screen);
}

bool HandleMouseUp(void* slate, int32_t button, const Vector2& screen) {
    const uint32_t mask = button >= 0 && button < 5 ? 1u << button : 0;
    if (editorMouse & mask) {
        editorMouse &= ~mask;
        return ue.mouseUp(slate, button, screen);
    }
    if (ready && (opened || capturedMouse) && PointerButton(button, false, opened ? Mouse() : Point{})) return true;
    return ue.mouseUp(slate, button, screen);
}

bool HandleMouseWheel(void* slate, float delta, const Vector2& screen) {
    if (!ready || !opened || SmlSettings::Contains(Mouse()) || SmlSettings::MenuOpen(slate) ||
        SmlSettings::PopupActive(currentController))
        return ue.mouseWheel(slate, delta, screen);
    if (!std::isfinite(delta)) return true;
    wheelRemainder += std::clamp(delta, -20.0f, 20.0f);
    const int steps = static_cast<int>(wheelRemainder);
    wheelRemainder -= static_cast<float>(steps);
    if (steps) panel.Wheel(Mouse(), -steps);
    return true;
}

bool HandleKey(void* viewport, const void* args) {
    if (!ready || viewport != currentViewport || (!opened && !capturedMouse)) return ue.input(viewport, args);
    if (opened && editorFocus && SmlSettings::Active()) return true;
    const auto name = Read<uint64_t>(args, Game::InputKeyName);
    const auto event = Read<uint32_t>(args, Game::InputEvent);
    if (name == Read<uint64_t>(leftMouseKey, 0) && (event == Pressed || event == Released || event == DoubleClick)) {
        if (PointerButton(LeftMouse, event != Released, opened ? Mouse() : Point{})) return true;
    } else if (opened && event == Pressed) {
        if (name == Read<uint64_t>(wheelUpKey, 0)) panel.Wheel(Mouse(), -1);
        else if (name == Read<uint64_t>(wheelDownKey, 0)) panel.Wheel(Mouse(), 1);
    }
    return opened || ue.input(viewport, args);
}

bool HandleAxis(void* viewport, const void* args) {
    return (ready && opened && viewport == currentViewport) || ue.axis(viewport, args);
}

bool HandleChar(void* client, void* viewport, int32_t controller, wchar_t character) {
    if (ready && opened && client == currentViewport) {
        if (!AltDown() && !capturedShortcut) panel.Character(character);
        return true;
    }
    return ue.character(client, viewport, controller, character);
}

float LinearComponent(uint32_t value) {
    const float s = value / 255.0f;
    return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
}

LinearColor Color(uint32_t rgb, float opacity = 1) {
    static const auto lookup = [] {
        std::array<float, 256> result{};
        for (uint32_t i = 0; i < result.size(); ++i) result[i] = LinearComponent(i);
        return result;
    }();
    return {lookup[(rgb >> 16) & 255], lookup[(rgb >> 8) & 255], lookup[rgb & 255], opacity};
}

class TextItem {
public:
    TextItem(const void* font, float points, Point position, LinearColor color, std::wstring_view text) {
        alignas(8) uint8_t fontInfo[Game::SlateFontInfoSize];
        alignas(8) const uint8_t noOutline[Game::FontOutlineSettingsSize]{};
        alignas(8) uint8_t message[Game::TextSize];
        const auto* typeface = static_cast<const uint8_t*>(font) + Game::FontLegacyName;
        ue.makeFontInfo(fontInfo, font, points, typeface, noOutline);
        ue.makeText(message, {text.data(), static_cast<int32_t>(text.size())});
        ue.makeTextItem(item_, {std::round(position.x), std::round(position.y)}, message, fontInfo, color);
        // FText's inline destructor releases its intrusive ITextData reference.
        if (void* data = Read<void*>(message, Game::TextData)) {
            const auto table = Read<void**>(data, 0);
            reinterpret_cast<void (*)(void*)>(table[Game::TextDataReleaseSlot])(data);
        }
        ue.destroyFontInfo(fontInfo);
    }

    ~TextItem() { ue.destroyTextItem(item_); }
    TextItem(const TextItem&) = delete;
    TextItem& operator=(const TextItem&) = delete;

    void Draw(void* canvas) { ue.drawTextItem(item_, canvas); }
    Point Measure(float dpi) const {
        Vector2 value;
        ue.measureTextItem(item_, &value, dpi);
        return {static_cast<float>(value.x), static_cast<float>(value.y)};
    }

private:
    alignas(16) uint8_t item_[Game::CanvasTextItemSize];
};

struct NativeCanvas {
    void* hud;
    void* canvas;
    void* font;
    float dpi;
    float pointsPerPixel;

    static void Rect(void* context, Fmp::Rect r, uint32_t rgb, float alpha) {
        ue.drawRect(static_cast<NativeCanvas*>(context)->hud, Color(rgb, alpha), r.x, r.y, r.w, r.h);
    }
    static void Line(void* context, Point a, Point b, uint32_t rgb, float width) {
        ue.drawLine(static_cast<NativeCanvas*>(context)->hud, a.x, a.y, b.x, b.y, Color(rgb), width);
    }
    static void Text(void* context, Point p, std::wstring_view text, float size, uint32_t rgb) {
        if (text.empty()) return;
        const auto& c = *static_cast<NativeCanvas*>(context);
        // Rasterize the glyphs through Slate at their final size instead of scaling the HUD font's glyphs.
        TextItem item(c.font, std::max(1.0f, std::round(size) * c.pointsPerPixel), p, Color(rgb), text);
        item.Draw(c.canvas);
    }
    static Point Measure(void* context, std::wstring_view text, float size) {
        if (text.empty()) return {};
        const auto& c = *static_cast<NativeCanvas*>(context);
        const TextItem item(c.font, std::max(1.0f, std::round(size) * c.pointsPerPixel), {}, {}, text);
        return item.Measure(c.dpi);
    }
};

void Render(void* hud) {
    ue.render(hud);
    if (!ready) return;
    void* canvas = Read<void*>(hud, Game::HudCanvas);
    if (!canvas) return;
    void* world = ue.world(hud);
    if (!world || !ue.isGameWorld(world)) return;
    void* controller = Read<void*>(hud, Game::HudOwner);
    if (!controller || !ue.localController(controller)) return;
    void* player = Read<void*>(controller, Game::ControllerPlayer);
    if (!player) return;
    void* viewport = Read<void*>(player, Game::LocalPlayerViewport);
    if (!viewport) return;

    if (opened && (controller != currentController || viewport != currentViewport)) Close(false);
    currentController = controller;
    currentViewport = viewport;
    currentHud = hud;
    if (!opened) return;
    const bool popup = SmlSettings::PopupActive(controller);
    const bool resumedEditor = SmlSettings::Suspend(popup);
    if (popup) return;
    const bool gameModal = HasGameModal();
    if (!Read<void*>(controller, Game::ControllerPawn) || gameModal) {
        Close(!gameModal);
        return;
    }
    // A game-owned reset dialog restores game-only input when it closes.
    if (resumedEditor || (SmlSettings::Active() && !ue.showCursor(controller))) {
        editorFocus = false;
        CapturePanelInput();
    }

    void* font = ue.font();
    if (!font) return;
    void* foreground = Read<void*>(hud, Game::HudDebugCanvas);
    // The standard editor is a live Slate widget layered above the regular HUD canvas.
    void* overlay = foreground && panel.StandardMod().empty() ? foreground : canvas;
    void* drawCanvas = Read<void*>(overlay, Game::CanvasNative);
    if (!drawCanvas) return;
    const auto size = Point{static_cast<float>(Read<int32_t>(overlay, Game::CanvasWidth)),
                            static_cast<float>(Read<int32_t>(overlay, Game::CanvasHeight))};
    Vector2 viewportSize;
    ue.viewportSize(viewport, viewportSize);
    mouseScale = {viewportSize.x > 0 ? size.x / static_cast<float>(viewportSize.x) : 1,
                  viewportSize.y > 0 ? size.y / static_cast<float>(viewportSize.y) : 1};
    const float dpi = std::max(0.1f, Read<float>(drawCanvas, Game::CanvasDpiScale));
    constexpr float referencePoints = 24;
    const TextItem sample(font, referencePoints, {}, {}, L"Hg");
    const float pointsPerPixel = referencePoints / std::max(1.0f, sample.Measure(dpi).y);
    if (overlay != canvas) ue.setCanvas(hud, overlay, foreground);
    NativeCanvas bridge{hud, drawCanvas, font, dpi, pointsPerPixel};
    const Fmp::Canvas painter{&bridge, NativeCanvas::Rect, NativeCanvas::Line, NativeCanvas::Text, NativeCanvas::Measure};
    panel.Draw(painter, size.x, size.y, Mouse());
    const auto mod = panel.StandardMod();
    if (!mod.empty()) {
        panel.SetEditorFailed(!SmlSettings::Show(mod, world, Read<void*>(hud, Game::HudGameUI),
                              panel.EditorBounds(), size, Color(Fmp::PanelBodyColor, panel.BackgroundAlpha())));
    } else {
        SmlSettings::Hide();
        editorFocus = false;
    }
    if (overlay != canvas) ue.setCanvas(hud, canvas, foreground);
}

void ControllerEndPlay(void* controller, uint8_t reason) {
    if (controller == currentController) {
        Close();
        currentController = nullptr;
        currentViewport = nullptr;
        currentHud = nullptr;
        altKeys = capturedMouse = 0;
        capturedShortcut = 0;
    }
    ue.endPlay(controller, reason);
}

FmpResult Available() {
    if (GetCurrentThreadId() != gameThread) return FMP_WRONG_THREAD;
    return ready ? FMP_OK : FMP_NOT_AVAILABLE;
}

FmpResult Register(const FmpPage* page) {
    const auto status = Available();
    if (status != FMP_OK) return status;
    const auto result = panel.Register(page);
    if (result == FMP_OK && diagnostics) {
        wchar_t message[225]{};
        swprintf_s(message, L"FactoryModPanel registered %hs/%hs.", page->mod_id, page->page_id);
        Log(message);
    }
    return result;
}

FmpResult Unregister(const char* mod, const char* id) {
    const auto status = Available();
    return status == FMP_OK ? panel.Unregister(mod, id) : status;
}

FmpResult Refresh(const char* mod, const char* id) {
    const auto status = Available();
    return status == FMP_OK ? panel.Refresh(mod, id) : status;
}

FmpResult OpenPage(const char* mod, const char* id) {
    const auto status = Available();
    if (status != FMP_OK) return status;
    if (!opened && !CanOpen()) return FMP_NOT_AVAILABLE;
    if (!opened && mod && std::strcmp(mod, "FactoryModPanel.SML") == 0) {
        panel.SetStandardPages(SmlSettings::List(currentController));
    }
    const auto result = panel.Select(mod, id);
    if (result == FMP_OK && !opened) Open();
    return result;
}

FmpResult ClosePanel() {
    const auto status = Available();
    if (status != FMP_OK) return status;
    if (panel.IsBuilding()) return FMP_BUSY;
    Close();
    return FMP_OK;
}

int32_t IsOpen() { return Available() == FMP_OK && opened; }

const wchar_t* Language() { return Available() == FMP_OK ? panel.Language() : L"en"; }

FmpResult SetBlocked(const char* mod, int32_t blocked) {
    const auto status = Available();
    if (status != FMP_OK) return status;
    const auto result = panel.Block(mod, blocked != 0);
    if (result == FMP_OK && blocked) Close();
    return result;
}

const FmpApi ApiV1{FMP_API_V1_SIZE, FMP_API_V1, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen,
                   Language, nullptr};
const FmpApi ApiV2{sizeof(FmpApi), FMP_API_V2, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen,
                   Language, SetBlocked};
const FmpApi ApiV3{sizeof(FmpApi), FMP_API_V3, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen,
                   Language, SetBlocked};

template <class T>
bool Hook(T& original, T detour, void*& target) {
    void* address = reinterpret_cast<void*>(original);
    if (MH_CreateHook(address, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original)) != MH_OK) return false;
    target = address;
    return MH_QueueEnableHook(address) == MH_OK;
}

void Stop() {
    Close();
    ready = false;
    for (void*& hook : hooks) {
        if (!hook) continue;
        MH_DisableHook(hook);
        MH_RemoveHook(hook);
        hook = nullptr;
    }
    if (hooksStarted) MH_Uninitialize();
    hooksStarted = false;
    panel.Clear();
    if (diagnostics) std::fclose(std::exchange(diagnostics, nullptr));
}

void Start() {
    gameThread = GetCurrentThreadId();
    const auto logPath = Argument(L"-FactoryModPanelLog=");
    if (!logPath.empty()) diagnostics = _wfsopen(logPath.c_str(), L"w, ccs=UTF-8", _SH_DENYWR);
    const auto engine = Unreal::Module(L"Engine"), factory = Unreal::Module(L"FactoryGame");
    const auto slate = Unreal::Module(L"Slate"), slateCore = Unreal::Module(L"SlateCore");
    const auto umg = Unreal::Module(L"UMG"), input = Unreal::Module(L"InputCore"), core = Unreal::Module(L"Core");
    if (!IdentityMatches(engine, Game::EngineIdentity) || !IdentityMatches(factory, Game::FactoryGameIdentity) ||
        !IdentityMatches(umg, Game::UMGIdentity) || !IdentityMatches(input, Game::InputCoreIdentity) ||
        !IdentityMatches(slate, Game::SlateIdentity) || !IdentityMatches(slateCore, Game::SlateCoreIdentity) ||
        !IdentityMatches(core, Game::CoreIdentity)) {
        Log(L"FactoryModPanel disabled: this package requires the Steam Win64 CL 523335 binaries.");
        return;
    }

    bool valid = true;
    valid &= Bind(ue.render, engine, "?PostRender@AHUD@@UEAAXXZ");
    valid &= Bind(ue.input, factory, "?InputKey@UFGGameViewportClient@@UEAA_NAEBUFInputKeyEventArgs@@@Z");
    valid &= Bind(ue.axis, engine, "?InputAxis@UGameViewportClient@@UEAA_NAEBUFInputKeyEventArgs@@@Z");
    valid &= Bind(ue.character, engine, "?InputChar@UGameViewportClient@@UEAA_NPEAVFViewport@@H_W@Z");
    valid &= Bind(ue.keyDown, slate, "?OnKeyDown@FSlateApplication@@UEAA_NHI_N@Z");
    valid &= Bind(ue.keyUp, slate, "?OnKeyUp@FSlateApplication@@UEAA_NHI_N@Z");
    valid &= Bind(ue.keyChar, slate, "?OnKeyChar@FSlateApplication@@UEAA_N_W_N@Z");
    valid &= Bind(ue.mouseDown, slate, "?OnMouseDown@FSlateApplication@@UEAA_NAEBV?$TSharedPtr@VFGenericWindow@@$00@@W4Type@EMouseButtons@@U?$TVector2@N@Math@UE@@@Z");
    valid &= Bind(ue.mouseDoubleClick, slate, "?OnMouseDoubleClick@FSlateApplication@@UEAA_NAEBV?$TSharedPtr@VFGenericWindow@@$00@@W4Type@EMouseButtons@@U?$TVector2@N@Math@UE@@@Z");
    valid &= Bind(ue.mouseUp, slate, "?OnMouseUp@FSlateApplication@@UEAA_NW4Type@EMouseButtons@@U?$TVector2@N@Math@UE@@@Z");
    valid &= Bind(ue.mouseWheel, slate, "?OnMouseWheel@FSlateApplication@@UEAA_NMU?$TVector2@N@Math@UE@@@Z");
    valid &= Bind(ue.activation, slate, "?OnApplicationActivationChanged@FSlateApplication@@UEAA_N_N@Z");
    valid &= Bind(ue.slateApplication, slate, "?CurrentApplication@FSlateApplication@@0V?$TSharedPtr@VFSlateApplication@@$00@@A");
    valid &= Bind(ue.focusGameViewport, slate, "?SetUserFocusToGameViewport@FSlateApplication@@QEAAXIW4EFocusCause@@@Z");
    valid &= Bind(ue.endPlay, factory, "?EndPlay@AFGPlayerController@@UEAAXW4Type@EEndPlayReason@@@Z");
    valid &= Bind(ue.drawRect, engine, "?DrawRect@AHUD@@QEAAXUFLinearColor@@MMMM@Z");
    valid &= Bind(ue.drawLine, engine, "?DrawLine@AHUD@@QEAAXMMMMUFLinearColor@@M@Z");
    valid &= Bind(ue.makeText, core, "?FromStringView@FText@@SA?AV1@V?$TStringView@_W@@@Z");
    valid &= Bind(ue.makeFontInfo, slateCore, "??0FSlateFontInfo@@QEAA@PEBVUObject@@MAEBVFName@@AEBUFFontOutlineSettings@@@Z");
    ue.destroyFontInfo = reinterpret_cast<decltype(ue.destroyFontInfo)>(
        reinterpret_cast<const uint8_t*>(slateCore) + Game::SlateFontInfoDestroyRva);
    valid &= Bind(ue.makeTextItem, engine, "??0FCanvasTextItem@@QEAA@AEBU?$TVector2@N@Math@UE@@AEBVFText@@AEBUFSlateFontInfo@@AEBUFLinearColor@@@Z");
    valid &= Bind(ue.destroyTextItem, engine, "??1FCanvasTextItem@@UEAA@XZ");
    valid &= Bind(ue.drawTextItem, engine, "?Draw@FCanvasTextItemBase@@UEAAXPEAVFCanvas@@@Z");
    valid &= Bind(ue.measureTextItem, engine, "?GetTextSize@FCanvasTextItem@@MEBA?AU?$TVector2@N@Math@UE@@M@Z");
    valid &= Bind(ue.setCanvas, engine, "?SetCanvas@AHUD@@QEAAXPEAVUCanvas@@0@Z");
    valid &= Bind(ue.font, engine, "?GetSmallFont@UEngine@@SAPEAVUFont@@XZ");
    valid &= Bind(ue.world, engine, "?GetWorld@AActor@@UEBAPEAVUWorld@@XZ");
    valid &= Bind(ue.isGameWorld, engine, "?IsGameWorld@UWorld@@QEBA_NXZ");
    valid &= Bind(ue.localController, engine, "?IsLocalController@APlayerController@@UEBA_NXZ");
    valid &= Bind(ue.showCursor, engine, "?ShouldShowMouseCursor@APlayerController@@UEBA_NXZ");
    valid &= Bind(ue.pauseMenu, factory, "?IsPauseMenuOpen@AFGPlayerController@@QEBA_NXZ");
    valid &= Bind(ue.photoMode, factory, "?GetIsPhotoMode@AFGPlayerController@@IEBA_NXZ");
    valid &= Bind(ue.intro, factory, "?IsPlayingIntroSequence@AFGPlayerController@@QEBA_NXZ");
    valid &= Bind(ue.mouse, engine, "?GetMousePosition@APlayerController@@QEBA_NAEAM0@Z");
    valid &= Bind(ue.viewportSize, engine, "?GetViewportSize@UGameViewportClient@@QEBAXAEAU?$TVector2@N@Math@UE@@@Z");
    valid &= Bind(ue.setCursor, engine, "?SetShowMouseCursor@APlayerController@@QEAAX_N@Z");
    valid &= Bind(ue.setUiMode, umg, "?SetInputMode_GameAndUIEx@UWidgetBlueprintLibrary@@SAXPEAVAPlayerController@@PEAVUWidget@@W4EMouseLockMode@@_N_N@Z");
    valid &= Bind(ue.setGameMode, umg, "?SetInputMode_GameOnly@UWidgetBlueprintLibrary@@SAXPEAVAPlayerController@@_N@Z");
    valid &= Bind(ue.getLanguage, engine, "?GetCurrentLanguage@UKismetInternationalizationLibrary@@SA?AVFString@@XZ");
    valid &= Bind(ue.getConfigDir, core, "?GeneratedConfigDir@FPaths@@SA?AVFString@@XZ");
    valid &= Bind(leftMouseKey, input, "?LeftMouseButton@EKeys@@2UFKey@@B");
    valid &= Bind(wheelUpKey, input, "?MouseScrollUp@EKeys@@2UFKey@@B");
    valid &= Bind(wheelDownKey, input, "?MouseScrollDown@EKeys@@2UFKey@@B");
    if (!valid) return;

    if (!IdentityMatches(Unreal::Module(L"SML"), Game::SmlConfigMenuIdentity) || !SmlSettings::Bind()) {
        Log(L"FactoryModPanel: standard configuration editor unavailable for this SML binary.");
    }
    panel.Configure(ConfigPath(), TakeString(ue.getLanguage), LocalizationPath(), PlayUiSound);
    hooksStarted = MH_Initialize() == MH_OK;
    if (!hooksStarted || !Hook(ue.render, Render, hooks[0]) || !Hook(ue.input, HandleKey, hooks[1]) ||
        !Hook(ue.endPlay, ControllerEndPlay, hooks[2]) || !Hook(ue.axis, HandleAxis, hooks[3]) ||
        !Hook(ue.character, HandleChar, hooks[4]) ||
        !Hook(ue.keyDown, HandleKeyDown, hooks[5]) || !Hook(ue.keyUp, HandleKeyUp, hooks[6]) ||
        !Hook(ue.keyChar, HandleKeyChar, hooks[7]) ||
        !Hook(ue.mouseDown, HandleMouseDown, hooks[8]) || !Hook(ue.mouseUp, HandleMouseUp, hooks[9]) ||
        !Hook(ue.mouseDoubleClick, HandleMouseDoubleClick, hooks[10]) ||
        !Hook(ue.mouseWheel, HandleMouseWheel, hooks[11]) || !Hook(ue.activation, HandleActivation, hooks[12]) ||
        MH_ApplyQueued() != MH_OK) {
        Log(L"FactoryModPanel disabled: Unreal render or input hooks could not start.");
        Stop();
        return;
    }
    ready = true;
    Log(L"FactoryModPanel ready. API versions 1, 2 and 3.");
}

class Module final : public Unreal::ModuleInterface {
    void StartupModule() override { Start(); }
    void ShutdownModule() override { Stop(); }
};
}

extern "C" __declspec(dllexport) const FmpApi* FactoryModPanel_GetApi(uint32_t version) {
    if (Available() != FMP_OK) return nullptr;
    if (version == FMP_API_V1) return &ApiV1;
    if (version == FMP_API_V2) return &ApiV2;
    if (version == FMP_API_V3) return &ApiV3;
    return nullptr;
}

extern "C" __declspec(dllexport) Unreal::ModuleInterface* InitializeModule() { return Unreal::Initialize<Module>(); }
extern "C" __declspec(dllexport) void ThisIsAnUnrealEngineModule() {}
