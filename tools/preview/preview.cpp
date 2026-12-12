// Offline renderer for the shared mod panel.
//
// It compiles the real drawing code (Panel.cpp) against a GDI+ canvas that
// implements the same four primitives the game provides, so the interface can be
// reviewed without launching the game. Panel internals are readable here on
// purpose: scenarios address rows and hit boxes by id instead of by pixel.
//
//   tools\preview\build.cmd
//   tools\preview\preview.exe [output directory]

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

#define private public
#include "Panel.h"
#undef private

#include "PreviewPlatform.h"
#include "Panel.cpp"
#include "Workbench.cpp"
#include "FactoryModPanelClient.h"

namespace {

using namespace Gdiplus;
using Fmp::Canvas;
using Fmp::Panel;
using Fmp::Point;
using Fmp::Rect;

bool WideChar(wchar_t ch) { return ch >= 0x2e80; }

struct Run {
    size_t begin, end;
    bool wide;
};

std::vector<Run> SplitRuns(std::wstring_view text) {
    std::vector<Run> runs;
    size_t index = 0;
    while (index < text.size()) {
        const bool wide = WideChar(text[index]);
        size_t next = index + 1;
        while (next < text.size() && WideChar(text[next]) == wide) ++next;
        runs.push_back({index, next, wide});
        index = next;
    }
    return runs;
}

class Painter {
public:
    Painter(int width, int height) : bitmap_(width, height) {
        graphics_ = Graphics::FromImage(&bitmap_);
        graphics_->SetSmoothingMode(SmoothingModeAntiAlias);
        graphics_->SetTextRenderingHint(TextRenderingHintAntiAlias);
        wide_ = std::make_unique<FontFamily>(L"Microsoft YaHei UI");
        latin_ = std::make_unique<FontFamily>(L"Segoe UI");
        format_ = std::make_unique<StringFormat>(StringFormat::GenericTypographic());
        format_->SetFormatFlags(format_->GetFormatFlags() & ~StringFormatFlagsMeasureTrailingSpaces);
        Font probe(latin_.get(), 64.0f, FontStyleRegular, UnitPixel);
        RectF bounds;
        graphics_->MeasureString(L"Hg", 2, &probe, PointF(0, 0), format_.get(), &bounds);
        baseHeight_ = bounds.Height;
    }

    void Scene() {
        LinearGradientBrush sky(Gdiplus::Rect(0, 0, bitmap_.GetWidth(), bitmap_.GetHeight()),
                                Color(255, 96, 112, 128), Color(255, 40, 46, 52), LinearGradientModeVertical);
        graphics_->FillRectangle(&sky, 0, 0, bitmap_.GetWidth(), bitmap_.GetHeight());
        SolidBrush steel(Color(255, 128, 142, 154));
        SolidBrush dark(Color(255, 62, 70, 78));
        SolidBrush glow(Color(255, 236, 148, 62));
        SolidBrush pale(Color(255, 196, 204, 210));
        graphics_->FillRectangle(&steel, 0, 120, 320, 460);
        graphics_->FillRectangle(&dark, 250, 180, 520, 300);
        graphics_->FillRectangle(&steel, 900, 60, 380, 520);
        graphics_->FillRectangle(&glow, 1180, 0, 26, 900);
        graphics_->FillRectangle(&pale, 1206, 0, 8, 900);
        for (int i = 0; i < 10; ++i) {
            graphics_->FillRectangle(&dark, 330 + i * 78, 836, 64, 64);
            graphics_->FillRectangle(&steel, 334 + i * 78, 840, 56, 56);
        }
        graphics_->FillRectangle(&dark, 1190, 60, 230, 120);
        graphics_->FillRectangle(&glow, 1190, 60, 230, 4);
    }

    void Save(const std::wstring& path) {
        UINT count = 0, size = 0;
        GetImageEncodersSize(&count, &size);
        std::vector<BYTE> buffer(size);
        auto* codecs = reinterpret_cast<ImageCodecInfo*>(buffer.data());
        GetImageEncoders(count, size, codecs);
        for (UINT i = 0; i < count; ++i) {
            if (std::wcscmp(codecs[i].MimeType, L"image/png") != 0) continue;
            bitmap_.Save(path.c_str(), &codecs[i].Clsid, nullptr);
            return;
        }
    }

    Canvas CanvasFor() { return {this, Rect, Line, Text, Measure}; }

private:
    Font* FontFor(bool wide, float size) {
        const int key = (wide ? 100000 : 0) + static_cast<int>(std::lround(size * 4));
        const auto found = fonts_.find(key);
        if (found != fonts_.end()) return found->second.get();
        const float em = 64.0f * size / baseHeight_;
        auto font = std::make_unique<Font>(wide ? wide_.get() : latin_.get(), em, FontStyleRegular, UnitPixel);
        Font* raw = font.get();
        fonts_.emplace(key, std::move(font));
        return raw;
    }

    float MeasureRun(std::wstring_view text, Font* font) {
        RectF bounds;
        graphics_->MeasureString(text.data(), static_cast<INT>(text.size()), font, PointF(0, 0),
                                 format_.get(), &bounds);
        return bounds.Width;
    }

    static Color Tone(uint32_t rgb, float opacity) {
        const BYTE alpha = static_cast<BYTE>(std::clamp(opacity, 0.0f, 1.0f) * 255.0f + 0.5f);
        return Color(alpha, static_cast<BYTE>((rgb >> 16) & 255), static_cast<BYTE>((rgb >> 8) & 255),
                     static_cast<BYTE>(rgb & 255));
    }

    static void Rect(void* context, Fmp::Rect r, uint32_t rgb, float opacity) {
        auto& painter = *static_cast<Painter*>(context);
        if (r.w <= 0 || r.h <= 0) return;
        SolidBrush brush(Tone(rgb, opacity));
        painter.graphics_->FillRectangle(&brush, r.x, r.y, r.w, r.h);
    }

    static void Line(void* context, Point a, Point b, uint32_t rgb, float thickness) {
        auto& painter = *static_cast<Painter*>(context);
        Pen pen(Tone(rgb, 1.0f), std::max(1.0f, thickness));
        painter.graphics_->DrawLine(&pen, a.x, a.y, b.x, b.y);
    }

    static void Text(void* context, Point at, std::wstring_view text, float size, uint32_t rgb) {
        auto& painter = *static_cast<Painter*>(context);
        SolidBrush brush(Tone(rgb, 1.0f));
        float x = at.x;
        for (const Run& run : SplitRuns(text)) {
            Font* font = painter.FontFor(run.wide, size);
            const std::wstring_view part = text.substr(run.begin, run.end - run.begin);
            painter.graphics_->DrawString(part.data(), static_cast<INT>(part.size()), font,
                                          PointF(x, at.y), painter.format_.get(), &brush);
            x += painter.MeasureRun(part, font);
        }
    }

    static Point Measure(void* context, std::wstring_view text, float size) {
        auto& painter = *static_cast<Painter*>(context);
        float width = 0;
        for (const Run& run : SplitRuns(text)) {
            width += painter.MeasureRun(text.substr(run.begin, run.end - run.begin),
                                        painter.FontFor(run.wide, size));
        }
        return {width, size};
    }

