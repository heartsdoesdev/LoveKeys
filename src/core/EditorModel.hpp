#pragma once

// Everything the layout editor does, without any drawing. Positions passed in are
// screen points (the UI converts from its canvas), so this can be tested directly.

#include "Editing.hpp"
#include "History.hpp"
#include "Presets.hpp"

#include <map>

namespace lk {

struct Mods {
    bool ctrl = false, shift = false, alt = false;
};

class EditorModel {
public:
    static constexpr float kDragStart = 2.5f; // movement below this is a click

    bool snapping = true; // screen, element and equal-spacing snapping
    bool gridSnap = false;
    float grid = 10.f;
    float snapDistance = 4.f;

    EditorModel(Config& config, Screen screen) : m_config(&config), m_screen(screen), m_saved(captureLayout(config)) {}

    Screen screen() const { return m_screen; }
    std::vector<Element> items() const { return place(*m_config, m_screen); }
    std::vector<int> const& selection() const { return m_selection; }
    bool groupMode() const { return m_groupMode; }

    // Group mode picks whole groups; single mode picks one element. Alt flips it for one click.
    void setGroupMode(bool on) {
        m_groupMode = on;
        m_selection.clear();
    }

    // What is under the pointer. Something already selected wins over whatever is drawn above it.
    int hit(Point p) const {
        auto const all = items();
        for (auto it = all.rbegin(); it != all.rend(); ++it) {
            if (holds(m_selection, it->id) && it->rect.contains(p.x, p.y)) return it->id;
        }
        for (auto it = all.rbegin(); it != all.rend(); ++it) {
            if (it->rect.contains(p.x, p.y)) return it->id;
        }
        return 0;
    }

    void select(std::vector<int> ids) {
        this->endEntry();
        m_selection = std::move(ids);
    }
    void clearSelection() { m_selection.clear(); }
    void selectAll() {
        m_selection.clear();
        for (auto const& e : items()) m_selection.push_back(e.id);
    }

    void pointerDown(Point p, Mods mods = {}) {
        this->pointerUp(); // a lost release must not leave a drag behind
        this->endEntry();
        m_start = p;
        m_before = captureLayout(*m_config);
        m_origin = items();
        m_collapse.clear();

        int const id = hit(p);
        if (!id) {
            if (!mods.ctrl) m_selection.clear();
            m_base = m_selection;
            m_pointer = Pointer::Box;
            return;
        }

        auto const unit = unitOf(m_origin, id, m_groupMode != mods.alt);
        bool const selected = std::all_of(unit.begin(), unit.end(), [&](int i) { return holds(m_selection, i); });
        m_pointer = Pointer::Move;
        if (mods.ctrl) {
            if (selected) {
                std::erase_if(m_selection, [&](int i) { return holds(unit, i); });
                m_pointer = Pointer::None;
            } else {
                add(m_selection, unit);
            }
        } else if (!selected || mods.alt) {
            m_selection = unit;
        } else {
            m_collapse = unit; // a plain click (no drag) narrows the selection to this
        }
    }

    void pointerMove(Point p, Mods mods = {}) {
        if (m_pointer == Pointer::None) return;
        Point d{p.x - m_start.x, p.y - m_start.y};
        if (!m_dragging && std::hypot(d.x, d.y) < kDragStart) return;
        m_dragging = true;

        if (m_pointer == Pointer::Box) {
            m_box = Rect{std::min(p.x, m_start.x), std::min(p.y, m_start.y), std::abs(d.x), std::abs(d.y)};
            m_selection = m_base;
            for (auto const& e : m_origin) {
                if (overlaps(*m_box, e.rect)) add(m_selection, unitOf(m_origin, e.id, m_groupMode));
            }
            return;
        }

        m_guides.clear();
        if (!mods.shift && (snapping || gridSnap)) {
            Rect block = boundsOfIds(m_origin, m_selection);
            block.x += d.x;
            block.y += d.y;
            std::vector<Rect> others;
            for (auto const& e : m_origin) {
                if (!holds(m_selection, e.id)) others.push_back(e.rect);
            }
            SnapOptions options;
            options.threshold = snapDistance;
            options.screen = options.elements = options.spacing = snapping;
            options.grid = gridSnap ? grid : 0;
            auto const result = snap(block, others, m_screen, options);
            d.x += result.offset.x;
            d.y += result.offset.y;
            m_guides = result.guides;
        }

        auto next = m_origin;
        moveBy(next, m_selection, d, m_screen);
        commit(*m_config, next, m_screen);
    }

