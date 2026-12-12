#include "Panel.h"
#include "PanelPlatform.h"
#include <algorithm>
#include <charconv>
#include <sstream>

namespace Fmp {

std::string Panel::Route::Encode() const {
    auto key = mod + "/" + page;
    if (!control.empty()) key += "/" + std::to_string(type) + "/" + control;
    return key;
}

void Panel::LoadPins(const std::wstring& encoded) {
    pins_.clear();
    if (encoded.size() > 12288) return;
    std::string ascii;
    for (const auto ch : encoded) ascii.push_back(ch <= 127 ? static_cast<char>(ch) : '?');
    std::istringstream records(ascii);
    const auto valid = [](const std::string& token) {
        return !token.empty() && token.size() <= 96 &&
            token.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") == std::string::npos;
    };
    for (std::string line; pins_.size() < PinLimit && std::getline(records, line, ',');) {
        std::istringstream fields(line);
        Route route;
        if (!std::getline(fields, route.mod, '/') || !std::getline(fields, route.page, '/') ||
            !valid(route.mod) || !valid(route.page) || route.mod == "FactoryModPanel") continue;
        std::string type;
        if (std::getline(fields, type, '/')) {
            const auto parsed = std::from_chars(type.data(), type.data() + type.size(), route.type);
            if (parsed.ec != std::errc{} || parsed.ptr != type.data() + type.size() ||
                route.type < FMP_TEXT || route.type > FMP_KEYBIND || route.type == FMP_PROGRESS ||
                (route.type == FMP_TEXT) != (route.mod == "FactoryModPanel.SML") ||
                !std::getline(fields, route.control) || !valid(route.control)) continue;
        }
        if (route.Encode() == line && !IsPinned(route)) pins_.push_back(std::move(route));
    }
}

Panel::Route Panel::PageRoute(int index) const {
    if (index < 0 || IsSettings(index)) return {};
    const auto& page = pages_[index];
    return {page.mod, page.id, {}, 0};
}

bool Panel::IsPinned(const Route& route) const {
    return std::find(pins_.begin(), pins_.end(), route) != pins_.end();
}

void Panel::TogglePin(Route route) {
    if (route.Empty()) return;
    pinLimitReached_ = false;
    const auto found = std::find(pins_.begin(), pins_.end(), route);
    if (found != pins_.end()) {
        pins_.erase(found);
        Play(Sound::SwitchOff);
    } else if (pins_.size() < PinLimit) {
        pins_.push_back(std::move(route));
        Play(Sound::SwitchOn);
    } else {
        pinLimitReached_ = true;
        return;
    }
    if (current_ == HomePage) {
        focus_.reset();
        hits_.clear();
        dirty_ = true;
    }
    SaveSettings();
}

void Panel::InvalidateCatalog() {
    index_.clear();
    catalogDirty_ = true;
    if (current_ < 0) dirty_ = true;
}

std::wstring Panel::Readout(const NativeSetting& entry) const {
    const auto display = [&](const std::wstring& value) -> std::wstring {
        if (entry.boolean) return Text(value == L"1" ? "row.on" : "row.off");
        return value;
    };
    if (entry.now.empty()) return {};
    if (!entry.changed) return display(entry.now);
    return display(entry.before) + L"  →  " + display(entry.now);
}

void Panel::AddLink(const Entry& entry, bool missing) {
    Row row;
    row.type = FMP_TEXT;
    row.label = entry.title;
    row.source = entry.source;
    row.text = entry.readout;
    row.route = entry.route;
    row.link = true;
    row.disabled = missing;
    row.changed = entry.changed;
    rows_.push_back(std::move(row));
}

void Panel::RebuildWorkbench() {
    auto section = [&](const std::wstring& title) {
        Row row;
        row.type = FMP_SECTION;
        row.label = title;
        rows_.push_back(std::move(row));
    };
    // Resolve every reference against today's registration. Build each supplying page at
    // most once, and only when it actually supplies a pinned control.
    std::vector<Route> groups;
    for (const auto& pin : pins_) {
        const Route page{pin.mod, pin.page, {}, 0};
        if (std::find(groups.begin(), groups.end(), page) == groups.end()) groups.push_back(page);
    }
    for (const auto& group : groups) {
        const int page = Find(group.mod.c_str(), group.page.c_str());
        const bool available = page >= 0;
        const std::wstring name = available ? pages_[page].title : std::wstring(group.page.begin(), group.page.end());
        const bool native = group.mod == "FactoryModPanel.SML";
        const auto source = available && !native ? pages_[page].category + L"   /   " + name : name;
        bool built = false, failed = false;
        std::vector<Row> controls;
        for (const auto& pin : pins_) {
            if (pin.mod != group.mod || pin.page != group.page || pin.control.empty() || native) continue;
            if (!built) {
                section(source);
                built = true;
                if (available && pages_[page].build) controls = BuildPage(page, failed);
            }
            auto match = std::find_if(controls.begin(), controls.end(), [&](const Row& row) { return row.route == pin; });
            if (match != controls.end()) {
                match->declaredPair = match->paired = match->pairStart = false;
                rows_.push_back(std::move(*match));
            } else {
                AddLink({pin, Text(failed ? "page.failed" : "bench.unavailable"),
                         std::wstring(pin.control.begin(), pin.control.end()), {}}, true);
            }
        }
    }
    bool links = false;
    for (const auto& pin : pins_) {
        if (!pin.control.empty() && pin.type != FMP_TEXT) continue;
        if (!links) section(Text("bench.links"));
        links = true;
        const int page = Find(pin.mod.c_str(), pin.page.c_str());
        if (page >= 0 && pin.control.empty()) {
            AddLink({pin, pages_[page].title, pages_[page].category, {}});
            continue;
        }
        if (page >= 0) {
            const auto field = std::find_if(native_.begin(), native_.end(), [&](const NativeSetting& entry) {
                return entry.mod == pin.page && entry.key == pin.control;
            });
            if (field != native_.end()) {
                AddLink({pin, field->caption, pages_[page].title, {}, field->changed, Readout(*field)});
                continue;
            }
        }
        AddLink({pin, Text("bench.unavailable"), std::wstring(pin.page.begin(), pin.page.end()), {}}, true);
    }
    if (pins_.empty()) {
        Row guide;
        guide.type = FMP_TEXT;
        guide.label = Text("bench.guide");
        guide.description = Text("bench.tip");
        rows_.push_back(std::move(guide));
    }
    const auto start = rows_.size();
    const auto addPage = [&](int page) {
        if (page < 0 || IsSettings(page) || IsPinned(PageRoute(page))) return;
        if (rows_.size() == start) section(Text(recent_.empty() ? "bench.browse" : "bench.recent"));
        AddLink({PageRoute(page), pages_[page].title, pages_[page].category, {}});
    };
    if (recent_.empty()) {
        for (const auto& item : nav_) {
            addPage(item.page);
            if (rows_.size() >= start + 6) break;
        }
    } else {
        for (const auto& item : recent_) addPage(Find(item.mod.c_str(), item.page.c_str()));
    }
}

void Panel::IndexPages() {
    index_.clear();
    for (int i = 0; i < static_cast<int>(pages_.size()); ++i) {
        const auto& page = pages_[i];
        if (IsSettings(i)) continue;
        const auto key = PageRoute(i);
        const auto owner = page.build ? page.mod : page.id;
        const auto terms = page.category + L" " + page.title + L" " + std::wstring(owner.begin(), owner.end());
        index_.push_back({key, page.title, page.category, Platform::Fold(terms)});
        if (!page.build) {
            for (const auto& field : native_) {
                if (field.mod != page.id) continue;
                index_.push_back({{key.mod, key.page, field.key, FMP_TEXT}, field.caption, page.title,
                    Platform::Fold(terms + L" " + field.caption + L" " + field.path), field.changed, Readout(field)});
            }
            continue;
        }
        bool failed = false;
        for (const Row& row : BuildPage(i, failed)) {
            if (row.route.Empty()) continue;
            std::wstring title = row.label;
            if (!row.button.empty() && row.type == FMP_BUTTON) title += L"  ·  " + row.button;
            std::wstring buttonIds;
            for (const auto& button : row.buttons) {
                title += L"  ·  " + button.text;
                buttonIds += L" " + std::wstring(button.id.begin(), button.id.end());
            }
            const auto& id = row.route.control;
            index_.push_back({row.route, title, page.title,
                Platform::Fold(terms + L" " + title + L" " + std::wstring(id.begin(), id.end()) + buttonIds)});
        }
    }
    std::stable_partition(index_.begin(), index_.end(), [](const Entry& item) { return item.route.control.empty(); });
}

void Panel::OpenSearch(bool changes) {
    if (!Searching()) {
        searchReturn_ = current_;
        searchReturnRow_ = rowFirst_;
        searchReturnNav_ = navFirst_;
        SelectIndex(SearchPage);
        query_.clear();
    }
    changesOnly_ = changes;
    rowFirst_ = 0;
    focus_.reset();
    dirty_ = true;
}

void Panel::SetQuery(std::wstring text) {
    if (!Searching()) return;
    if (text.size() > 128) text.resize(128);
    if (text == query_) return;
    query_ = std::move(text);
    rowFirst_ = 0;
    focus_.reset();
    hits_.clear();
    dirty_ = true;
}

void Panel::RebuildSearch() {
    std::wistringstream input(Platform::Fold(query_));
    std::vector<std::wstring> words;
    for (std::wstring word; input >> word;) words.push_back(word);
    for (const auto& entry : index_) {
        if (changesOnly_ && !entry.changed) continue;
        if (!std::all_of(words.begin(), words.end(), [&](const std::wstring& word) {
                return entry.keywords.find(word) != std::wstring::npos;
            })) continue;
        AddLink(entry);
    }
    if (!rows_.empty()) {
        focus_ = Focus{Target::Link, 0};
        keyboardFocus_ = true;
    }
}

void Panel::Follow(const Route& route) {
    const int page = Find(route.mod.c_str(), route.page.c_str());
    if (page < 0) return;
    Play(Sound::Move);
    SelectIndex(page);
    if (route.control.empty()) return;
    if (route.type == FMP_TEXT) {
        for (const auto& field : native_) {
            if (field.mod == route.page && field.key == route.control) {
                nativeTarget_ = field.caption;
                break;
            }
        }
    } else pending_ = route;
}

}