    Bitmap bitmap_;
    Graphics* graphics_{};
    std::unique_ptr<FontFamily> wide_, latin_;
    std::unique_ptr<StringFormat> format_;
    std::map<int, std::unique_ptr<Font>> fonts_;
    float baseHeight_ = 64.0f;
};

struct Fake {
    bool sampling = true;
    double interval = 45;
    int detail = 2;
    int clicks = 1;
    std::wstring minutes = L"12.5";
    std::wstring secret = L"factory";
    double progress = 0.62;
    double load = 0.18;
    std::vector<std::pair<std::string, double>> events;
};

FmpRow MakeRow(uint32_t type, const char* id, const wchar_t* label, const wchar_t* description = nullptr) {
    FmpRow row{};
    row.size = sizeof(row);
    row.type = type;
    row.id = id;
    row.label = label;
    row.description = description;
    return row;
}

void BuildMonitor(void* data, const FmpWriter* writer) {
    const auto& fake = *static_cast<Fake*>(data);
    FmpRow row = MakeRow(FMP_SECTION, nullptr, L"采样");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TOGGLE, "sample", L"启用采样", L"开启后可以手动记录一笔示例采样。");
    row.value = fake.sampling;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SLIDER, "interval", L"采样间隔（秒）", L"拖动滑块，或选中后按左右方向键。");
    row.minimum = 15;
    row.maximum = 60;
    row.step = 1;
    row.value = fake.interval;
    writer->add(writer->context, &row);
    static const wchar_t* levels[] = {L"简单", L"标准", L"详细"};
    row = MakeRow(FMP_CHOICE, "detail", L"记录详细度", L"选择示例记录的输出级别。");
    row.choices = levels;
    row.choice_count = 3;
    row.value = fake.detail;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SECTION, nullptr, L"操作");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_BUTTON, "record", L"记录一笔采样", L"本次会话已记录 1 笔。");
    row.button_text = L"运行采样";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"最近一次记录", L"12:05:44 · 详细 · 间隔 45 秒");
    writer->add(writer->context, &row);
}

void BuildLog(void* data, const FmpWriter* writer) {
    const auto& fake = *static_cast<Fake*>(data);
    FmpRow row = MakeRow(FMP_SECTION, nullptr, L"事件记录");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"本次会话", L"共 1 条事件，最近一条在 12:05:44。");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_PROGRESS, "window", L"采样窗口", L"距离下一次自动采样");
    row.value = fake.load;
    row.text = L"约 8 秒";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_BUTTON, "clear", L"清空事件记录", L"清空后无法恢复。");
    row.button_text = L"清空";
    writer->add(writer->context, &row);
}

void BuildControl(void* data, const FmpWriter* writer) {
    const auto& fake = *static_cast<Fake*>(data);
    FmpRow row = MakeRow(FMP_TEXT, nullptr, L"持续模式 · 已额外推进 11.512 工厂分钟",
                         L"现时耗时 0.04 分钟 · 平均 +290.17× · 每 0.02 分钟汇报");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_PROGRESS, "advance", L"推进进度", L"目标 33.00 分钟");
    row.value = fake.progress;
    row.text = L"34.9%";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_BUTTON, "stop", L"结束当前快进", L"保留已推进的工厂时间。也可按 F7 停止。");
    row.button_text = L"停止";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SECTION, nullptr, L"精确分钟");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_INPUT, "minutes", L"推进分钟数", L"输入 0.01 到 240 之间的数值。");
    row.text = fake.minutes.c_str();
    row.text_limit = 24;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_BUTTON, "start", L"按输入推进", L"推进完成后自动停止。");
    row.button_text = L"开始推进";
    writer->add(writer->context, &row);
}

void BuildMetrics(void*, const FmpWriter* writer) {
    FmpRow row = MakeRow(FMP_TEXT, nullptr, L"数据来源", L"单人游戏 · 本地计量");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"世界 Tick", L"24.0 TPS · 平均 3.23 ms/tick · 峰值 5.30 ms");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"工厂子步", L"48.0 TPS · 平均 0.13 ms/步 · 峰值 0.49 ms");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"工厂模拟",
                  L"1.001× 模拟速度 · 平均步长 20.85 ms · 24.0 次调度/秒 · 保留 100% 时间");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"工厂步长设置", L"目标 33.00 ms · 每次 Tick 最多 2 个子步");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"网络刷新", L"当前为单人世界");
    writer->add(writer->context, &row);
}

void BuildTelemetry(void*, const FmpWriter* writer) {
    FmpRow row = MakeRow(FMP_SECTION, nullptr, L"显示");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TOGGLE, "hud", L"显示计量 HUD", L"在屏幕左上角显示实时计量。");
    row.value = 1;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SLIDER, "opacity", L"HUD 不透明度", L"调整计量 HUD 的整体透明度。");
    row.minimum = 10;
    row.maximum = 100;
    row.step = 5;
    row.value = 85;
    writer->add(writer->context, &row);
    static const wchar_t* corners[] = {L"左上", L"右上", L"左下", L"右下"};
    row = MakeRow(FMP_CHOICE, "corner", L"HUD 位置", L"选择计量 HUD 所在的屏幕角落。");
    row.choices = corners;
    row.choice_count = 4;
    row.value = 0;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SECTION, nullptr, L"遥测");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_INPUT, "token", L"遥测令牌", L"用于上报的访问令牌。");
    row.text = L"factory";
    row.input_flags = FMP_INPUT_MASKED;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"上报状态", L"已连接 · 最近一次上报在 3 秒前");
    writer->add(writer->context, &row);
}

void BuildScroll(void*, const FmpWriter* writer) {
    FmpRow row = MakeRow(FMP_SECTION, nullptr, L"Rows for scroll validation");
    writer->add(writer->context, &row);
    for (int i = 0; i < 32; ++i) {
        const std::string id = "row-" + std::to_string(i);
        const std::wstring label = L"Probe button " + std::to_wstring(i);
        row = MakeRow(FMP_BUTTON, id.c_str(), label.c_str());
        row.button_text = L"Run";
        writer->add(writer->context, &row);
    }
}

void BuildControls(void* data, const FmpWriter* writer) {
    const auto& fake = *static_cast<Fake*>(data);
    FmpRow row = MakeRow(FMP_SECTION, nullptr, L"Every control");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TOGGLE, "toggle", L"Enabled", L"A switch with a description.");
    row.value = 1;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TOGGLE, "toggle-off", L"Disabled switch", L"This row cannot be changed.");
    row.disabled = 1;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SLIDER, "slider", L"Sample interval");
    row.minimum = 15;
    row.maximum = 60;
    row.step = 1;
    row.value = fake.interval;
    writer->add(writer->context, &row);
    static const wchar_t* levels[] = {L"Simple", L"Standard", L"Detailed", L"Verbose", L"Trace",
                                      L"Debug", L"Extreme", L"Insane", L"Custom"};
    row = MakeRow(FMP_CHOICE, "choice", L"Verbosity", L"Nine options so the menu scrolls.");
    row.choices = levels;
    row.choice_count = 9;
    row.value = 2;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_INPUT, "input", L"Minutes", L"Inline single line input.");
    row.text = fake.minutes.c_str();
    writer->add(writer->context, &row);
    row = MakeRow(FMP_INPUT, "masked", L"Token", L"Masked input, copying is disabled.");
    row.text = fake.secret.c_str();
    row.input_flags = FMP_INPUT_MASKED;
    writer->add(writer->context, &row);
    row = MakeRow(FMP_PROGRESS, "progress", L"Advance", L"Read only meter.");
    row.value = fake.progress;
    row.text = L"34.9%";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_BUTTON, "button", L"Run the thing", L"A button with a description.");
    row.button_text = L"Run";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_BUTTON, "button-bare", L"Button without description");
    row.button_text = L"Execute";
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"Read only text", L"A long value that has to be truncated when it does not fit.");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TEXT, nullptr, L"Read only text without description");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_SECTION, nullptr, L"Long labels");
    writer->add(writer->context, &row);
    row = MakeRow(FMP_TOGGLE, "long", L"A very long label that should be truncated with an ellipsis when it does not fit",
                  L"An equally long description that also has to be truncated so the row stays readable.");
    row.value = 0;
    writer->add(writer->context, &row);
}

