// Controls for the pedalboard and the RV-4, built from the web version's definitions.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "fx/Effects.h"
#include "Ui.h"

// A rotary control with its name underneath.
struct Knob : juce::Component {
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    Knob(const juce::String& name, double min, double max, double value, std::function<void(double)> changed) {
        slider.setRange(min, max, 0.01);
        slider.setValue(value, juce::dontSendNotification);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
        slider.setWantsKeyboardFocus(false);
        slider.setColour(juce::Slider::textBoxTextColourId, ui::dim);
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.onValueChange = [this, changed] { changed(slider.getValue()); };
        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(ui::font(11.0f, true));
        addAndMakeVisible(slider);
        addAndMakeVisible(label);
    }
    void resized() override {
        auto area = getLocalBounds();
        label.setBounds(area.removeFromTop(16));
        slider.setBounds(area);
    }
};

inline juce::var readState(fx::Effects& e) { return juce::JSON::parse(e.getState()); }

class PedalPanel : public juce::Component {
public:
    explicit PedalPanel(fx::Effects& e) : effects(e) { rebuild(); }

    void rebuild() {
        const auto state = readState(effects);
        const auto& defs = effects.definitions()["pedals"];
        for (int i = 0; i < 3; ++i) {
            auto& s = slots[i];
            const auto saved = state["pedals"][i];
            const auto id = saved["id"].toString();
            s = {};
            s.pedal = std::make_unique<juce::ComboBox>();
            s.pedal->addItem(juce::String::fromUTF8("(vac\xc3\xado)"), 1);
            juce::var def;
            for (int d = 0; d < defs.size(); ++d) {
                s.pedal->addItem(defs[d]["name"].toString(), d + 2);
                if (defs[d]["id"].toString() == id) def = defs[d];
            }
            int selected = 1;
            for (int d = 0; d < defs.size(); ++d) if (defs[d]["id"].toString() == id) selected = d + 2;
            s.pedal->setSelectedId(selected, juce::dontSendNotification);
            s.pedal->onChange = [this, i] {
                const int chosen = slots[i].pedal->getSelectedId() - 2;
                const auto& list = effects.definitions()["pedals"];
                effects.call("pedal", { i, chosen < 0 ? juce::var("none") : list[chosen]["id"] });
                // Rebuild once the combo has finished handling its own event.
                rebuildLater();
            };
            addAndMakeVisible(*s.pedal);
            if (def.isVoid()) continue;

            s.on = std::make_unique<juce::ToggleButton>("Activo");
            s.on->setToggleState(! (bool) saved["bypassed"], juce::dontSendNotification);
            s.on->onClick = [this, i] { effects.call("bypass", { i, ! slots[i].on->getToggleState() }); };
            addAndMakeVisible(*s.on);

            const auto toggle = def["toggle"];
            if (toggle.isObject()) {
                s.mode = std::make_unique<juce::ComboBox>();
                const auto options = toggle["options"];
                for (int o = 0; o < options.size(); ++o) {
                    s.mode->addItem(toggle["label"].toString() + ": " + options[o]["label"].toString(), o + 1);
                    if (options[o]["id"].toString() == saved["toggle"].toString()) s.mode->setSelectedId(o + 1, juce::dontSendNotification);
                }
                s.mode->onChange = [this, i, options] { effects.call("toggle", { i, options[slots[i].mode->getSelectedId() - 1]["id"] }); };
                addAndMakeVisible(*s.mode);
            }
            const auto knobs = def["knobs"];
            for (int k = 0; k < knobs.size(); ++k) {
                const auto key = knobs[k]["key"].toString();
                s.knobs.push_back(std::make_unique<Knob>(knobs[k]["label"].toString(), knobs[k]["min"], knobs[k]["max"], saved["knobs"][juce::Identifier(key)],
                                                         [this, i, key] (double v) { effects.call("knob", { i, key, v }); }));
                addAndMakeVisible(*s.knobs.back());
            }
        }
        resized();
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto area = getLocalBounds().reduced(8);
        const int width = area.getWidth() / 3;
        for (int i = 0; i < 3; ++i) {
            const auto card = area.removeFromLeft(width).reduced(4, 0);
            ui::drawCard(g, card, "PEDAL " + juce::String(i + 1));
            if (slots[i].on == nullptr) {
                g.setColour(ui::dim);
                g.setFont(ui::font(14.0f));
                g.drawText(juce::String::fromUTF8("Eleg\xc3\xad un pedal en la lista"), card, juce::Justification::centred);
            }
        }
    }

