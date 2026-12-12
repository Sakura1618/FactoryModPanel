#include "SFactoryPanel.h"
#include "PanelRuntime.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SConstraintCanvas.h"

namespace {
Fmp::Point Position(const FGeometry& geometry, FVector2D absolute) {
    FVector2D local = geometry.AbsoluteToLocal(absolute);
    return {static_cast<float>(local.X), static_cast<float>(local.Y)};
}
FLinearColor Ink(uint32 rgb, float alpha = 1) {
    FLinearColor color(FColor((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255));
    color.A = alpha;
    return color;
}
struct Painter {
    const FGeometry& geometry;
    FSlateWindowElementList& elements;
    int32 layer;
    const FSlateBrush* brush;
    const FSlateFontInfo baseFont;
    const FSlateFontMeasure& metrics;
    float pointsPerUnit;

    FSlateFontInfo Font(float size) const {
        FSlateFontInfo font = baseFont;
        font.Size = FMath::Max(1.0f, size * pointsPerUnit);
        return font;
    }
    static void Rect(void* state, Fmp::Rect r, uint32 rgb, float alpha) {
        auto& p = *static_cast<Painter*>(state);
        const auto box = p.geometry.ToPaintGeometry(FVector2f(r.w, r.h), FSlateLayoutTransform(FVector2f(r.x, r.y)));
        FSlateDrawElement::MakeBox(p.elements, p.layer, box, p.brush, ESlateDrawEffect::None, Ink(rgb, alpha));
    }
    static void Line(void* state, Fmp::Point a, Fmp::Point b, uint32 rgb, float width) {
        auto& p = *static_cast<Painter*>(state);
        TArray<FVector2f> points{{a.x, a.y}, {b.x, b.y}};
        FSlateDrawElement::MakeLines(p.elements, p.layer, p.geometry.ToPaintGeometry(), MoveTemp(points),
                                    ESlateDrawEffect::None, Ink(rgb), true, width);
    }
    static FString TextValue(std::wstring_view text) {
        return FString(static_cast<int32>(text.size()), text.data());
    }
    static void Text(void* state, Fmp::Point at, std::wstring_view text, float size, uint32 rgb) {
        auto& p = *static_cast<Painter*>(state);
        auto box = p.geometry.ToPaintGeometry(FSlateLayoutTransform(FVector2f(at.x, at.y)));
        FSlateDrawElement::MakeText(p.elements, p.layer, box, TextValue(text), p.Font(size), ESlateDrawEffect::None, Ink(rgb));
    }
    static Fmp::Point Measure(void* state, std::wstring_view text, float size) {
        auto& p = *static_cast<Painter*>(state);
        const auto measured = p.metrics.Measure(TextValue(text), p.Font(size));
        return {static_cast<float>(measured.X), static_cast<float>(measured.Y)};
    }
};
}

void SFactoryPanel::Construct(const FArguments& args) {
    PanelFont = args._Font;
    SetCanTick(false);
    ForceVolatile(true);
    ChildSlot [
        SNew(SConstraintCanvas).Visibility(EVisibility::SelfHitTestInvisible)
        + SConstraintCanvas::Slot()
          .Anchors(FAnchors(0, 0)).Alignment(FVector2D::ZeroVector)
          .Offset_Lambda([] {
              const auto r = Fmp::Runtime::Model().EditorBounds();
              return FMargin(r.x, r.y, r.w, r.h);
          })
          [ SAssignNew(EditorBox, SBox).Visibility(EVisibility::Collapsed) ]
        + SConstraintCanvas::Slot()
          .Anchors(FAnchors(0, 0)).Alignment(FVector2D::ZeroVector)
          .Offset_Lambda([] {
              const auto r = Fmp::Runtime::Model().SearchBounds();
              return FMargin(r.x, r.y, r.w, r.h);
          })
          [
              SAssignNew(SearchBox, SBox).Visibility(EVisibility::Collapsed).VAlign(VAlign_Center)
              [
                  SAssignNew(SearchField, SEditableText)
                  .Font_Lambda([baseFont = PanelFont] {
                      auto font = baseFont;
                      font.Size = FMath::Max(1.f, Fmp::Runtime::Model().SearchBounds().h * .36f);
                      return font;
                  })
                  .ColorAndOpacity(FLinearColor::White)
                  .HintText_Lambda([] { return FText::FromString(Fmp::Runtime::Model().SearchHint()); })
                  .OnTextChanged_Lambda([](const FText& text) { Fmp::Runtime::Model().SetQuery(*text.ToString()); })
                  .OnKeyDownHandler_Lambda([](const FGeometry&, const FKeyEvent& event) {
                      auto& panel = Fmp::Runtime::Model();
                      const auto key = event.GetKey();
                      using Fmp::PanelKey;
                      if (key == EKeys::Up || key == EKeys::Down)
                          panel.Key(key == EKeys::Up ? PanelKey::Up : PanelKey::Down);
                      else if (key == EKeys::Escape || key == EKeys::Enter) {
                          if (!event.IsRepeat()) panel.Key(key == EKeys::Escape ? PanelKey::Back : PanelKey::Activate);
                      } else return FReply::Unhandled();
                      return FReply::Handled();
                  })
              ]
          ]
    ];
    // The default Slate selection tint can be blue even over a neutral field.
    auto textStyle = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>(TEXT("NormalText"));
    textStyle.HighlightShape = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    textStyle.SetSelectedBackgroundColor(Ink(0x994e13)).SetHighlightColor(Ink(0xe59344));
    SearchField->SetTextBlockStyle(&textStyle);
}

void SFactoryPanel::FocusSearch() {
    if (!SearchShown) return; // SyncSearch will focus the field on its first visible tick.
    FSlateApplication::Get().SetKeyboardFocus(SearchField, EFocusCause::SetDirectly);
    SearchField->SelectAllText();
}

void SFactoryPanel::SyncSearch() {
    const auto& model = Fmp::Runtime::Model();
    if (SearchShown == model.Searching()) return;
    SearchShown = model.Searching();
    SearchBox->SetVisibility(SearchShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed);
    auto& app = FSlateApplication::Get();
    if (SearchShown) {
        SearchField->SetText(FText::FromString(model.Query().c_str()));
        app.SetKeyboardFocus(SearchField, EFocusCause::SetDirectly);
    } else if (SearchField->HasKeyboardFocus() || !app.GetKeyboardFocusedWidget()) {
        app.SetKeyboardFocus(AsShared(), EFocusCause::SetDirectly);
    }
}

void SFactoryPanel::SetEditor(TSharedRef<SWidget> content) {
    const bool empty = content == SNullWidget::NullWidget;
    EditorBox->SetContent(content);
    EditorBox->SetVisibility(empty ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible);
}

int32 SFactoryPanel::OnPaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& clip,
                            FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const {
    const auto& app = FSlateApplication::Get();
    const auto metrics = app.GetRenderer()->GetFontMeasureService();
    const auto reference = metrics->Measure(TEXT("Ag"), PanelFont);
    Painter painter{geometry, elements, layer, FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), PanelFont, *metrics,
                    20.0f / FMath::Max(1.0f, static_cast<float>(reference.Y))};
    const Fmp::Canvas canvas{&painter, Painter::Rect, Painter::Line, Painter::Text, Painter::Measure,
                            [](void* state) { ++static_cast<Painter*>(state)->layer; },
                            geometry.GetAccumulatedLayoutTransform().GetScale()};
    const auto size = geometry.GetLocalSize();
    Fmp::Runtime::Model().Draw(canvas, static_cast<float>(size.X), static_cast<float>(size.Y),
                                Position(geometry, app.GetCursorPos()));
    return SCompoundWidget::OnPaint(args, geometry, clip, elements, painter.layer + 1, style, enabled);
}

