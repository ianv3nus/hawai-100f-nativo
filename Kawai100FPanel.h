#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include <vector>
#include "BinaryData.h"

// Photographic, interactive recreation of the Kawai 100F front panel.
// The supplied panel photograph is the visual surface; JUCE sliders are layered
// over the original fader tracks and remain attached to the existing APVTS.
class Kawai100FPanel final : public juce::Component
{
public:
    explicit Kawai100FPanel(juce::AudioProcessorValueTreeState& apvts)
    {
        panelImage = juce::ImageCache::getFromMemory(BinaryData::kawai100f_panel_png,
                                                     BinaryData::kawai100f_panel_pngSize);

        struct Item { const char* id; float x; float top; float bottom; juce::Colour cap; };
        // Coordinates are in the rectified 1400 x 465 photograph.
        static constexpr Item items[] {
            { "env1Attack", 169.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "env1Decay",  239.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "env2Attack", 438.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "env2Decay",  509.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "tune",       737.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "cutoff",    1008.0f, 91.0f, 190.0f, juce::Colour(0xffe5e6d8) },
            { "peak",      1107.0f, 91.0f, 190.0f, juce::Colour(0xffe5e6d8) },
            { "vcaGain",   1273.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "hpf",       1370.0f, 91.0f, 190.0f, juce::Colour(0xffaeb7b9) },
            { "volume",    110.0f, 252.0f, 354.0f, juce::Colour(0xffc52d39) },
            { "portamento",290.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "lfoRate",   410.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "delayVib",  585.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "vcoLfo",    659.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "vcoEnv",    730.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "vcfExp",   1027.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "vcfLfo",   1100.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) },
            { "vcfEnv",   1168.0f, 252.0f, 354.0f, juce::Colour(0xffaeb7b9) }
        };

        for (size_t i = 0; i < std::size(items); ++i)
        {
            auto s = std::make_unique<juce::Slider>();
            s->setSliderStyle(juce::Slider::LinearVertical);
            s->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s->setRange(0.0, 1.0, 0.0001);
            s->setLookAndFeel(&lookAndFeel);
            lookAndFeel.setCapColour((int)i, items[i].cap);
            s->setMouseCursor(juce::MouseCursor::PointingHandCursor);
            s->setComponentID(juce::String((int)i));
            addAndMakeVisible(*s);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, items[i].id, *s);
            sliders[i] = std::move(s);
            positions[i] = { items[i].x, items[i].top, items[i].bottom };
        }
        setSize(1400, 465);
    }

    ~Kawai100FPanel() override
    {
        for (auto& s : sliders) if (s) s->setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff20252a));
        if (panelImage.isValid())
            g.drawImage(panelImage, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    }

    void resized() override
    {
        const auto sx = (float)getWidth() / 1400.0f;
        const auto sy = (float)getHeight() / 465.0f;
        for (size_t i = 0; i < sliders.size(); ++i)
        {
            const auto p = positions[i];
            const int x = juce::roundToInt(p.x * sx);
            const int y = juce::roundToInt(p.top * sy);
            const int bottom = juce::roundToInt(p.bottom * sy);
            sliders[i]->setBounds(x - juce::roundToInt(22 * sx), y,
                                  juce::jmax(juce::roundToInt(44 * sx), 1),
                                  juce::jmax(bottom - y, 1));
        }
    }

private:
    struct SliderPosition { float x = 0, top = 0, bottom = 0; };

    class PanelLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void setCapColour(int index, juce::Colour colour) { colours[(size_t)index] = colour; }
        void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPos, float, float, juce::Slider::SliderStyle,
                              juce::Slider& slider) override
        {
            const auto index = (size_t)juce::jlimit(0, 17, slider.getComponentID().getIntValue());
            auto c = colours[index];
            const float w = juce::jmin(35.0f, (float)width - 5.0f);
            const float h = 17.0f;
            const float cx = (float)x + (float)width * 0.5f;
            const float cy = sliderPos;
            auto r = juce::Rectangle<float>(cx - w * 0.5f, cy - h * 0.5f, w, h);
            g.setColour(juce::Colours::black.withAlpha(0.68f));
            g.fillRoundedRectangle(r.translated(1.2f, 1.5f), 2.0f);
            g.setColour(c);
            g.fillRoundedRectangle(r, 2.0f);
            g.setColour(c.brighter(0.32f));
            g.drawLine(r.getX() + 2.0f, r.getY() + 2.0f, r.getRight() - 2.0f, r.getY() + 2.0f, 1.0f);
            g.setColour(juce::Colours::black.withAlpha(0.45f));
            g.drawLine(cx, r.getY() + 2.0f, cx, r.getBottom() - 2.0f, 1.0f);
        }
        void setCurrentIndex(int i) { currentIndex = i; }
    private:
        std::array<juce::Colour, 18> colours {};
        int currentIndex = 0;
    };

    juce::Image panelImage;
    PanelLookAndFeel lookAndFeel;
    std::array<std::unique_ptr<juce::Slider>, 18> sliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 18> attachments;
    std::array<SliderPosition, 18> positions {};
};
