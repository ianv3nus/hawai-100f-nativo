#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include <vector>
#include <algorithm>

// Vector-drawn Kawai 100F control surface. Every control is attached to the
// processor APVTS; no bitmap panel is used as a background.
class Kawai100FPanel final : public juce::Component
{
public:
    explicit Kawai100FPanel(juce::AudioProcessorValueTreeState& state) : apvts(state)
    {
        buildSliders();
        buildChoices();
        addAndMakeVisible(antiClip);
        antiClip.setButtonText("ANTI-CLIP");
        antiClip.setColour(juce::ToggleButton::textColourId, text);
        antiClip.setColour(juce::ToggleButton::tickColourId, accent);
        antiClip.setColour(juce::ToggleButton::tickDisabledColourId, muted);
        antiClipAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, "antiClip", antiClip);
        setSize(1400, 700);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(bg);
        auto bounds = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff252c32));
        g.fillRoundedRectangle(bounds.reduced(7.0f), 12.0f);

        // Header strip
        auto header = bounds.reduced(7.0f).removeFromTop(66.0f);
        g.setColour(juce::Colour(0xff171d22));
        g.fillRoundedRectangle(header, 10.0f);
        g.setColour(accent);
        g.fillRoundedRectangle(header.removeFromLeft(6.0f), 3.0f);
        g.setColour(juce::Colour(0xfff0eee7));
        g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
        g.drawText("KAWAI 100F", 30, 17, 250, 28, juce::Justification::left);
        g.setColour(juce::Colour(0xff9ba5aa));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText("POLYPHONIC SYNTHESIZER  /  ANALOG MODEL", 31, 43, 340, 15, juce::Justification::left);
        g.setColour(accent.withAlpha(0.85f));
        g.drawText("100F", getWidth() - 100, 20, 70, 26, juce::Justification::centredRight);

        for (const auto& card : cards)
        {
            auto r = card.toFloat();
            g.setColour(juce::Colour(0xff303940));
            g.fillRoundedRectangle(r, 8.0f);
            g.setColour(juce::Colour(0xff46525a));
            g.drawRoundedRectangle(r, 8.0f, 1.0f);
            auto title = r.removeFromTop(34.0f);
            g.setColour(juce::Colour(0xff20282e));
            g.fillRoundedRectangle(title, 7.0f);
            g.fillRect(title.withTop(title.getBottom() - 7.0f));
            g.setColour(cardAccent[(&card - cards.data()) % cardAccent.size()]);
            g.fillRoundedRectangle(title.removeFromLeft(4.0f).reduced(0.0f, 7.0f), 2.0f);
            g.setColour(juce::Colour(0xffe9e7df));
            g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
            g.drawText(cardTitles[(&card - cards.data()) % cardTitles.size()], r.getX() + 12.0f, r.getY() - 34.0f, 260.0f, 34.0f, juce::Justification::centredLeft);
        }

        g.setColour(juce::Colour(0xff77838a));
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("HARDWARE-INSPIRED CONTROL LAYOUT  •  ALL PARAMETERS LIVE", 20, getHeight() - 19, getWidth() - 40, 12, juce::Justification::centred);
    }

    void resized() override
    {
        const float sx = (float)getWidth() / 1400.0f;
        const float sy = (float)getHeight() / 700.0f;
        auto scaleRect = [sx, sy](juce::Rectangle<int> r) {
            return juce::Rectangle<int>(juce::roundToInt(r.getX()*sx), juce::roundToInt(r.getY()*sy),
                juce::roundToInt(r.getWidth()*sx), juce::roundToInt(r.getHeight()*sy));
        };

        const juce::Rectangle<int> baseCards[] = {
            {16, 84, 676, 278}, {708, 84, 676, 278},
            {16, 374, 676, 278}, {708, 374, 676, 278}
        };
        for (size_t i=0; i<cards.size(); ++i) cards[i] = scaleRect(baseCards[i]);

        for (size_t i=0; i<sliders.size(); ++i)
        {
            const auto& d = sliderDefs[i];
            auto card = baseCards[d.card];
            const int x = card.getX() + 18 + d.slot * 104;
            const int y = card.getY() + 48;
            sliderLabels[i]->setBounds(scaleRect({x - 5, card.getY() + 33, 88, 14}));
            sliders[i]->setBounds(scaleRect({x, y, 78, 135}));
        }
        for (size_t i=0; i<combos.size(); ++i)
        {
            const auto& d = choiceDefs[i];
            auto card = baseCards[d.card];
            const int x = card.getX() + 18 + (d.slot % 3) * 210;
            const int y = card.getY() + 196 + (d.slot / 3) * 39;
            choiceLabels[i]->setBounds(scaleRect({x, y - 19, 194, 16}));
            combos[i]->setBounds(scaleRect({x, y, 194, 25}));
        }
        antiClip.setBounds(scaleRect({1125, 28, 145, 25}));
    }