FReply SFactoryPanel::OnMouseButtonDown(const FGeometry& geometry, const FPointerEvent& event) {
    if (event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Handled();
    if (!Fmp::Runtime::Model().Pointer(Position(geometry, event.GetScreenSpacePosition()))) {
        Fmp::Runtime::Close();
        return FReply::Handled();
    }
    if (SearchShown && Fmp::Runtime::Model().Searching())
        return FReply::Handled().SetUserFocus(SearchField.ToSharedRef(), EFocusCause::Mouse);
    return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse).CaptureMouse(AsShared());
}
FReply SFactoryPanel::OnMouseButtonDoubleClick(const FGeometry& geometry, const FPointerEvent& event) {
    return OnMouseButtonDown(geometry, event);
}
FReply SFactoryPanel::OnMouseButtonUp(const FGeometry& geometry, const FPointerEvent& event) {
    if (event.GetEffectingButton() == EKeys::LeftMouseButton) {
        Fmp::Runtime::Model().Pointer(Position(geometry, event.GetScreenSpacePosition()), false);
        return FReply::Handled().ReleaseMouseCapture();
    }
    return FReply::Handled();
}
FReply SFactoryPanel::OnMouseWheel(const FGeometry& geometry, const FPointerEvent& event) {
    WheelRemainder -= event.GetWheelDelta();
    const auto steps = FMath::TruncToInt(WheelRemainder);
    if (steps) {
        Fmp::Runtime::Model().Wheel(Position(geometry, event.GetScreenSpacePosition()), steps);
        WheelRemainder -= steps;
    }
    return FReply::Handled();
}
void SFactoryPanel::OnMouseCaptureLost(const FCaptureLostEvent& event) {
    Fmp::Runtime::Model().CancelDrag();
    SCompoundWidget::OnMouseCaptureLost(event);
}

