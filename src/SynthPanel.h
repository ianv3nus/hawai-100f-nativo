// The synth page: the signal path on the first row, its modulators on the second.
#pragma once
#include "Ui.h"

class SynthPanel : public juce::Component {
public:
    explicit SynthPanel(juce::AudioProcessorValueTreeState& s) : state(s) {
        // { title, row, relative width, controls }
        section("SOURCE", 0, 120);
        choice("source", "INPUT", { "Audio In", "VCO", "Noise" }, 1.0f);

        section("VCO", 0, 420);
        choice("footage", "RANGE", { "LOW", "64'", "32'", "16'", "8'", "4'", "2'" }, 3.6f, true);
        choice("vcoWave", "WAVE", { "Saw", "Square" }, 1.2f);
        fader("tune", "TUNE", 1.0f);

        section("VCF", 0, 270);
        fader("cutoff", "CUTOFF", 1.0f);
        fader("peak", "PEAK", 1.0f);
        choice("topologyMode", "CIRCUIT", { "Original", "470 mod" }, 1.3f);

        section("VCA", 0, 180);
        fader("vcaGain", "GAIN", 1.0f);
        choice("vcaModSource", "CONTROL", { "Kybd", "ENV II" }, 1.3f);

        section("HPF", 0, 90);
        fader("hpf", "CUTOFF", 1.0f);

        section("OUTPUT", 0, 90);
        fader("volume", "VOLUME", 1.0f);

        section("ENV I", 1, 185);
        choice("env1Mode", "SHAPE", { "ADR", "AD", "AR" }, 1.1f);
        fader("env1Attack", "ATTACK", 1.0f);
        fader("env1Decay", "DECAY", 1.0f);

        section("ENV II", 1, 250);
        choice("env2Mode", "SHAPE", { "ADR", "AD", "AR" }, 1.1f);
        fader("env2Attack", "ATTACK", 1.0f);
        fader("env2Decay", "DECAY", 1.0f);
        choice("envTrigger", "TRIGGER", { "Kybd", "LFO" }, 1.1f);

        section("LFO", 1, 130);
        choice("lfoWave", "WAVE", { "Tri", "Saw", "Sqr" }, 1.0f);
        fader("lfoRate", "RATE", 1.0f);

        section("VCO MOD", 1, 240);
        fader("delayVib", "DELAY VIB", 1.0f);
        fader("vcoLfo", "LFO", 1.0f);
        fader("vcoEnv", "ENV", 1.0f);
        choice("vcoEnvSource", "ENV", { "ENV I", "ENV II" }, 1.1f);

        section("VCF MOD", 1, 240);
        choice("vcfModSource", "SOURCE", { "Exp CV", "Saw", "Sqr" }, 1.1f);
        fader("vcfExp", "AMOUNT", 1.0f);
        fader("vcfLfo", "LFO", 1.0f);
        fader("vcfEnv", "ENV I", 1.0f);

        section("GLIDE", 1, 110);
        choice("portamentoMode", "MODE", { "A", "B", "C" }, 1.0f);
        fader("portamento", "TIME", 1.0f);

        section("MAINS HUM", 1, 130);
        choice("mainsMode", "MAINS", { "220V", "100V", "Off" }, 1.0f);
        fader("mainsAmount", "AMOUNT", 1.0f);
    }

    void paint(juce::Graphics& g) override {
        for (auto& s : sections) ui::drawCard(g, s.bounds, s.title);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(8);
        auto first = area.removeFromTop((area.getHeight() - 8) / 2);
        area.removeFromTop(8);
        layoutRow(0, first);
        layoutRow(1, area);
    }

private:
    struct Control { std::unique_ptr<juce::Component> view; float weight; };
    struct Section { juce::String title; int row, width; std::vector<Control> controls; juce::Rectangle<int> bounds; };

    void section(const juce::String& title, int row, int width) { sections.push_back({ title, row, width, {}, {} }); }
    void add(std::unique_ptr<juce::Component> c, float weight) {
        addAndMakeVisible(*c);
        sections.back().controls.push_back({ std::move(c), weight });
    }
    void fader(const char* id, const char* name, float weight) { add(std::make_unique<ui::Fader>(state, id, name), weight); }
    void choice(const char* id, const char* name, juce::StringArray labels, float weight, bool horizontal = false) {
        add(std::make_unique<ui::Switch>(state, id, name, std::move(labels), horizontal), weight);
    }

    void layoutRow(int row, juce::Rectangle<int> area) {
        int total = 0, count = 0;
        for (auto& s : sections) if (s.row == row) { total += s.width; ++count; }
        const float scale = (float) (area.getWidth() - 8 * (count - 1)) / (float) total;
        float x = (float) area.getX();
        for (auto& s : sections) {
            if (s.row != row) continue;
            const float w = (float) s.width * scale;
            s.bounds = { juce::roundToInt(x), area.getY(), juce::roundToInt(w), area.getHeight() };
            x += w + 8.0f;
            auto inner = s.bounds.reduced(6).withTrimmedTop(26);
            float weights = 0;
            for (auto& c : s.controls) weights += c.weight;
            const float unit = (float) inner.getWidth() / weights;
            for (auto& c : s.controls) c.view->setBounds(inner.removeFromLeft(juce::roundToInt(unit * c.weight)).reduced(2, 0));
        }
    }

    juce::AudioProcessorValueTreeState& state;
    std::vector<Section> sections;
};
