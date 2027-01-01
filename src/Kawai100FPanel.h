#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include <vector>

// Native interactive recreation of the Kawai Synthesizer-100F front panel.
// The keyboard is a separate JUCE MidiKeyboardComponent in Plugin.cpp.
// All visible controls remain attached to the existing APVTS parameter IDs.
class Kawai100FPanel final : public juce::Component
{
public:
    explicit Kawai100FPanel(juce::AudioProcessorValueTreeState& s) : apvts(s)
    {
        buildSliders();
        buildChoices();

        rangeKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        rangeKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        rangeKnob.setRotaryParameters(-2.35f, 2.35f, true);
        rangeKnob.setLookAndFeel(&rotaryLook);
        addAndMakeVisible(rangeKnob);
        rangeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "footage", rangeKnob);

        setSize(1800, 450);
    }

    ~Kawai100FPanel() override
    {
        rangeKnob.setLookAndFeel(nullptr);
        for (auto& slider : sliders) slider->setLookAndFeel(nullptr);
        for (auto& combo : combos) combo->setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        const auto full = getLocalBounds().toFloat();
        g.fillAll(juce::Colour(0xff090a0b));

        // The original instrument has a charcoal control plate, blue pinstripes
        // and wood cheeks. These are drawn as part of the faceplate, not as a
        // generic collection of synth modules.
        juce::ColourGradient wood(juce::Colour(0xff68472d), 0.0f, 0.0f,
                                  juce::Colour(0xff281a12), 0.0f, full.getHeight(), false);
        g.setGradientFill(wood);
        g.fillRoundedRectangle(full.reduced(4.0f), 7.0f);

        auto plate = full.reduced(30.0f, 18.0f);
        g.setColour(juce::Colour(0xff111416));
        g.fillRoundedRectangle(plate, 5.0f);
        g.setColour(juce::Colour(0xff747b7d));
        g.drawRoundedRectangle(plate, 5.0f, 1.0f);

        // Fine grain and edge highlights give the wooden end cheeks depth.
        g.setColour(juce::Colour(0xffa27a4e).withAlpha(0.28f));
        for (int i = 0; i < 8; ++i) {
            const float y = 32.0f + i * 72.0f;
            g.drawLine(7.0f, y, 25.0f, y + 8.0f, 1.0f);
            g.drawLine((float)getWidth() - 25.0f, y + 5.0f, (float)getWidth() - 7.0f, y, 1.0f);
        }

        // Original blue horizontal rules: upper panel edge and lower logo rail.
        g.setColour(blue);
        g.fillRect(68.0f, 34.0f, (float)getWidth() - 136.0f, 4.0f);
        g.fillRect(68.0f, 385.0f, (float)getWidth() - 136.0f, 3.0f);

        drawScrew(g, 49.0f, 52.0f); drawScrew(g, (float)getWidth() - 49.0f, 52.0f);
        drawScrew(g, 49.0f, 365.0f); drawScrew(g, (float)getWidth() - 49.0f, 365.0f);

        // The actual top-row order of the 100F: ENV 1, ENV 2, VCO,
        // AUDIO INPUT / NOISE, VCF, VCA and HPF.
        drawSection(g, "ENV I", 252, 52, 225, 160);
        drawSection(g, "ENV II", 495, 52, 207, 160);
        drawSection(g, "VCO", 720, 52, 216, 160);
        drawSection(g, "AUDIO / NOISE", 945, 52, 135, 160);
        drawSection(g, "VCF", 1098, 52, 216, 160);
        drawSection(g, "VCA", 1332, 52, 90, 160);
        drawSection(g, "HPF", 1440, 52, 90, 160);

        // Lower row follows the physical instrument from left to right.
        drawSection(g, "VOLUME", 252, 222, 108, 112);
        drawSection(g, "PORTAMENTO", 369, 222, 153, 112);
        drawSection(g, "LFO", 531, 222, 189, 112);
        drawSection(g, "VCO MODULATION", 729, 222, 289, 112);
        drawSection(g, "VCF MODULATION", 1044, 222, 300, 112);
        drawSection(g, "VCA CONTROL", 1404, 222, 126, 112);
        drawSection(g, "POWER", 1538, 222, 82, 112);

        // Exact panel legends, retaining the restrained original typography.
        drawLegend(g, "ATTACK", 300, 78, 72, 10);
        drawLegend(g, "DECAY", 390, 78, 72, 10);
        drawLegend(g, "ATTACK", 543, 78, 72, 10);
        drawLegend(g, "DECAY", 633, 78, 72, 10);
        drawLegend(g, "RANGE", 765, 74, 72, 10);
        {
            static const char* rangeNames[] = { "LOW", "64", "32", "16", "8", "4", "2" };
            const float cx = 796.0f, cy = 132.0f, outer = 53.0f, inner = 46.0f;
            g.setColour(juce::Colour(0xffd7dbd6));
            g.setFont(juce::Font(juce::FontOptions(8.0f)));
            for (int i = 0; i < 7; ++i) {
                const float a = -2.35f + (4.70f * (float)i / 6.0f);
                const float sx = cx + std::sin(a) * inner;
                const float sy = cy - std::cos(a) * inner;
                const float ex = cx + std::sin(a) * outer;
                const float ey = cy - std::cos(a) * outer;
                g.drawLine(sx, sy, ex, ey, 1.0f);
                g.drawText(rangeNames[i], juce::roundToInt(cx + std::sin(a) * 66.0f - 13.0f),
                           juce::roundToInt(cy - std::cos(a) * 66.0f - 6.0f), 26, 12,
                           juce::Justification::centred);
            }
        }
        drawLegend(g, "TUNE", 858, 78, 60, 10);
        drawLegend(g, "AUDIO IN", 955, 78, 55, 10);
        drawLegend(g, "NOISE", 1020, 78, 50, 10);
        drawLegend(g, "CUT OFF", 1135, 78, 75, 10);
        drawLegend(g, "PEAK", 1240, 78, 70, 10);
        drawLegend(g, "GAIN", 1340, 78, 70, 10);
        drawLegend(g, "CUT OFF", 1448, 78, 75, 10);

        // Printed legends along the lower control row.
        drawLegend(g, "VOLUME", 270, 314, 72, 12);
        drawLegend(g, "PORTAMENTO", 450, 314, 82, 12);
        drawLegend(g, "FREQUENCY", 580, 314, 76, 12);
        drawLegend(g, "DELAY VIB.", 760, 314, 76, 12);
        drawLegend(g, "LFO", 850, 314, 64, 12);
        drawLegend(g, "ENV I / II", 915, 314, 76, 12);
        drawLegend(g, "LFO", 1110, 314, 64, 12);
        drawLegend(g, "ENV I", 1195, 314, 64, 12);
        drawLegend(g, "EXP. PEDAL", 1280, 314, 76, 12);

        // Three-position portamento switch legends.
        drawLegend(g, "A", 360, 260, 20, 10);
        drawLegend(g, "B", 360, 282, 20, 10);
        drawLegend(g, "C", 360, 304, 20, 10);


        // Signal-flow strokes and small arrowheads printed on the original plate.
        g.setColour(juce::Colour(0xffd6d9d5).withAlpha(0.9f));
        g.drawLine(936.0f, 132.0f, 945.0f, 132.0f, 1.4f);
        g.drawLine(1080.0f, 132.0f, 1098.0f, 132.0f, 1.4f);
        g.drawLine(1314.0f, 132.0f, 1332.0f, 132.0f, 1.4f);
        g.drawLine(1422.0f, 132.0f, 1440.0f, 132.0f, 1.4f);
        g.drawLine(963.0f, 278.0f, 1044.0f, 278.0f, 1.2f);
        g.drawLine(1332.0f, 278.0f, 1404.0f, 278.0f, 1.2f);

        // Original lower logo strip.
        g.setColour(juce::Colour(0xffe4e6e2));
        g.setFont(juce::Font(juce::FontOptions(32.0f, juce::Font::bold)));
        g.drawText("KAWAI", 90, 340, 205, 42, juce::Justification::centredLeft);
        g.setColour(blue);
        g.setFont(juce::Font(juce::FontOptions(31.0f, juce::Font::italic)));
        g.drawText("Synthesizer-100F", 1215, 340, 365, 42, juce::Justification::centredRight);
        g.fillRect(305.0f, 360.0f, 775.0f, 2.0f);
        g.fillRect(1590.0f, 360.0f, 115.0f, 2.0f);

        // Power lamp and switch remain in the far-right lower corner.
        g.setColour(juce::Colour(0xffd83d35));
        g.fillEllipse(1560.0f, 238.0f, 14.0f, 14.0f);
        g.setColour(juce::Colour(0xfff7e5df));
        g.drawEllipse(1559.0f, 237.0f, 16.0f, 16.0f, 1.0f);
        g.setColour(juce::Colour(0xffd0d2ce));
        g.drawRoundedRectangle(1545.0f, 260.0f, 46.0f, 54.0f, 4.0f, 1.4f);
        g.drawLine(1568.0f, 268.0f, 1568.0f, 292.0f, 3.0f);
        g.setColour(juce::Colour(0xffe6e8e3));
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText("POWER", 1540, 314, 60, 12, juce::Justification::centred);

        g.setColour(juce::Colour(0xffc7cbc7));
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("KYBD", 1410, 300, 48, 12, juce::Justification::centred);
        g.drawText("ENV I", 1460, 300, 48, 12, juce::Justification::centred);
    }

    void resized() override
    {
        const float sx = (float)getWidth() / 1800.0f;
        const float sy = (float)getHeight() / 450.0f;
        auto R = [&] (int x, int y, int w, int h) {
            return juce::Rectangle<int>(juce::roundToInt(x * sx), juce::roundToInt(y * sy),
                                        juce::roundToInt(w * sx), juce::roundToInt(h * sy));
        };

        for (size_t i = 0; i < sliders.size(); ++i) {
            const auto& d = sliderDefs[i];
            sliders[i]->setBounds(R(d.x, d.y, 54, d.h));
        }

        for (size_t i = 0; i < combos.size(); ++i) {
            const auto& d = choiceDefs[i];
            const int labelWidth = juce::jmax(50, d.w + 16);
            choiceLabels[i]->setBounds(R(d.x + (d.w - labelWidth) / 2, d.y - 17, labelWidth, 13));
            combos[i]->setBounds(R(d.x, d.y, d.w, 24));
        }

        rangeKnob.setBounds(R(750, 86, 92, 92));
    }