    void resized() override {
        auto area = getLocalBounds().reduced(8);
        const int width = area.getWidth() / 3;
        for (auto& s : slots) {
            auto column = area.removeFromLeft(width).reduced(20, 0).withTrimmedTop(36);
            if (s.pedal == nullptr) continue;
            s.pedal->setBounds(column.removeFromTop(28));
            if (s.on != nullptr) s.on->setBounds(column.removeFromTop(28));
            if (s.mode != nullptr) s.mode->setBounds(column.removeFromTop(28));
            const int perRow = 3, w = column.getWidth() / perRow;
            for (size_t k = 0; k < s.knobs.size(); ++k)
                s.knobs[k]->setBounds(column.getX() + (int) (k % perRow) * w, column.getY() + 16 + (int) (k / perRow) * 112, w, 104);
        }
    }

private:
    // Deferred, so the control that triggered it has finished with its own event.
    // (Kept out of the lambdas: MSVC cannot capture `this` this way from inside one.)
    void rebuildLater() {
        juce::Component::SafePointer<PedalPanel> safe(this);
        juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->rebuild(); });
    }
    struct Slot {
        std::unique_ptr<juce::ComboBox> pedal, mode;
        std::unique_ptr<juce::ToggleButton> on;
        std::vector<std::unique_ptr<Knob>> knobs;
    };
    fx::Effects& effects;
    Slot slots[3];
};

class RackPanel : public juce::Component {
public:
    explicit RackPanel(fx::Effects& e) : effects(e) {
        view.setViewedComponent(&content, false);
        view.setScrollBarsShown(true, false);
        addAndMakeVisible(view);
        rebuild();
    }

    void rebuild() {
        items.clear();
        const auto state = readState(effects);
        const auto rv = state["rv4"];
        const auto& defs = effects.definitions();

        power = addToggle("RV-4 encendido", (bool) rv["poweredOn"], [this] (bool on) { effects.call("rvSet", { "poweredOn", on }); });
        light = addToggle("Modo liviano", (bool) state["light"], [this] (bool on) { effects.call("setLight", { on }); });
        program = addCombo(defs["programs"], "name", rv["programId"].toString(), [this] (const juce::var& id) {
            effects.call("rvProgram", { id });
            rebuildLater();
        });
        routing = addCombo(defs["routing"], "label", rv["routing"].toString(), [this] (const juce::var& id) { effects.call("rvSet", { "routing", id }); });
        mix = addKnob("MIX", rv["masterMix"], [this] (double v) { effects.call("rvSet", { "masterMix", v }); });
        level = addKnob("LEVEL", rv["outputLevel"], [this] (double v) { effects.call("rvSet", { "outputLevel", v }); });

        for (int i = 0; i < 4; ++i) {
            const auto sec = rv["sections"][i];
            const auto algorithm = sec["algorithm"].toString();
            juce::var def;
            for (int a = 0; a < defs["algorithms"].size(); ++a)
                if (defs["algorithms"][a]["id"].toString() == algorithm) def = defs["algorithms"][a];
            auto& s = sections[i];
            s.on = addToggle("FX" + juce::String(i + 1), ! (bool) sec["bypassed"], [this, i] (bool on) { effects.call("rvSection", { i, "bypassed", ! on }); });
            s.algorithm = addCombo(defs["algorithms"], "name", algorithm, [this, i] (const juce::var& id) {
                effects.call("rvSection", { i, "algorithm", id });
                effects.call("rvSection", { i, "bypassed", id.toString() == "OFF" });
                rebuildLater();
            });
            const char* keys[] = { "time", "param2", "hiDamp", "lpf", "hpf", "width", "mix", "level" };
            const juce::String names[] = { def["timeLabel"].toString(), def["param2Label"].toString(), def["dampLabel"].toString(), "LPF", "HPF", "WIDTH", "MIX", "LEVEL" };
            for (int k = 0; k < 8; ++k) {
                const juce::String key(keys[k]);
                s.knobs[k] = addKnob(names[k], sec[juce::Identifier(key)], [this, i, key] (double v) { effects.call("rvSection", { i, key, v }); });
            }
        }
        resized();
    }

