#include "FactoryPanelWidget.h"
#include "PanelRuntime.h"
#include "SFactoryPanel.h"
#include "Configuration/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SScrollBox.h"

UFactoryPanelWidget::UFactoryPanelWidget(const FObjectInitializer& initializer) : Super(initializer) {
    SetIsFocusable(true);
    mUseKeyboard = mUseMouse = true;
    mDisablePlayerActions = mDisableBuildGunActions = true;
    mHideCursorDuringCapture = false;
    mDesiredHorizontalAlignment = HAlign_Fill;
    mDesiredVerticalAlignment = VAlign_Fill;
    mDesiredAlignmentSize.SizeRule = ESlateSizeRule::Fill;
    mRestoreFocusWhenLost = false; // The embedded configuration editor owns its text fields and dropdowns.
    mSupportsCaching = false;
}

TSharedRef<SWidget> UFactoryPanelWidget::RebuildWidget() {
    SAssignNew(Surface, SFactoryPanel);
    return Surface.ToSharedRef();
}

void UFactoryPanelWidget::NativeConstruct() {
    Super::NativeConstruct();
    Fmp::Runtime::OnConstructed(this);
    if (Surface) FSlateApplication::Get().SetKeyboardFocus(Surface, EFocusCause::SetDirectly);
}
void UFactoryPanelWidget::NativeDestruct() {
    SetEditor(FString());
    Fmp::Runtime::OnDestructed(this);
    Super::NativeDestruct();
}
void UFactoryPanelWidget::ReleaseSlateResources(bool releaseChildren) {
    Super::ReleaseSlateResources(releaseChildren);
    Surface.Reset();
    Scroll.Reset();
    Editor = nullptr;
    ShownMod.Empty();
}
void UFactoryPanelWidget::OnEscapePressed_Implementation() {
    if (!Fmp::Runtime::Model().Key(Fmp::PanelKey::Back)) Fmp::Runtime::Close();
}

void UFactoryPanelWidget::NativeTick(const FGeometry& geometry, float deltaTime) {
    Super::NativeTick(geometry, deltaTime);
    const auto mod = Fmp::Runtime::Model().StandardMod();
    // Page IDs are validated ASCII and the backing std::string is null-terminated.
    if (mod.empty()) {
        if (!ShownMod.IsEmpty()) SetEditor(FString());
    } else if (ShownMod != mod.data()) {
        SetEditor(UTF8_TO_TCHAR(mod.data()));
    }
}

void UFactoryPanelWidget::SetEditor(const FString& mod) {
    if (Scroll && !ShownMod.IsEmpty()) ScrollOffsets.Add(ShownMod, Scroll->GetScrollOffset());
    if (Surface) Surface->SetEditor(SNullWidget::NullWidget);
    Scroll.Reset();
    Editor = nullptr;
    ShownMod = mod;
    auto& model = Fmp::Runtime::Model();
    model.SetEditorFailed(false);
    if (!Surface || mod.IsEmpty()) return;
    FConfigId id;
    id.ModReference = mod;
    auto* game = GetGameInstance();
    auto* configs = game ? game->GetSubsystem<UConfigManager>() : nullptr;
    Editor = configs ? configs->CreateConfigurationWidget(id, this) : nullptr;
    if (!Editor) {
        model.SetEditorFailed(true);
        return;
    }
    SAssignNew(Scroll, SScrollBox)
        + SScrollBox::Slot() [ Editor->TakeWidget() ];
    Scroll->SetScrollOffset(ScrollOffsets.FindRef(mod));
    Surface->SetEditor(Scroll.ToSharedRef());
}
