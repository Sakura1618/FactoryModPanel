#pragma once

#include "UI/FGInteractWidget.h"
#include "FactoryPanelWidget.generated.h"

class SFactoryPanel;
class SScrollBox;
class UFont;

UCLASS()
class UFactoryPanelWidget final : public UFGInteractWidget {
    GENERATED_BODY()

public:
    explicit UFactoryPanelWidget(const FObjectInitializer& Initializer);
    void FocusSearch();
    void FocusContent();
    void ReleaseSlateResources(bool ReleaseChildren) override;
    void OnEscapePressed_Implementation() override;

protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
    void SetEditor(const FString& Mod);
    TSharedPtr<SFactoryPanel> Surface;
    TSharedPtr<SScrollBox> Scroll;
    UPROPERTY(Transient)
    TObjectPtr<UFont> PanelFont;
    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> Editor;
    FString ShownMod;
    FString LastTarget;
    FVector2D LastEditorSize{-1, -1};
    TMap<FString, float> ScrollOffsets;
};
