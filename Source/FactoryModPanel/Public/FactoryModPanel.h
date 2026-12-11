#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FMP_API_V1 1u
#define FMP_API_V2 2u
#define FMP_API_V3 3u
#define FMP_API_V4 4u
#define FMP_GET_API_SYMBOL "FactoryModPanel_GetApi"

// All strings are UTF-16 on Windows. IDs use ASCII letters, digits, '.', '_' or '-'.
typedef enum FmpRowType {
    FMP_SECTION = 0,
    FMP_TEXT = 1,
    FMP_TOGGLE = 2,
    FMP_BUTTON = 3,
    FMP_SLIDER = 4,
    FMP_CHOICE = 5,
    FMP_INPUT = 6,                  // API v2, inline single-line text input.
    FMP_PROGRESS = 7,               // API v2, read-only value in [0, 1].
    FMP_BUTTON_ROW = 8,             // Panel 0.1.7+, independent buttons on one line.
    FMP_STEPPER = 9,                // API v3, decrement/increment a stepped numeric value.
    FMP_SEGMENTED = 10,             // API v3, two to four directly selectable options.
    FMP_KEYBIND = 11                // API v4. Row and event value are a keyboard chord.
} FmpRowType;

// A Win32 keyboard virtual key in the low byte, combined with these flags.
typedef enum FmpKeyModifier {
    FMP_KEY_CTRL = 0x100, FMP_KEY_ALT = 0x200, FMP_KEY_SHIFT = 0x400, FMP_KEY_WIN = 0x800
} FmpKeyModifier;

typedef enum FmpInputFlags {
    FMP_INPUT_MASKED = 1            // Hide characters on screen and disallow copying.
} FmpInputFlags;

typedef enum FmpResult {
    FMP_OK = 0,
    FMP_INVALID_ARGUMENT = 1,
    FMP_ALREADY_REGISTERED = 2,
    FMP_NOT_FOUND = 3,
    FMP_NOT_AVAILABLE = 4,
    FMP_WRONG_THREAD = 5,
    FMP_BUSY = 6
} FmpResult;

typedef struct FmpButton {
    const char* id;                 // Uses the same page-wide ID space as other controls.
    const wchar_t* text;
    int32_t disabled;
} FmpButton;

typedef struct FmpRow {
    uint32_t size;
    uint32_t type;
    const char* id;                 // Required and unique within the page for interactive rows.
    const wchar_t* label;
    const wchar_t* description;    // Optional.
    const wchar_t* button_text;    // Optional for buttons.
    double value;                  // Toggle: 0/1. Choice/segmented: zero-based index. Slider/stepper: number.
    double minimum;                // Numeric range for sliders and steppers.
    double maximum;
    double step;                   // Positive; used by both pointer and keyboard.
    const wchar_t* const* choices; // Choice or segmented selector.
    uint32_t choice_count;
    int32_t disabled;
    const wchar_t* text;            // Input value, or progress value label. API v2.
    uint32_t text_limit;            // Input max characters, 0 uses 64. Maximum 256.
    uint32_t input_flags;           // FmpInputFlags.
    const FmpButton* buttons;       // Button row only. Copied by FmpWriter.add.
    uint32_t button_count;          // Button row only, 2 to 4 buttons.
    const wchar_t* unit;            // API v3, optional slider/stepper suffix, e.g. L"%" or L" s".
} FmpRow;

typedef struct FmpWriter {
    uint32_t size;
    void* context;
    FmpResult (*add)(void* context, const FmpRow* row);
    const wchar_t* language;       // Effective panel language (e.g. zh-Hans or en), valid during build.
    // API v3. Adds two equal-width controls together, or neither if validation fails.
    // Sections and button rows are full-width only. Both controls share the page ID space.
    FmpResult (*add_pair)(void* context, const FmpRow* left, const FmpRow* right);
} FmpWriter;

typedef struct FmpEvent {
    uint32_t size;
    uint32_t type;
    const char* row_id;
    double value;                  // New value, or zero for a button. Store it in your mod.
    const wchar_t* text;            // Submitted input, borrowed for this callback. API v2.
} FmpEvent;

typedef struct FmpPage {
    uint32_t size;
    const char* mod_id;            // Use your SML mod reference.
    const char* page_id;
    const char* category_id;       // Shared by pages in a group. Includes your mod ID by convention.
    const wchar_t* category;
    const wchar_t* title;
    const wchar_t* description;    // Optional.
    int32_t category_order;        // Lower values appear first.
    int32_t page_order;
    void* user_data;
    void (*build)(void* user_data, const FmpWriter* writer);
    void (*on_event)(void* user_data, const FmpEvent* event);
} FmpPage;

typedef struct FmpApi {
    uint32_t size;
    uint32_t version;
    FmpResult (*register_page)(const FmpPage* page);
    FmpResult (*unregister_page)(const char* mod_id, const char* page_id);
    FmpResult (*refresh_page)(const char* mod_id, const char* page_id);
    FmpResult (*open_page)(const char* mod_id, const char* page_id); // Both NULL opens the last page.
    FmpResult (*close_panel)(void);
    int32_t (*is_open)(void);
    const wchar_t* (*language)(void);  // Effective panel language. Borrowed; read on the game thread.
    FmpResult (*set_blocked)(const char* mod_id, int32_t blocked); // API v2. Release when your full-screen UI closes.
    // API v4. Game thread only. A polled chord may run in gameplay when no UI owns input.
    // The shared panel's own shortcut takes precedence.
    int32_t (*can_use_shortcut)(uint32_t chord);
} FmpApi;

#define FMP_API_V1_SIZE offsetof(FmpApi, set_blocked)
#define FMP_API_V3_SIZE offsetof(FmpApi, can_use_shortcut)

typedef const FmpApi* (*FmpGetApiFn)(uint32_t version);

// UBT supplies the import/export declaration for linked Unreal modules.
#ifdef FACTORYMODPANEL_API
FACTORYMODPANEL_API
#endif
const FmpApi* FactoryModPanel_GetApi(uint32_t version);

#ifdef __cplusplus
}
#endif
