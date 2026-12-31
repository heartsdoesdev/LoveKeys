#include "Menu.hpp"
#include "Editor.hpp"
#include "Overlay.hpp"
#include "../Input.hpp"
#include "../Store.hpp"
#include "../core/ColorMath.hpp"
#include "../Fonts.hpp"

#include <Geode/loader/Mod.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

using namespace geode::prelude;

namespace lk::ui {
namespace {

constexpr float kWidth = 460, kHeight = 290;
constexpr float kPageX = 104, kPageY = 10, kPageW = 228, kPageH = 232;
constexpr float kViewX = 340, kViewW = 110;

Color& targetColor(Config& c, int i) {
    switch (i) {
        case 0: return c.keyColor;
        case 1: return c.pressedColor;
        case 2: return c.borderColor;
        case 3: return c.textColor;
        case 4: return c.rainColor;
        default: return c.backColor;
    }
}

struct ThemePreset {
    char const* name;
    Color key, pressed, border, rain, back;
};
constexpr ThemePreset kThemes[] = {
    {"Love Pink", {58, 24, 48}, {255, 79, 176}, {255, 143, 208}, {255, 105, 190}, {24, 8, 20}},
    {"Magenta", {34, 8, 40}, {214, 36, 170}, {240, 100, 230}, {224, 62, 210}, {16, 3, 20}},
    {"Blush", {255, 206, 232}, {255, 79, 160}, {255, 255, 255}, {255, 150, 205}, {255, 235, 246}},
    {"Snow", {30, 28, 36}, {250, 240, 250}, {255, 190, 225}, {255, 214, 236}, {12, 10, 14}},
};

constexpr Color kPalette[] = {
    {255, 79, 176}, {255, 143, 208}, {255, 222, 240}, {214, 36, 170}, {168, 62, 214}, {255, 86, 110},
    {255, 255, 255}, {96, 190, 255}, {96, 232, 180}, {255, 204, 92}, {58, 24, 48}, {12, 8, 14},
};

} // namespace

Menu* Menu::create() {
    auto popup = new Menu();
    if (popup->setup()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool Menu::setup() {
    if (!Popup::init(kWidth, kHeight)) return false;
    // Replace the stock window art and close button with our own.
    m_bgSprite->setVisible(false);
    m_closeBtn->setVisible(false);
    m_closeBtn->setPosition({-2000, -2000});

    auto const win = CCDirector::get()->getWinSize();
    float const scale = std::min({1.f, (win.width - 16) / kWidth, (win.height - 16) / kHeight});

    m_root = CCNode::create();
    m_root->setContentSize({kWidth, kHeight});
    m_root->setAnchorPoint({0.5f, 0.5f});
    m_root->setPosition({kWidth / 2, kHeight / 2});
    m_root->setScale(scale);
    m_mainLayer->addChild(m_root, 5);

    m_root->addChild(panel(kWidth, kHeight, 16));

    auto logo = CCSprite::create("lk-logo.png"_spr);
    if (logo) {
        logo->setScale(30.f / std::max(logo->getContentSize().height, 1.f));
        logo->setPosition({24, kHeight - 23});
        m_root->addChild(logo, 2);
    }
    auto title = label("LoveKeys", 12.f);
    title->setAnchorPoint({0, 0.5f});
    title->setPosition({44, kHeight - 19});
    m_root->addChild(title, 2);
    auto by = label("by Love Studios", 5.f, kPinkLight, false);
    by->setAnchorPoint({0, 0.5f});
    by->setPosition({44, kHeight - 33});
    m_root->addChild(by, 2);

    auto headMenu = CCMenu::create();
    headMenu->setPosition({0, 0});
    auto close = closeButton([this] { this->onClose(nullptr); });
    close->setPosition({kWidth - 20, kHeight - 22});
    headMenu->addChild(close);
    m_root->addChild(headMenu, 3);

    // side bar and preview surfaces
    auto side = card(88, kPageH, 10);
    side->setPosition({10, kPageY});
    m_root->addChild(side, 1);
    auto middle = card(kPageW, kPageH, 10);
    middle->setPosition({kPageX, kPageY});
    m_root->addChild(middle, 1);
    auto view = card(kViewW, kPageH, 10);
    view->setPosition({kViewX, kPageY});
    m_root->addChild(view, 1);

    auto live = label("LIVE PREVIEW", 5.f, kPinkLight);
    live->setPosition({kViewX + kViewW / 2, kPageY + kPageH - 11});
    m_root->addChild(live, 3);
    auto hint = label("press your keys", 4.5f, kPinkPale, false, kViewW - 10);
    hint->setOpacity(150);
    hint->setPosition({kViewX + kViewW / 2, kPageY + 10});
    m_root->addChild(hint, 3);

    m_preview = Visualizer::create();
    m_root->addChild(m_preview, 4);

    m_tabs = CCNode::create();
    m_root->addChild(m_tabs, 3);
    m_page = CCNode::create();
    m_page->setPosition({kPageX, kPageY});
    m_root->addChild(m_page, 3);

    this->buildPage();
    this->fitPreview();
    this->scheduleUpdate();
    return true;
}

void Menu::onEnter() {
    Popup::onEnter();
    overlay::setSuppressed(true);
}

void Menu::onExit() {
    input::cancelCapture();
    store::save();
    overlay::setSuppressed(false);
    Popup::onExit();
}

// Only Escape does anything, so pressing Space or Enter to test a key cannot close the window.
void Menu::keyDown(enumKeyCodes key, double timestamp) {
    if (key == KEY_Escape) FLAlertLayer::keyDown(key, timestamp);
}

void Menu::update(float) {
    if (m_dirty) {
        m_dirty = false;
        this->buildPage();
    }
    this->fitPreview();
}

void Menu::fitPreview() {
    auto const& c = store::config();
    Rect const b = boundsOf(place(c, input::engine().screen));
    float const lane = c.rain ? c.rainLength : 24.f;
    float const needW = std::max(b.w + 16, 30.f);
    float const needH = std::max(b.h + lane + 16, 30.f);
    float const scale = std::min({1.4f, (kViewW - 8) / needW, (kPageH - 40) / needH});
    bool const rise = c.rainDirection == RainDirection::Rise;
    float const bottom = kPageY + 22, top = kPageY + kPageH - 22;
    float const x = kViewX + kViewW / 2 - b.cx() * scale;
    float const y = rise ? bottom + (8 - b.y) * scale : top - (b.top() + 8) * scale;
    m_preview->setScale(scale);
    m_preview->setPosition({x, y});
    m_preview->redraw(c, input::engine());
}

void Menu::buildTabs() {
    m_tabs->removeAllChildren();
    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    m_tabs->addChild(menu);
    static char const* const names[] = {"General", "Keys",  "Colours",   "Font",    "Shape",
                                        "Rainy",   "Counters", "Particles", "Position"};
    for (int i = 0; i < 9; ++i) {
        auto item = button(names[i], 76, 22, m_tab == static_cast<Tab>(i), [this, i] {
            input::cancelCapture();
            m_tab = static_cast<Tab>(i);
            this->refresh();
        });
        item->setPosition({54, kPageY + kPageH - 14 - i * 25.5f});
        menu->addChild(item);
    }
}

void Menu::buildPage() {
    this->buildTabs();
    m_page->removeAllChildren();
    m_pageMenu = CCMenu::create();
    m_pageMenu->setPosition({0, 0});
    m_page->addChild(m_pageMenu, 2);
    switch (m_tab) {
        case Tab::General: this->pageGeneral(); break;
        case Tab::Keys: this->pageKeys(); break;
        case Tab::Colours: this->pageColours(); break;
        case Tab::Font: this->pageFont(); break;
        case Tab::Shape: this->pageShape(); break;
        case Tab::Rainy: this->pageRainy(); break;
        case Tab::Counters: this->pageCounters(); break;
        case Tab::Particles: this->pageParticles(); break;
        case Tab::Position: this->pagePosition(); break;
    }
}

void Menu::add(CCNode* node, float x, float y) {
    node->setPosition({x, y});
    m_page->addChild(node);
}

void Menu::click(CCNode* item, float x, float y) {
    item->setPosition({x, y});
    m_pageMenu->addChild(item);
}

void Menu::rowLabel(std::string const& text, float y) {
    auto node = label(text, 6.f, kPinkPale, false, 82);
    node->setAnchorPoint({0, 0.5f});
    this->add(node, 10, y);
}

void Menu::rowToggle(std::string const& text, float y, bool& value) {
    this->rowLabel(text, y);
    this->click(toggle(value, [&value](bool on) { value = on; }), kPageW - 24, y);
}

void Menu::rowSlider(std::string const& text, float y, float& value, float min, float max, float step,
                     std::string const& suffix, float shownScale) {
    this->rowLabel(text, y);
    auto format = [suffix, shownScale](float v) {
        float const shown = v * shownScale;
        if (std::abs(shown) < 10 && std::abs(shown - std::round(shown)) > 0.01f) {
            return fmt::format("{:.1f}{}", shown, suffix);
        }
        return fmt::format("{}{}", static_cast<int>(std::lround(shown)), suffix);
    };
    auto readout = label(format(value), 5.5f, kWhite, true, 30);
    readout->setAnchorPoint({1, 0.5f});
    this->add(readout, kPageW - 8, y);
    auto slider = Slider::create(88, min, max, step, value, [&value, readout, format](float v) {
        value = v;
        readout->setString(format(v).c_str());
    });
    this->add(slider, 96 + 44, y);
}

void Menu::rowChoice(std::string const& text, float y, std::vector<std::string> const& options,
                     int selected, std::function<void(int)> pick) {
    float const left = text.empty() ? 8.f : 70.f;
    if (!text.empty()) this->rowLabel(text, y);
    float const gap = 3.f;
    float const w = (kPageW - left - 8 - gap * (options.size() - 1)) / options.size();
    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
        auto item = button(options[i], w, 16, i == selected, [this, pick, i] {
            pick(i);
            this->refresh();
        });
        this->click(item, left + w / 2 + i * (w + gap), y);
    }
}

void Menu::pageGeneral() {
    auto& c = store::config();
    this->rowToggle("Visualizer", 214, c.enabled);
    this->rowLabel("Show it in", 190);
    this->rowChoice("", 172, {"Levels", "+ Editor", "Everywhere"}, int(c.showIn),
                    [](int i) { store::config().showIn = static_cast<ShowIn>(i); });

    this->click(button("Layout editor", kPageW - 24, 26, true, [this] { this->openEditor(); }), kPageW / 2, 130);

    auto note = label("Drag, align and save your layout.", 4.8f, kPinkLight, false, kPageW - 16);
    this->add(note, kPageW / 2, 108);

    this->rowLabel("Reset", 74);
    this->click(button("Reset all settings", kPageW - 24, 22, false, [this] {
        createQuickPopup("LoveKeys", "Reset every LoveKeys setting to its default?", "Keep", "Reset",
            [self = Ref(this)](FLAlertLayer*, bool reset) {
                if (!reset) return;
                store::resetAll();
                input::engine().reset();
                self->m_selectedKey = 0;
                self->refresh();
            });
    }), kPageW / 2, 52);

    auto saved = label("Settings save automatically.", 4.8f, kPinkPale, false);
    saved->setOpacity(150);
    this->add(saved, kPageW / 2, 16);
}

void Menu::toggleKey(int code) {
    auto& keys = store::config().keys;
    auto it = std::find_if(keys.begin(), keys.end(), [&](auto const& k) { return k.code == code; });
    if (it == keys.end()) {
        if (keys.size() >= kMaxKeys) return;
        keys.push_back({code});
        m_selectedKey = static_cast<int>(keys.size()) - 1;
    } else {
        keys.erase(it);
        input::engine().states.erase(code);
        m_selectedKey = 0;
    }
}

void Menu::pageKeys() {
    auto& c = store::config();
    auto has = [&](int code) {
        return std::any_of(c.keys.begin(), c.keys.end(),
                           [&](auto const& k) { return k.code == code && k.enabled; });
    };
    auto chip = [&](int code, std::string const& text, float x, float y, float w) {
        this->click(button(text, w, 15, has(code), [this, code] {
            this->toggleKey(code);
            this->refresh();
        }), x, y);
    };

    // tap-to-select keyboard
    char const* const rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    float const indent[] = {0, 0, 10.5f, 31.5f};
    for (int r = 0; r < 4; ++r) {
        for (int i = 0; rows[r][i]; ++i) {
            char const ch = rows[r][i];
            chip(ch, std::string(1, ch), 19.5f + indent[r] + i * 21.f, 221 - r * 17.f, 19);
        }
    }
    chip(0xA0, "SHIFT", 24, 153, 30);
    chip(0xA2, "CTRL", 56, 153, 30);
    chip(0x20, "SPACE", 105, 153, 62);
    chip(0x25, "<", 148, 153, 17);
    chip(0x26, "^", 167, 153, 17);
    chip(0x28, "v", 186, 153, 17);
    chip(0x27, ">", 205, 153, 17);
    chip(kMouseLeft, "LMB", 24, 136, 30);
    chip(kMouseRight, "RMB", 56, 136, 30);

    bool const waiting = input::capturing();
    this->click(button(waiting ? "Press a key...  (Esc cancels)" : "Add any other key", 142, 15, waiting,
        [this, self = Ref(this)] {
            if (input::capturing()) {
                input::cancelCapture();
            } else {
                input::capture([this, self](int code) {
                    if (code != 0) {
                        auto& keys = store::config().keys;
                        bool const present = std::any_of(keys.begin(), keys.end(),
                            [&](auto const& k) { return k.code == code; });
                        if (!present) this->toggleKey(code);
                    }
                    this->refresh();
                });
            }
            this->refresh();
        }), 149, 136);

    // ready-made sets
    auto const& sets = presets();
    for (size_t i = 0; i < sets.size(); ++i) {
        float const x = 34.5f + (i % 4) * 53.f, y = 114 - (i / 4) * 18.f;
        this->click(button(sets[i].name, 50, 15, false, [this, i] {
            auto& config = store::config();
            auto const& set = presets()[i];
            config.customLayout = false; // a new set of keys starts from its own arrangement
            config.placements.clear();
            config.keys.clear();
            for (int code : set.codes) config.keys.push_back({code});
            config.arrangement = set.arrangement;
            m_selectedKey = 0;
            input::engine().reset();
            this->refresh();
        }), x, y);
    }
    this->click(button("Defaults", 50, 15, false, [this] {
        store::resetKeys();
        input::engine().reset();
        m_selectedKey = 0;
        this->refresh();
    }), 34.5f + 3 * 53.f, 96);

    // per-key label, visibility and removal
    if (c.keys.empty()) {
        this->add(label("No keys selected yet.", 6.f, kPinkPale, false), kPageW / 2, 50);
        return;
    }
    int const count = static_cast<int>(c.keys.size());
    m_selectedKey = std::clamp(m_selectedKey, 0, count - 1);
    auto& key = c.keys[m_selectedKey];

    this->click(button("<", 18, 18, false, [this, count] {
        m_selectedKey = (m_selectedKey + count - 1) % count;
        this->refresh();
    }), 20, 68);
    this->add(label(fmt::format("{}  ({}/{})", autoLabel(key.code), m_selectedKey + 1, count), 6.f,
                    kWhite, true, 150), kPageW / 2, 68);
    this->click(button(">", 18, 18, false, [this, count] {
        m_selectedKey = (m_selectedKey + 1) % count;
        this->refresh();
    }), kPageW - 20, 68);

    this->rowLabel("Custom label", 45);
    auto box = card(120, 20, 6);
    this->add(box, 96, 35);
    auto field = TextInput::create(120, "auto", "lk-medium.fnt"_spr);
    field->getBGSprite()->setVisible(false);
    field->setCommonFilter(CommonFilter::Any);
    field->setMaxCharCount(kMaxLabel);
    field->setString(key.label, false);
    field->setScale(.8f);
    int const index = m_selectedKey;
    field->setCallback([index](std::string const& value) {
        auto& keys = store::config().keys;
        if (index < static_cast<int>(keys.size())) keys[index].label = value;
    });
    this->add(field, 156, 45);

    this->rowLabel("Shown", 17);
    this->click(toggle(key.enabled, [this, index](bool on) {
        auto& keys = store::config().keys;
        if (index < static_cast<int>(keys.size())) {
            keys[index].enabled = on;
            if (!on) input::engine().states.erase(keys[index].code);
        }
        this->refresh();
    }), 62, 17);
    this->click(button("Remove key", 70, 16, false, [this, code = key.code] {
        this->toggleKey(code);
        this->refresh();
    }), kPageW - 43, 17);
}

void Menu::pageColours() {
    auto& c = store::config();
    static char const* const names[] = {"Key", "Pressed", "Border", "Text", "Rain", "Backplate"};
    for (int i = 0; i < 6; ++i) {
        float const x = 41.f + (i % 3) * 73.f, y = 217 - (i / 3) * 20.f;
        this->click(button(names[i], 68, 17, i == m_colorTarget, [this, i] {
            m_colorTarget = i;
            this->refresh();
        }), x, y);
    }

    Color const current = targetColor(c, m_colorTarget);
    for (int i = 0; i < 12; ++i) {
        float const x = 24.f + (i % 6) * 36.f, y = 172 - (i / 6) * 22.f;
        this->click(swatch(kPalette[i], 17, kPalette[i] == current, [this, i] {
            targetColor(store::config(), m_colorTarget) = kPalette[i];
            // choosing a backplate colour is pointless while it is invisible
            if (m_colorTarget == 5 && store::config().backOpacity <= 0) store::config().backOpacity = .6f;
            this->refresh();
        }), x, y);
    }

    toHsv(current, m_hue, m_sat, m_val);
    // The gradients depend on each other, so every change repaints all three.
    auto sliders = std::make_shared<std::vector<Slider*>>();
    auto apply = [this, sliders] {
        targetColor(store::config(), m_colorTarget) = fromHsv(m_hue, m_sat, m_val);
        for (auto slider : *sliders) slider->repaint();
    };
    struct Channel { char const* name; float* value; float y; };
    Channel const channels[] = {{"Hue", &m_hue, 119}, {"Saturation", &m_sat, 97}, {"Brightness", &m_val, 75}};
    for (int i = 0; i < 3; ++i) {
        this->rowLabel(channels[i].name, channels[i].y);
        float* value = channels[i].value;
        auto slider = Slider::create(130, 0.f, 1.f, 0.f, *value, [value, apply](float v) {
            *value = v;
            apply();
        });
        slider->setTrack([this, i](float t) {
            if (i == 0) return rgba(fromHsv(t, 1.f, 1.f));
            if (i == 1) return rgba(fromHsv(m_hue, t, 1.f));
            return rgba(fromHsv(m_hue, m_sat, t));
        });
        this->add(slider, 148, channels[i].y);
        sliders->push_back(slider);
    }

    this->rowLabel("Themes", 49);
    for (int i = 0; i < 4; ++i) {
        this->click(button(kThemes[i].name, 50, 18, false, [this, i] {
            auto& config = store::config();
            auto const& t = kThemes[i];
            config.keyColor = t.key;
            config.pressedColor = t.pressed;
            config.borderColor = t.border;
            config.rainColor = t.rain;
            config.backColor = t.back;
            config.textColor = i == 2 ? Color{92, 16, 60} : Color{255, 255, 255};
            this->refresh();
        }), 34.5f + i * 53.f, 27);
    }
}

void Menu::pageFont() {
    auto& c = store::config();
    auto const entries = fonts::list();
    constexpr int kPerPage = 8;
    int const pages = std::max(1, (static_cast<int>(entries.size()) + kPerPage - 1) / kPerPage);
    m_fontPage = std::clamp(m_fontPage, 0, pages - 1);

    for (int slot = 0; slot < kPerPage; ++slot) {
        int const index = m_fontPage * kPerPage + slot;
        if (index >= static_cast<int>(entries.size())) break;
        auto const& entry = entries[index];
        this->click(button(entry.name, 103, 16, entry.id == c.font, [this, id = entry.id] {
            if (!fonts::isGameFont(id) && !fonts::face(id)) {
                Notification::create("That font could not be loaded", NotificationIcon::Error)->show();
                return;
            }
            store::config().font = id;
            this->refresh();
        }), 60.f + (slot % 2) * 108.f, 219 - (slot / 2) * 18.f);
    }
    if (pages > 1) {
        this->click(button("<", 16, 14, false, [this, pages] {
            m_fontPage = (m_fontPage + pages - 1) % pages;
            this->refresh();
        }), 84, 147);
        this->add(label(fmt::format("{}/{}", m_fontPage + 1, pages), 5.f), kPageW / 2, 147);
        this->click(button(">", 16, 14, false, [this, pages] {
            m_fontPage = (m_fontPage + 1) % pages;
            this->refresh();
        }), 144, 147);
    }

    bool const imported = c.font.starts_with("file:");
    this->click(button("Import font", 82, 18, true, [this] { this->importFont(); }), 49, 127);
    this->click(button("Folder", 58, 18, false, [] {
        fonts::folder(); // creates it
        geode::utils::file::openFolder(Mod::get()->getSaveDir() / "fonts");
    }), 124, 127);
    this->click(button(imported ? "Remove" : "Rescan", 62, 18, false, [this, imported] {
        if (imported) {
            fonts::removeImported(store::config().font);
            store::config().font = "poppins";
        } else {
            fonts::invalidate();
        }
        this->refresh();
    }), 190, 127);

    this->rowSlider("Letter size", 103, c.textScale, 0.5f, 1.8f, 0.05f, "%", 100);
    this->rowSlider("Outline", 82, c.outline, 0, 1, 0.05f, "%", 100);

    this->rowLabel("Outline colour", 61);
    constexpr Color kOutlines[] = {{70, 8, 44}, {0, 0, 0}, {255, 255, 255}, {255, 79, 176}, {96, 190, 255}};
    for (int i = 0; i < 5; ++i) {
        this->click(swatch(kOutlines[i], 13, kOutlines[i] == c.outlineColor, [this, color = kOutlines[i]] {
            auto& config = store::config();
            config.outlineColor = color;
            if (config.outline <= 0) config.outline = 0.4f; // a colour with no outline shows nothing
            this->refresh();
        }), 122.f + i * 22.f, 61);
    }
    this->rowToggle("Shadow", 40, c.shadow);

    auto note = label(fonts::isGameFont(c.font) ? "GD Pusab has its own outline."
                                                : "Import .ttf or .otf files you trust.",
                      4.5f, kPinkPale, false, kPageW - 16);
    note->setOpacity(150);
    this->add(note, kPageW / 2, 16);
}

void Menu::importFont() {
    using namespace geode::utils;
    file::FilePickOptions options;
    options.filters = {{"Fonts", {"*.ttf", "*.otf"}}};
    // The picker answers later, so keep the window alive until it does.
    geode::async::spawn(file::pick(file::PickMode::OpenFile, options), [this, self = Ref(this)](auto result) {
        if (result.isErr()) {
            Notification::create("The file picker could not open", NotificationIcon::Error)->show();
            return;
        }
        auto const picked = result.unwrap();
        if (!picked) return; // cancelled
        std::string error;
        auto const id = fonts::importFile(std::filesystem::path(picked->native()), error);
        if (id.empty()) {
            Notification::create(error.c_str(), NotificationIcon::Error)->show();
            return;
        }
        store::config().font = id;
        store::save();
        Notification::create("Font imported", NotificationIcon::Success)->show();
        this->refresh();
    });
}

void Menu::openEditor() {
    store::save();
    if (auto screen = Editor::create([self = Ref(this)] { self->refresh(); })) screen->show();
}

void Menu::pageCounters() {
    auto& c = store::config();
    this->rowLabel("On each key", 217);
    this->rowChoice("", 199, {"Nothing", "CPS", "Clicks"}, int(c.keyCounter),
                    [](int i) { store::config().keyCounter = static_cast<KeyCounter>(i); });
    this->rowToggle("Total CPS", 172, c.totalCps);
    this->rowToggle("Max CPS", 149, c.maxCps);
    this->rowToggle("Total clicks", 126, c.clicks);
    this->rowLabel("Start over", 101);
    this->rowChoice("", 83, {"Each attempt", "Each level", "By hand"}, int(c.counterReset),
                    [](int i) { store::config().counterReset = static_cast<CounterReset>(i); });
    this->click(button("Reset counters now", kPageW - 24, 22, false, [] { input::engine().stats.reset(); }),
                kPageW / 2, 52);
    auto note = label("Move the counter boxes in the layout editor.", 4.8f, kPinkPale, false, kPageW - 16);
    note->setOpacity(160);
    this->add(note, kPageW / 2, 22);
}

void Menu::pageShape() {
    auto& c = store::config();
    this->rowSlider("Key size", 217, c.keySize, 18, 70, 1);
    if (c.customLayout) {
        this->rowLabel("Spacing", 194);
        this->add(label("Set in the layout editor", 5.f, kPinkLight, false, 118), 156, 194);
    } else {
        this->rowSlider("Spacing", 194, c.spacing, 0, 30, 1);
    }
    this->rowSlider("Rounded corners", 171, c.corner, 0, 0.5f, 0.02f, "%", 200);
    this->rowSlider("Border", 148, c.borderWidth, 0, 5, 0.2f);
    this->rowSlider("Key opacity", 125, c.keyOpacity, 0.05f, 1, 0.01f, "%", 100);
    this->rowSlider("Backplate", 102, c.backOpacity, 0, 1, 0.01f, "%", 100);
    this->rowToggle("Gloss shine", 76, c.gloss);
    this->rowToggle("Glow", 52, c.glow);
    this->rowSlider("Glow strength", 27, c.glowStrength, 0, 1, 0.01f, "%", 100);
}

void Menu::pageRainy() {
    auto& c = store::config();
    this->rowToggle("Rainy trails", 219, c.rain);
    this->rowChoice("Direction", 198, {"Rise", "Fall"}, int(c.rainDirection),
                    [](int i) { store::config().rainDirection = static_cast<RainDirection>(i); });
    this->rowChoice("Trail", 178, {"Solid", "Fade", "Neon"}, int(c.trail),
                    [](int i) { store::config().trail = static_cast<TrailStyle>(i); });
    this->rowSlider("Rain speed", 156, c.rainSpeed, 30, 600, 5);
    this->rowSlider("Trail length", 135, c.rainLength, 20, 320, 5);
    this->rowSlider("Trail width", 114, c.rainWidth, 0.15f, 1, 0.01f, "%", 100);
    this->rowSlider("Trail opacity", 93, c.rainOpacity, 0.05f, 1, 0.01f, "%", 100);
    this->rowSlider("Animation speed", 72, c.animSpeed, 0.25f, 3, 0.05f, "%", 100);
    this->rowSlider("Intensity", 51, c.intensity, 0, 2, 0.05f, "%", 100);
    this->rowToggle("Press ripple", 28, c.ripple);
    auto note = label("Trail colour is on the Colours tab.", 4.5f, kPinkPale, false);
    note->setOpacity(140);
    this->add(note, kPageW / 2, 8);
}

void Menu::pageParticles() {
    auto& c = store::config();
    this->rowToggle("Particles", 214, c.particles);
    this->rowChoice("Shape", 186, {"Hearts", "Sparkle", "Dots"}, int(c.particleShape),
                    [](int i) { store::config().particleShape = static_cast<ParticleShape>(i); });
    this->rowLabel("Amount", 158);
    auto readout = label(std::to_string(c.particleCount), 5.5f);
    readout->setAnchorPoint({1, 0.5f});
    this->add(readout, kPageW - 8, 158);
    this->add(Slider::create(88, 0, 20, 1, static_cast<float>(c.particleCount), [readout](float v) {
        store::config().particleCount = static_cast<int>(std::lround(v));
        readout->setString(std::to_string(store::config().particleCount).c_str());
    }), 140, 158);
    this->rowSlider("Size", 130, c.particleSize, 1, 10, 0.5f);
}

void Menu::pagePosition() {
    auto& c = store::config();
    this->rowLabel("Arrangement", 217);
    this->rowChoice("", 199, {"Row", "Two rows", "Keyboard", "Column"},
                    c.customLayout ? -1 : int(c.arrangement), [](int i) {
        auto& config = store::config();
        config.arrangement = static_cast<Arrangement>(i);
        config.customLayout = false;
        config.placements.clear();
        for (auto& k : config.keys) k.offsetX = k.offsetY = 0;
    });

    this->click(button("Open layout editor", kPageW - 24, 28, true, [this] { this->openEditor(); }),
                kPageW / 2, 162);

    if (c.customLayout) {
        this->add(label("Using your custom layout.", 6.f, kWhite, true, kPageW - 16), kPageW / 2, 126);
        auto warn = label("Picking an arrangement replaces it.", 4.8f, kPinkLight, false, kPageW - 16);
        this->add(warn, kPageW / 2, 108);
    } else {
        this->rowSlider("Across", 128, c.posX, 0, 1, 0.005f, "%", 100);
        this->rowSlider("Up", 104, c.posY, 0, 1, 0.005f, "%", 100);
    }

    this->click(button("Reset layout", 100, 22, false, [this] {
        store::resetLayout();
        this->refresh();
    }), 60, 64);
    this->click(button("Save layout", 100, 22, true, [] {
        store::save();
        Notification::create("Layout saved", NotificationIcon::Success)->show();
    }), kPageW - 60, 64);
}

} // namespace lk::ui
