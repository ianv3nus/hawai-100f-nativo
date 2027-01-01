// The synth's front panel. Every fader, switch and knob sits where it does on the
// original instrument; coordinates below are measured on the reference photo.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Ui.h"

class Kawai100FPanel final : public juce::Component {
public:
    static constexpr int originX = 125, originY = 35, width = 2435, height = 755;

    Kawai100FPanel(juce::AudioProcessorValueTreeState& state, std::function<bool()> isOn, std::function<void(bool)> setOn)
        : apvts(state), powered(std::move(isOn)), setPower(std::move(setOn)) {
        const juce::Colour black(0xff24272b), white(0xffe4e2d8), grey(0xff9ba1a6), red(0xffc92f35);
        // Upper row: x, top (10) and bottom (0) of the travel.
        addFader("env1Attack", 355, 160, 282, black);
        addFader("env1Decay", 480, 160, 282, black);
        addFader("env2Attack", 818, 158, 280, black);
        addFader("env2Decay", 933, 158, 280, black);
        addFader("tune", 1332, 155, 287, black);
        addFader("cutoff", 1856, 158, 281, white);
        addFader("peak", 1973, 158, 281, white);
        addFader("vcaGain", 2258, 158, 281, black);
        addFader("hpf", 2432, 158, 281, black);
        // Lower row.
        addFader("volume", 232, 442, 573, red);
        addFader("portamento", 545, 441, 571, grey);
        addFader("lfoRate", 762, 440, 570, grey);
        addFader("delayVib", 1080, 440, 570, grey);
        addFader("vcoLfo", 1205, 440, 570, grey);
        addFader("vcoEnv", 1328, 440, 570, grey);
        addFader("vcfExp", 1870, 437, 568, grey);
        addFader("vcfLfo", 2000, 437, 568, grey);
        addFader("vcfEnv", 2122, 437, 568, grey);

        // Switches: x, slot top and bottom, and the choice shown at each position from the top.
        addSwitch("env1Mode", 233, 202, 280, { 0, 1, 2 });
        addSwitch("envTrigger", 595, 202, 278, { 0, 1 });
        addSwitch("env2Mode", 700, 201, 277, { 0, 1, 2 });
        addSwitch("vcoWave", 1450, 198, 274, { 0, 1 });
        addSwitch("source", 1590, 204, 276, { 0, 1, 2 });
        addSwitch("portamentoMode", 388, 488, 567, { 0, 1, 2 });
        addSwitch("lfoWave", 893, 495, 566, { 1, 0, 2 });       // saw, triangle, square
        addSwitch("vcoEnvSource", 1450, 495, 566, { 0, 1 });
        addSwitch("vcfModSource", 1750, 487, 565, { 1, 2, 0 }); // saw, square, exp. pedal
        addSwitch("vcaModSource", 2297, 497, 566, { 0, 1 });

        range.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        range.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        const float pi = juce::MathConstants<float>::pi;
        range.setRotaryParameters(1.5f * pi, 2.5f * pi, true);
        range.setLookAndFeel(&knobLook);
        range.setBounds(at(1153 - 55, 195 - 55, 110, 110));
        addAndMakeVisible(range);
        rangeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "footage", range);

        power.setBounds(at(2450, 515, 82, 82));
        power.setWantsKeyboardFocus(false);
        power.setTooltip("Encendido: silencia o activa el sonido");
        power.setAlpha(0.0f); // drawn by the panel
        power.onClick = [this] { setPower(! powered()); repaint(); };
        addAndMakeVisible(power);
        power.setMouseCursor(juce::MouseCursor::PointingHandCursor);

