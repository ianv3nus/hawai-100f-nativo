#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include <vector>

// Faithful, interactive recreation of the Kawai Synthesizer-100F front panel.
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

        setSize(1800, 650);
    }

    ~Kawai100FPanel() override
    {
        rangeKnob.setLookAndFeel(nullptr);
        for (auto& slider : sliders) slider->setLookAndFeel(nullptr);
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
        g.fillRect(68.0f, 584.0f, (float)getWidth() - 136.0f, 3.0f);

        drawScrew(g, 49.0f, 52.0f); drawScrew(g, (float)getWidth() - 49.0f, 52.0f);
        drawScrew(g, 49.0f, 558.0f); drawScrew(g, (float)getWidth() - 49.0f, 558.0f);

        // The actual top-row order of the 100F: ENV 1, ENV 2, VCO,
        // AUDIO INPUT / NOISE, VCF, VCA and HPF.
        drawSection(g, "ENV 1", 82, 58, 235, 190);
        drawSection(g, "ENV 2", 326, 58, 235, 190);
        drawSection(g, "VCO", 570, 58, 270, 190);
        drawSection(g, "AUDIO INPUT", 849, 58, 145, 190);
        drawSection(g, "VCF", 1003, 58, 295, 190);
        drawSection(g, "VCA", 1307, 58, 155, 190);
        drawSection(g, "HPF", 1471, 58, 155, 190);

        // Lower row follows the physical instrument from left to right.
        drawSection(g, "VOLUME", 82, 263, 118, 274);
        drawSection(g, "PORTAMENTO", 209, 263, 205, 274);
        drawSection(g, "LOW FREQUENCY OSC.", 423, 263, 205, 274);
        drawSection(g, "DELAY VIB.", 637, 263, 165, 274);
        drawSection(g, "VCO MODULATION", 811, 263, 330, 274);
        drawSection(g, "VCF MODULATION", 1150, 263, 330, 274);
        drawSection(g, "KEYBOARD / POWER", 1489, 263, 137, 274);

        // Exact panel legends, retaining the restrained original typography.
        drawLegend(g, "ATTACK", 128, 82, 82, 16);
        drawLegend(g, "DECAY", 219, 82, 82, 16);
        drawLegend(g, "ATTACK", 372, 82, 82, 16);
        drawLegend(g, "DECAY", 463, 82, 82, 16);
        drawLegend(g, "RANGE", 632, 82, 82, 16);
        drawLegend(g, "TUNE", 748, 82, 72, 16);
        drawLegend(g, "AUDIO IN", 858, 86, 58, 16);
        drawLegend(g, "NOISE", 930, 86, 54, 16);
        drawLegend(g, "CUT OFF", 1068, 82, 90, 16);
        drawLegend(g, "PEAK", 1178, 82, 90, 16);
        drawLegend(g, "GAIN", 1340, 82, 90, 16);
        drawLegend(g, "CUT OFF", 1503, 82, 90, 16);


        // Signal-flow strokes and small arrowheads printed on the original plate.
        g.setColour(juce::Colour(0xffd6d9d5).withAlpha(0.9f));
        g.drawLine(840.0f, 166.0f, 849.0f, 166.0f, 1.4f);
        g.drawLine(994.0f, 166.0f, 1003.0f, 166.0f, 1.4f);
        g.drawLine(1298.0f, 166.0f, 1307.0f, 166.0f, 1.4f);
        g.drawLine(1462.0f, 166.0f, 1471.0f, 166.0f, 1.4f);
        g.drawLine(1141.0f, 418.0f, 1150.0f, 418.0f, 1.2f);
        g.drawLine(1480.0f, 418.0f, 1489.0f, 418.0f, 1.2f);

        // Original lower logo strip.
        g.setColour(juce::Colour(0xffe4e6e2));
        g.setFont(juce::Font(juce::FontOptions(32.0f, juce::Font::bold)));
        g.drawText("KAWAI", 90, 590, 205, 42, juce::Justification::centredLeft);
        g.setColour(blue);
        g.setFont(juce::Font(juce::FontOptions(31.0f, juce::Font::italic)));
        g.drawText("Synthesizer-100F", 1215, 590, 365, 42, juce::Justification::centredRight);
        g.fillRect(305.0f, 609.0f, 775.0f, 2.0f);
        g.fillRect(1590.0f, 609.0f, 115.0f, 2.0f);

        // Power lamp and switch remain in the far-right lower corner.
        g.setColour(juce::Colour(0xffd83d35));
        g.fillEllipse(1550.0f, 320.0f, 18.0f, 18.0f);
        g.setColour(juce::Colour(0xfff7e5df));
        g.drawEllipse(1549.0f, 319.0f, 20.0f, 20.0f, 1.0f);
        g.setColour(juce::Colour(0xffd0d2ce));
        g.drawRoundedRectangle(1533.0f, 360.0f, 52.0f, 108.0f, 4.0f, 1.4f);
        g.drawLine(1559.0f, 370.0f, 1559.0f, 410.0f, 3.0f);
        g.setColour(juce::Colour(0xffe6e8e3));
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText("POWER", 1515, 472, 88, 18, juce::Justification::centred);

        g.setColour(juce::Colour(0xffc7cbc7));
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("KYBD TRIG", 1488, 500, 66, 15, juce::Justification::centred);
        g.drawText("ENV 1", 1555, 500, 64, 15, juce::Justification::centred);
    }

    void resized() override
    {
        const float sx = (float)getWidth() / 1800.0f;
        const float sy = (float)getHeight() / 650.0f;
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
            choiceLabels[i]->setBounds(R(d.x - 8, d.y - 17, d.w + 16, 13));
            combos[i]->setBounds(R(d.x, d.y, d.w, 24));
        }

        rangeKnob.setBounds(R(620, 104, 100, 100));
    }