void BuildEmpty(void*, const FmpWriter*) {}

void BuildBroken(void*, const FmpWriter*) { throw 1; }

void OnEvent(void* data, const FmpEvent* event) {
    auto& fake = *static_cast<Fake*>(data);
    const std::string_view id(event->row_id ? event->row_id : "");
    fake.events.emplace_back(std::string(id), event->value);
    if (id == "sample") fake.sampling = event->value != 0;
    else if (id == "interval" || id == "slider") fake.interval = event->value;
    else if (id == "detail" || id == "choice") fake.detail = static_cast<int>(event->value);
    else if (id == "record") ++fake.clicks;
    else if (id == "minutes") fake.minutes = event->text ? event->text : L"";
    else if (id == "input") fake.minutes = event->text ? event->text : L"";
}

void RegisterPages(Panel& panel, Fake& fake) {
    struct Entry {
        const char* mod;
        const char* page;
        const char* group;
        const wchar_t* category;
        const wchar_t* title;
        const wchar_t* description;
        int categoryOrder;
        int pageOrder;
        void (*build)(void*, const FmpWriter*);
    };
    const Entry entries[] = {
        {"Example", "monitor", "Example", L"示例模组", L"产线监控", L"由独立示例模组提供，在这里试用共享控件。", 100, 0, BuildMonitor},
        {"Example", "log", "Example", L"示例模组", L"事件记录", L"示例采样只累加本次会话的计数。", 100, 1, BuildLog},
        {"FactoryTickWarp", "control", "FactoryTickWarp", L"工厂快进", L"快进控制", L"推进工厂时间，或结束当前快进。", 200, 0, BuildControl},
        {"FactoryTickHUD", "metrics", "FactoryTickHUD", L"工厂计量", L"实时计量", L"每秒更新一次世界、工厂和网络样本。", 300, 0, BuildMetrics},
        {"FactoryTickHUD", "telemetry", "FactoryTickHUD", L"工厂计量", L"显示与遥测", L"调整计量 HUD 的显示与上报。", 300, 1, BuildTelemetry},
        {"FmpProbe", "scroll", "FmpProbe", L"探针", L"Scroll validation", L"Thirty two rows for scroll checks.", 400, 0, BuildScroll},
        {"FmpProbe", "controls", "FmpProbe", L"探针", L"All controls", L"Every row type the shared panel supports.", 400, 1, BuildControls},
        {"FmpProbe", "empty", "FmpProbe", L"探针", L"Empty page", L"A page that registers no rows at all.", 400, 2, BuildEmpty},
        {"FmpProbe", "broken", "FmpProbe", L"探针", L"Broken page", L"A page whose build callback throws.", 400, 3, BuildBroken},
    };
    for (const Entry& entry : entries) {
        FmpPage page{};
        page.size = sizeof(page);
        page.mod_id = entry.mod;
        page.page_id = entry.page;
        page.category_id = entry.group;
        page.category = entry.category;
        page.title = entry.title;
        page.description = entry.description;
        page.category_order = entry.categoryOrder;
        page.page_order = entry.pageOrder;
        page.user_data = &fake;
        page.build = entry.build;
        page.on_event = OnEvent;
        panel.Register(&page);
    }
}

Point ScreenOf(const Panel& panel, Point design) {
    return {panel.frame_.x + design.x * panel.scale_, panel.frame_.y + design.y * panel.scale_};
}

bool HitOf(const Panel& panel, Panel::Target target, int index, Rect& out) {
    for (const Panel::Hit& hit : panel.hits_) {
        if (hit.target == target && hit.index == index) {
            out = hit.rect;
            return true;
        }
    }
    return false;
}

int RowIndex(const Panel& panel, std::string_view id) {
    for (int i = 0; i < static_cast<int>(panel.rows_.size()); ++i) {
        if (panel.rows_[i].id == id) return i;
    }
    return -1;
}

Point RowPoint(const Panel& panel, std::string_view id, float fractionX = 0.5f, float fractionY = 0.5f) {
    Rect box{};
    const int index = RowIndex(panel, id);
    if (index < 0 || !HitOf(panel, Panel::Target::Row, index, box)) return {-1000, -1000};
    return ScreenOf(panel, {box.x + box.w * fractionX, box.y + box.h * fractionY});
}

struct Scenario {
    std::string name;
    int width = 1440;
    int height = 900;
    std::wstring language = L"zh-Hans";
    int frames = 90;
    std::function<void(Panel&, Fake&, const Canvas&, int, int)> prepare;
    std::function<Point(const Panel&, int)> mouse;
};

void Refresh(Panel& panel, const Canvas& canvas, int width, int height, Point mouse) {
    panel.Draw(canvas, static_cast<float>(width), static_cast<float>(height), mouse);
}

void Render(const Scenario& scenario, const std::filesystem::path& out, const std::wstring& localization) {
    Painter painter(scenario.width, scenario.height);
    painter.Scene();
    Fake fake;
    Panel panel;
    panel.Configure(L"", scenario.language, localization);
    panel.languageOverride_.clear();
    panel.SetLanguage(scenario.language);
    RegisterPages(panel, fake);
    panel.OnOpen();
    const Canvas canvas = painter.CanvasFor();
    const Point nowhere{-4000, -4000};
    Point mouse = scenario.mouse ? scenario.mouse(panel, 0) : nowhere;
    Refresh(panel, canvas, scenario.width, scenario.height, mouse);
    if (scenario.prepare) scenario.prepare(panel, fake, canvas, scenario.width, scenario.height);
    for (int i = 0; i < scenario.frames; ++i) {
        if (scenario.mouse) mouse = scenario.mouse(panel, i);
        painter.Scene();
        Refresh(panel, canvas, scenario.width, scenario.height, mouse);
        if (i + 1 < scenario.frames) Sleep(4);
    }
    const std::filesystem::path file = out / (scenario.name + ".png");
    painter.Save(file.wstring());
    std::printf("%-22s %4dx%-4d rows=%-3zu nav=%-3zu hits=%-3zu -> %s\n", scenario.name.c_str(), scenario.width,
                scenario.height, panel.rows_.size(), panel.nav_.size(), panel.hits_.size(), file.string().c_str());
}