    void resized() override {
        view.setBounds(getLocalBounds());
        const int width = std::max(600, view.getMaximumVisibleWidth());
        content.setSize(width, 104 + 4 * 108);
        if (power == nullptr) return;
        auto area = content.getLocalBounds().reduced(8);
        auto top = area.removeFromTop(88);
        auto knobs = top.removeFromRight(150);
        mix->setBounds(knobs.removeFromLeft(75).withHeight(86));
        level->setBounds(knobs.withHeight(86));
        auto row = top.removeFromTop(30);
        power->setBounds(row.removeFromLeft(160));
        light->setBounds(row.removeFromLeft(160));
        row = top.removeFromTop(36).withTrimmedTop(6);
        program->setBounds(row.removeFromLeft(row.getWidth() * 2 / 3).withTrimmedRight(8));
        routing->setBounds(row);
        for (auto& s : sections) {
            auto block = area.removeFromTop(108).reduced(0, 2);
            content.cards[&s - sections] = block;
            block = block.reduced(8, 2);
            auto head = block.removeFromTop(28);
            s.on->setBounds(head.removeFromLeft(70));
            s.algorithm->setBounds(head.removeFromLeft(260).reduced(0, 2));
            const int w = block.getWidth() / 8;
            for (auto* k : s.knobs) k->setBounds(block.removeFromLeft(w).withHeight(78));
        }
    }

private:
    // Deferred, so the control that triggered it has finished with its own event.
    // (Kept out of the lambdas: MSVC cannot capture `this` this way from inside one.)
    void rebuildLater() {
        juce::Component::SafePointer<RackPanel> safe(this);
        juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->rebuild(); });
    }
    template <typename T> T* keep(std::unique_ptr<T> c) {
        auto* raw = c.get();
        content.addAndMakeVisible(*raw);
        items.push_back(std::move(c));
        return raw;
    }
    juce::ToggleButton* addToggle(const juce::String& name, bool value, std::function<void(bool)> changed) {
        auto* b = keep(std::make_unique<juce::ToggleButton>(name));
        b->setToggleState(value, juce::dontSendNotification);
        b->onClick = [b, changed] { changed(b->getToggleState()); };
        return b;
    }
    juce::ComboBox* addCombo(const juce::var& list, const char* nameKey, const juce::String& selected, std::function<void(const juce::var&)> changed) {
        auto* c = keep(std::make_unique<juce::ComboBox>());
        for (int i = 0; i < list.size(); ++i) {
            c->addItem(list[i][nameKey].toString(), i + 1);
            if (list[i]["id"].toString() == selected) c->setSelectedId(i + 1, juce::dontSendNotification);
        }
        c->onChange = [c, list, changed] { changed(list[c->getSelectedId() - 1]["id"]); };
        return c;
    }
    Knob* addKnob(const juce::String& name, double value, std::function<void(double)> changed) {
        return keep(std::make_unique<Knob>(name, 0.0, 1.0, value, std::move(changed)));
    }

    struct Section {
        juce::ToggleButton* on = nullptr;
        juce::ComboBox* algorithm = nullptr;
        Knob* knobs[8] {};
    };
    fx::Effects& effects;
    juce::Viewport view;
    struct Content : juce::Component {
        juce::Rectangle<int> cards[4];
        void paint(juce::Graphics& g) override {
            g.setColour(ui::card);
            for (const auto& c : cards) g.fillRoundedRectangle(c.toFloat(), 8.0f);
        }
    } content;
    std::vector<std::unique_ptr<juce::Component>> items;
    juce::ToggleButton *power = nullptr, *light = nullptr;
    juce::ComboBox *program = nullptr, *routing = nullptr;
    Knob *mix = nullptr, *level = nullptr;
    Section sections[4];
};
