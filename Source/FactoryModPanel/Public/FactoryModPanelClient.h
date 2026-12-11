#pragma once

#include "FactoryModPanel.h"


namespace FmpClient {

inline const FmpApi* Find() {
    const FmpApi* api = FactoryModPanel_GetApi(FMP_API_V4);
    if (!api) api = FactoryModPanel_GetApi(FMP_API_V3);
    if (!api) api = FactoryModPanel_GetApi(FMP_API_V2);
    return api && api->size >= FMP_API_V3_SIZE ? api : nullptr;
}

inline bool Chinese(const wchar_t* language) {
    return language && language[0] == L'z' && language[1] == L'h';
}

// Descriptors borrow their arguments until Add or Pair returns.
namespace Controls {
inline FmpRow Row(FmpRowType kind, const char* id, const wchar_t* label, const wchar_t* detail = nullptr) {
    FmpRow row{};
    row.size = sizeof(row);
    row.type = kind;
    row.id = id;
    row.label = label;
    row.description = detail;
    return row;
}

inline FmpRow Text(const wchar_t* label, const wchar_t* detail = nullptr) {
    return Row(FMP_TEXT, nullptr, label, detail);
}

inline FmpRow Button(const char* id, const wchar_t* label, const wchar_t* button, const wchar_t* detail = nullptr,
                     bool disabled = false) {
    auto row = Row(FMP_BUTTON, id, label, detail);
    row.button_text = button;
    row.disabled = disabled;
    return row;
}

inline FmpRow Toggle(const char* id, const wchar_t* label, bool enabled, const wchar_t* detail = nullptr) {
    auto row = Row(FMP_TOGGLE, id, label, detail);
    row.value = enabled;
    return row;
}

inline FmpRow Keybind(const char* id, const wchar_t* label, uint32_t chord, const wchar_t* detail = nullptr) {
    auto row = Row(FMP_KEYBIND, id, label, detail);
    row.value = chord;
    return row;
}

inline FmpRow Slider(const char* id, const wchar_t* label, double value, double min, double max, double step,
                     const wchar_t* unit = nullptr, const wchar_t* detail = nullptr) {
    auto row = Row(FMP_SLIDER, id, label, detail);
    row.value = value;
    row.minimum = min;
    row.maximum = max;
    row.step = step;
    row.unit = unit;
    return row;
}

inline FmpRow Stepper(const char* id, const wchar_t* label, double value, double min, double max, double step,
                      const wchar_t* unit = nullptr, const wchar_t* detail = nullptr) {
    auto row = Slider(id, label, value, min, max, step, unit, detail);
    row.type = FMP_STEPPER;
    return row;
}

inline FmpRow Choice(const char* id, const wchar_t* label, const wchar_t* const* options, uint32_t count,
                     int index, const wchar_t* detail = nullptr) {
    auto row = Row(FMP_CHOICE, id, label, detail);
    row.choices = options;
    row.choice_count = count;
    row.value = index;
    return row;
}

inline FmpRow Segmented(const char* id, const wchar_t* label, const wchar_t* const* options, uint32_t count,
                        int index, const wchar_t* detail = nullptr) {
    auto row = Choice(id, label, options, count, index, detail);
    row.type = FMP_SEGMENTED;
    return row;
}

inline FmpRow Input(const char* id, const wchar_t* label, const wchar_t* value, uint32_t limit,
                    const wchar_t* detail = nullptr, uint32_t flags = 0) {
    auto row = Row(FMP_INPUT, id, label, detail);
    row.text = value;
    row.text_limit = limit;
    row.input_flags = flags;
    return row;
}

inline FmpRow Progress(const wchar_t* label, double value, const wchar_t* text, const wchar_t* detail = nullptr) {
    auto row = Row(FMP_PROGRESS, nullptr, label, detail);
    row.value = value;
    row.text = text;
    return row;
}
}

class Form {
public:
    explicit Form(const FmpWriter* writer) : writer_(writer), chinese_(Chinese(writer->language)) {}

    const wchar_t* L(const wchar_t* en, const wchar_t* zh) const { return chinese_ ? zh : en; }

    FmpResult Add(const FmpRow& row) const { return writer_->add(writer_->context, &row); }
    FmpResult Pair(const FmpRow& left, const FmpRow& right) const {
        if (writer_->size < offsetof(FmpWriter, add_pair) + sizeof(writer_->add_pair) || !writer_->add_pair) {
            return FMP_NOT_AVAILABLE;
        }
        return writer_->add_pair(writer_->context, &left, &right);
    }

    void Section(const wchar_t* title) const { Add(Controls::Row(FMP_SECTION, nullptr, title)); }
    void Text(const wchar_t* label, const wchar_t* detail = nullptr) const { Add(Controls::Text(label, detail)); }

    void Button(const char* id, const wchar_t* label, const wchar_t* button, const wchar_t* detail = nullptr,
                bool disabled = false) const {
        Add(Controls::Button(id, label, button, detail, disabled));
    }

    // Older panels decline this row type. Callers can then add individual buttons.
    bool ButtonRow(const wchar_t* label, const FmpButton* buttons, uint32_t count, const wchar_t* detail = nullptr) const {
        auto row = Controls::Row(FMP_BUTTON_ROW, nullptr, label, detail);
        row.buttons = buttons;
        row.button_count = count;
        return Add(row) == FMP_OK;
    }

    void Toggle(const char* id, const wchar_t* label, bool enabled, const wchar_t* detail = nullptr) const {
        Add(Controls::Toggle(id, label, enabled, detail));
    }

    FmpResult Keybind(const char* id, const wchar_t* label, uint32_t chord, const wchar_t* detail = nullptr) const {
        return Add(Controls::Keybind(id, label, chord, detail));
    }

    void Choice(const char* id, const wchar_t* label, const wchar_t* const* choices, uint32_t count,
                int index, const wchar_t* detail = nullptr) const {
        Add(Controls::Choice(id, label, choices, count, index, detail));
    }

    void Input(const char* id, const wchar_t* label, const wchar_t* value, uint32_t limit,
               const wchar_t* detail = nullptr, uint32_t flags = 0) const {
        Add(Controls::Input(id, label, value, limit, detail, flags));
    }

    void Progress(const wchar_t* label, double value, const wchar_t* text, const wchar_t* detail = nullptr) const {
        Add(Controls::Progress(label, value, text, detail));
    }

    FmpResult Slider(const char* id, const wchar_t* label, double value, double min, double max, double step,
                     const wchar_t* unit = nullptr, const wchar_t* detail = nullptr) const {
        return Add(Controls::Slider(id, label, value, min, max, step, unit, detail));
    }
    FmpResult Stepper(const char* id, const wchar_t* label, double value, double min, double max, double step,
                      const wchar_t* unit = nullptr, const wchar_t* detail = nullptr) const {
        return Add(Controls::Stepper(id, label, value, min, max, step, unit, detail));
    }
    FmpResult Segmented(const char* id, const wchar_t* label, const wchar_t* const* options, uint32_t count,
                        int index, const wchar_t* detail = nullptr) const {
        return Add(Controls::Segmented(id, label, options, count, index, detail));
    }

private:
    const FmpWriter* writer_;
    bool chinese_;
};
}