std::vector<Scenario> Scenarios() {
    std::vector<Scenario> all;

    Scenario workbench;
    workbench.name = "00-workbench-zh";
    workbench.frames = 2;
    workbench.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) {
        panel.SetStandardPages({{"Smart", L"Smart!"}, {"AutoSort", L"AutoSort"}});
        panel.LoadPins(L"Example/monitor/2/sample,Example/monitor/4/interval,FactoryTickWarp/control/6/minutes,FactoryModPanel.SML/Smart");
        panel.Key(Fmp::PanelKey::Home);
    };
    all.push_back(workbench);
    Scenario settings;
    settings.name = "01-settings-zh";
    settings.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("FactoryModPanel", "display"); };
    settings.mouse = [](const Panel& panel, int) {
        Rect box{};
        const int index = RowIndex(panel, "contrast");
        if (index < 0 || !HitOf(panel, Panel::Target::Row, index, box)) return Point{-4000, -4000};
        return ScreenOf(panel, {box.x + box.w - 60, box.y + box.h / 2});
    };
    all.push_back(settings);

    Scenario monitor;
    monitor.name = "02-monitor-zh";
    monitor.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("Example", "monitor"); };
    monitor.mouse = [](const Panel& panel, int) {
        Rect box{};
        const int index = RowIndex(panel, "record");
        if (index < 0 || !HitOf(panel, Panel::Target::Row, index, box)) return Point{-4000, -4000};
        return ScreenOf(panel, {box.x + box.w - 90, box.y + box.h / 2});
    };
    all.push_back(monitor);

    Scenario drag;
    drag.name = "03-slider-drag-zh";
    drag.frames = 3;
    drag.prepare = [](Panel& panel, Fake&, const Canvas& canvas, int width, int height) {
        panel.Select("Example", "monitor");
        Refresh(panel, canvas, width, height, {-4000, -4000});
        const int i = RowIndex(panel, "interval");
        Rect box{};
        if (i >= 0 && HitOf(panel, Panel::Target::Row, i, box)) {
            const Rect track = Fmp::Track(panel.rows_[i].ControlBox(box));
            panel.Pointer(ScreenOf(panel, {track.x + track.w * 0.5f, track.y + track.h / 2}));
        }
    };
    drag.mouse = [](const Panel& panel, int) {
        Rect box{};
        const int index = RowIndex(panel, "interval");
        if (index < 0 || !HitOf(panel, Panel::Target::Row, index, box)) return Point{-4000, -4000};
        const Rect track = Fmp::Track(panel.rows_[index].ControlBox(box));
        return ScreenOf(panel, {track.x + track.w * 0.85f, track.y + track.h / 2});
    };
    all.push_back(drag);

    Scenario metrics;
    metrics.name = "04-metrics-zh";
    metrics.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("FactoryTickHUD", "metrics"); };
    all.push_back(metrics);

    Scenario controls;
    controls.name = "05-controls-en";
    controls.language = L"en";
    controls.prepare = [](Panel& panel, Fake&, const Canvas& canvas, int width, int height) {
        panel.Select("FmpProbe", "controls");
        Refresh(panel, canvas, width, height, {-4000, -4000});
        panel.Pointer(RowPoint(panel, "choice", 0.8f, 0.5f));
        Refresh(panel, canvas, width, height, {-4000, -4000});
        panel.Wheel(RowPoint(panel, "choice", 0.8f, 0.5f), 2);
    };
    all.push_back(controls);

    Scenario editing;
    editing.name = "06-input-editing-en";
    editing.language = L"en";
    editing.prepare = [](Panel& panel, Fake&, const Canvas& canvas, int width, int height) {
        panel.Select("FmpProbe", "controls");
        Refresh(panel, canvas, width, height, {-4000, -4000});
        const Point at = RowPoint(panel, "input", 0.6f, 0.5f);
        panel.Pointer(at);
        panel.Character(L'7');
        panel.Character(L'.');
        panel.Character(L'5');
    };
    all.push_back(editing);

    Scenario hant;
    hant.name = "07-telemetry-hant";
    hant.language = L"zh-Hant";
    hant.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("FactoryTickHUD", "telemetry"); };
    all.push_back(hant);

    Scenario scroll;
    scroll.name = "08-scroll-zh";
    scroll.prepare = [](Panel& panel, Fake&, const Canvas& canvas, int width, int height) {
        panel.Select("FmpProbe", "scroll");
        Refresh(panel, canvas, width, height, {-4000, -4000});
        panel.Wheel(ScreenOf(panel, {600, 350}), 11);
    };
    all.push_back(scroll);

    Scenario compact;
    compact.name = "09-compact-1280x720";
    compact.width = 1280;
    compact.height = 720;
    compact.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("Example", "monitor"); };
    all.push_back(compact);

    Scenario ultrawide;
    ultrawide.name = "10-ultrawide-2560x1080";
    ultrawide.width = 2560;
    ultrawide.height = 1080;
    ultrawide.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) {
        panel.Select("FactoryTickWarp", "control");
    };
    all.push_back(ultrawide);

    Scenario opening;
    opening.name = "11-opening-zh";
    opening.frames = 1;
    opening.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("Example", "monitor"); };
    all.push_back(opening);

    Scenario empty;
    empty.name = "12-empty-zh";
    empty.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("FmpProbe", "empty"); };
    all.push_back(empty);

    Scenario broken;
    broken.name = "13-failed-zh";
    broken.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) { panel.Select("FmpProbe", "broken"); };
    all.push_back(broken);

    Scenario contrast;
    contrast.name = "14-high-contrast-en";
    contrast.language = L"en";
    contrast.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) {
        panel.highContrast_ = true;
        panel.Select("FmpProbe", "controls");
    };
    contrast.mouse = [](const Panel& panel, int) { return RowPoint(panel, "choice", 0.8f, 0.5f); };
    all.push_back(contrast);

    Scenario language;
    language.name = "15-language-en";
    language.language = L"zh-Hans";
    language.prepare = [](Panel& panel, Fake&, const Canvas& canvas, int width, int height) {
        panel.Select("FactoryModPanel", "display");
        Refresh(panel, canvas, width, height, {-4000, -4000});
        panel.Pointer(RowPoint(panel, "language", 0.8f, 0.5f));
        Refresh(panel, canvas, width, height, {-4000, -4000});
        const int row = RowIndex(panel, "language");
        int english = -1;
        if (row >= 0) {
            for (int i = 0; i < static_cast<int>(panel.rows_[row].choices.size()); ++i) {
                if (panel.rows_[row].choices[i] == L"English") english = i;
            }
        }
        Rect option{};
        if (english >= 0 && HitOf(panel, Panel::Target::Option, english, option)) {
            panel.Pointer(ScreenOf(panel, {option.x + option.w * 0.5f, option.y + option.h * 0.5f}));
        }
    };
    all.push_back(language);

    Scenario japanese;
    japanese.name = "16-settings-ja";
    japanese.language = L"ja";
    japanese.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) {
        panel.Select("FactoryModPanel", "display");
    };
    all.push_back(japanese);

    Scenario russian;
    russian.name = "17-settings-ru";
    russian.language = L"ru-RU";
    russian.prepare = [](Panel& panel, Fake&, const Canvas&, int, int) {
        panel.Select("FactoryModPanel", "display");
    };
    all.push_back(russian);

    Scenario listed;
    listed.name = "18-language-list";
    listed.language = L"zh-Hans";
    listed.prepare = [](Panel& panel, Fake&, const Canvas& canvas, int width, int height) {
        panel.Select("FactoryModPanel", "display");
        Refresh(panel, canvas, width, height, {-4000, -4000});
        panel.Pointer(RowPoint(panel, "language", 0.8f, 0.5f));
    };
    all.push_back(listed);

    return all;
}

