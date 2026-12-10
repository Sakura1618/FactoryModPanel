#pragma once

#include "FactoryModPanel.h"
#include <cstring>

// Include the appropriate Windows API wrapper for your project before this header.
namespace FmpClient {

inline const FmpApi* Find() {
    const auto dll = GetModuleHandleW(FMP_WINDOWS_MODULE);
    if (!dll) return nullptr;
    const auto address = GetProcAddress(dll, FMP_GET_API_SYMBOL);
    if (!address) return nullptr;
    static_assert(sizeof(address) == sizeof(FmpGetApiFn));
    FmpGetApiFn getApi{};
    std::memcpy(&getApi, &address, sizeof(getApi));
    const FmpApi* api = getApi(FMP_API_V2);
    return api && api->size >= sizeof(FmpApi) ? api : nullptr;
}

inline bool Chinese(const wchar_t* language) {
    return language && language[0] == L'z' && language[1] == L'h';
}

class Form {
public:
    explicit Form(const FmpWriter* writer) : writer_(writer), chinese_(Chinese(writer->language)) {}

    const wchar_t* L(const wchar_t* en, const wchar_t* zh) const { return chinese_ ? zh : en; }

    void Section(const wchar_t* title) const { Add(Row(FMP_SECTION, nullptr, title, nullptr)); }
    void Text(const wchar_t* label, const wchar_t* detail = nullptr) const { Add(Row(FMP_TEXT, nullptr, label, detail)); }

    void Button(const char* id, const wchar_t* label, const wchar_t* button, const wchar_t* detail = nullptr,
                bool disabled = false) const {
        auto row = Row(FMP_BUTTON, id, label, detail);
        row.button_text = button;
        row.disabled = disabled;
        Add(row);
    }

    // Older panels decline this row type. Callers can then add individual buttons.
    bool ButtonRow(const wchar_t* label, const FmpButton* buttons, uint32_t count, const wchar_t* detail = nullptr) const {
        auto row = Row(FMP_BUTTON_ROW, nullptr, label, detail);
        row.buttons = buttons;
        row.button_count = count;
        return writer_->add(writer_->context, &row) == FMP_OK;
    }

    void Toggle(const char* id, const wchar_t* label, bool enabled, const wchar_t* detail = nullptr) const {
        auto row = Row(FMP_TOGGLE, id, label, detail);
        row.value = enabled;
        Add(row);
    }

    void Choice(const char* id, const wchar_t* label, const wchar_t* const* choices, uint32_t count,
                int index, const wchar_t* detail = nullptr) const {
        auto row = Row(FMP_CHOICE, id, label, detail);
        row.choices = choices;
        row.choice_count = count;
        row.value = index;
        Add(row);
    }

    void Input(const char* id, const wchar_t* label, const wchar_t* value, uint32_t limit,
               const wchar_t* detail = nullptr, uint32_t flags = 0) const {
        auto row = Row(FMP_INPUT, id, label, detail);
        row.text = value;
        row.text_limit = limit;
        row.input_flags = flags;
        Add(row);
    }

    void Progress(const wchar_t* label, double value, const wchar_t* text, const wchar_t* detail = nullptr) const {
        auto row = Row(FMP_PROGRESS, nullptr, label, detail);
        row.value = value;
        row.text = text;
        Add(row);
    }

private:
    static FmpRow Row(FmpRowType kind, const char* id, const wchar_t* label, const wchar_t* detail) {
        FmpRow row{};
        row.size = sizeof(row);
        row.type = kind;
        row.id = id;
        row.label = label;
        row.description = detail;
        return row;
    }

    void Add(const FmpRow& row) const { writer_->add(writer_->context, &row); }
    const FmpWriter* writer_;
    bool chinese_;
};
}