private:
    static constexpr juce::uint32 bgColour = 0xff171d22;
    const juce::Colour bg { bgColour }, text { 0xffe8e6df }, muted { 0xff829097 }, accent { 0xffd34b42 };
    const std::array<juce::Colour,4> cardAccent { juce::Colour(0xffd34b42), juce::Colour(0xffd0a34a), juce::Colour(0xff8da7ad), juce::Colour(0xffc2c5bb) };
    const std::array<const char*,4> cardTitles { "VCO  /  MODULATION", "VCF  /  FILTER", "ENVELOPES", "VCA  /  OUTPUT" };

    struct SliderDef { const char* id; const char* label; int card; int slot; };
    static constexpr SliderDef sliderDefs[] = {
        {"tune","TUNE",0,0}, {"portamento","PORTAMENTO",0,1}, {"lfoRate","LFO RATE",0,2},
        {"delayVib","DELAY VIB",0,3}, {"vcoLfo","VCO LFO",0,4}, {"vcoEnv","VCO ENV",0,5},
        {"cutoff","CUTOFF",1,0}, {"peak","PEAK",1,1}, {"hpf","HPF",1,2},
        {"vcfExp","EXP",1,3}, {"vcfLfo","LFO",1,4}, {"vcfEnv","ENV I",1,5},
        {"env1Attack","ATTACK I",2,0}, {"env1Decay","DECAY I",2,1},
        {"env2Attack","ATTACK II",2,2}, {"env2Decay","DECAY II",2,3},
        {"vcaGain","INITIAL GAIN",3,0}, {"volume","MASTER",3,1}, {"mainsAmount","HUM",3,2}
    };
    struct ChoiceDef { const char* id; const char* label; int card; int slot; };
    static constexpr ChoiceDef choiceDefs[] = {
        {"source","SOURCE",0,0}, {"footage","RANGE",0,1}, {"vcoWave","WAVE",0,2},
        {"portamentoMode","PORTAMENTO MODE",0,3}, {"vcoEnvSource","VCO ENV SOURCE",0,4}, {"lfoWave","LFO WAVE",0,5},
        {"vcfModSource","MOD SOURCE",1,0}, {"topologyMode","FILTER MODE",1,1},
        {"env1Mode","ENV I MODE",2,0}, {"env2Mode","ENV II MODE",2,1}, {"envTrigger","TRIGGER",2,2},
        {"vcaModSource","VCA SOURCE",3,0}, {"mainsMode","MAINS",3,1}
    };

    class FaderLook final : public juce::LookAndFeel_V4
    {
    public:
        void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                              juce::Slider::SliderStyle, juce::Slider&) override
        {
            const float cx = x + w*0.5f;
            auto track = juce::Rectangle<float>(cx-2.0f, (float)y+7.0f, 4.0f, (float)h-30.0f);
            g.setColour(juce::Colour(0xff161c20)); g.fillRoundedRectangle(track, 2.0f);
            g.setColour(juce::Colour(0xff59666d)); g.drawRoundedRectangle(track, 2.0f, 1.0f);
            g.setColour(juce::Colour(0xffd34b42).withAlpha(0.7f));
            g.fillRoundedRectangle({cx-1.0f, pos, 2.0f, track.getBottom()-pos}, 1.0f);
            juce::Rectangle<float> cap(cx-18.0f, pos-8.0f, 36.0f, 16.0f);
            g.setColour(juce::Colours::black.withAlpha(0.55f)); g.fillRoundedRectangle(cap.translated(1.0f,2.0f), 3.0f);
            g.setColour(juce::Colour(0xffc8c9c3)); g.fillRoundedRectangle(cap, 3.0f);
            g.setColour(juce::Colour(0xfff2f0e9)); g.drawLine(cap.getX()+4.0f, cap.getY()+3.0f, cap.getRight()-4.0f, cap.getY()+3.0f, 1.0f);
            g.setColour(juce::Colour(0xff5d6669)); g.drawLine(cap.getX()+4.0f, cap.getCentreY(), cap.getRight()-4.0f, cap.getCentreY(), 1.0f);
        }
    };

    void buildSliders()
    {
        for (const auto& d : sliderDefs)
        {
            auto s = std::make_unique<juce::Slider>();
            s->setSliderStyle(juce::Slider::LinearVertical);
            s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 17);
            s->setColour(juce::Slider::textBoxTextColourId, text);
            s->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff222a30));
            s->setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff46525a));
            s->setLookAndFeel(&faderLook);
            s->setMouseCursor(juce::MouseCursor::PointingHandCursor);
            s->setTooltip(d.label);
            auto label = std::make_unique<juce::Label>();
            label->setText(d.label, juce::dontSendNotification);
            label->setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
            label->setJustificationType(juce::Justification::centred);
            label->setColour(juce::Label::textColourId, juce::Colour(0xffc4cbcd));
            addAndMakeVisible(*label);
            sliderLabels.push_back(std::move(label));
            addAndMakeVisible(*s);
            sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, d.id, *s));
            sliders.push_back(std::move(s));
        }
    }

    void buildChoices()
    {
        for (const auto& d : choiceDefs)
        {
            auto c = std::make_unique<juce::ComboBox>();
            c->setName(d.label);
            c->setTooltip(d.label);
            auto label = std::make_unique<juce::Label>();
            label->setText(d.label, juce::dontSendNotification);
            label->setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
            label->setColour(juce::Label::textColourId, juce::Colour(0xffaab4b8));
            addAndMakeVisible(*label);
            choiceLabels.push_back(std::move(label));
            c->setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff20282e));
            c->setColour(juce::ComboBox::textColourId, text);
            c->setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff65727a));
            c->setColour(juce::ComboBox::arrowColourId, accent);
            c->setJustificationType(juce::Justification::centredLeft);
            addAndMakeVisible(*c);
            choiceAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, d.id, *c));
            combos.push_back(std::move(c));
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    FaderLook faderLook;
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::Label>> sliderLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::Label>> choiceLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> choiceAttachments;
    juce::ToggleButton antiClip;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> antiClipAttachment;
    std::array<juce::Rectangle<int>,4> cards {};
};