void Require(bool test, const char* message) {
    if (!test) throw std::runtime_error(message);
}

void CheckPrompts(const std::wstring& localization) {
    using Fmp::PanelKey;
    struct Sample {
        float width{}, height{}, bottom{};
        std::vector<std::wstring> keys;
        int caps{};
        static void Color(uint32_t rgb) {
            Require((rgb >> 16) >= ((rgb >> 8) & 255) && ((rgb >> 8) & 255) >= (rgb & 255),
                    "panel palette includes a cool tint");
        }
    } sample;
    Canvas canvas{&sample,
        [](void* p, Rect r, uint32_t color, float) {
            auto& s = *static_cast<Sample*>(p);
            Sample::Color(color);
            if (r.y > s.bottom + .1f && color == 0xe59344) {
                Require(r.x >= 0 && r.x + r.w <= s.width + .1f && r.y + r.h <= s.height + .1f,
                        "shortcut cap outside viewport");
                ++s.caps;
            }
        },
        [](void*, Point, Point, uint32_t color, float) { Sample::Color(color); },
        [](void* p, Point at, std::wstring_view text, float size, uint32_t color) {
            Sample::Color(color);
            auto& s = *static_cast<Sample*>(p);
            if (at.y > s.bottom) {
                Require(at.y + size <= s.height + .1f && text.find(L'…') == std::wstring_view::npos,
                        "truncated shortcut prompt");
                s.keys.emplace_back(text);
            }
        },
        [](void*, std::wstring_view text, float size) {
            float w = 0;
            for (const auto c : text) w += size * (WideChar(c) ? 1.0f : .58f);
            return Point{w, size};
        }};
    Panel panel;
    Fake fake;
    panel.Configure(L"", L"en", localization);
    RegisterPages(panel, fake);
    panel.OnOpen();
    panel.Key(PanelKey::Search);
    Require(panel.Searching(), "Ctrl+F ignored before first paint");
    panel.Key(PanelKey::Home);
    panel.shortcutLabel_ = L"Ctrl + Shift + K";
    panel.languageOverride_.clear();
    Require(panel.locales_.size() >= 13, "missing localization files");
    for (const auto& locale : panel.locales_) {
        panel.SetLanguage(std::wstring(locale.code.begin(), locale.code.end()));
        for (Point size : {Point{1280,720},Point{1080,2340},Point{2560,1080},Point{3840,2160}}) {
            for (int percent : {85,100,125}) {
                panel.scalePercent_ = percent;
                const auto draw = [&](std::wstring_view check) {
                    sample = {size.x,size.y,size.y};
                    panel.Draw(canvas,size.x,size.y,{-100,-100});
                    sample.bottom = panel.frame_.y + panel.frame_.h;
                    panel.Draw(canvas,size.x,size.y,{-100,-100});
                    Require(sample.caps > 0 && sample.keys.size() == static_cast<size_t>(2 * sample.caps) &&
                            std::find(sample.keys.begin(), sample.keys.end(), check) != sample.keys.end(),
                            "missing action caption or keycap");
                };
                panel.Select("Example","monitor");
                draw(L"Ctrl + F");
                panel.Key(PanelKey::Search);
                draw(L"Ctrl + P");
                panel.Key(PanelKey::Back);
                draw(L"Ctrl + Shift + K / Esc");
                panel.Select("FactoryModPanel","display");
                draw(L"Ctrl + Shift + K");
            }
        }
    }
}

