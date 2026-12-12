#pragma once

#include "Panel.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SEditableText;

// Slate owns painting, focus, mouse capture and delivery to the embedded SML editor.
class SFactoryPanel final : public SCompoundWidget {
public:
    SLATE_BEGIN_ARGS(SFactoryPanel) {}
        SLATE_ARGUMENT(FSlateFontInfo, Font)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void SetEditor(TSharedRef<SWidget> Content);
    void SyncSearch();
    void FocusSearch();
    bool SupportsKeyboardFocus() const override { return true; }
    int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&,
                  int32, const FWidgetStyle&, bool) const override;
    FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    FReply OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&) override;
    FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override;
    FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) override;
    void OnMouseCaptureLost(const FCaptureLostEvent&) override;
    FReply OnKeyDown(const FGeometry&, const FKeyEvent&) override;
    FReply OnKeyChar(const FGeometry&, const FCharacterEvent&) override;

private:
    FSlateFontInfo PanelFont;
    TSharedPtr<SBox> EditorBox, SearchBox;
    TSharedPtr<SEditableText> SearchField;
    bool SearchShown = false;
    float WheelRemainder = 0;
};