        setSize(width, height);
    }

    ~Kawai100FPanel() override {
        range.setLookAndFeel(nullptr);
        for (auto& s : faders) s->setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override {
        g.addTransform(juce::AffineTransform::translation((float) -originX, (float) -originY));
        g.setColour(juce::Colour(0xff2b2f36));
        g.fillRect(originX, originY, width, height);
        g.setColour(blue);
        g.fillRect(185, 62, 2350, 15);
        for (auto p : { juce::Point<int>(155, 190), juce::Point<int>(2545, 690), juce::Point<int>(2545, 190) }) drawScrew(g, p);

        // Module outlines.
        for (auto r : { box(182, 104, 560, 362), box(660, 103, 1012, 357), box(1030, 101, 1405, 357), box(1697, 102, 2150, 357),
                        box(2180, 100, 2358, 358), box(2353 + 14, 100, 2540, 358),
                        box(140, 383, 330, 657), box(346, 380, 634, 657), box(658, 378, 990, 658), box(2390, 380, 2546, 657) }) {
            g.setColour(ink);
            g.drawRoundedRectangle(r, 16.0f, 2.5f);
        }

        g.setColour(ink);
        text(g, "ENV I", 388, 118, 22);
        text(g, "ENV II", 840, 117, 22);
        text(g, "VCO", 1220, 116, 22);
        text(g, "VCF", 1913, 117, 22);
        text(g, "VCA", 2256, 117, 22);
        text(g, "HPF", 2448, 117, 22);
        text(g, "ENVELOPE GENERATOR", 364, 346, 21);
        text(g, "ENVELOPE GENERATOR", 836, 343, 21);
        text(g, "VOLTAGE CONTROLLED OSC.", 1216, 341, 21);
        text(g, "VOLTAGE CONTROLLED FILTER", 1924, 343, 21);
        text(g, "ATTACK", 340, 323, 20);   text(g, "DECAY", 458, 323, 20);
        text(g, "ATTACK", 806, 321, 20);   text(g, "DECAY", 927, 321, 20);
        text(g, "SLOW", 322, 136, 15);     text(g, "LONG", 520, 136, 15);
        text(g, "SLOW", 782, 134, 15);     text(g, "LONG", 980, 133, 15);
        text(g, "RANGE", 1151, 283, 20);   text(g, "TUNE", 1330, 320, 20);
        text(g, "HIGH", 1370, 133, 15);    text(g, "LOW", 1366, 302, 15);
        text(g, "CUT OFF", 1866, 322, 20); text(g, "PEAK", 1988, 322, 20);
        text(g, "20KHz", 1806, 135, 15);   text(g, "16Hz", 1813, 303, 15);   text(g, "OSC", 2022, 135, 15);
        text(g, "GAIN", 2277, 322, 20);    text(g, "CUT OFF", 2456, 322, 20);
        text(g, "16KHz", 2404, 134, 15);   text(g, "10Hz", 2397, 303, 15);

        // Fader scales, 0 to 10.
        scale(g, 300, 448, 160, 282, 418);
        scale(g, 765, 905, 158, 280, 877);
        scale(g, 1296, 1370, 155, 287, 0, 2);
        scale(g, 1804, 2025, 158, 281, 1912);
        scale(g, 2205, 2310, 158, 281, 2304);
        scale(g, 2380, 2485, 158, 281, 2479);
        scale(g, 195, 285, 442, 573, 279);
        scale(g, 505, 605, 441, 571, 599);
        scale(g, 718, 814, 440, 570, 808);
        for (int x : { 1080, 1205, 1328 }) scale(g, x - 36, x + 36, 440, 570, x + 62);
        for (int x : { 1870, 2000, 2122 }) scale(g, x - 36, x + 36, 437, 568, x + 60);

        // Range positions, from LOW at nine o'clock to 2' at three.
        const char* ranges[] = { "LOW", "64", "32", "16", "8", "4", "2" };
        for (int i = 0; i < 7; ++i) {
            const float a = -juce::MathConstants<float>::halfPi + (float) i * juce::MathConstants<float>::pi / 6.0f;
            const juce::Point<float> c(1153.0f, 195.0f);
            g.setColour(ink);
            g.drawLine({ c.getPointOnCircumference(56.0f, a), c.getPointOnCircumference(68.0f, a) }, 2.0f);
            const auto p = c.getPointOnCircumference(i == 0 ? 92.0f : 82.0f, a);
            text(g, ranges[i], (int) p.x, (int) p.y, 16);
        }

        // Envelope shapes beside their switches: ADR, AD, AR.
        for (int x : { 270, 737 }) {
            stroke(g, { { x - 20, 232 }, { x - 10, 214 }, { x - 2, 222 }, { x + 10, 222 }, { x + 20, 232 } });
            stroke(g, { { x - 20, 254 }, { x - 12, 254 }, { x, 236 }, { x + 12, 254 }, { x + 20, 254 } });
            stroke(g, { { x - 20, 275 }, { x - 8, 259 }, { x + 8, 259 }, { x + 20, 275 } });
        }
        text(g, "KYBD", 598, 174, 18); text(g, "TRIG", 598, 192, 18);
        text(g, "LFO", 592, 298, 18);  text(g, "TRIG", 592, 315, 18);
        arrow(g, { { 585, 240 }, { 562, 240 } });
        arrow(g, { { 606, 240 }, { 658, 240 } });

        // VCO wave, source and the audio path.
        saw(g, 1450, 184);
        square(g, 1450, 298);
        text(g, "AUDIO", 1590, 152, 18); text(g, "INPUT", 1590, 171, 18); text(g, "NOISE", 1592, 321, 18);
        arrow(g, { { 1590, 181 }, { 1590, 200 } });
        arrow(g, { { 1592, 305 }, { 1592, 284 } });
        arrow(g, { { 1405, 241 }, { 1431, 241 } });
        arrow(g, { { 1468, 241 }, { 1572, 241 } });
        arrow(g, { { 1609, 241 }, { 1695, 241 } });
        arrow(g, { { 2150, 241 }, { 2178, 241 } });
        arrow(g, { { 2358, 243 }, { 2367, 243 } });

        // Portamento, LFO and volume.
        text(g, "A", 425, 508, 20); text(g, "B", 425, 532, 20); text(g, "C", 422, 555, 20);
        text(g, "MODE", 383, 591, 20); text(g, "LONG", 512, 415, 15);
        text(g, "PORTAMENTO", 466, 639, 21); text(g, "VOLUME", 220, 639, 21);
        text(g, "LFO", 835, 396, 22); text(g, "50Hz", 716, 415, 15); text(g, "0.03Hz", 700, 598, 15);
        text(g, "LOW FREQUENCY OSC.", 822, 639, 21);
        saw(g, 932, 508); triangle(g, 932, 530); square(g, 932, 551);

        // VCO modulation.
        text(g, "DELAY VIB.", 1075, 616, 19); text(g, "LFO", 1200, 616, 19);
        text(g, "ENV I", 1453, 472, 19); text(g, "ENV II", 1453, 591, 19);
        stroke(g, { { 1080, 417 }, { 1080, 378 }, { 1328, 378 }, { 1328, 417 } });
        arrow(g, { { 1207, 417 }, { 1207, 359 } });
        stroke(g, { { 990, 527 }, { 1004, 527 }, { 1004, 655 }, { 2012, 655 } });
        arrow(g, { { 1074, 655 }, { 1074, 628 } });
        arrow(g, { { 1201, 655 }, { 1201, 628 } });
        arrow(g, { { 2012, 655 }, { 2012, 628 } });
        stroke(g, { { 1430, 534 }, { 1414, 534 }, { 1414, 620 }, { 1328, 620 } });
        arrow(g, { { 1328, 620 }, { 1328, 594 } });

        // VCF modulation.
        saw(g, 1712, 508); square(g, 1712, 529);
        text(g, "EXP. P", 1705, 548, 17); text(g, "CV", 1710, 563, 17);
        stroke(g, { { 1405, 243 }, { 1418, 243 }, { 1418, 355 }, { 1593, 355 }, { 1593, 520 } });
        arrow(g, { { 1593, 520 }, { 1650, 520 } });
        stroke(g, { { 1686, 508 }, { 1660, 508 }, { 1660, 529 }, { 1686, 529 } });
        stroke(g, { { 1767, 528 }, { 1796, 528 }, { 1796, 620 }, { 1870, 620 } });
        arrow(g, { { 1870, 620 }, { 1870, 592 } });
        text(g, "LFO", 2012, 616, 19); text(g, "ENV I", 2128, 616, 19);
        stroke(g, { { 1870, 415 }, { 1870, 381 }, { 2122, 381 }, { 2122, 415 } });
        arrow(g, { { 1996, 415 }, { 1996, 359 } });

        // VCA control.
        text(g, "KYBD", 2297, 473, 19); text(g, "ENV II", 2306, 591, 19);
        arrow(g, { { 2287, 458 }, { 2282, 360 } });

        // Power.
        const bool on = powered();
        g.setColour(juce::Colour(0xff15171a));
        g.fillEllipse(2454.0f, 420.0f, 40.0f, 40.0f);
        g.setColour(juce::Colour(on ? 0xffff4038 : 0xff4a1d1c));
        g.fillEllipse(2462.0f, 428.0f, 24.0f, 24.0f);
        g.setColour(juce::Colour(0xff0d0e10));
        g.fillEllipse(2450.0f, 515.0f, 82.0f, 82.0f);
        g.setColour(juce::Colour(0xff8f959b));
        g.drawEllipse(2460.0f, 525.0f, 62.0f, 62.0f, 4.0f);
        g.setColour(ink);
        text(g, on ? "ON" : "OFF", 2491, 500, 16);
        text(g, "POWER", 2470, 640, 21);

        // Name strip. The instrument goes by its own name.
        g.setColour(ink);
        g.setFont(ui::font(58.0f, true));
        g.drawText("HAWAI", 185, 697, 300, 66, juce::Justification::centredLeft);
        g.setColour(blue);
        g.fillRect(485, 730, 1215, 10);
        g.fillRect(2405, 730, 130, 10);
        g.setFont(juce::Font(juce::FontOptions(60.0f, juce::Font::italic)));
        g.drawText("Synthesizer-100F", 1710, 695, 685, 72, juce::Justification::centred);
    }

private:
    // A slide switch: a lever in a slot with two or three positions.
    class Lever final : public juce::Component, public juce::SettableTooltipClient {
    public:
        Lever(juce::AudioProcessorValueTreeState& state, const juce::String& id, std::vector<int> positions)
            : parameter(*state.getParameter(id)), order(std::move(positions)),
              attachment(parameter, [this] (float v) { show(juce::roundToInt(v)); }) {
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            attachment.sendInitialUpdate();
        }
        void paint(juce::Graphics& g) override {
            const auto area = getLocalBounds().toFloat();
            const auto slot = area.withSizeKeepingCentre(26.0f, area.getHeight());
            g.setColour(juce::Colour(0xff0c0d0f));
            g.fillRoundedRectangle(slot, 4.0f);
            g.setColour(juce::Colour(0xff6d737a));
            g.drawRoundedRectangle(slot.reduced(1.0f), 4.0f, 1.5f);
            const float step = (area.getHeight() - 30.0f) / (float) (order.size() - 1);
            const juce::Rectangle<float> cap(area.getCentreX() - 17.0f, 3.0f + step * (float) index, 34.0f, 24.0f);
            g.setColour(juce::Colour(0xff3a3e44));
            g.fillRoundedRectangle(cap, 4.0f);
            g.setColour(juce::Colour(0xffe8eaed));
            g.fillRect(cap.getX() + 5.0f, cap.getCentreY() - 2.0f, cap.getWidth() - 10.0f, 4.0f);
        }
        void mouseDown(const juce::MouseEvent& e) override { move(e); }
        void mouseDrag(const juce::MouseEvent& e) override { move(e); }

    private:
        void move(const juce::MouseEvent& e) {
            const int n = (int) order.size();
            const int chosen = juce::jlimit(0, n - 1, e.y * n / juce::jmax(1, getHeight()));
            if (chosen != index) attachment.setValueAsCompleteGesture((float) order[(size_t) chosen]);
        }
        void show(int value) {
            for (size_t i = 0; i < order.size(); ++i)
                if (order[i] == value) index = (int) i;
            setTooltip(parameter.getName(100) + ": " + parameter.getCurrentValueAsText());
            repaint();
        }
        juce::RangedAudioParameter& parameter;
        std::vector<int> order;
        int index = 0;
        juce::ParameterAttachment attachment;
    };

    class FaderLook final : public juce::LookAndFeel_V4 {
    public:
        int getSliderThumbRadius(juce::Slider&) override { return 22; }
        void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                              juce::Slider::SliderStyle, juce::Slider& s) override {
            const float cx = (float) x + (float) w * 0.5f;
            g.setColour(juce::Colour(0xff0c0d0f));
            g.fillRoundedRectangle(cx - 6.0f, (float) y - 14.0f, 12.0f, (float) h + 28.0f, 6.0f);
            const auto colour = s.findColour(juce::Slider::thumbColourId);
            const juce::Rectangle<float> cap(cx - 31.0f, pos - 20.0f, 62.0f, 40.0f);
            g.setColour(juce::Colours::black.withAlpha(0.5f));
            g.fillRoundedRectangle(cap.translated(3.0f, 5.0f), 5.0f);
            g.setColour(colour);
            g.fillRoundedRectangle(cap, 5.0f);
            g.setColour(colour.brighter(0.5f));
            g.drawRoundedRectangle(cap.reduced(1.0f), 5.0f, 2.0f);
            g.setColour(colour.getBrightness() > 0.6f ? juce::Colour(0xff555a60) : juce::Colour(0xffe8eaed));
            g.fillRect(cap.getX() + 8.0f, pos - 2.0f, cap.getWidth() - 16.0f, 4.0f);
        }
    };

    class KnobLook final : public juce::LookAndFeel_V4 {
    public:
        void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                              float start, float end, juce::Slider&) override {
            const auto c = juce::Rectangle<int>(x, y, w, h).toFloat().getCentre();
            g.setColour(juce::Colour(0xff0d0e10));
            g.fillEllipse(c.x - 52.0f, c.y - 52.0f, 104.0f, 104.0f);
            g.setColour(juce::Colour(0xff3a3e44));
            g.fillEllipse(c.x - 38.0f, c.y - 38.0f, 76.0f, 76.0f);
            g.setColour(juce::Colour(0xff8f959b));
            g.fillEllipse(c.x - 28.0f, c.y - 28.0f, 56.0f, 56.0f);
            const float a = start + pos * (end - start);
            g.setColour(juce::Colours::white);
            g.drawLine({ c.getPointOnCircumference(14.0f, a), c.getPointOnCircumference(50.0f, a) }, 6.0f);
        }
    };

    static juce::Rectangle<int> at(int x, int y, int w, int h) { return { x - originX, y - originY, w, h }; }
    static juce::Rectangle<float> box(int x1, int y1, int x2, int y2) {
        return juce::Rectangle<int>(x1, y1, x2 - x1, y2 - y1).toFloat();
    }

    void addFader(const char* id, int x, int top, int bottom, juce::Colour cap) {
        auto s = std::make_unique<juce::Slider>(juce::Slider::LinearVertical, juce::Slider::NoTextBox);
        s->setLookAndFeel(&faderLook);
        s->setColour(juce::Slider::thumbColourId, cap);
        s->setWantsKeyboardFocus(false);
        s->setBounds(at(x - 35, top - 22, 70, bottom - top + 44));
        addAndMakeVisible(*s);
        faderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, id, *s));
        // Set after the attachment, which installs its own text functions.
        auto* parameter = apvts.getParameter(id);
        s->textFromValueFunction = [parameter] (double v) { return parameter->getName(100) + ": " + ui::valueText(*parameter, (float) v); };
        s->setPopupDisplayEnabled(true, true, this);
        s->setDoubleClickReturnValue(true, parameter->convertFrom0to1(parameter->getDefaultValue()));
        faders.push_back(std::move(s));
    }

    void addSwitch(const char* id, int x, int top, int bottom, std::vector<int> order) {
        auto lever = std::make_unique<Lever>(apvts, id, std::move(order));
        lever->setBounds(at(x - 19, top, 38, bottom - top));
        addAndMakeVisible(*lever);
        levers.push_back(std::move(lever));
    }

    void text(juce::Graphics& g, const juce::String& words, int cx, int cy, int size) const {
        g.setColour(ink);
        g.setFont(ui::font((float) size, true));
        g.drawText(words, cx - 190, cy - 15, 380, 30, juce::Justification::centred);
    }
    // Lines across a fader's travel, with the numbers at `numbers` unless it is zero.
    void scale(juce::Graphics& g, int left, int right, int top, int bottom, int numbers, int step = 1) const {
        for (int i = 0; i <= 5; i += step) {
            const float y = (float) bottom - (float) (bottom - top) * (float) i / 5.0f;
            g.setColour(ink.withAlpha(0.6f));
            g.fillRect((float) left, y - 1.0f, (float) (right - left), 2.0f);
            if (numbers != 0) text(g, juce::String(i * 2), numbers, (int) y, 14);
        }
    }
    void stroke(juce::Graphics& g, std::initializer_list<juce::Point<int>> points) const {
        juce::Path p;
        p.startNewSubPath(points.begin()->toFloat());
        for (auto q = points.begin() + 1; q != points.end(); ++q) p.lineTo(q->toFloat());
        g.setColour(ink);
        g.strokePath(p, juce::PathStrokeType(2.5f));
    }
    void arrow(juce::Graphics& g, std::initializer_list<juce::Point<int>> points) const {
        const auto from = points.begin()->toFloat(), to = (points.begin() + 1)->toFloat();
        g.setColour(ink);
        g.drawArrow({ from, to }, 2.5f, 11.0f, 10.0f);
    }
    void saw(juce::Graphics& g, int x, int y) const {
        stroke(g, { { x - 16, y + 7 }, { x, y - 7 }, { x, y + 7 }, { x + 16, y - 7 }, { x + 16, y + 7 } });
    }
    void triangle(juce::Graphics& g, int x, int y) const {
        stroke(g, { { x - 16, y + 7 }, { x - 8, y - 7 }, { x, y + 7 }, { x + 8, y - 7 }, { x + 16, y + 7 } });
    }
    void square(juce::Graphics& g, int x, int y) const {
        stroke(g, { { x - 16, y + 7 }, { x - 16, y - 7 }, { x - 5, y - 7 }, { x - 5, y + 7 }, { x + 5, y + 7 },
                    { x + 5, y - 7 }, { x + 16, y - 7 }, { x + 16, y + 7 } });
    }
    void drawScrew(juce::Graphics& g, juce::Point<int> p) const {
        g.setColour(juce::Colour(0xff0c0d0f));
        g.fillEllipse((float) p.x - 13.0f, (float) p.y - 13.0f, 26.0f, 26.0f);
        g.setColour(juce::Colour(0xff8f959b));
        g.drawLine((float) p.x - 7.0f, (float) p.y, (float) p.x + 7.0f, (float) p.y, 3.0f);
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<bool()> powered;
    std::function<void(bool)> setPower;
    const juce::Colour ink { 0xffe9ebe8 }, blue { 0xff3fb6e8 };
    FaderLook faderLook;
    KnobLook knobLook;
    juce::Slider range;
    juce::TextButton power;
    std::vector<std::unique_ptr<juce::Slider>> faders;
    std::vector<std::unique_ptr<Lever>> levers;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rangeAttachment;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> faderAttachments;
};