FReply SFactoryPanel::OnKeyDown(const FGeometry&, const FKeyEvent& event) {
    auto& panel = Fmp::Runtime::Model();
    const FKey key = event.GetKey();
    if (EditorBox->HasFocusedDescendants() && key != EKeys::Escape) return FReply::Unhandled();
    using Fmp::PanelKey;
    using Fmp::TextKey;
    if (key == EKeys::Escape || key == EKeys::Enter) {
        if (!event.IsRepeat() && !panel.Key(key == EKeys::Escape ? PanelKey::Back : PanelKey::Activate))
            Fmp::Runtime::Close();
    } else if (panel.IsEditing()) {
        if (key == EKeys::BackSpace) panel.EditInput(TextKey::EraseBefore);
        else if (key == EKeys::Delete) panel.EditInput(TextKey::EraseAfter);
        else if (key == EKeys::Home) panel.EditInput(TextKey::Home);
        else if (key == EKeys::End) panel.EditInput(TextKey::End);
        else if (key == EKeys::Left) panel.EditInput(TextKey::Left);
        else if (key == EKeys::Right) panel.EditInput(TextKey::Right);
    } else if (key == EKeys::Tab) {
        panel.Key(event.IsShiftDown() ? PanelKey::Previous : PanelKey::Next);
        if (panel.FocusOnEditor()) return FReply::Handled().SetNavigation(EUINavigation::Next, ENavigationGenesis::Keyboard);
    }
    else if (key == EKeys::Left) panel.Key(PanelKey::Left);
    else if (key == EKeys::Right) panel.Key(PanelKey::Right);
    else if (key == EKeys::Up) panel.Key(PanelKey::Up);
    else if (key == EKeys::Down) panel.Key(PanelKey::Down);
    return FReply::Handled();
}
FReply SFactoryPanel::OnKeyChar(const FGeometry&, const FCharacterEvent& event) {
    if (!event.IsControlDown() && !event.IsAltDown()) Fmp::Runtime::Model().Character(event.GetCharacter());
    return FReply::Handled();
}