private:
    struct SliderDef { const char* id; const char* label; int x, y, h; };
    struct ChoiceDef { const char* id; const char* label; int x, y, w; };

    // Eighteen physical faders, in the same order and relative positions as
    // the real panel. The rotary RANGE control is handled separately.
    static constexpr SliderDef sliderDefs[] = {
        { "env1Attack", "ATTACK", 142, 111, 112 },
        { "env1Decay", "DECAY", 232, 111, 112 },
        { "env2Attack", "ATTACK", 386, 111, 112 },
        { "env2Decay", "DECAY", 476, 111, 112 },
        { "tune", "TUNE", 760, 111, 112 },
        { "cutoff", "CUT OFF", 1080, 111, 112 },
        { "peak", "PEAK", 1190, 111, 112 },
        { "vcaGain", "GAIN", 1357, 111, 112 },
        { "hpf", "CUT OFF", 1520, 111, 112 },
        { "volume", "VOLUME", 112, 328, 168 },
        { "portamento", "PORTAMENTO", 292, 328, 168 },
        { "lfoRate", "FREQUENCY", 486, 328, 168 },
        { "delayVib", "DELAY VIB.", 682, 328, 168 },
        { "vcoLfo", "LFO", 850, 328, 168 },
        { "vcoEnv", "ENV 1", 944, 328, 168 },
        { "vcfLfo", "LFO", 1190, 328, 168 },
        { "vcfEnv", "ENV 1", 1285, 328, 168 },
        { "vcfExp", "EXP. PEDAL", 1380, 328, 168 }
    };

    // Only controls represented by physical switches are placed on the plate.
    // Engineering-only options (anti-clip, mains simulation and filter mod)
    // stay in the processor state and are deliberately not printed as hardware.
    static constexpr ChoiceDef choiceDefs[] = {
        { "source", "SOURCE", 868, 167, 52 },
        { "vcoWave", "WAVE", 765, 217, 62 },
        { "portamentoMode", "MODE", 224, 352, 62 },
        { "vcfModSource", "VCF SOURCE", 1050, 217, 210 },
        { "lfoWave", "WAVE", 515, 466, 62 },
        { "vcoEnvSource", "VCO ENV", 895, 466, 80 },
        { "envTrigger", "TRIGGER", 280, 205, 92 },
        { "env1Mode", "ENV 1 MODE", 130, 217, 92 },
        { "env2Mode", "ENV 2 MODE", 374, 217, 92 },
        { "vcaModSource", "VCA SOURCE", 1495, 520, 112 }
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
            g.setColour(juce::Colour(0xff168ac5));
            g.strokePath(arc, juce::PathStrokeType(3.0f));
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
                              float, float, juce::Slider::SliderStyle, juce::Slider&) override
        {
            const float cx = (float)x + (float)w * 0.5f;
            juce::Rectangle<float> track(cx - 2.0f, (float)y + 4.0f, 4.0f, (float)h - 8.0f);
            g.setColour(juce::Colour(0xff050607));
            g.fillRoundedRectangle(track, 2.0f);
            g.setColour(juce::Colour(0xff8e9697));
            g.drawRoundedRectangle(track, 2.0f, 0.8f);
            juce::Rectangle<float> cap(cx - 19.0f, pos - 6.0f, 38.0f, 12.0f);
            g.setColour(juce::Colours::black.withAlpha(0.75f));
            g.fillRoundedRectangle(cap.translated(1.0f, 2.0f), 2.0f);
            g.setColour(juce::Colour(0xffc2c6c1));
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(juce::Colour(0xfff2f3ed));
            g.drawLine(cap.getX() + 4.0f, cap.getY() + 2.0f,
                       cap.getRight() - 4.0f, cap.getY() + 2.0f, 1.0f);
        }
    };

    void drawSection(juce::Graphics& g, const juce::String& name, int x, int y, int w, int h)
    {
        g.setColour(juce::Colour(0xff171b1d));
        g.fillRoundedRectangle((float)x, (float)y, (float)w, (float)h, 2.0f);
        g.setColour(juce::Colour(0xffaeb5b4));
        g.drawRoundedRectangle((float)x, (float)y, (float)w, (float)h, 2.0f, 0.8f);
        g.setColour(blue);
        g.fillRect((float)x + 8.0f, (float)y + 25.0f, (float)w - 16.0f, 2.0f);
        g.setColour(juce::Colour(0xffe3e6e0));
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(name, x + 5, y + 4, w - 10, 17, juce::Justification::centred);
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
    juce::Slider rangeKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rangeAttachment;
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::Label>> choiceLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> choiceAttachments;
};