void CheckWorkbench() {
    using Fmp::PanelKey;
    using Target = Panel::Target;
    struct Mod {
        int builds{}, events{};
        bool available = true, enabled = false;
        std::string last;
    };
    const auto build = [](void* data, const FmpWriter* writer) {
        auto& mod = *static_cast<Mod*>(data);
        ++mod.builds;
        FmpClient::Form form(writer);
        if (mod.available) form.Toggle("same", L"Enable monitor", mod.enabled);
        const FmpButton buttons[]{{"once", L"Sample", 0}, {"reset", L"Reset", 1}};
        form.ButtonRow(L"Actions", buttons, 2);
        auto secret = MakeRow(FMP_INPUT, "token", L"Do not index this");
        secret.input_flags = FMP_INPUT_MASKED;
        secret.text = L"never stored";
        form.Add(secret);
        for (int i = 0; i < 24; ++i) form.Text(L"Status");
        form.Button("last", L"Last control", L"Run");
    };
    const auto event = [](void* data, const FmpEvent* e) {
        auto& mod = *static_cast<Mod*>(data);
        ++mod.events;
        mod.last = e->row_id;
        if (mod.last == "same") mod.enabled = e->value != 0;
    };
    const Canvas canvas{nullptr, [](void*, Rect, uint32_t, float){}, [](void*, Point, Point, uint32_t, float){},
        [](void*, Point, std::wstring_view, float, uint32_t){}, [](void*, std::wstring_view s, float sz) {
            return Point{static_cast<float>(s.size()) * sz * .5f, sz};
        }};
    for (Point size : {Point{1280,720}, Point{2560,1080}, Point{3840,2160}, Point{1080,2340}}) {
        Panel panel;
        Mod a, b;
        panel.Configure(L"", L"en", L"");
        FmpPage first{sizeof(first), "First", "page", "A", L"Monitor", L"Alpha", nullptr, 0, 0, &a, build, event};
        FmpPage second{sizeof(second), "Second", "page", "B", L"Monitor", L"Beta", nullptr, 0, 0, &b, build, event};
        Require(panel.Register(&first) == FMP_OK && panel.Register(&second) == FMP_OK, "workbench registration failed");
        panel.SetStandardPages({{"Smart", L"Smart!"}});
        panel.SetNativeReader([] { return std::vector<Fmp::NativeSetting>{
            {"Smart","Key1",L"管道自动连接",L"Pipe Auto",true,L"0",L"1",true}, {"Smart","Key2",L"HUD X",L"HUD",false}}; });
        panel.OnOpen();
        const auto draw = [&] {
            panel.Draw(canvas, size.x, size.y, {-100,-100});
            for (const auto& hit : panel.hits_) Require(hit.rect.x >= 0 && hit.rect.y >= 0 &&
                hit.rect.w > 0 && hit.rect.h > 0 && hit.rect.x + hit.rect.w <= panel.panelWidth_ + .01f &&
                hit.rect.y + hit.rect.h <= 640, "a click target escaped the frame");
        };
        const auto click = [&](Target target, int index) {
            Rect box;
            Require(HitOf(panel, target, index, box), "missing workbench target");
            panel.Pointer(ScreenOf(panel, {box.x + box.w/2, box.y + box.h/2}));
        };
        draw();
        Require(a.builds == 0 && b.builds == 0 && panel.changedCount_ == 1, "idle workbench eagerly built consumer pages");
        click(Target::Changes, 1); draw();
        Require(panel.Searching() && panel.rows_.size() == 1 && panel.rows_[0].changed, "incorrect changed-only results");
        Require(panel.rows_[0].text == L"Off  →  On", "default/current toggle comparison not localized");
        panel.Key(PanelKey::Pin);
        panel.Key(PanelKey::Activate); draw();
        Require(panel.StandardMod() == "Smart" && panel.NativeTarget() == L"管道自动连接", "native deep link lost its caption");
        click(Target::Pin, -1);
        panel.Key(PanelKey::Search); draw();
        const auto builds = a.builds;
        panel.SetQuery(L"pIpE 管道"); draw();
        Require(panel.rows_.size() == 1, "multi-word native search failed");
        panel.SetQuery(L"token"); draw();
        Require(panel.rows_.empty(), "masked input indexed");
        panel.Key(PanelKey::Activate);
        Require(panel.Searching(), "empty query activated a hidden result");
        panel.SetQuery(L"Alpha reset"); draw();
        Require(panel.rows_.size() == 1 && panel.rows_[0].route.type == FMP_BUTTON_ROW,
                "second button missing from search");
        panel.SetQuery(L"Alpha last"); draw();
        Require(panel.rows_.size() == 1 && a.builds == builds, "queries must reuse the catalog");
        panel.Key(PanelKey::Activate); draw();
        Require(panel.rowFirst_ > 0 && panel.Focused(Target::Row, RowIndex(panel, "last")) && !a.events,
                "search should reveal a control without running it");
        panel.Select("First","page"); draw();
        click(Target::Pin, 0); click(Target::Pin, 1);
        panel.Select("Second","page"); draw();
        panel.Key(PanelKey::Next); panel.Key(PanelKey::Pin);
        Require(panel.pins_.size() == 5, "page, setting, button row or toggle pin missing");
        const auto before = a.builds;
        panel.Key(PanelKey::Home); draw(); draw();
        Require(a.builds == before + 1 && panel.rows_[1].label == L"Enable monitor", "workbench repeated a build");
        click(Target::Row, 1); draw();
        Require(a.enabled && !b.enabled && panel.rows_[1].value == 1, "wrong owner or failed live toggle readback");
        click(Target::Button, 2); draw();
        Require(a.last == "once" && a.events == 2 && !b.events, "grouped action routed to wrong mod");
        click(Target::Row, 4); draw();
        Require(b.enabled && b.events == 1 && panel.Focused(Target::Row,4) == false, "duplicate row ID leaked across pages");
        panel.Key(PanelKey::Activate); draw();
        Require(!b.enabled && a.enabled, "focus restoration failed across identical row IDs");
        a.available = false;
        panel.Refresh("First","page"); draw();
        Require(panel.rows_[1].disabled && panel.rows_[1].link, "temporarily missing control still active");
        a.available = true;
        panel.Refresh("First","page"); draw();
        Require(panel.rows_[1].Actionable(), "restored control still missing");
        Require(panel.Unregister("First","page") == FMP_OK, "unregister failed"); draw();
        Require(panel.rows_[1].disabled && panel.rows_[2].disabled && a.events == 2, "a stale route remained live");
        Require(panel.Register(&first) == FMP_OK, "reregister failed"); draw();
        Require(panel.rows_[1].Actionable(), "reregistration did not restore pin");
        click(Target::Pin, 1); draw();
        Require(panel.pins_.size() == 4, "unpin failed");
        panel.Key(PanelKey::Search); draw();
        panel.Key(PanelKey::Back); draw();
        Require(panel.current_ == Panel::HomePage, "search return state not restored");
        panel.LoadPins(L"First/page/2/same,First/page/2/same,a//2/b,../bad/999/o,Second/page,broken,First/p/1/k");
        Require(panel.pins_.size() == 2 && panel.pins_[0].Encode() == "First/page/2/same", "pin decoding or dedup failed");
        panel.Select("FactoryModPanel", "display"); draw();
        click(Target::Row, RowIndex(panel, "home")); draw();
        panel.Select("First", "page"); draw();
        panel.OnClose(); panel.OnOpen(); panel.OnShortcutOpen(); draw();
        Require(panel.current_ == Panel::HomePage, "workbench-on-shortcut preference lost");
        for (int scale : {85, 100, 125}) {
            panel.scalePercent_ = scale;
            draw();
            Require(panel.frame_.x > 0 && panel.frame_.y > 0 && panel.frame_.x + panel.frame_.w < size.x &&
                    panel.frame_.y + panel.frame_.h < size.y, "user scale overflows viewport");
        }
        panel.Clear();
    }
}

