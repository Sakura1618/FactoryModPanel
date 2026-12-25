#include "FactoryPanelWidget.h"
#include "PanelRuntime.h"
#include "SFactoryPanel.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/NamedSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Configuration/ConfigManager.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"

namespace {
// Only jump to unambiguous visible SML captions. Custom editors keep their own layout.
bool LocateSetting(UWidgetTree* tree, const TSharedPtr<SScrollBox>& scroll, const FString& title) {
    auto normalize = [](FString value) {
        value.TrimStartAndEndInline();
        value.RemoveFromEnd(TEXT(":"));
        value.RemoveFromEnd(TEXT("："));
        return value.TrimEnd();
    };
    const auto target = normalize(title);
    UTextBlock* found = nullptr;
    bool duplicate = false;
    tree->ForEachWidgetAndDescendants([&](UWidget* widget) {
        auto* label = Cast<UTextBlock>(widget);
        if (!label || label->GetFName() != TEXT("NameText") || !label->IsVisible() ||
            normalize(label->GetText().ToString()) != target) return;
        if (found && found != label) duplicate = true;
        found = label;
    });
    if (!found || duplicate || !found->GetCachedWidget() || !scroll) return false;
    found->SetColorAndOpacity(FSlateColor(FLinearColor(FColor(255, 182, 93))));
    scroll->ScrollDescendantIntoView(found->GetCachedWidget(), false, EDescendantScrollDestination::Center);
    return true;
}

// Scope the adjustment to the standard SML row blueprint in this editor instance.
void FitNativeCheckbox(UWidget* widget) {
    auto* value = Cast<USizeBox>(widget);
    if (!value || value->GetFName() != TEXT("PropertySizeBox")) return;
    auto* row = value->GetTypedOuter<UUserWidget>();
    if (!row || !row->WidgetTree || row->GetClass()->GetPathName() !=
        TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/Widgets/Container/Widget_CP_Container.Widget_CP_Container_C")) return;
    auto* editor = value->GetContent();
    if (auto* slot = Cast<UNamedSlot>(editor)) editor = slot->GetContent();
    if (!editor || editor->GetClass()->GetPathName() !=
        TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/Widgets/ValueWidgets/Widget_CP_Bool.Widget_CP_Bool_C")) return;
    auto* valueSlot = Cast<UHorizontalBoxSlot>(value->Slot);
    if (!valueSlot || valueSlot->GetSize().SizeRule == ESlateSizeRule::Automatic) return;
    auto* columns = Cast<UHorizontalBox>(value->GetParent());
    const int valueIndex = columns ? columns->GetChildIndex(value) : INDEX_NONE;
    if (valueIndex < 2) return;
    auto* labelBox = Cast<USizeBox>(columns->GetChildAt(valueIndex - 2));
    auto* spacer = Cast<USpacer>(columns->GetChildAt(valueIndex - 1));
    auto* boolean = Cast<UUserWidget>(editor);
    auto* root = boolean && boolean->WidgetTree ? Cast<UHorizontalBox>(boolean->WidgetTree->RootWidget) : nullptr;
    auto* inner = root && root->GetChildrenCount() == 1 ? Cast<USizeBox>(root->GetChildAt(0)) : nullptr;
    auto* innerSlot = inner && inner->GetContent() ? Cast<USizeBoxSlot>(inner->GetContent()->Slot) : nullptr;
    auto* contentSlot = Cast<USizeBoxSlot>(value->GetContent()->Slot);
    const float side = static_cast<float>(editor->GetDesiredSize().Y);
    if (!labelBox || !spacer || !innerSlot || !contentSlot || side <= 0) return;
    constexpr float captionGap = 8;
    const auto padding = contentSlot->GetPadding();
    const float checkWidth = side + padding.Left + padding.Right;
    const float wrapWidth = labelBox->GetMaxDesiredWidth() + value->GetMinDesiredWidth() - checkWidth - captionGap;
    if (auto* caption = Cast<UTextBlock>(row->WidgetTree->FindWidget(TEXT("NameText"))); caption && wrapWidth > 0) {
        // Let the text wrap within the space reclaimed from the value column before Slate places the checkbox.
        caption->SetWrapTextAt(wrapWidth);
        caption->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
        labelBox->ClearMaxDesiredWidth();
    }
    labelBox->ClearWidthOverride();
    labelBox->ClearMinDesiredWidth();
    spacer->SetVisibility(ESlateVisibility::Collapsed);
    inner->ClearMinDesiredWidth();
    const auto inset = innerSlot->GetPadding();
    innerSlot->SetPadding(FMargin(0, inset.Top, 0, inset.Bottom));
    value->ClearMinDesiredWidth();
    // The SML boolean editor centers its square checkbox inside the width it receives.
    value->SetWidthOverride(checkWidth);
    valueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
    valueSlot->SetHorizontalAlignment(HAlign_Left);
    valueSlot->SetPadding(FMargin(captionGap, 0, 0, 0));
}
}

UFactoryPanelWidget::UFactoryPanelWidget(const FObjectInitializer& initializer) : Super(initializer) {
    SetIsFocusable(true);
    mUseKeyboard = mUseMouse = true;
    mDisablePlayerActions = mDisableBuildGunActions = true;
    mInputToPassThrough.Reset();
    mListenForShortcutPressed = false;
    mHideCursorDuringCapture = false;
    mDesiredHorizontalAlignment = HAlign_Fill;
    mDesiredVerticalAlignment = VAlign_Fill;
    mDesiredAlignmentSize.SizeRule = ESlateSizeRule::Fill;
    mRestoreFocusWhenLost = false; // The embedded configuration editor owns its text fields and dropdowns.
    mSupportsCaching = false;
}

void UFactoryPanelWidget::FocusContent() {
    if (Surface) FSlateApplication::Get().SetKeyboardFocus(Surface, EFocusCause::SetDirectly);
}

TSharedRef<SWidget> UFactoryPanelWidget::RebuildWidget() {
    PanelFont = LoadObject<UFont>(nullptr, TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText"));
    const auto font = PanelFont ? FSlateFontInfo(PanelFont.Get(), 16, TEXT("Regular"))
                                : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 16);
    SAssignNew(Surface, SFactoryPanel).Font(font);
    return Surface.ToSharedRef();
}

void UFactoryPanelWidget::FocusSearch() {
    if (Surface) Surface->FocusSearch();
}

void UFactoryPanelWidget::NativeConstruct() {
    Super::NativeConstruct();
    Fmp::Runtime::OnConstructed(this);
    FocusContent();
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
    auto& model = Fmp::Runtime::Model();
    if (Surface) Surface->SyncSearch();
    const auto mod = model.StandardMod();
    // Page IDs are validated ASCII and the backing std::string is null-terminated.
    if (mod.empty()) {
        if (!ShownMod.IsEmpty()) SetEditor(FString());
    } else if (ShownMod != mod.data()) {
        SetEditor(UTF8_TO_TCHAR(mod.data()));
    }
    if (Editor && Editor->WidgetTree) {
        const auto size = Editor->GetDesiredSize();
        if (!size.Equals(LastEditorSize, 0.5)) {
            LastEditorSize = size;
            Editor->WidgetTree->ForEachWidgetAndDescendants(FitNativeCheckbox);
        }
        const auto target = model.NativeTarget();
        if (!target.empty() && LastTarget != target.data() && size.Y > 0) {
            LastTarget = target.data();
            model.NativeLocated(LocateSetting(Editor->WidgetTree, Scroll, LastTarget));
        }
    }
}

void UFactoryPanelWidget::SetEditor(const FString& mod) {
    if (Scroll && !ShownMod.IsEmpty()) ScrollOffsets.Add(ShownMod, Scroll->GetScrollOffset());
    if (Surface) Surface->SetEditor(SNullWidget::NullWidget);
    Scroll.Reset();
    Editor = nullptr;
    ShownMod = mod;
    LastTarget.Empty();
    LastEditorSize = FVector2D(-1, -1);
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
        .ScrollBarPadding(FMargin(2, 0, 0, 0))
        .ScrollBarThickness(FVector2D(6, 6))
        .AllowOverscroll(EAllowOverscroll::No)
        .ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)
        + SScrollBox::Slot().HAlign(HAlign_Fill)
        [
            SNew(SScaleBox)
            .Stretch(EStretch::ScaleToFitX).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Fill).VAlign(VAlign_Top)
            [ Editor->TakeWidget() ]
        ];
    Scroll->SetScrollOffset(ScrollOffsets.FindRef(mod));
    Surface->SetEditor(Scroll.ToSharedRef());
}
