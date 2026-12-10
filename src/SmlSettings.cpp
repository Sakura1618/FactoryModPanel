#include "SmlSettings.h"
#include "UnrealModule.h"
#include <algorithm>

namespace SmlSettings {
namespace {
// Win64 value types from the supported SML/UMG public interfaces. UObject instances
// and widget trees are created, owned and edited by Unreal and SML.
struct String { const wchar_t* data; int32_t num, capacity; };
struct ConfigId { String mod, category; };
// TSubclassOf is passed indirectly by the Win64 Unreal ABI.
struct Subclass { void* type; };
struct Version { int64_t major, minor, patch; String prerelease, build; };
struct Array { void* data; int32_t num, capacity; };
struct ModInfo {
    String name, friendlyName;
    Version version;
    String description, author, docs, support;
    bool requiredOnRemote;
    Array remoteVersionRange;
};
struct Vector2 { double x, y; };
struct Margin { float left, top, right, bottom; };
struct ViewportSlot {
    Vector2 min, max;
    float offsets[4];
    Vector2 alignment;
    int32_t zOrder;
    bool autoRemove;
};
static_assert(sizeof(ModInfo) == 176 && sizeof(ViewportSlot) == 72);

struct {
    void* (*modLibraryClass)(){};
    void* (*managerClass)(){};
    void* (*subsystem)(void*, const Subclass&){};
    Array* (*loadedMods)(void*, Array*){};
    void (*destroyMod)(ModInfo*){};
    void* (*root)(void*, const ConfigId&){};
    void* (*editor)(void*, const ConfigId&, void*){};
    void* (*scrollClass)(){};
    void* (*borderClass)(){};
    void* (*spawn)(const Subclass&, void*){};
    void* (*addChild)(void*, void*){};
    void (*setBrush)(void*, Color){};
    void (*setPadding)(void*, Margin){};
    float (*getScroll)(const void*){};
    void (*setScroll)(void*, float){};
    void* (*viewport)(void*){};
    bool (*addWidget)(void*, void*, ViewportSlot){};
    void (*setSlot)(void*, void*, ViewportSlot){};
    void (*removeWidget)(void*, void*){};
    void (*retain)(void*){};
    void (*release)(void*){};
    bool (*menusVisible)(void*){};
    bool (*hasPopup)(void*){};
    void (*visibility)(void*, uint8_t){};
} api;

bool available{};
bool suspended{};
void* scroll{};
void* host{};
void* viewportSystem{};
std::string shown;
Fmp::Rect area{};
Fmp::Point extent{};
std::unordered_map<std::string, float> offsets;

template<class T> bool Load(T& target, HMODULE dll, const char* name) {
    target = Unreal::Symbol<T>(dll, name);
    return target != nullptr;
}
std::wstring Copy(String value) {
    return value.data && value.num > 1 ? std::wstring(value.data, value.num - 1) : std::wstring{};
}
ViewportSlot Slot(Fmp::Rect box, Fmp::Point size) {
    ViewportSlot slot{};
    slot.min = {box.x / size.x, box.y / size.y};
    slot.max = {(box.x + box.w) / size.x, (box.y + box.h) / size.y};
    slot.zOrder = 100;
    slot.autoRemove = true;
    return slot;
}
}

bool Bind() {
    const auto sml = Unreal::Module(L"SML"), engine = Unreal::Module(L"Engine"), umg = Unreal::Module(L"UMG");
    const auto object = Unreal::Module(L"CoreUObject"), slate = Unreal::Module(L"Slate");
    available = Load(api.modLibraryClass, sml, "?StaticClass@UModLoadingLibrary@@SAPEAVUClass@@XZ") &&
        Load(api.managerClass, sml, "?StaticClass@UConfigManager@@SAPEAVUClass@@XZ") &&
        Load(api.subsystem, engine, "?GetGameInstanceSubsystem@USubsystemBlueprintLibrary@@SAPEAVUGameInstanceSubsystem@@PEAVUObject@@V?$TSubclassOf@VUGameInstanceSubsystem@@@@@Z") &&
        Load(api.loadedMods, sml, "?GetLoadedMods@UModLoadingLibrary@@QEAA?AV?$TArray@UFModInfo@@V?$TSizedDefaultAllocator@$0CA@@@@@XZ") &&
        Load(api.destroyMod, sml, "??1FModInfo@@QEAA@XZ") &&
        Load(api.root, sml, "?GetConfigurationRootSection@UConfigManager@@QEBAPEAVUConfigPropertySection@@AEBUFConfigId@@@Z") &&
        Load(api.editor, sml, "?CreateConfigurationWidget@UConfigManager@@QEAAPEAVUUserWidget@@AEBUFConfigId@@PEAV2@@Z") &&
        Load(api.scrollClass, umg, "?Z_Construct_UClass_UScrollBox_NoRegister@@YAPEAVUClass@@XZ") &&
        Load(api.borderClass, umg, "?Z_Construct_UClass_UBorder_NoRegister@@YAPEAVUClass@@XZ") &&
        Load(api.spawn, engine, "?SpawnObject@UGameplayStatics@@SAPEAVUObject@@V?$TSubclassOf@VUObject@@@@PEAV2@@Z") &&
        Load(api.addChild, umg, "?AddChild@UPanelWidget@@QEAAPEAVUPanelSlot@@PEAVUWidget@@@Z") &&
        Load(api.setBrush, umg, "?SetBrushColor@UBorder@@QEAAXUFLinearColor@@@Z") &&
        Load(api.setPadding, umg, "?SetPadding@UBorder@@QEAAXUFMargin@@@Z") &&
        Load(api.getScroll, umg, "?GetScrollOffset@UScrollBox@@QEBAMXZ") &&
        Load(api.setScroll, umg, "?SetScrollOffset@UScrollBox@@QEAAXM@Z") &&
        Load(api.viewport, umg, "?Get@UGameViewportSubsystem@@SAPEAV1@PEAVUWorld@@@Z") &&
        Load(api.addWidget, umg, "?AddWidget@UGameViewportSubsystem@@QEAA_NPEAVUWidget@@UFGameViewportWidgetSlot@@@Z") &&
        Load(api.setSlot, umg, "?SetWidgetSlot@UGameViewportSubsystem@@QEAAXPEAVUWidget@@UFGameViewportWidgetSlot@@@Z") &&
        Load(api.removeWidget, umg, "?RemoveWidget@UGameViewportSubsystem@@QEAAXPEAVUWidget@@@Z") &&
        Load(api.retain, object, "?AddRef@UObjectBase@@QEBAXXZ") &&
        Load(api.release, object, "?ReleaseRef@UObjectBase@@QEBAXXZ") &&
        Load(api.menusVisible, slate, "?AnyMenusVisible@FSlateApplication@@UEBA_NXZ") &&
        Load(api.hasPopup, Unreal::Module(L"FactoryGame"), "?HasActivePopup@UFGBlueprintFunctionLibrary@@SA_NPEAVAPlayerController@@@Z") &&
        Load(api.visibility, umg, "?SetVisibility@UWidget@@UEAAXW4ESlateVisibility@@@Z");
    return available;
}

std::vector<std::pair<std::string, std::wstring>> List(void* worldContext) {
    std::vector<std::pair<std::string, std::wstring>> result;
    if (!available || !worldContext) return result;
    void* library = api.subsystem(worldContext, {api.modLibraryClass()});
    void* manager = api.subsystem(worldContext, {api.managerClass()});
    if (!library || !manager) return result;
    Array mods{};
    api.loadedMods(library, &mods);
    for (int i = 0; i < mods.num; ++i) {
        auto& mod = static_cast<ModInfo*>(mods.data)[i];
        // The Mods list requests the mod reference with the default (empty) category.
        if (api.root(manager, {mod.name, {}})) {
            const auto name = Copy(mod.name);
            if (!name.empty() && name.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") == name.npos) {
                std::string id;
                for (wchar_t ch : name) id.push_back(static_cast<char>(ch));
                auto title = Copy(mod.friendlyName);
                result.emplace_back(std::move(id), title.empty() ? name : std::move(title));
            }
        }
        api.destroyMod(&mod);
    }
    Unreal::Free(mods.data);
    return result;
}

bool Show(std::string_view mod, void* world, void* gameUI, Fmp::Rect bounds, Fmp::Point size, Color background) {
    if (!available || mod.empty() || !world || !gameUI || size.x <= 0 || size.y <= 0) {
        Hide();
        return false;
    }
    if (mod != shown) {
        Hide();
        shown = mod;
        std::wstring ref(mod.begin(), mod.end());
        const int32_t count = static_cast<int32_t>(ref.size() + 1);
        const ConfigId id{{ref.c_str(), count, count}, {}};
        void* manager = api.subsystem(gameUI, {api.managerClass()});
        void* viewport = api.viewport(world);
        void* editor = manager && viewport ? api.editor(manager, id, gameUI) : nullptr;
        void* container = editor ? api.spawn({api.scrollClass()}, gameUI) : nullptr;
        void* border = container ? api.spawn({api.borderClass()}, gameUI) : nullptr;
        if (!border || !api.addChild(container, editor) || !api.addChild(border, container)) return false;
        api.setBrush(border, background);
        api.setPadding(border, {});
        if (!api.addWidget(viewport, border, Slot(bounds, size))) return false;
        api.retain(border);
        host = border;
        scroll = container;
        viewportSystem = viewport;
        if (const auto saved = offsets.find(shown); saved != offsets.end()) api.setScroll(scroll, saved->second);
    } else if (scroll && (bounds.x != area.x || bounds.y != area.y || bounds.w != area.w || bounds.h != area.h ||
                           size.x != extent.x || size.y != extent.y)) {
        api.setSlot(viewportSystem, host, Slot(bounds, size));
    }
    area = bounds;
    extent = size;
    return scroll != nullptr;
}

void Hide() {
    if (scroll) {
        offsets[shown] = api.getScroll(scroll);
        api.removeWidget(viewportSystem, host);
        api.release(host);
    }
    scroll = host = viewportSystem = nullptr;
    suspended = false;
    shown.clear();
}
bool Active() { return scroll != nullptr; }
bool Contains(Fmp::Point cursor) { return scroll && area.Contains(cursor); }
bool MenuOpen(void* slate) { return scroll && slate && api.menusVisible(slate); }
bool PopupActive(void* controller) { return scroll && controller && api.hasPopup(controller); }
bool Suspend(bool popup) {
    if (scroll && suspended != popup) {
        suspended = popup;
        // Leave the game-owned confirmation dialog above a non-interactive editor.
        api.visibility(host, popup ? 2 : 0); // ESlateVisibility::Hidden / Visible
        return !popup;
    }
    return false;
}
}
