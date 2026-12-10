#include "FactoryModPanel.h"
#include "UnrealModule.h"
#include <string>
#include <string_view>

namespace {
constexpr char Mod[] = "FactoryModPanelExample";
constexpr char Settings[] = "controls";
constexpr char Events[] = "events";
const FmpApi* panel{};

struct ExampleSettings {
    bool sampling = true;
    double interval = 15;
    int detail = 1;
    int samples = 0;
};

bool Chinese(const wchar_t* locale) { return std::wstring_view(locale).starts_with(L"zh"); }

void BuildControls(void* data, const FmpWriter* writer) {
    const auto& state = *static_cast<ExampleSettings*>(data);
    const bool zh = Chinese(writer->language);
    FmpRow row{};
    row.size = sizeof(row);
    row.type = FMP_SECTION;
    row.label = zh ? L"采样" : L"Sampling";
    writer->add(writer->context, &row);

    row.type = FMP_TOGGLE;
    row.id = "sampling";
    row.label = zh ? L"启用采样" : L"Enable sampling";
    row.description = zh ? L"开启后可以手动记录一笔示例采样。" : L"Enable the action that records a sample event.";
    row.value = state.sampling;
    writer->add(writer->context, &row);

    row.type = FMP_SLIDER;
    row.id = "interval";
    row.label = zh ? L"采样间隔（秒）" : L"Interval (seconds)";
    row.description = zh ? L"拖动滑块后松开以应用。" : L"Drag the thumb and release to apply.";
    row.minimum = 5;
    row.maximum = 60;
    row.step = 5;
    row.value = state.interval;
    writer->add(writer->context, &row);

    const wchar_t* const choicesZh[] = {L"精简", L"标准", L"详细"};
    const wchar_t* const choicesEn[] = {L"Compact", L"Standard", L"Detailed"};
    row.type = FMP_CHOICE;
    row.id = "detail";
    row.label = zh ? L"记录详细度" : L"Report detail";
    row.description = zh ? L"选择示例记录的输出级别。" : L"Choose the level of detail for the example report.";
    row.value = state.detail;
    row.choices = zh ? choicesZh : choicesEn;
    row.choice_count = 3;
    writer->add(writer->context, &row);

    row.type = FMP_SECTION;
    row.id = nullptr;
    row.label = zh ? L"操作" : L"Actions";
    row.description = nullptr;
    writer->add(writer->context, &row);

    row.type = FMP_BUTTON;
    row.id = "sample";
    row.label = zh ? L"记录一笔采样" : L"Record a sample";
    const std::wstring count = (zh ? std::wstring(L"本次会话已记录 ") : std::wstring(L"Recorded this session: ")) +
                               std::to_wstring(state.samples) + (zh ? L" 笔。" : L".");
    row.description = count.c_str();
    row.button_text = zh ? L"运行采样" : L"Run sample";
    row.disabled = !state.sampling;
    writer->add(writer->context, &row);
}

void BuildEvents(void* data, const FmpWriter* writer) {
    const auto& state = *static_cast<ExampleSettings*>(data);
    const bool zh = Chinese(writer->language);
    FmpRow row{};
    row.size = sizeof(row);
    row.type = FMP_TEXT;
    row.label = zh ? L"本次会话采样次数" : L"Samples recorded this session";
    const std::wstring count = std::to_wstring(state.samples);
    row.description = count.c_str();
    writer->add(writer->context, &row);

    row.type = FMP_BUTTON;
    row.id = "controls";
    row.label = zh ? L"查看采样控件" : L"View sampling controls";
    row.description = nullptr;
    row.button_text = zh ? L"打开控件" : L"Open controls";
    writer->add(writer->context, &row);
}

void OnEvent(void* data, const FmpEvent* event) {
    auto& state = *static_cast<ExampleSettings*>(data);
    const std::string_view id(event->row_id);
    if (id == "sampling") state.sampling = event->value != 0;
    else if (id == "interval") state.interval = event->value;
    else if (id == "detail") state.detail = static_cast<int>(event->value);
    else if (id == "sample" && state.sampling) ++state.samples;
    else if (id == "controls") panel->open_page(Mod, Settings);
}

class Module final : public Unreal::ModuleInterface {
public:
    void StartupModule() override {
        const auto host = GetModuleHandleW(FMP_WINDOWS_MODULE);
        const auto getApi = Unreal::Symbol<FmpGetApiFn>(host, FMP_GET_API_SYMBOL);
        panel = getApi ? getApi(FMP_API_V1) : nullptr;
        if (!panel || panel->size < FMP_API_V1_SIZE) {
            OutputDebugStringW(L"FactoryModPanelExample requires Factory Mod Panel API v1.\n");
            return;
        }
        const bool zh = Chinese(panel->language());
        FmpPage page{};
        page.size = sizeof(page);
        page.mod_id = Mod;
        page.category_id = "FactoryModPanelExample.diagnostics";
        page.category = zh ? L"示例模组" : L"Example mod";
        page.category_order = 100;
        page.user_data = &state_;
        page.on_event = OnEvent;
        page.page_id = Settings;
        page.title = zh ? L"产线监控" : L"Line monitoring";
        page.description = zh ? L"由独立示例模组提供，在这里试用共享控件。" : L"Try the shared controls supplied by an independent example mod.";
        page.build = BuildControls;
        controls_ = panel->register_page(&page) == FMP_OK;
        page.page_id = Events;
        page.title = zh ? L"事件记录" : L"Event log";
        page.description = zh ? L"查看示例按钮提交给模组的事件。" : L"Inspect the sample events submitted to the example mod.";
        page.page_order = 10;
        page.build = BuildEvents;
        events_ = panel->register_page(&page) == FMP_OK;
    }

    void ShutdownModule() override {
        if (!panel) return;
        if (events_) panel->unregister_page(Mod, Events);
        if (controls_) panel->unregister_page(Mod, Settings);
        panel = nullptr;
    }

private:
    ExampleSettings state_;
    bool controls_ = false;
    bool events_ = false;
};
}

extern "C" __declspec(dllexport) Unreal::ModuleInterface* InitializeModule() { return Unreal::Initialize<Module>(); }
extern "C" __declspec(dllexport) void ThisIsAnUnrealEngineModule() {}