    void pointerUp() {
        if (m_pointer == Pointer::Move && m_dragging) {
            if (captureLayout(*m_config) != m_before) m_history.record(m_before);
        } else if (m_pointer != Pointer::None && !m_dragging && !m_collapse.empty()) {
            m_selection = m_collapse;
        }
        this->endPointer();
    }

    void pointerCancel() {
        if (m_pointer == Pointer::Move && m_dragging) applyLayout(*m_config, m_before);
        this->endPointer();
    }

    bool dragging() const { return m_dragging; }
    std::vector<Guide> const& guides() const { return m_guides; }
    std::optional<Rect> box() const { return m_box; }

    // Centre of the selection.
    Point position() const {
        Rect const r = boundsOfIds(items(), m_selection);
        return {r.cx(), r.cy()};
    }

    // While a number is being typed into one field, all its keystrokes are one undo step.
    void beginEntry(int field) {
        if (field != m_entry) m_entryRecorded = false;
        m_entry = field;
    }
    void endEntry() { m_entry = 0; }

    void setPosition(std::optional<float> x, std::optional<float> y) {
        if (m_selection.empty()) return;
        Point const at = position();
        Point d{0, 0};
        if (x && std::isfinite(*x)) d.x = *x - at.x;
        if (y && std::isfinite(*y)) d.y = *y - at.y;
        m_typed = true;
        this->nudge(d.x, d.y);
        m_typed = false;
    }

    void nudge(float dx, float dy) {
        this->edit([&](std::vector<Element>& all) { moveBy(all, m_selection, {dx, dy}, m_screen); });
    }

    // Fully selected groups count as one; everything else is on its own.
    Units units() const {
        Units out;
        auto const all = items();
        std::vector<int> taken;
        for (auto const& e : all) {
            if (!holds(m_selection, e.id) || holds(taken, e.id)) continue;
            auto unit = unitOf(all, e.id, m_groupMode);
            if (!std::all_of(unit.begin(), unit.end(), [&](int i) { return holds(m_selection, i); })) unit = {e.id};
            add(taken, unit);
            out.push_back(unit);
        }
        return out;
    }

    void align(Align how) {
        auto const u = units();
        this->edit([&](std::vector<Element>& all) { lk::align(all, u, how, m_screen); });
    }

    void distribute(Axis axis) {
        auto const u = units();
        this->edit([&](std::vector<Element>& all) { lk::distribute(all, u, axis, m_screen); });
    }

    void gap(Axis axis, float value) {
        auto const u = units();
        this->edit([&](std::vector<Element>& all) { setGap(all, u, axis, value, m_screen); });
    }

    std::optional<float> currentGap(Axis axis) const { return gapOf(items(), units(), axis); }

    void group() {
        if (m_selection.size() < 2) return;
        this->edit([&](std::vector<Element>& all) {
            int next = 1;
            for (auto const& e : all) next = std::max(next, e.group + 1);
            for (auto const& p : m_config->placements) next = std::max(next, p.group + 1);
            for (auto& e : all) {
                if (holds(m_selection, e.id)) e.group = next;
            }
        });
    }

    void ungroup() {
        this->edit([&](std::vector<Element>& all) {
            for (auto& e : all) {
                if (holds(m_selection, e.id)) e.group = 0;
            }
        });
    }

