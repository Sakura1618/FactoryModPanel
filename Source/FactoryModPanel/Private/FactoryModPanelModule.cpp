#include "PanelRuntime.h"
#include "FactoryPanelWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "AkAudioEvent.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyBool.h"
#include "Configuration/Properties/ConfigPropertyFloat.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertyString.h"
#include "Engine/Console.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "FGBlueprintFunctionLibrary.h"
#include "FGCharacterPlayer.h"
#include "Equipment/FGBuildGun.h"
#include "FGHUD.h"
#include "FGPhotoModeComponent.h"
#include "FGPlayerController.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ModLoading/ModLoadingLibrary.h"
#include "Modules/ModuleManager.h"
#include "UI/FGGameUI.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogFactoryModPanel, Log, All);

namespace {
Fmp::Panel Panel;
TWeakObjectPtr<UFactoryPanelWidget> OpenWidget;
TWeakObjectPtr<UFactoryPanelWidget> BuildPanel;
TWeakObjectPtr<UFGInteractWidget> UnderlyingBuildHUD;
float OriginalBuildOpacity = 1.f;
bool Ready = false;
FString DiagnosticPath;

void Note(const FString& message) {
    UE_LOG(LogFactoryModPanel, Log, TEXT("%s"), *message);
    if (!DiagnosticPath.IsEmpty()) {
        FFileHelper::SaveStringToFile(message + LINE_TERMINATOR, *DiagnosticPath,
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
    }
}

AFGPlayerController* LocalPlayer() {
    UGameViewportClient* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
    UGameInstance* game = viewport ? viewport->GetGameInstance() : nullptr;
    return game ? Cast<AFGPlayerController>(game->GetFirstLocalPlayerController()) : nullptr;
}

bool EditingNativeText(const FSlateApplication& app);

// The game puts the passive build overlay on the same stack as menus.
// Only a single matching native overlay may remain beneath the panel.
bool OnlyBuildOverlay(AFGPlayerController* player, UFGGameUI* ui) {
    const auto stack = ui->GetInteractWidgetStack();
    if (stack.Num() != 1 || !IsValid(stack[0]) || stack[0]->GetOwningPlayer() != player) return false;
    auto* character = Cast<AFGCharacterPlayer>(player->GetPawn());
    if (!IsValid(character) || !character->IsBuildGunEquipped() || !character->IsAliveAndWell() ||
        character->IsDrivingVehicle() || character->IsInPortal()) return false;
    auto* tool = character->GetBuildGun();
    auto* state = IsValid(tool) ? tool->GetCurrentState() : nullptr;
    if (!IsValid(state) || !state->IsActive() || tool->GetWorld() != player->GetWorld()) return false;
    const FString type = stack[0]->GetClass()->GetPathName();
    const bool build = state == tool->GetBuildGunStateFor(EBuildGunState::BGS_BUILD) &&
        type == TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/Widget_BuildMode.Widget_BuildMode_C");
    const bool dismantle = state == tool->GetBuildGunStateFor(EBuildGunState::BGS_DISMANTLE) &&
        type == TEXT("/Game/FactoryGame/Interface/UI/InGame/Widget_DismantleMode.Widget_DismantleMode_C");
    if (player->IsInputKeyDown(EKeys::LeftMouseButton) || player->IsInputKeyDown(EKeys::RightMouseButton)) return false;
    if ((!build && !dismantle) || !FSlateApplication::IsInitialized()) return false;
    const auto& app = FSlateApplication::Get();
    auto* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
    return viewport && !viewport->IgnoreInput() && !(viewport->ViewportConsole && viewport->ViewportConsole->ConsoleActive()) &&
           !app.AnyMenusVisible() && !EditingNativeText(app);
}

// OpenInteractUI normally replaces the active build widget, which destroys
// a locked hologram. For this one HUD, display the same panel above the HUD
// layer and route input exclusively to Slate until it is removed.
FmpResult OpenOverBuild(AFGPlayerController* player, UFGGameUI* ui) {
    const auto stack = ui->GetInteractWidgetStack();
    if (stack.Num() != 1 || !OnlyBuildOverlay(player, ui)) return FMP_NOT_AVAILABLE;
    auto* panel = CreateWidget<UFactoryPanelWidget>(player, UFactoryPanelWidget::StaticClass());
    if (!panel) return FMP_NOT_AVAILABLE;
    UnderlyingBuildHUD = stack[0];
    BuildPanel = panel;
    panel->AddToViewport(100);
    if (!panel->IsInViewport() || OpenWidget.Get() != panel) {
        BuildPanel.Reset();
        UnderlyingBuildHUD.Reset();
        panel->RemoveFromParent();
        return FMP_NOT_AVAILABLE;
    }
    // Suppress just the duplicate build prompts. Do not pop or collapse
    // the native widget, as that would end the current operation.
    OriginalBuildOpacity = stack[0]->GetRenderOpacity();
    stack[0]->SetRenderOpacity(0.f);
    player->SetShowMouseCursor(true);
    UWidgetBlueprintLibrary::SetInputMode_UIOnlyEx(player, panel, EMouseLockMode::DoNotLock, true);
    panel->FocusContent();
    return FMP_OK;
}

void FinishBuildPanel(UFactoryPanelWidget* widget) {
    if (BuildPanel.Get() != widget) return;
    BuildPanel.Reset();
    auto* base = UnderlyingBuildHUD.Get();
    UnderlyingBuildHUD.Reset();
    if (IsValid(base) && base->GetRenderOpacity() == 0.f) base->SetRenderOpacity(OriginalBuildOpacity);
    auto* pc = Cast<AFGPlayerController>(widget->GetOwningPlayer());
    if (!IsValid(pc) || !pc->IsLocalController() || !pc->GetWorld() || pc->GetWorld()->bIsTearingDown) return;
    auto* ui = pc->GetGameUI();
    auto stack = ui ? ui->GetInteractWidgetStack() : TArray<UFGInteractWidget*>{};
    auto* top = stack.IsEmpty() ? nullptr : stack.Last();
    if (IsValid(top) && top != base) {
        top->SetInputMode();
        return;
    }
    if (pc->IsPauseMenuOpen() || UFGBlueprintFunctionLibrary::HasActivePopup(pc)) return;
    pc->SetShowMouseCursor(false);
    UWidgetBlueprintLibrary::SetInputMode_GameOnly(pc, true);
    if (IsValid(top)) top->SetInputMode();
}

bool AllowsGameplayInput(AFGPlayerController* player) {
    if (!player || !player->GetPawn() || player->ShouldShowMouseCursor() ||
        player->IsPauseMenuOpen() || player->IsPlayingIntroSequence() ||
        UFGBlueprintFunctionLibrary::HasActivePopup(player)) return false;
    const auto* photo = UFGPhotoModeComponent::GetUFGPhotoModeComponent(player);
    if (photo && photo->GetIsPhotoModeOn()) return false;
    const auto* hud = Cast<AFGHUD>(player->GetHUD());
    auto* ui = hud ? hud->GetGameUI() : nullptr;
    return ui && !hud->GetPartialPumpiMode() && (!ui->HasActiveInteractWidget() || OnlyBuildOverlay(player, ui));
}

void CollectSettings(UConfigPropertySection* section, const std::string& mod, const FString& path,
                     const FString& terms, int depth, std::vector<Fmp::NativeSetting>& out) {
    if (!IsValid(section) || section->bHidden || depth > 24) return;
    for (const auto& pair : section->SectionProperties) {
        auto* property = pair.Value.Get();
        if (!IsValid(property) || property->bHidden) continue;
        const FString label = property->DisplayName.IsEmpty() ? pair.Key : property->DisplayName.ToString();
        const FString keys = terms + TEXT(" ") + pair.Key + TEXT(" ") + label;
        // Hash only the length-delimited schema path. Translations and setting values never enter the key.
        const FString id = path + FString::FromInt(pair.Key.Len()) + TEXT("/") + pair.Key;
        if (auto* child = Cast<UConfigPropertySection>(property)) {
            CollectSettings(child, mod, id, keys, depth + 1, out);
            continue;
        }
        // The base and arbitrary custom property types need not implement default comparison.
        const bool comparable = property->IsA<UConfigPropertyBool>() || property->IsA<UConfigPropertyInteger>() ||
            property->IsA<UConfigPropertyFloat>() || property->IsA<UConfigPropertyString>();
        const FString stable = FGuid::NewDeterministicGuid(id).ToString(EGuidFormats::Digits);
        Fmp::NativeSetting entry{mod, TCHAR_TO_UTF8(*stable), *label, *keys, comparable && !property->IsSetToDefaultValue()};
        if (const auto* toggle = Cast<UConfigPropertyBool>(property)) {
            entry.boolean = true;
            entry.before = toggle->DefaultValue ? L"1" : L"0";
            entry.now = toggle->Value ? L"1" : L"0";
        } else if (const auto* number = Cast<UConfigPropertyInteger>(property)) {
            entry.before = *FString::FromInt(number->DefaultValue);
            entry.now = *FString::FromInt(number->Value);
        } else if (const auto* real = Cast<UConfigPropertyFloat>(property)) {
            entry.before = *FString::SanitizeFloat(real->DefaultValue, 0);
            entry.now = *FString::SanitizeFloat(real->Value, 0);
        }
        // Never project string values (which may be credentials) onto the workbench or into search.
        out.push_back(std::move(entry));
    }
}

std::vector<Fmp::NativeSetting> ReadNativeSettings() {
    std::vector<Fmp::NativeSetting> result;
    auto* pc = LocalPlayer();
    auto* game = pc ? pc->GetGameInstance() : nullptr;
    auto* configs = game ? game->GetSubsystem<UConfigManager>() : nullptr;
    auto* mods = game ? game->GetSubsystem<UModLoadingLibrary>() : nullptr;
    if (configs && mods) {
        for (const auto& mod : mods->GetLoadedMods()) {
            FConfigId id;
            id.ModReference = mod.Name;
            CollectSettings(configs->GetConfigurationRootSection(id), TCHAR_TO_UTF8(*mod.Name), {}, {}, 0, result);
        }
    }
    return result;
}

void UpdatePages(UGameInstance* game) {
    std::vector<std::pair<std::string, std::wstring>> pages;
    auto* configs = game->GetSubsystem<UConfigManager>();
    auto* mods = game->GetSubsystem<UModLoadingLibrary>();
    if (configs && mods) {
        for (const FModInfo& mod : mods->GetLoadedMods()) {
            FConfigId id;
            id.ModReference = mod.Name;
            if (configs->GetConfigurationRootSection(id)) {
                pages.emplace_back(TCHAR_TO_UTF8(*mod.Name), *(mod.FriendlyName.IsEmpty() ? mod.Name : mod.FriendlyName));
            }
        }
    }
    Panel.SetStandardPages(pages);
}

void PlaySound(Fmp::Sound sound) {
    static constexpr const TCHAR* Paths[] = {
        TEXT("/Game/WwiseAudio/Events/Interface/BuildMenu/Play_UI_BuildMenu_Hover_Category.Play_UI_BuildMenu_Hover_Category"),
        TEXT("/Game/WwiseAudio/Events/Interface/StandbyButton/Play_UI_StandBy_Ticked.Play_UI_StandBy_Ticked"),
        TEXT("/Game/WwiseAudio/Events/Interface/StandbyButton/Play_UI_StandBy_UnTicked.Play_UI_StandBy_UnTicked")
    };
    static TWeakObjectPtr<UAkAudioEvent> events[UE_ARRAY_COUNT(Paths)];
    const int index = static_cast<int>(sound);
    auto* event = events[index].Get();
    if (!event) {
        event = LoadObject<UAkAudioEvent>(nullptr, Paths[index]);
        events[index] = event;
    }
    if (event) event->PostAmbient(nullptr, nullptr, nullptr, static_cast<AkCallbackType>(0), nullptr);
}

FmpResult Available() {
    if (!IsInGameThread()) return FMP_WRONG_THREAD;
    return Ready ? FMP_OK : FMP_NOT_AVAILABLE;
}

FmpResult Register(const FmpPage* page) {
    const auto status = Available();
    if (status != FMP_OK) return status;
    const auto result = Panel.Register(page);
    if (result == FMP_OK) Note(FString::Printf(TEXT("FactoryModPanel registered %hs/%hs."), page->mod_id, page->page_id));
    return result;
}
FmpResult Unregister(const char* mod, const char* id) {
    const auto status = Available();
    return status == FMP_OK ? Panel.Unregister(mod, id) : status;
}
FmpResult Refresh(const char* mod, const char* id) {
    const auto status = Available();
    return status == FMP_OK ? Panel.Refresh(mod, id) : status;
}
FmpResult OpenPage(const char* mod, const char* id) {
    const auto status = Available();
    if (status != FMP_OK) return status;
    if (OpenWidget.IsValid()) return Panel.Select(mod, id);
    AFGPlayerController* player = LocalPlayer();
    if (Panel.IsBlocked() || !AllowsGameplayInput(player)) return FMP_NOT_AVAILABLE;
    Panel.SetLanguage(*FInternationalization::Get().GetCurrentLanguage()->GetName());
    UpdatePages(player->GetGameInstance());
    const auto selected = Panel.Select(mod, id);
    if (selected != FMP_OK) return selected;
    if (auto* ui = player->GetGameUI(); ui && ui->HasActiveInteractWidget()) return OpenOverBuild(player, ui);
    CastChecked<AFGHUD>(player->GetHUD())->OpenInteractUI(UFactoryPanelWidget::StaticClass(), player);
    return OpenWidget.IsValid() ? FMP_OK : FMP_NOT_AVAILABLE;
}
FmpResult ClosePanel() {
    const auto status = Available();
    if (status != FMP_OK) return status;
    if (Panel.IsBuilding()) return FMP_BUSY;
    Fmp::Runtime::Close();
    return FMP_OK;
}
int32_t IsOpen() { return Available() == FMP_OK && OpenWidget.IsValid(); }
const wchar_t* Language() { return Available() == FMP_OK ? Panel.Language() : L"en"; }
FmpResult SetBlocked(const char* mod, int32_t blocked) {
    const auto status = Available();
    if (status != FMP_OK) return status;
    auto result = Panel.Block(mod, blocked != 0);
    if (result == FMP_OK && blocked) Fmp::Runtime::Close();
    return result;
}

bool EditingNativeText(const FSlateApplication& app) {
    for (auto widget = app.GetKeyboardFocusedWidget(); widget; widget = widget->GetParentWidget()) {
        const FName type = widget->GetType();
        if (type == TEXT("SEditableText") || type == TEXT("SMultiLineEditableText") || type == TEXT("SInputKeySelector")) return true;
    }
    return false;
}

bool ViewportOwnsInput() {
    auto* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
    return viewport && viewport->Viewport && (viewport->Viewport->HasFocus() || viewport->Viewport->HasMouseCapture()) &&
           !(viewport->ViewportConsole && viewport->ViewportConsole->ConsoleActive()) && !EditingNativeText(FSlateApplication::Get());
}

int32_t CanUseShortcut(uint32_t chord) {
    return Available() == FMP_OK && !OpenWidget.IsValid() && chord != Panel.OpenShortcut() &&
           ViewportOwnsInput() && !FSlateApplication::Get().AnyMenusVisible() && AllowsGameplayInput(LocalPlayer());
}

const FmpApi ApiV1{FMP_API_V1_SIZE, FMP_API_V1, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, nullptr, nullptr};
const FmpApi ApiV2{FMP_API_V3_SIZE, FMP_API_V2, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, SetBlocked, nullptr};
const FmpApi ApiV3{FMP_API_V3_SIZE, FMP_API_V3, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, SetBlocked, nullptr};
const FmpApi ApiV4{sizeof(FmpApi), FMP_API_V4, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, SetBlocked, CanUseShortcut};

uint32_t KeyboardChord(const FKeyEvent& event) {
    const FKey key = event.GetKey();
    if (key.IsModifierKey() || key.IsGamepadKey() || key.IsMouseButton()) return 0;
    uint32_t code = event.GetKeyCode();
    if (!code) {
        const uint32 *vk = nullptr, *character = nullptr;
        FInputKeyManager::Get().GetCodesFromKey(key, vk, character);
        if (vk) code = *vk;
        else if (key == EKeys::Tilde) code = 0xc0;
        else if (character && FChar::IsAlnum(static_cast<TCHAR>(*character)))
            code = FChar::ToUpper(static_cast<TCHAR>(*character));
    }
    if (!code || code > 255) return 0;
    return code | (event.IsControlDown() ? FMP_KEY_CTRL : 0) | (event.IsAltDown() ? FMP_KEY_ALT : 0) |
           (event.IsShiftDown() ? FMP_KEY_SHIFT : 0) | (event.IsCommandDown() ? FMP_KEY_WIN : 0);
}

// Panel commands must run before the game's key-state tracker, even when focus
// is moving from the viewport to a Slate editor. Other widgets retain normal routing.
class FPanelShortcut final : public IInputProcessor {
    TSet<FKey> Consumed;

    bool Consume(FKey key) {
        Consumed.Add(key);
        return true;
    }

    static bool TopPanel(const FSlateApplication& app, UFactoryPanelWidget* widget) {
        auto* player = Cast<AFGPlayerController>(widget->GetOwningPlayer());
        auto* ui = player ? player->GetGameUI() : nullptr;
        auto* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
        if (!ui || app.AnyMenusVisible() || player->IsPauseMenuOpen() ||
            (viewport && viewport->ViewportConsole && viewport->ViewportConsole->ConsoleActive()) ||
            UFGBlueprintFunctionLibrary::HasActivePopup(player)) return false;
        const auto stack = ui->GetInteractWidgetStack();
        if (BuildPanel.Get() == widget)
            return stack.Num() == 1 && stack[0] == UnderlyingBuildHUD.Get();
        return !stack.IsEmpty() && stack.Last() == widget;
    }

public:
    void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {
        if (auto* panel = BuildPanel.Get()) {
            auto* player = Cast<AFGPlayerController>(panel->GetOwningPlayer());
            auto* ui = IsValid(player) ? player->GetGameUI() : nullptr;
            const auto stack = ui ? ui->GetInteractWidgetStack() : TArray<UFGInteractWidget*>{};
            if (!UnderlyingBuildHUD.IsValid() || stack.Num() != 1 || stack[0] != UnderlyingBuildHUD.Get() ||
                player->IsPauseMenuOpen() || UFGBlueprintFunctionLibrary::HasActivePopup(player)) Fmp::Runtime::Close();
        }
    }
    bool HandleKeyDownEvent(FSlateApplication& app, const FKeyEvent& event) override {
        const FKey key = event.GetKey();
        // Keep repeats paired with the original press across Ctrl release, focus
        // changes and closing the panel. A fresh press also recovers a lost key-up.
        if (event.IsRepeat()) return Consumed.Contains(key);
        Consumed.Remove(key);
        if (key.IsGamepadKey() || key.IsMouseButton()) return false;

        const auto chord = KeyboardChord(event);
        if (auto* widget = OpenWidget.Get()) {
            if (!TopPanel(app, widget)) return false;
            if (Panel.IsCapturingKey()) {
                if (key == EKeys::Escape) Panel.Key(Fmp::PanelKey::Back);
                else Panel.CaptureKey(chord);
                return Consume(key);
            }
            if (key == EKeys::LeftControl || key == EKeys::RightControl) return Consume(key);
            const bool nativeText = !Panel.Searching() && EditingNativeText(app);
            if (chord == Panel.OpenShortcut() && !Panel.IsEditing() && !Panel.Searching() &&
                !Panel.HasOpenChoice() && !nativeText) {
                Fmp::Runtime::Close();
            } else {
                if (!event.IsControlDown() || event.IsAltDown() || event.IsShiftDown() || event.IsCommandDown()) return false;
                if (Panel.IsEditing() && (key == EKeys::A || key == EKeys::V)) {
                    Panel.EditInput(key == EKeys::A ? Fmp::TextKey::SelectAll : Fmp::TextKey::Paste);
                    return Consume(key);
                }
                if (key != EKeys::F && key != EKeys::P && key != EKeys::Home) return false;
                // A native editor may use Ctrl+Home for caret navigation.
                if (key == EKeys::Home && (nativeText || Panel.IsEditing())) return false;
                if (!nativeText) {
                    if (key == EKeys::F && Panel.Searching()) widget->FocusSearch();
                    else Panel.Key(key == EKeys::F ? Fmp::PanelKey::Search :
                                   key == EKeys::P ? Fmp::PanelKey::Pin : Fmp::PanelKey::Home);
                }
                return Consume(key);
            }
        } else {
            if (chord != Panel.OpenShortcut() || app.AnyMenusVisible() || !ViewportOwnsInput() ||
                OpenPage(nullptr, nullptr) != FMP_OK) return false;
            Panel.OnShortcutOpen();
        }
        PlaySound(Fmp::Sound::Move);
        return Consume(key);
    }

    bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& event) override {
        // Never consume release of a modifier that was already down before opening.
        return Consumed.Remove(event.GetKey()) != 0;
    }
};

class FFactoryModPanelModule final : public IModuleInterface {
    TSharedPtr<FPanelShortcut> Shortcut;
public:
    void StartupModule() override {
        if (IsRunningCommandlet() || !FSlateApplication::IsInitialized()) return;
        const auto plugin = IPluginManager::Get().FindPlugin(TEXT("FactoryModPanel"));
        if (!plugin) return;
        if (FParse::Value(FCommandLine::Get(), TEXT("FactoryModPanelLog="), DiagnosticPath)) {
            FFileHelper::SaveStringToFile(FString(), *DiagnosticPath);
        }
        FString config;
        if (!FParse::Value(FCommandLine::Get(), TEXT("FactoryModPanelConfig="), config))
            config = FPaths::Combine(FPaths::GeneratedConfigDir(), TEXT("FactoryModPanel.ini"));
        const FString locales = FPaths::ConvertRelativePathToFull(FPaths::Combine(plugin->GetBaseDir(), TEXT("Localization")));
        Panel.Configure(*FPaths::ConvertRelativePathToFull(config),
                        *FInternationalization::Get().GetCurrentLanguage()->GetName(), *locales, PlaySound);
        Panel.SetNativeReader(ReadNativeSettings);
        Shortcut = MakeShared<FPanelShortcut>();
        FInputPreprocessorRegistrationKey order;
        order.Type = EInputPreProcessorType::PreGame;
        order.Priority = 0;
        FSlateApplication::Get().RegisterInputPreProcessor(Shortcut, order);
        Ready = true;
        Note(TEXT("FactoryModPanel ready. API versions 1 through 4."));
    }
    void ShutdownModule() override {
        Ready = false;
        if (Shortcut && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Shortcut);
        Shortcut.Reset();
        Fmp::Runtime::Close();
        Panel.Clear();
    }
};
}

