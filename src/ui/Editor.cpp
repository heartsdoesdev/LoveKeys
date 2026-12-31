#include "Editor.hpp"
#include "Overlay.hpp"
#include "../Input.hpp"
#include "../Store.hpp"

#include <Geode/loader/Mod.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/cocos.hpp>

using namespace geode::prelude;

namespace lk::ui {
namespace {

constexpr float kHeight = 320;
constexpr float kSide = 138;      // inspector width
constexpr float kCanvasY = 40, kCanvasH = 242;
constexpr Color kSpacingGuide{120, 220, 255};

std::string number(float v) {
    if (std::abs(v - std::round(v)) < .05f) return std::to_string(static_cast<int>(std::lround(v)));
    return fmt::format("{:.1f}", v);
}

std::optional<float> parse(std::string const& text) {
    char* end = nullptr;
    float const v = std::strtof(text.c_str(), &end);
    if (text.empty() || end == text.c_str() || *end != '\0' || !std::isfinite(v)) return std::nullopt;
    return v;
}

// A line of the given width between two points (horizontal or vertical only).
void line(Mesh& m, float x1, float y1, float x2, float y2, float width, RGBA color) {
    Rect const r{std::min(x1, x2) - width / 2, std::min(y1, y2) - width / 2, std::abs(x2 - x1) + width,
                 std::abs(y2 - y1) + width};
    m.roundRect(r, 0, color);
}

void outline(Mesh& m, Rect r, float width, RGBA color) {
    line(m, r.x, r.y, r.right(), r.y, width, color);
    line(m, r.x, r.top(), r.right(), r.top(), width, color);
    line(m, r.x, r.y, r.x, r.top(), width, color);
    line(m, r.right(), r.y, r.right(), r.top(), width, color);
}

} // namespace

Editor* Editor::create(std::function<void()> onDone) {
    auto popup = new Editor();
    popup->m_onDone = std::move(onDone);
    if (popup->setup()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool Editor::setup() {
    auto const win = CCDirector::get()->getWinSize();
    if (!Popup::init(win.width, kHeight)) return false;
    m_bgSprite->setVisible(false);
    m_closeBtn->setVisible(false);
    m_closeBtn->setPosition({-2000, -2000});
    m_noElasticity = true;

    auto mod = Mod::get();
    m_screen = {win.width, win.height};
    input::engine().screen = m_screen;
    m_demo.screen = m_screen;
    m_model = std::make_unique<EditorModel>(store::config(), m_screen);
    m_model->snapping = mod->getSavedValue<bool>("editor-snap", true);
    m_model->gridSnap = mod->getSavedValue<bool>("editor-grid-snap", false);
    m_model->grid = std::clamp(mod->getSavedValue<int>("editor-grid", 10), 2, 40);
    m_model->setGroupMode(mod->getSavedValue<bool>("editor-group-mode", true));
    m_showGrid = mod->getSavedValue<bool>("editor-grid-show", m_model->gridSnap);

    m_view.screen = m_screen;
    m_view.frame = {8, kCanvasY, win.width - kSide - 20, kCanvasH};

    auto back = MeshNode::create();
    back->mesh.roundRect({0, 0, win.width, kHeight}, 0, rgba(Color{12, 4, 11}, .98f), rgba(kPlum, .98f));
    m_mainLayer->addChild(back, 0);

    auto frame = card(m_view.frame.w + 4, m_view.frame.h + 4, 8);
    frame->setPosition({m_view.frame.x - 2, m_view.frame.y - 2});
    m_mainLayer->addChild(frame, 1);

    // Everything on the canvas is clipped to it.
    auto stencil = MeshNode::create();
    stencil->mesh.roundRect(m_view.frame, 0, {1, 1, 1, 1});
    auto clip = CCClippingNode::create(stencil);
    m_mainLayer->addChild(clip, 2);
    m_world = CCNode::create();
    clip->addChild(m_world, 0);
    this->buildBackdrop();
    m_under = MeshNode::create();
    clip->addChild(m_under, 1);
    // the grid sits between the mock level and the keys, so the keys get their own layer
    m_keyLayer = CCNode::create();
    clip->addChild(m_keyLayer, 2);
    m_keys = Visualizer::create();
    m_keyLayer->addChild(m_keys);
    m_over = MeshNode::create();
    clip->addChild(m_over, 3);

    m_bars = CCNode::create();
    m_mainLayer->addChild(m_bars, 4);
    m_inspector = CCNode::create();
    m_inspector->setPosition({win.width - kSide - 6, 0});
    m_mainLayer->addChild(m_inspector, 5);

    this->buildBars();
    this->buildInspector();
    this->setMouseEnabled(true);
    this->setKeyboardEnabled(true);
    this->scheduleUpdate();
    this->update(0);
    return true;
}

// A plain stand-in for a level, so the layout can be judged against something.
void Editor::buildBackdrop() {
    auto mock = MeshNode::create();
    auto& m = mock->mesh;
    float const w = m_screen.w, h = m_screen.h, ground = 90;
    m.roundRect({0, 0, w, h}, 0, rgba(Color{44, 16, 62}), rgba(Color{16, 8, 34}));
    for (float x = 20; x < w; x += 110) {
        float const tall = 60 + 40 * std::fmod(x / 110, 2.f);
        m.roundRect({x, ground, 70, tall}, 4, rgba(Color{120, 50, 120}, .16f));
    }
    m.roundRect({0, 0, w, ground}, 0, rgba(Color{24, 8, 30}), rgba(Color{44, 14, 48}));
    for (float x = 0; x < w; x += 46) outline(m, {x + 2, ground - 44, 42, 42}, 1, rgba(kPinkLight, .07f));
    line(m, 0, ground, w, ground, 1.5f, rgba(kPinkPale, .55f));
    // the player cube
    float const px = w * .3f;
    m.roundRect({px, ground, 30, 30}, 3, rgba(kPinkLight, .5f));
    m.roundRect({px + 8, ground + 8, 14, 14}, 2, rgba(kPlum, .8f));
    // spikes and a block
    for (int i = 0; i < 3; ++i) {
        float const x = w * .6f + i * 30;
        RGBA const tint = rgba(kPinkPale, .3f);
        m.tri({x, ground, tint}, {x + 30, ground, tint}, {x + 15, ground + 28, tint});
    }
    outline(m, {w * .8f, ground, 30, 60}, 1.5f, rgba(kPinkPale, .4f));
    // progress bar
    m.roundRect({w / 2 - 80, h - 12, 160, 6}, 3, rgba(kWhite, .12f));
    m.roundRect({w / 2 - 80, h - 12, 56, 6}, 3, rgba(kPink, .5f));
    m_world->addChild(mock, 0);
}

CCMenuItemSpriteExtra* Editor::add(CCNode*, CCMenu* menu, std::string const& text, float x, float y, float w,
                                   bool active, std::function<void()> fn) {
    auto item = button(text, w, 16, active, std::move(fn));
    item->setPosition({x, y});
    menu->addChild(item);
    return item;
}

void Editor::buildBars() {
    m_bars->removeAllChildren();
    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    m_bars->addChild(menu, 2);
    auto const win = m_screen;

    auto title = label("Layout Editor", 9.f);
    title->setAnchorPoint({0, .5f});
    title->setPosition({10, kHeight - 13});
    m_bars->addChild(title);
    auto by = label("by Love Studios", 4.5f, kPinkLight, false);
    by->setAnchorPoint({0, .5f});
    by->setPosition({10, kHeight - 25});
    m_bars->addChild(by);

    // top: history on the left of the actions, finishing on the right
    float const top = kHeight - 18;
    float x = win.w - 8;
    auto right = [&](std::string const& text, float w, bool active, std::function<void()> fn) {
        x -= w;
        auto item = this->add(m_bars, menu, text, x + w / 2, top, w, active, std::move(fn));
        x -= 4;
        return item;
    };
    right("Done", 38, true, [this] { this->save(true); });
    right("Save", 38, false, [this] { this->save(false); });
    right("Cancel", 42, false, [this] { this->leave(); });
    right("Revert", 42, false, [this] {
        m_model->revert();
        this->refresh();
    });
    x -= 8;
    m_redo = right("Redo", 36, false, [this] {
        m_model->redo();
        this->refresh();
    });
    m_undo = right("Undo", 36, false, [this] {
        m_model->undo();
        this->refresh();
    });

    // bottom: how dragging and the camera behave
    float const low = 24;
    x = 8;
    auto left = [&](std::string const& text, float w, bool active, std::function<void()> fn) {
        this->add(m_bars, menu, text, x + w / 2, low, w, active, std::move(fn));
        x += w + 2;
    };
    left("Snap", 28, m_model->snapping, [this] {
        m_model->snapping = !m_model->snapping;
        Mod::get()->setSavedValue("editor-snap", m_model->snapping);
        this->refresh();
    });
    left("Grid", 26, m_model->gridSnap, [this] {
        m_model->gridSnap = m_showGrid = !m_model->gridSnap;
        Mod::get()->setSavedValue("editor-grid-snap", m_model->gridSnap);
        Mod::get()->setSavedValue("editor-grid-show", m_showGrid);
        this->refresh();
    });
    left(m_model->groupMode() ? "Groups" : "Single", 36, false, [this] {
        m_model->setGroupMode(!m_model->groupMode());
        Mod::get()->setSavedValue("editor-group-mode", m_model->groupMode());
        this->refresh();
    });
    x += 2;
    left("-", 14, false, [this] { m_view.zoomAt({m_view.frame.cx(), m_view.frame.cy()}, 1 / 1.25f); });
    m_zoomText = label("100%", 5.f, kPinkPale);
    m_zoomText->setPosition({x + 12, low});
    m_bars->addChild(m_zoomText);
    x += 26;
    left("+", 14, false, [this] { m_view.zoomAt({m_view.frame.cx(), m_view.frame.cy()}, 1.25f); });
    left("Fit", 22, false, [this] { m_view.fit(boundsOf(m_model->items())); });
    left("1:1", 22, false, [this] { m_view.reset(); });
    left("Pan", 24, m_panTool, [this] {
        m_panTool = !m_panTool;
        this->refresh();
    });
    left("Demo", 30, m_demoOn, [this] {
        m_demoOn = !m_demoOn;
        m_demo.reset();
        m_demo.stats.reset();
        m_demoDown = 0;
        this->refresh();
    });

    m_status = label(" ", 4.6f, kPinkLight, false, m_view.frame.w);
    m_status->setAnchorPoint({0, .5f});
    m_status->setPosition({10, 8});
    m_bars->addChild(m_status);
}

TextInput* Editor::field(CCNode* parent, float x, float y, float w, char const* placeholder) {
    auto box = card(w, 16, 5);
    box->setPosition({x - w / 2, y - 8});
    parent->addChild(box, 0);
    auto input = TextInput::create(w / .7f, placeholder, "lk-medium.fnt"_spr);
    input->getBGSprite()->setVisible(false);
    input->setScale(.7f);
    input->setPosition({x, y});
    parent->addChild(input, 3);
    return input;
}

void Editor::buildInspector() {
    m_inspector->removeAllChildren();
    m_x = m_y = m_gap = m_name = nullptr;
    m_title = nullptr;
    m_shownX = m_shownY = m_shownGap = m_shownTitle = "\n"; // force a refresh of the fields

    auto back = card(kSide, 278, 8);
    back->setPosition({0, 4});
    m_inspector->addChild(back, -1);

    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    m_inspector->addChild(menu, 2);
    this->add(m_inspector, menu, "Inspect", 36, 270, 62, !m_presetsTab, [this] {
        m_presetsTab = false;
        this->refresh();
    });
    this->add(m_inspector, menu, "Layouts", 102, 270, 62, m_presetsTab, [this] {
        m_presetsTab = true;
        this->refresh();
    });
    if (m_presetsTab) this->buildPresetPage();
    else this->buildInspectPage();
}

void Editor::buildInspectPage() {
    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    m_inspector->addChild(menu, 2);
    auto text = [&](std::string const& t, float x, float y, float cap = 5.f) {
        auto node = label(t, cap, kPinkPale, false, kSide - 10);
        node->setPosition({x, y});
        m_inspector->addChild(node, 1);
        return node;
    };
    auto press = [&](std::string const& t, float x, float y, float w, std::function<void()> fn) {
        this->add(m_inspector, menu, t, x, y, w, false, [this, fn = std::move(fn)] {
            fn();
            this->refresh();
        });
    };

    m_title = text(" ", kSide / 2, 251, 6.f);

    text("X", 9, 231);
    m_x = this->field(m_inspector, 40, 231, 48, "-");
    text("Y", 74, 231);
    m_y = this->field(m_inspector, 105, 231, 48, "-");
    for (auto [input, axis] : {std::pair{m_x, 1}, std::pair{m_y, 2}}) {
        input->setCommonFilter(CommonFilter::Float);
        input->setMaxCharCount(6);
        input->setCallback([this, axis = axis](std::string const& value) {
            auto const v = parse(value);
            if (!v) return;
            m_typing = axis;
            m_model->beginEntry(axis);
            if (axis == 1) m_model->setPosition(*v, std::nullopt);
            else m_model->setPosition(std::nullopt, *v);
        });
    }

    text("Gap", 12, 209);
    m_gap = this->field(m_inspector, 47, 209, 44, "-");
    m_gap->setCommonFilter(CommonFilter::Float);
    m_gap->setMaxCharCount(5);
    m_gap->setCallback([this](std::string const& value) { m_gapText = value; });
    press("Set X", 87, 209, 30, [this] {
        if (auto v = parse(m_gapText)) m_model->gap(Axis::Horizontal, *v);
    });
    press("Set Y", 119, 209, 30, [this] {
        if (auto v = parse(m_gapText)) m_model->gap(Axis::Vertical, *v);
    });

    text("Align", kSide / 2, 192, 4.6f);
    struct Choice { char const* name; Align how; };
    static Choice const rows[2][3] = {{{"Left", Align::Left}, {"Centre", Align::CentreX}, {"Right", Align::Right}},
                                      {{"Top", Align::Top}, {"Middle", Align::CentreY}, {"Bottom", Align::Bottom}}};
    for (int r = 0; r < 2; ++r) {
        for (int i = 0; i < 3; ++i) {
            press(rows[r][i].name, 25 + i * 44.f, 177 - r * 19.f, 41, [this, how = rows[r][i].how] { m_model->align(how); });
        }
    }
    press("Space across", 36, 135, 62, [this] { m_model->distribute(Axis::Horizontal); });
    press("Space down", 102, 135, 62, [this] { m_model->distribute(Axis::Vertical); });
    press("Group", 36, 114, 62, [this] { m_model->group(); });
    press("Ungroup", 102, 114, 62, [this] { m_model->ungroup(); });
    press("Select all", 36, 95, 62, [this] { m_model->selectAll(); });
    press("Reset these", 102, 95, 62, [this] { m_model->resetSelected(); });
    press("Reset whole layout", kSide / 2, 74, 128, [this] { m_model->resetAll(); });

    text("Grid", 13, 52);
    this->add(m_inspector, menu, "Show", 41, 52, 32, m_showGrid, [this] {
        m_showGrid = !m_showGrid;
        Mod::get()->setSavedValue("editor-grid-show", m_showGrid);
        this->refresh();
    });
    auto resize = [this](float by) {
        m_model->grid = std::clamp(m_model->grid + by, 2.f, 40.f);
        Mod::get()->setSavedValue("editor-grid", static_cast<int>(m_model->grid));
        m_showGrid = true; // so the change can be seen
        Mod::get()->setSavedValue("editor-grid-show", true);
    };
    press("-", 74, 52, 16, [resize] { resize(-1); });
    text(number(m_model->grid), 96, 52);
    press("+", 119, 52, 16, [resize] { resize(1); });

    text("Arrows nudge, Shift x10", kSide / 2, 31, 4.3f);
    text("Ctrl+Z undo, Ctrl+Y redo", kSide / 2, 21, 4.3f);
    text("Hold Shift to drag freely", kSide / 2, 11, 4.3f);
}

void Editor::buildPresetPage() {
    auto menu = CCMenu::create();
    menu->setPosition({0, 0});
    m_inspector->addChild(menu, 2);
    auto text = [&](std::string const& t, float y) {
        auto node = label(t, 4.8f, kPinkLight, false, kSide - 10);
        node->setPosition({kSide / 2, y});
        m_inspector->addChild(node, 1);
    };
    auto press = [&](std::string const& t, float x, float y, float w, bool active, std::function<void()> fn) {
        this->add(m_inspector, menu, t, x, y, w, active, [this, fn = std::move(fn)] {
            fn();
            this->refresh();
        });
    };

    text("Built in", 252);
    auto const& builtins = builtinLayouts();
    for (size_t i = 0; i < builtins.size(); ++i) {
        press(builtins[i].name, 36 + (i % 2) * 66.f, 236 - (i / 2) * 19.f, 62, false, [this, i] {
            m_model->apply(builtinLayouts()[i]);
        });
    }
    press("Default", 102, 198, 62, false, [this] { m_model->resetAll(); });

    auto& list = store::presets();
    int const count = static_cast<int>(list.size());
    m_preset = count ? std::min(m_preset, count - 1) : -1;
    constexpr int kPerPage = 4;
    int const pages = std::max(1, (count + kPerPage - 1) / kPerPage);
    m_presetPage = std::clamp(m_presetPage, 0, pages - 1);

    text("Your layouts (click to load)", 176);
    if (!count) text("None saved yet.", 150);
    for (int slot = 0; slot < kPerPage; ++slot) {
        int const i = m_presetPage * kPerPage + slot;
        if (i >= count) break;
        press(list[i].name, kSide / 2, 160 - slot * 18.f, 128, i == m_preset, [this, i] {
            m_preset = i;
            m_nameText = store::presets()[i].name;
            m_model->apply(store::presets()[i].state);
        });
    }
    if (pages > 1) {
        press("<", 36, 87, 20, false, [this, pages] { m_presetPage = (m_presetPage + pages - 1) % pages; });
        text(fmt::format("{}/{}", m_presetPage + 1, pages), 87);
        press(">", 102, 87, 20, false, [this, pages] { m_presetPage = (m_presetPage + 1) % pages; });
    }

    m_name = this->field(m_inspector, kSide / 2, 66, 128, "layout name");
    m_name->setCommonFilter(CommonFilter::Any);
    m_name->setMaxCharCount(kMaxPresetName);
    m_name->setString(m_nameText, false);
    m_name->setCallback([this](std::string const& value) { m_nameText = value; });

    press("Save current", 36, 45, 62, false, [this] {
        int const at = savePreset(store::presets(), m_nameText, captureLayout(store::config()));
        if (at < 0) {
            Notification::create("Delete a layout first: the list is full", NotificationIcon::Error)->show();
            return;
        }
        m_preset = at;
        m_presetPage = at / 4;
        m_nameText = store::presets()[at].name;
        store::savePresets();
    });
    press("Rename", 102, 45, 62, false, [this] {
        if (renamePreset(store::presets(), m_preset, m_nameText)) {
            m_nameText = store::presets()[m_preset].name;
            store::savePresets();
        }
    });
    press("Duplicate", 36, 26, 62, false, [this] {
        int const at = duplicatePreset(store::presets(), m_preset);
        if (at < 0) return;
        m_preset = at;
        m_presetPage = at / 4;
        m_nameText = store::presets()[at].name;
        store::savePresets();
    });
    press("Delete", 102, 26, 62, false, [this] {
        if (m_preset < 0) return;
        createQuickPopup("LoveKeys", "Delete the selected layout?", "Keep", "Delete",
            [self = Ref(this), index = m_preset](FLAlertLayer*, bool yes) {
                if (!yes || !deletePreset(store::presets(), index)) return;
                store::savePresets();
                self->m_preset = -1;
                self->m_nameText.clear();
                self->refresh();
            });
    });
}

void Editor::onEnter() {
    Popup::onEnter();
    overlay::setSuppressed(true);
}

void Editor::onExit() {
    // Leaving any way other than Done puts the last saved layout back.
    if (m_model) m_model->discard();
    store::save();
    overlay::setSuppressed(false);
    Popup::onExit();
}

void Editor::save(bool close) {
    m_model->markSaved();
    store::save();
    if (close) {
        m_closing = true;
        this->onClose(nullptr);
    } else {
        Notification::create("Layout saved", NotificationIcon::Success)->show();
    }
}

void Editor::leave() {
    m_closing = true;
    this->onClose(nullptr);
}

// The stock close paths (Escape, back) ask before throwing work away.
void Editor::onClose(CCObject* sender) {
    if (!m_closing && m_model->dirty()) {
        createQuickPopup("LoveKeys", "Leave without saving your layout?", "Stay", "Discard",
            [self = Ref(this)](FLAlertLayer*, bool discard) {
                if (discard) self->leave();
            });
        return;
    }
    auto done = std::move(m_onDone);
    m_model->discard();
    Popup::onClose(sender);
    if (done) done();
}

Mods Editor::mods() const {
    auto keys = CCKeyboardDispatcher::get();
    return {keys->getControlKeyPressed(), keys->getShiftKeyPressed(), keys->getAltKeyPressed()};
}

// Only the editor's own shortcuts do anything, so testing keys cannot close it.
void Editor::keyDown(enumKeyCodes key, double timestamp) {
    if (key == KEY_Escape) return FLAlertLayer::keyDown(key, timestamp);
    auto const m = this->mods();
    float const step = m.shift ? 10.f : 1.f;
    if (m.ctrl) {
        if (key == KEY_Z) m.shift ? m_model->redo() : m_model->undo();
        else if (key == KEY_Y) m_model->redo();
        else if (key == KEY_A) m_model->selectAll();
        else if (key == KEY_G) m.shift ? m_model->ungroup() : m_model->group();
        else if (key == KEY_S) this->save(false);
        else return;
    } else {
        // the arrows can arrive under either set of codes
        if (key == KEY_Left || key == KEY_ArrowLeft) m_model->nudge(-step, 0);
        else if (key == KEY_Right || key == KEY_ArrowRight) m_model->nudge(step, 0);
        else if (key == KEY_Up || key == KEY_ArrowUp) m_model->nudge(0, step);
        else if (key == KEY_Down || key == KEY_ArrowDown) m_model->nudge(0, -step);
        else return;
    }
    m_typing = 0;
}

CCPoint Editor::local(CCTouch* touch) const { return m_mainLayer->convertToNodeSpace(touch->getLocation()); }

Point Editor::toLayout(CCPoint at) const { return m_view.toLayout({at.x, at.y}); }

bool Editor::ccTouchBegan(CCTouch* touch, CCEvent*) {
    if (m_touching) return true;
    CCPoint const at = this->local(touch);
    // Only the canvas drags anything, so using the panels can never move a key.
    if (!m_view.frame.contains(at.x, at.y)) return true;
    m_touching = true;
    m_last = at;
    m_typing = 0;
    m_panning = m_panTool || input::held(KEY_Space);
    if (!m_panning) {
        m_model->snapDistance = 5.f / m_view.scale(); // the same feel at every zoom
        m_model->pointerDown(this->toLayout(at), this->mods());
    }
    return true; // the screen always swallows touches
}

void Editor::ccTouchMoved(CCTouch* touch, CCEvent*) {
    if (!m_touching) return;
    CCPoint const at = this->local(touch);
    if (m_panning) m_view.panBy({at.x - m_last.x, at.y - m_last.y});
    else m_model->pointerMove(this->toLayout(at), this->mods());
    m_last = at;
}

void Editor::ccTouchEnded(CCTouch*, CCEvent*) {
    if (m_touching && !m_panning) m_model->pointerUp();
    m_touching = m_panning = false;
}

void Editor::ccTouchCancelled(CCTouch*, CCEvent*) {
    if (m_touching && !m_panning) m_model->pointerCancel();
    m_touching = m_panning = false;
}

Editor::ScrollResult Editor::scrollWheel(float y, float) {
    CCPoint const at = m_mainLayer->convertToNodeSpace(geode::cocos::getMousePos());
    if (y != 0 && m_view.frame.contains(at.x, at.y)) {
        m_view.zoomAt({at.x, at.y}, y < 0 ? 1.12f : 1 / 1.12f);
    }
    return static_cast<ScrollResult>(true);
}

// Taps each key in turn, so press colours, trails and counters can be judged.
void Editor::runDemo(float dt) {
    auto const& c = store::config();
    std::vector<int> codes;
    for (auto const& e : m_model->items()) {
        if (e.kind == ElementKind::Key) codes.push_back(e.id);
    }
    m_demoClock += dt;
    if (m_demoDown && m_demoClock > .1) {
        m_demo.release(m_demoDown, m_demoClock);
        m_demoDown = 0;
    }
    if (!m_demoDown && m_demoClock > .2 && !codes.empty()) {
        m_demoDown = codes[m_demoStep++ % codes.size()];
        m_demo.press(c, m_demoDown);
        m_demoClock = 0;
    }
    m_demo.update(c, dt);
}

void Editor::update(float dt) {
    if (m_dirtyUi) {
        m_dirtyUi = false;
        this->buildBars();
        this->buildInspector();
    }
    this->setOpacity(255); // show() fades to the stock dim, so hold ours

    // middle button drags the view
    bool const middle = input::held(input::kMouseMiddle);
    CCPoint const mouse = m_mainLayer->convertToNodeSpace(geode::cocos::getMousePos());
    if (middle && m_middle) m_view.panBy({mouse.x - m_last.x, mouse.y - m_last.y});
    if (middle) m_last = mouse;
    m_middle = middle;

    auto const& c = store::config();
    if (m_demoOn) this->runDemo(dt);
    Point const origin = m_view.toCanvas({0, 0});
    float const scale = m_view.scale();
    m_world->setPosition({origin.x, origin.y});
    m_world->setScale(scale);
    m_keyLayer->setPosition({origin.x, origin.y});
    m_keyLayer->setScale(scale);
    m_keys->redraw(c, m_demoOn ? m_demo : input::engine());

    this->paintCanvas();
    this->syncFields();

    m_zoomText->setString(fmt::format("{}%", static_cast<int>(std::lround(m_view.zoom * 100))).c_str());
    m_undo->setOpacity(m_model->canUndo() ? 255 : 110);
    m_redo->setOpacity(m_model->canRedo() ? 255 : 110);
}

void Editor::paintCanvas() {
    auto& grid = m_under->mesh;
    auto& m = m_over->mesh;
    grid.clear();
    m.clear();
    auto canvas = [&](Rect r) {
        Point const a = m_view.toCanvas({r.x, r.y}), b = m_view.toCanvas({r.right(), r.top()});
        return Rect{a.x, a.y, b.x - a.x, b.y - a.y};
    };
    Rect const screen = canvas({0, 0, m_screen.w, m_screen.h});

    if (m_showGrid) {
        float step = m_model->grid;
        while (step * m_view.scale() < 4) step *= 2; // too dense to see
        RGBA const faint = rgba(kWhite, .07f);
        for (float x = std::fmod(m_screen.w / 2, step); x <= m_screen.w; x += step) {
            float const at = m_view.toCanvas({x, 0}).x;
            line(grid, at, screen.y, at, screen.top(), .5f, faint);
        }
        for (float y = std::fmod(m_screen.h / 2, step); y <= m_screen.h; y += step) {
            float const at = m_view.toCanvas({0, y}).y;
            line(grid, screen.x, at, screen.right(), at, .5f, faint);
        }
    }
    // the edge of the game screen, and its centre
    outline(m, screen, 1.2f, rgba(kPinkLight, .75f));
    line(m, screen.cx() - 5, screen.cy(), screen.cx() + 5, screen.cy(), .6f, rgba(kWhite, .3f));
    line(m, screen.cx(), screen.cy() - 5, screen.cx(), screen.cy() + 5, .6f, rgba(kWhite, .3f));

    auto const items = m_model->items();
    auto const& picked = m_model->selection();
    auto handles = [&](Rect o) {
        for (float x : {o.x, o.right()}) {
            for (float y : {o.y, o.top()}) m.roundRect({x - 2, y - 2, 4, 4}, 1, rgba(kPink));
        }
    };
    for (auto const& e : items) {
        Rect const r = canvas(e.rect);
        if (holds(picked, e.id)) {
            Rect const o{r.x - 1.5f, r.y - 1.5f, r.w + 3, r.h + 3};
            outline(m, o, .8f, rgba(kWhite, .9f));
            if (picked.size() == 1) handles(o);
        } else {
            outline(m, r, .5f, rgba(kWhite, .25f));
        }
    }
    if (picked.size() > 1) {
        // one frame with handles around the lot, so many keys stay readable
        Rect const r = canvas(boundsOfIds(items, picked));
        Rect const o{r.x - 5, r.y - 5, r.w + 10, r.h + 10};
        outline(m, o, .7f, rgba(kPink, .85f));
        handles(o);
    }

    for (auto const& g : m_model->guides()) {
        RGBA const col = g.spacing ? rgba(kSpacingGuide, .95f) : rgba(kPink, .95f);
        if (g.vertical) {
            float const x = m_view.toCanvas({g.at, 0}).x;
            line(m, x, screen.y, x, screen.top(), .8f, col);
        } else {
            float const y = m_view.toCanvas({0, g.at}).y;
            line(m, screen.x, y, screen.right(), y, .8f, col);
        }
    }
    if (auto box = m_model->box()) {
        Rect const r = canvas(*box);
        m.roundRect(r, 0, rgba(kPink, .16f));
        outline(m, r, .8f, rgba(kPinkLight, .9f));
    }
}

void Editor::syncFields() {
    auto const& picked = m_model->selection();
    if (picked != m_shownSelection) {
        m_shownSelection = picked;
        m_typing = 0;
        m_model->endEntry();
    }

    if (m_status) {
        std::string hint = "Drag to move. Ctrl-click adds, drag empty space to box-select, scroll to zoom.";
        if (m_model->dragging() && !picked.empty()) {
            auto const at = m_model->position();
            hint = fmt::format("X {}   Y {}", number(at.x), number(at.y));
        } else if (m_panTool) {
            hint = "Pan tool: drag to move the view. Your layout does not move.";
        }
        if (hint != m_status->getString()) m_status->setString(hint.c_str());
    }
    if (m_presetsTab || !m_title) return;

    std::string title = "Nothing selected";
    if (picked.size() > 1) {
        title = fmt::format("{} selected", picked.size());
    } else if (picked.size() == 1) {
        int const id = picked.front();
        if (id == kStatTotal) title = "Total CPS";
        else if (id == kStatMax) title = "Max CPS";
        else if (id == kStatClicks) title = "Total clicks";
        else title = autoLabel(id) + " key";
    }
    if (title != m_shownTitle) {
        m_shownTitle = title;
        m_title->setString(title.c_str());
    }

    Point const at = m_model->position();
    std::string const x = picked.empty() ? "" : number(at.x), y = picked.empty() ? "" : number(at.y);
    // never overwrite a field while it is being typed into
    if (m_typing != 1 && x != m_shownX) m_x->setString(m_shownX = x, false);
    if (m_typing != 2 && y != m_shownY) m_y->setString(m_shownY = y, false);
    auto const gap = m_model->currentGap(Axis::Horizontal);
    std::string const g = gap ? number(*gap) : "";
    if (g != m_shownGap) {
        m_shownGap = m_gapText = g;
        m_gap->setString(g, false);
    }
}

} // namespace lk::ui