    // Puts the selected elements back where the automatic arrangement has them.
    void resetSelected() {
        Config plain = *m_config;
        plain.customLayout = false;
        for (auto& k : plain.keys) k.offsetX = k.offsetY = 0;
        auto const home = place(plain, m_screen);
        this->edit([&](std::vector<Element>& all) {
            for (auto& e : all) {
                if (!holds(m_selection, e.id)) continue;
                for (auto const& h : home) {
                    if (h.id == e.id) e.rect = h.rect;
                }
            }
        });
    }

    void resetAll() {
        this->change([](Config& c) {
            c.customLayout = false;
            c.placements.clear();
            for (auto& k : c.keys) k.offsetX = k.offsetY = 0;
            c.posX = Config{}.posX;
            c.posY = Config{}.posY;
        });
    }

    void apply(LayoutState const& state) {
        this->change([&](Config& c) { applyLayout(c, state); });
    }

    void apply(BuiltinLayout const& layout) {
        this->change([&](Config& c) { applyBuiltin(c, layout); });
    }

    bool undo() { return this->travel(true); }
    bool redo() { return this->travel(false); }
    bool canUndo() const { return m_history.canUndo(); }
    bool canRedo() const { return m_history.canRedo(); }

    void markSaved() { m_saved = captureLayout(*m_config); }
    void revert() {
        this->endEntry();
        this->apply(LayoutState(m_saved));
    }
    // Leaving without saving: put the saved layout back.
    void discard() {
        this->pointerUp();
        applyLayout(*m_config, m_saved);
    }
    bool dirty() const { return captureLayout(*m_config) != m_saved; }

private:
    enum class Pointer { None, Move, Box };

    static void add(std::vector<int>& to, std::vector<int> const& ids) {
        for (int id : ids) {
            if (!holds(to, id)) to.push_back(id);
        }
    }

    static std::vector<int> unitOf(std::vector<Element> const& all, int id, bool grouped) {
        int group = 0;
        for (auto const& e : all) {
            if (e.id == id) group = e.group;
        }
        if (!grouped || group == 0) return {id};
        std::vector<int> out;
        for (auto const& e : all) {
            if (e.group == group) out.push_back(e.id);
        }
        return out;
    }

    // Changes element rectangles or groups as one undoable step.
    template <class Fn>
    void edit(Fn&& fn) {
        auto const before = items();
        auto after = before;
        fn(after);
        bool same = true;
        for (size_t i = 0; i < after.size(); ++i) {
            auto const &a = before[i], &b = after[i];
            same = same && a.group == b.group && std::abs(a.rect.x - b.rect.x) < .001f &&
                   std::abs(a.rect.y - b.rect.y) < .001f;
        }
        if (!same) this->change([&](Config& c) { commit(c, after, m_screen); });
    }

    template <class Fn>
    void change(Fn&& fn) {
        auto const before = captureLayout(*m_config);
        fn(*m_config);
        if (captureLayout(*m_config) == before) return;
        bool const typing = m_typed && m_entry;
        if (typing && m_entryRecorded) return;
        m_history.record(before);
        m_entryRecorded = typing;
    }

    bool travel(bool back) {
        this->pointerUp();
        this->endEntry();
        LayoutState state = captureLayout(*m_config);
        if (!(back ? m_history.undo(state) : m_history.redo(state))) return false;
        applyLayout(*m_config, state);
        return true;
    }

    void endPointer() {
        m_pointer = Pointer::None;
        m_dragging = false;
        m_guides.clear();
        m_box.reset();
        m_collapse.clear();
    }

    Config* m_config;
    Screen m_screen;
    LayoutState m_saved;
    History<LayoutState> m_history;
    std::vector<int> m_selection;
    bool m_groupMode = true;
    int m_entry = 0; // field being typed into, 0 = none
    bool m_entryRecorded = false;
    bool m_typed = false; // the change in progress comes from a typed number

    Pointer m_pointer = Pointer::None;
    bool m_dragging = false;
    Point m_start{0, 0};
    LayoutState m_before;
    std::vector<Element> m_origin;
    std::vector<int> m_base, m_collapse;
    std::vector<Guide> m_guides;
    std::optional<Rect> m_box;
};

} // namespace lk
