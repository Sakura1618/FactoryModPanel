#include "PanelRuntime.h"
#include "FactoryPanelWidget.h"
#include "AkAudioEvent.h"
#include "Configuration/ConfigManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "FGBlueprintFunctionLibrary.h"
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

bool CanOpen(AFGPlayerController* player) {
    if (!player || !player->GetPawn() || player->ShouldShowMouseCursor() ||
        player->IsPauseMenuOpen() || player->IsPlayingIntroSequence() ||
        UFGBlueprintFunctionLibrary::HasActivePopup(player) || Panel.IsBlocked()) return false;
    const auto* photo = UFGPhotoModeComponent::GetUFGPhotoModeComponent(player);
    if (photo && photo->GetIsPhotoModeOn()) return false;
    const auto* hud = Cast<AFGHUD>(player->GetHUD());
    auto* ui = hud ? hud->GetGameUI() : nullptr;
    return ui && !hud->GetPartialPumpiMode() && !ui->HasActiveInteractWidget();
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
    if (!CanOpen(player)) return FMP_NOT_AVAILABLE;
    Panel.SetLanguage(*FInternationalization::Get().GetCurrentLanguage()->GetName());
    UpdatePages(player->GetGameInstance());
    const auto selected = Panel.Select(mod, id);
    if (selected != FMP_OK) return selected;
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

const FmpApi ApiV1{FMP_API_V1_SIZE, FMP_API_V1, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, nullptr};
const FmpApi ApiV2{sizeof(FmpApi), FMP_API_V2, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, SetBlocked};
const FmpApi ApiV3{sizeof(FmpApi), FMP_API_V3, Register, Unregister, Refresh, OpenPage, ClosePanel, IsOpen, Language, SetBlocked};

// Only the panel shortcut is global. All other input is routed by Slate to the focused widget.
class FPanelShortcut final : public IInputProcessor {
    FKey HeldKey;
public:
    void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
    bool HandleKeyDownEvent(FSlateApplication& app, const FKeyEvent& event) override {
        static const FKey Keys[] = {EKeys::Tilde, EKeys::F6, EKeys::F7, EKeys::F9, EKeys::F10};
        const auto shortcut = Panel.OpenShortcut();
        if (event.GetKey() != Keys[static_cast<int>(shortcut)] ||
            (shortcut == Fmp::Shortcut::AltGrave && !event.IsAltDown())) return false;
        if (event.IsRepeat()) return HeldKey == event.GetKey();
        if (app.AnyMenusVisible()) return false;
        if (OpenWidget.IsValid()) {
            if (UFGBlueprintFunctionLibrary::HasActivePopup(OpenWidget->GetOwningPlayer())) return false;
            Fmp::Runtime::Close();
        } else {
            auto* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            if (!viewport || !viewport->Viewport || (!viewport->Viewport->HasFocus() && !viewport->Viewport->HasMouseCapture()) ||
                OpenPage(nullptr, nullptr) != FMP_OK) return false;
        }
        HeldKey = event.GetKey();
        PlaySound(Fmp::Sound::Move);
        return true;
    }
    bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& event) override {
        if (HeldKey != event.GetKey()) return false;
        HeldKey = FKey();
        return true;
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
        Shortcut = MakeShared<FPanelShortcut>();
        FSlateApplication::Get().RegisterInputPreProcessor(Shortcut);
        Ready = true;
        Note(TEXT("FactoryModPanel ready. API versions 1, 2 and 3."));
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
        default: return nullptr;
    }
}

IMPLEMENT_MODULE(FFactoryModPanelModule, FactoryModPanel)