private:
    struct SliderDef { const char* id; const char* label; int x, y, h; };
    struct ChoiceDef { const char* id; const char* label; int x, y, w; const char* item1; const char* item2; const char* item3; };

    // Eighteen physical faders, in the same order and relative positions as
    // the real panel. The rotary RANGE control is handled separately.
    static constexpr SliderDef sliderDefs[] = {
        { "env1Attack", "ATTACK", 315, 92, 94 },
        { "env1Decay", "DECAY", 400, 92, 94 },
        { "env2Attack", "ATTACK", 558, 92, 94 },
        { "env2Decay", "DECAY", 643, 92, 94 },
        { "tune", "TUNE", 864, 92, 94 },
        { "cutoff", "CUT OFF", 1145, 92, 94 },
        { "peak", "PEAK", 1250, 92, 94 },
        { "vcaGain", "GAIN", 1345, 92, 94 },
        { "hpf", "CUT OFF", 1450, 92, 94 },
        { "volume", "VOLUME", 278, 246, 64 },
        { "portamento", "PORTAMENTO", 465, 246, 64 },
        { "lfoRate", "FREQUENCY", 590, 246, 64 },
        { "delayVib", "DELAY VIB.", 775, 246, 64 },
        { "vcoLfo", "LFO", 855, 246, 64 },
        { "vcoEnv", "ENV 1", 910, 246, 64 },
        { "vcfLfo", "LFO", 1120, 246, 64 },
        { "vcfEnv", "ENV 1", 1205, 246, 64 },
        { "vcfExp", "EXP. PEDAL", 1290, 246, 64 }
    };

    // Only controls represented by physical switches are placed on the plate.
    // Engineering-only options (anti-clip, mains simulation and filter mod)
    // stay in the processor state and are deliberately not printed as hardware.
    static constexpr ChoiceDef choiceDefs[] = {
        { "source", "SOURCE", 1018, 112, 34, "Audio In", "VCO", "Noise" },
        { "vcoWave", "WAVE", 958, 112, 34, "Saw", "Square", nullptr },
        { "portamentoMode", "A / B / C", 390, 262, 34, "A", "B", "C" },
        { "vcfModSource", "EXP / VCO", 1060, 262, 38, "EXP", "SAW", "SQ" },
        { "lfoWave", "WAVE", 670, 262, 34, "Triangle", "Saw", "Square" },
        { "vcoEnvSource", "ENV I / II", 980, 262, 34, "ENV I", "ENV II", nullptr },
        { "envTrigger", "KYBD / LFO", 478, 112, 18, "Keyboard", "LFO", nullptr },
        { "env1Mode", "ENV I", 270, 112, 34, "ADR", "AD", "AR" },
        { "env2Mode", "ENV II", 513, 112, 34, "ADR", "AD", "AR" },
        { "vcaModSource", "VCA SOURCE", 1448, 262, 34, "Keyboard", "ENV II", nullptr }
    };

    class SwitchLook final : public juce::LookAndFeel_V4
    {
    public:
        void drawComboBox(juce::Graphics& g, int width, int height, bool,
                          int, int, int, int, juce::ComboBox& box) override
        {
            const float trackW = juce::jmax(8.0f, width * 0.34f);
            const float trackX = ((float) width - trackW) * 0.5f;
            juce::Rectangle<float> track(trackX, 2.0f, trackW, (float) height - 4.0f);
            g.setColour(juce::Colour(0xff050607));
            g.fillRoundedRectangle(track, 3.0f);
            g.setColour(juce::Colour(0xffaeb5b4));
            g.drawRoundedRectangle(track, 3.0f, 0.8f);

            const int count = juce::jmax(1, box.getNumItems());
            const int index = juce::jlimit(0, count - 1, box.getSelectedItemIndex());
            const float travel = juce::jmax(0.0f, (float) height - 14.0f);
            const float top = 3.0f + (count <= 1 ? 0.0f : travel * (float) index / (float) (count - 1));
            juce::Rectangle<float> cap(2.0f, top, (float) width - 4.0f, 10.0f);
            g.setColour(juce::Colour(0xff111416));
            g.fillRoundedRectangle(cap.translated(0.0f, 1.0f), 2.0f);
            g.setColour(juce::Colour(0xffd7dad4));
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(juce::Colour(0xff777f80));
            g.drawLine(cap.getX() + 3.0f, cap.getCentreY(), cap.getRight() - 3.0f, cap.getCentreY(), 0.8f);
        }
    };

    class RotaryLook final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                              float start, float end, juce::Slider&) override
        {
            auto b = juce::Rectangle<float>((float)x + 12.0f, (float)y + 12.0f,
                                            (float)w - 24.0f, (float)h - 24.0f);
            g.setColour(juce::Colour(0xff080a0b));
            g.fillEllipse(b.expanded(3.0f));
            g.setColour(juce::Colour(0xffaeb4b1));
            g.drawEllipse(b, 1.4f);
            auto angle = start + pos * (end - start);
            auto c = b.getCentre();
            juce::Path arc;
            arc.addCentredArc(c.x, c.y, b.getWidth() * 0.5f, b.getHeight() * 0.5f,
                              0.0f, start, angle, true);
            g.setColour(juce::Colour(0xff899394));
            g.strokePath(arc, juce::PathStrokeType(1.5f));
            juce::Path pointer;
            pointer.startNewSubPath(c.x, c.y);
            pointer.lineTo(c.x + std::sin(angle) * b.getWidth() * 0.34f,
                           c.y - std::cos(angle) * b.getHeight() * 0.34f);
            g.setColour(juce::Colour(0xffe8eae5));
            g.strokePath(pointer, juce::PathStrokeType(3.0f));
        }
    };

    class FaderLook final : public juce::LookAndFeel_V4
    {
    public:
        void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                              float, float, juce::Slider::SliderStyle, juce::Slider& slider) override
        {
            const float cx = (float)x + (float)w * 0.5f;
            juce::Rectangle<float> track(cx - 2.0f, (float)y + 4.0f, 4.0f, (float)h - 8.0f);
            g.setColour(juce::Colour(0xff050607));
            g.fillRoundedRectangle(track, 2.0f);
            g.setColour(juce::Colour(0xff8e9697));
            g.drawRoundedRectangle(track, 2.0f, 0.8f);
            g.setColour(juce::Colour(0xffc6cbc6).withAlpha(0.8f));
            for (int i = 0; i <= 10; ++i) {
                const float tickY = (float)y + 4.0f + ((float)h - 8.0f) * (float)i / 10.0f;
                const float tickOuter = (i % 2 == 0) ? 25.0f : 22.0f;
                g.drawLine(cx - tickOuter, tickY, cx - 18.0f, tickY, 0.8f);
                g.drawLine(cx + 18.0f, tickY, cx + tickOuter, tickY, 0.8f);
            }
            juce::Rectangle<float> cap(cx - 17.0f, pos - 6.0f, 34.0f, 12.0f);
            g.setColour(juce::Colours::black.withAlpha(0.75f));
            g.fillRoundedRectangle(cap.translated(1.0f, 2.0f), 2.0f);
            const bool isVolume = slider.getTooltip() == "VOLUME";
            g.setColour(isVolume ? juce::Colour(0xffc92f35) : juce::Colour(0xffc2c6c1));
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(isVolume ? juce::Colour(0xffff7770) : juce::Colour(0xfff2f3ed));
            g.drawLine(cap.getX() + 4.0f, cap.getY() + 2.0f,
                       cap.getRight() - 4.0f, cap.getY() + 2.0f, 1.0f);
        }
    };

    void drawSection(juce::Graphics& g, const juce::String& name, int x, int y, int w, int h)
    {
        g.setColour(juce::Colour(0xff111416));
        g.fillRect((float)x, (float)y, (float)w, (float)h);
        g.setColour(juce::Colour(0xffc8ceca));
        g.drawRect((float)x, (float)y, (float)w, (float)h, 1.0f);
        g.setColour(blue);
        
        g.setColour(juce::Colour(0xffe3e6e0));
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        if (h > 130)
            g.drawText(name, x + 5, y + 4, w - 10, 14, juce::Justification::centred);
    }

    void drawLegend(juce::Graphics& g, const juce::String& text, int x, int y, int w, int h)
    {
        g.setColour(juce::Colour(0xffd7dbd6));
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText(text, x, y, w, h, juce::Justification::centred);
    }

    void drawScrew(juce::Graphics& g, float x, float y)
    {
        g.setColour(juce::Colour(0xff050607));
        g.fillEllipse(x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour(juce::Colour(0xff9ca2a0));
        g.drawEllipse(x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.0f);
        g.drawLine(x - 2.5f, y, x + 2.5f, y, 0.8f);
    }

    void buildSliders()
    {
        for (const auto& d : sliderDefs) {
            auto slider = std::make_unique<juce::Slider>();
            slider->setSliderStyle(juce::Slider::LinearVertical);
            slider->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider->setLookAndFeel(&faderLook);
            slider->setTooltip(d.label);
            addAndMakeVisible(*slider);
            sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, d.id, *slider));
            sliders.push_back(std::move(slider));
        }
    }

    void buildChoices()
    {
        for (const auto& d : choiceDefs) {
            auto combo = std::make_unique<juce::ComboBox>();
            combo->setTooltip(d.label);
            // ComboBoxAttachment does not create the choices: item IDs must
            // match AudioParameterChoice's zero-based index plus one.
            if (d.item1 != nullptr) combo->addItem(d.item1, 1);
            if (d.item2 != nullptr) combo->addItem(d.item2, 2);
            if (d.item3 != nullptr) combo->addItem(d.item3, 3);
            combo->setLookAndFeel(&switchLook);
            combo->setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff090c0d));
            combo->setColour(juce::ComboBox::textColourId, ink);
            combo->setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff7e8889));
            combo->setColour(juce::ComboBox::arrowColourId, blue);
            combo->setJustificationType(juce::Justification::centred);
            addAndMakeVisible(*combo);
            choiceAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, d.id, *combo));
            combos.push_back(std::move(combo));

            auto label = std::make_unique<juce::Label>();
            label->setText(d.label, juce::dontSendNotification);
            label->setFont(juce::Font(juce::FontOptions(8.0f, juce::Font::bold)));
            label->setColour(juce::Label::textColourId, ink);
            label->setJustificationType(juce::Justification::centred);
            addAndMakeVisible(*label);
            choiceLabels.push_back(std::move(label));
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    const juce::Colour ink { 0xffe7e8e3 }, blue { 0xff168ac5 };
    FaderLook faderLook;
    RotaryLook rotaryLook;
    SwitchLook switchLook;
    juce::Slider rangeKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rangeAttachment;
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::Label>> choiceLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> choiceAttachments;
};