namespace Fmp::Runtime {
Panel& Model() { return ::Panel; }
void Close() {
    if (auto* widget = OpenWidget.Get()) {
        if (BuildPanel.Get() == widget) {
            widget->RemoveFromParent();
            if (OpenWidget.Get() == widget) OnDestructed(widget);
            return;
        }
        auto* pc = Cast<AFGPlayerController>(widget->GetOwningPlayer());
        if (auto* ui = pc ? pc->GetGameUI() : nullptr) ui->PopWidget(widget);
    }
}
void OnConstructed(UFactoryPanelWidget* widget) {
    OpenWidget = widget;
    Model().OnOpen();
    Note(TEXT("FactoryModPanel opened."));
}
void OnDestructed(UFactoryPanelWidget* widget) {
    if (OpenWidget.Get() == widget) {
        OpenWidget.Reset();
        FinishBuildPanel(widget);
        Model().OnClose();
        Note(TEXT("FactoryModPanel closed."));
    }
}
}

extern "C" FACTORYMODPANEL_API const FmpApi* FactoryModPanel_GetApi(uint32_t version) {
    if (Available() != FMP_OK) return nullptr;
    switch (version) {
        case FMP_API_V1: return &ApiV1;
        case FMP_API_V2: return &ApiV2;
        case FMP_API_V3: return &ApiV3;
        case FMP_API_V4: return &ApiV4;
        default: return nullptr;
    }
}

IMPLEMENT_MODULE(FFactoryModPanelModule, FactoryModPanel)
