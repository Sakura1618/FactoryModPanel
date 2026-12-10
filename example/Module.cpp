#include "FactoryModPanel.h"
#include "UnrealModule.h"
#include "FactoryModPanelClient.h"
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
    int batch = 1;
};

bool Chinese(const wchar_t* locale) { return std::wstring_view(locale).starts_with(L"zh"); }

void BuildControls(void* data, const FmpWriter* writer) {
    const auto& state = *static_cast<ExampleSettings*>(data);
    namespace C = FmpClient::Controls;
    const FmpClient::Form form(writer);
    form.Section(form.L(L"Sampling", L"采样"));
    form.Pair(C::Toggle("sampling", form.L(L"Enable sampling", L"启用采样"), state.sampling),
              C::Stepper("batch", form.L(L"Samples per batch", L"每批采样数"), state.batch, 1, 10, 1));
    const wchar_t* modes[] = {form.L(L"Compact", L"精简"), form.L(L"Standard", L"标准"), form.L(L"Detailed", L"详细")};
    form.Pair(C::Slider("interval", form.L(L"Sample interval", L"采样间隔"), state.interval, 5, 60, 5, form.L(L" s", L" 秒")),
              C::Segmented("detail", form.L(L"Report detail", L"记录详细度"), modes, 3, state.detail));
    form.Section(form.L(L"Session", L"本次会话"));
    const auto count = std::to_wstring(state.samples);
    form.Text(form.L(L"Samples recorded", L"已记录采样数"), count.c_str());
    const FmpButton actions[] = {{"sample", form.L(L"Record batch", L"记录一批"), !state.sampling},
                                 {"reset", form.L(L"Clear", L"清空"), state.samples == 0},
                                 {"events", form.L(L"Event log", L"事件记录"), 0}};
    form.ButtonRow(form.L(L"Actions", L"操作"), actions, 3);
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
    else if (id == "batch") state.batch = static_cast<int>(event->value);
    else if (id == "sample" && state.sampling) state.samples += state.batch;
    else if (id == "reset") state.samples = 0;
    else if (id == "events") panel->open_page(Mod, Events);
    else if (id == "controls") panel->open_page(Mod, Settings);
}

class Module final : public Unreal::ModuleInterface {
public:
    void StartupModule() override {
        const auto host = GetModuleHandleW(FMP_WINDOWS_MODULE);
        const auto getApi = Unreal::Symbol<FmpGetApiFn>(host, FMP_GET_API_SYMBOL);
        panel = getApi ? getApi(FMP_API_V3) : nullptr;
        if (!panel || panel->size < sizeof(FmpApi)) {
            OutputDebugStringW(L"FactoryModPanelExample requires Factory Mod Panel API v3.\n");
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