void CheckControls() {
    using Fmp::PanelKey;
    namespace C = FmpClient::Controls;
    struct Values { double units = 10; int mode = 0; std::wstring input; };
    const auto build = [](void* data, const FmpWriter* writer) {
        auto& values = *static_cast<Values*>(data);
        FmpClient::Form f(writer);
        auto step = C::Stepper("units", L"Units", values.units, 0, 10, 3, L" kg");
        const wchar_t* modes[]{L"A", L"B", L"C"};
        auto choice = C::Segmented("mode", L"Mode", modes, 3, values.mode);
        Require(f.Pair(step, step) == FMP_INVALID_ARGUMENT, "duplicate ID accepted");
        Require(f.Pair(step, choice) == FMP_OK, "a rejected pair left half a row");
        auto legacy = C::Input("input", L"Input", values.input.c_str(), 20);
        legacy.size = offsetof(FmpRow, buttons);
        Require(f.Pair(legacy, C::Progress(L"Charge", .5, L"50%")) == FMP_OK, "v2 input prefix rejected");
        auto old = C::Button("old", L"Old button", L"Run");
        old.size = offsetof(FmpRow, text);
        Require(f.Add(old) == FMP_OK, "v1 button prefix rejected");
        FmpButton actions[]{{"a", L"A", false}, {"b", L"B", true}};
        auto group = C::Row(FMP_BUTTON_ROW, nullptr, L"Actions");
        group.size = offsetof(FmpRow, unit);
        group.buttons = actions;
        group.button_count = 2;
        Require(f.Add(group) == FMP_OK, "0.1.7 button row prefix rejected");
        for (int i = 0; i < 32; ++i) Require(f.Pair(C::Text(L"Left"), C::Text(L"Right")) == FMP_OK, "text pair rejected");
    };
    const auto event = [](void* data, const FmpEvent* e) {
        auto& values = *static_cast<Values*>(data);
        if (e->type == FMP_STEPPER) values.units = e->value;
        if (e->type == FMP_SEGMENTED) values.mode = static_cast<int>(e->value);
        if (e->type == FMP_INPUT) values.input = e->text;
    };
    const Canvas canvas{nullptr, [](void*, Rect, uint32_t, float){}, [](void*, Point, Point, uint32_t, float){},
        [](void*, Point, std::wstring_view, float, uint32_t){}, [](void*, std::wstring_view s, float sz) {
            return Point{static_cast<float>(s.size()) * sz * .5f, sz};
        }};
    struct Hairline { float minWidth = 100; int edges{}; } stroke;
    Canvas fractional = canvas;
    fractional.context = &stroke;
    fractional.pixelsPerUnit = .8f;
    fractional.rect = [](void* state, Rect rect, uint32_t, float) {
        auto& sample = *static_cast<Hairline*>(state);
        sample.minWidth = std::min({sample.minWidth, rect.w, rect.h});
        ++sample.edges;
    };
    Fmp::Outline(fractional, {4, 46, 174, 29}, Fmp::Ink);
    Require(stroke.edges == 4 && stroke.minWidth * fractional.pixelsPerUnit >= 1,
            "all four edges must survive physical pixel rounding below 100% scale");
    for (Point size : {Point{1280,720}, Point{1440,900}, Point{2560,1080}, Point{3840,2160}, Point{1080,2340}}) {
        Values values;
        Panel panel;
        panel.Configure(L"", L"en", L"");
        FmpPage page{sizeof(page), "Probe", "pair", "Probe", L"Probe", L"Controls", nullptr, 0, 0, &values, build, event};
        Require(panel.Register(&page) == FMP_OK, "registration failed");
        Require(panel.Select("Probe", "pair") == FMP_OK, "open the contributed page");
        panel.OnOpen();
        const auto drawAt = [&](Point viewport) {
            panel.Draw(canvas, viewport.x, viewport.y, {-10, -10});
            const Rect frame = panel.frame_;
            const float width = std::min(840.0f * panel.scale_, viewport.x - 32 * panel.scale_);
            Require(std::abs(frame.w - width) < .01f && std::abs(2 * frame.x + frame.w - viewport.x) < .01f,
                    "native, contributed and settings pages must share the same horizontal edges");
            Require(std::abs(frame.h - 640 * panel.scale_) < 0.01f &&
                    std::abs(2 * frame.y + frame.h - viewport.y) < 0.01f &&
                    frame.y >= 0 && frame.y + frame.h <= viewport.y,
                    "all pages must share one centered, viewport-scaled height");
        };
        const auto draw = [&] { drawAt(size); };
        const auto click = [&](Panel::Target target, int index, size_t part = 0) {
            for (const auto& hit : panel.hits_) {
                if (hit.target == target && hit.index == index && hit.button == part) {
                    panel.Pointer(ScreenOf(panel, {hit.rect.x + hit.rect.w/2, hit.rect.y + hit.rect.h/2}));
                    return;
                }
            }
            throw std::runtime_error("missing click target");
        };
        draw();
        Require(!panel.failed_ && panel.rows_.size() == 70 && panel.nav_.size() == 2, "home page or pair validation failed");
        Rect selectedNav{};
        Require(HitOf(panel, Panel::Target::Nav, 1, selectedNav), "missing selected navigation row");
        struct BorderSample { std::array<Point, 4> points; std::array<uint32_t, 4> colors{}; };
        BorderSample border{{ScreenOf(panel, {selectedNav.x + 1, selectedNav.y + selectedNav.h / 2}),
                             ScreenOf(panel, {selectedNav.x + selectedNav.w - 1, selectedNav.y + selectedNav.h / 2}),
                             ScreenOf(panel, {selectedNav.x + selectedNav.w / 2, selectedNav.y + 1}),
                             ScreenOf(panel, {selectedNav.x + selectedNav.w / 2, selectedNav.y + selectedNav.h - 1})}};
        Canvas outlined = canvas;
        outlined.context = &border;
        outlined.rect = [](void* context, Rect rect, uint32_t rgb, float) {
            auto& sample = *static_cast<BorderSample*>(context);
            for (size_t i = 0; i < sample.points.size(); ++i)
                if (rect.Contains(sample.points[i])) sample.colors[i] = rgb;
        };
        panel.highContrast_ = true;
        panel.Draw(outlined, size.x, size.y, ScreenOf(panel, {selectedNav.x + 10, selectedNav.y + 10}));
        Require(std::all_of(border.colors.begin(), border.colors.end(), [](uint32_t c) { return c == Fmp::Ink; }),
                "selected sidebar marker covered a side of its hover outline");
        panel.highContrast_ = false;
        click(Panel::Target::Step, 0);
        draw();
        Require(values.units == 9, "step down from a partial final step");
        panel.Key(PanelKey::Right);
        draw();
        Require(values.units == 10, "step up to maximum");
        click(Panel::Target::Segment, 1, 2);
        draw();
        Require(values.mode == 2, "right-hand segment event");
        panel.Key(PanelKey::Next);
        panel.Key(PanelKey::Activate);
        panel.Character(L'X');
        panel.Refresh("Probe", "pair");
        draw();
        Require(panel.IsEditing(), "refresh interrupted input");
        panel.Key(PanelKey::Activate);
        draw();
        Require(values.input == L"X", "Enter did not submit input");
        panel.Wheel(ScreenOf(panel, {500,350}), 99);
        draw();
        const int first = panel.rowFirst_;
        Require(first > 0 && panel.rows_[first].pairStart, "scroll split a pair");
        click(Panel::Target::Settings, 0);
        draw();
        Require(panel.IsSettings(panel.current_) && std::none_of(panel.hits_.begin(), panel.hits_.end(),
            [](const Panel::Hit& hit) { return hit.target == Panel::Target::Nav; }), "settings leaked mod navigation");
        const auto& dim = panel.rows_[RowIndex(panel, "dim")];
        const auto& contrast = panel.rows_[RowIndex(panel, "contrast")];
        Require(dim.pairStart && contrast.paired && dim.labelX - dim.fieldX - dim.fieldWidth == 8,
                "related switches should share a line with the label next to its checkbox");
        const int slider = RowIndex(panel, "transparency");
        Rect box{};
        Require(slider >= 0 && HitOf(panel, Panel::Target::Row, slider, box), "missing transparency slider");
        const Rect track = Fmp::Track(panel.rows_[slider].ControlBox(box));
        const Point endpoint = ScreenOf(panel, {track.x + track.w, track.y});
        panel.Pointer(endpoint);
        panel.Draw(canvas, size.x, size.y, endpoint);
        Require(panel.BackgroundAlpha() == 0 && panel.transparency_ == 0, "drag preview must precede commit");
        panel.Pointer(endpoint, false);
        draw();
        Require(panel.transparency_ == 100, "transparency was not committed");
        const int hotkey = RowIndex(panel, "hotkey");
        click(Panel::Target::Row, hotkey);
        draw();
        Require(panel.IsCapturingKey() && !panel.CaptureKey(0x11) && !panel.CaptureKey(0x1b), "modifier and Esc cannot be primary keys");
        panel.Key(PanelKey::Back);
        Require(!panel.IsCapturingKey() && panel.OpenShortcut() == FmpKeys::DefaultPanel, "Esc changed the previous binding");
        panel.Key(PanelKey::Activate);
        panel.Refresh("FactoryModPanel", "display");
        draw();
        const uint32_t chord = FMP_KEY_CTRL | FMP_KEY_SHIFT | 'K';
        Require(panel.CaptureKey(chord) && panel.OpenShortcut() == chord &&
                FmpKeys::Parse(L"shift+ctrl+k") == chord && FmpKeys::Format(chord) == L"Ctrl + Shift + K",
                "key capture, refresh and chord serialization failed");
        Require(FmpKeys::Parse(L"Alt + `") == FmpKeys::DefaultPanel && FmpKeys::Parse(L"F7") == 0x76 &&
                !FmpKeys::Parse(L"Ctrl+Ctrl+K") && !FmpKeys::Parse(L"Alt+"), "invalid or legacy chord parsing");
        draw();
        const int language = RowIndex(panel, "language");
        click(Panel::Target::Row, language);
        draw();
        Require(HitOf(panel, Panel::Target::Row, language, box), "missing choice field");
        const Rect field = panel.rows_[language].ControlBox(box);
        Require(HitOf(panel, Panel::Target::Option, panel.optionFirst_, box), "language options were not shown");
        struct MenuPaint { int layer{}, background{}, options{}; float opacity{}; } paint;
        Canvas layers = canvas;
        layers.context = &paint;
        layers.nextLayer = [](void* state) { ++static_cast<MenuPaint*>(state)->layer; };
        layers.rect = [](void* state, Rect, uint32_t ink, float opacity) {
            auto& record = *static_cast<MenuPaint*>(state);
            if (ink == Fmp::Side && record.layer > 0) {
                record.background = record.layer;
                record.opacity = opacity;
            }
        };
        layers.text = [](void* state, Point, std::wstring_view, float, uint32_t) {
            auto& record = *static_cast<MenuPaint*>(state);
            if (record.layer > record.background) record.options = record.layer;
        };
        panel.Draw(layers, size.x, size.y, {-1, -1});
        Require(paint.background > 0 && paint.options > paint.background && paint.opacity == 1,
                "dropdown background must cover page text even with full panel transparency");
        for (const auto& hit : panel.hits_) {
            if (hit.target != Panel::Target::Option) continue;
            Require(hit.rect.y >= panel.bodyArea_.y && hit.rect.y + hit.rect.h <= panel.bodyArea_.y + panel.bodyArea_.h &&
                    (hit.rect.y >= field.y + field.h || hit.rect.y + hit.rect.h <= field.y),
                    "a popup option obscures its field or escapes the content viewport");
        }
        panel.Key(PanelKey::Back);
        panel.Key(PanelKey::Back);
        draw();
        Require(!panel.IsSettings(panel.current_) && panel.rowFirst_ == first, "Back lost page or scroll position");
        panel.SetStandardPages({{"ConfigTest", L"Standard configuration"}, {"TinyConfig", L"Two settings"}});
        Require(panel.Select("FactoryModPanel.SML", "ConfigTest") == FMP_OK, "missing SML configuration page");
        draw();
        const Rect editor = panel.EditorBounds();
        struct BackgroundSample { Point center; int fills{}; float alpha{}; };
        BackgroundSample sample{{editor.x + editor.w / 2, editor.y + editor.h / 2}};
        Canvas measured = canvas;
        measured.context = &sample;
        measured.rect = [](void* context, Rect rect, uint32_t color, float opacity) {
            auto& result = *static_cast<BackgroundSample*>(context);
            if (color == Fmp::PanelBodyColor && rect.Contains(result.center)) {
                ++result.fills;
                result.alpha = opacity;
            }
        };
        panel.transparency_ = 20;
        panel.Draw(measured, size.x, size.y, {-1, -1});
        Require(sample.fills == 1 && std::abs(sample.alpha - 0.8f) < 0.001f,
                "the native configuration editor needs the same background opacity as the panel");
        Require(panel.Select("FactoryModPanel.SML", "TinyConfig") == FMP_OK, "short SML page unavailable");
        draw();
        Require(panel.EditorBounds().y == editor.y && panel.EditorBounds().h == editor.h,
                "switching native editors moved their viewport");

        page.page_id = "status";
        page.build = [](void*, const FmpWriter* writer) {
            FmpClient::Form form(writer);
            form.Pair(C::Text(L"Elapsed", L"0.03 min"), C::Text(L"Average speed", L"+128.69×"));
            const std::wstring detail(240, L'界');
            form.Text(L"Details", detail.c_str());
        };
        Require(panel.Register(&page) == FMP_OK && panel.Select("Probe", "status") == FMP_OK, "status page unavailable");
        draw();
        Require(panel.rows_[0].inlineValue && panel.rows_[1].inlineValue && panel.LineHeight(0) <= 34,
                "paired readouts should fit in one text line without a control rail");
        const auto& readout = panel.rows_[0];
        Require(std::abs(readout.valueX - readout.labelX - Fmp::TextWidth(canvas, readout.label, Fmp::LabelSize) - 12) < 0.01f,
                "a short readout should follow its label at a reading distance");
        const auto& lines = panel.rows_[2].detailLines;
        size_t visible = 0;
        for (const auto& line : lines) visible += line.size();
        Require(lines.size() > 1 && visible == 240 && panel.LastFirstRow() == 0,
                "a short status page should show its entire translated detail without scrolling");
        page.page_id = "empty";
        page.build = [](void*, const FmpWriter*) {};
        Require(panel.Register(&page) == FMP_OK && panel.Select("Probe", "empty") == FMP_OK, "empty page unavailable");
        draw();
        Require(panel.rows_.empty() && panel.LastFirstRow() == 0, "empty page unexpectedly scrolls");
        drawAt({800, 600});
        draw();
        page.page_id = "long";
        page.build = [](void*, const FmpWriter* writer) {
            const std::wstring label(192, L'界'), detail(320, L'界');
            auto left = C::Toggle("long", label.c_str(), false);
            left.description = detail.c_str();
            FmpClient::Form(writer).Pair(left, C::Toggle("small", L"Short", true));
        };
        panel.Register(&page);
        panel.Select("Probe", "long");
        Canvas wide = canvas;
        wide.measure = [](void*, std::wstring_view s, float sz) {
            return Point{static_cast<float>(s.size()) * sz, sz};
        };
        panel.Draw(wide, 1080, 2340, {-10,-10});
        Require(!panel.rows_[0].pairStart && HitOf(panel, Panel::Target::Row, 0, box),
                "a tall translated pair must reflow rather than disappear");
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--check") {
        wchar_t executable[MAX_PATH]{};
        GetModuleFileNameW(nullptr, executable, MAX_PATH);
        const auto localeDir = std::filesystem::path(executable).parent_path().parent_path().parent_path() / L"Localization";
        try { CheckControls(); CheckWorkbench(); CheckPrompts(localeDir.wstring()); }
        catch (const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
        std::puts("PASS: neutral palette, localized caption/key pairs, shortcut before first paint, viewport bounds at 85/100/125%");
        std::puts("PASS: workbench, live cross-mod events, refresh and unregister, pins, private input exclusion, native and control search");
        std::puts("PASS: stable frame, opaque layered dropdowns, shortcut recording and legacy settings, embedded viewport, keyboard, pointer, scrolling, translated text and transparency");
        return 0;
    }
    GdiplusStartupInput startup;
    ULONG_PTR token = 0;
    GdiplusStartup(&token, &startup, nullptr);
    const std::filesystem::path out = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path("preview");
    std::filesystem::create_directories(out);
    wchar_t module[MAX_PATH]{};
    GetModuleFileNameW(nullptr, module, MAX_PATH);
    const std::wstring localization =
        (std::filesystem::path(module).parent_path().parent_path().parent_path() / L"Localization").wstring();
    const std::vector<Scenario> scenarios = Scenarios();
    const std::string filter = argc > 2 ? argv[2] : "";
    for (const Scenario& scenario : scenarios) {
        if (!filter.empty() && scenario.name.find(filter) == std::string::npos) continue;
        Render(scenario, out, localization);
    }
    GdiplusShutdown(token);
    return 0;
}
