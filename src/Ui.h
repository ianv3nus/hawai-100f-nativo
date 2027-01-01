// Colours, look and small controls shared by every page of the editor.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace ui {
const juce::Colour back(0xff14171c), card(0xff1e232b), well(0xff0e1115), line(0xff333b47),
    text(0xffe8eaed), dim(0xff99a3b0), accent(0xff3fb6e8), warm(0xffe8a23f);

inline juce::Font font(float size, bool bold = false) {
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawCard(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title) {
    const auto r = area.toFloat();
    g.setColour(card);
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(line);
    g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);
    g.setColour(accent);
    g.setFont(font(13.0f, true));
    g.drawText(title, area.withHeight(28), juce::Justification::centred);
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, back);
        setColour(juce::ComboBox::backgroundColourId, well);
        setColour(juce::ComboBox::outlineColourId, line);
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::ComboBox::arrowColourId, accent);
        setColour(juce::PopupMenu::backgroundColourId, card);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour(juce::PopupMenu::highlightedTextColourId, well);
        setColour(juce::TextButton::buttonColourId, card);
        setColour(juce::TextButton::buttonOnColourId, accent);
        setColour(juce::TextButton::textColourOffId, text);
        setColour(juce::TextButton::textColourOnId, well);
        setColour(juce::Label::textColourId, text);
        setColour(juce::ToggleButton::textColourId, text);
        setColour(juce::ToggleButton::tickColourId, accent);
        setColour(juce::ToggleButton::tickDisabledColourId, dim);
        setColour(juce::Slider::textBoxTextColourId, dim);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override {
        const auto box = juce::Rectangle<int>(x, y, w, h).toFloat();
        const float radius = juce::jmin(box.getWidth(), box.getHeight()) * 0.5f - 4.0f;
        const auto c = box.getCentre();
        const float angle = start + pos * (end - start);
        juce::Path track, value;
        track.addCentredArc(c.x, c.y, radius, radius, 0, start, end, true);
        value.addCentredArc(c.x, c.y, radius, radius, 0, start, angle, true);
        const juce::PathStrokeType stroke(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour(line); g.strokePath(track, stroke);
        g.setColour(accent); g.strokePath(value, stroke);
        g.setColour(well); g.fillEllipse(c.x - radius + 5, c.y - radius + 5, (radius - 5) * 2, (radius - 5) * 2);
        g.setColour(text);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.0f, angle) }, 2.5f);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override {
        if (style != juce::Slider::LinearVertical) {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0.0f, 0.0f, style, slider);
            return;
        }
        const float cx = (float) x + (float) w * 0.5f;
        g.setColour(line);
        for (int i = 0; i <= 5; ++i) {
            const float ty = (float) y + (float) h * (float) i / 5.0f;
            g.fillRect(cx - 14.0f, ty, 28.0f, 1.0f);
        }
        g.setColour(well);
        g.fillRoundedRectangle(cx - 3.0f, (float) y - 4.0f, 6.0f, (float) h + 8.0f, 3.0f);
        const juce::Rectangle<float> cap(cx - 17.0f, pos - 7.0f, 34.0f, 14.0f);
        g.setColour(juce::Colour(0xffc9ced6));
        g.fillRoundedRectangle(cap, 3.0f);
        g.setColour(well);
        g.fillRect(cap.getX() + 4.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 8.0f, 2.0f);
    }
};

// A parameter value with its unit, read from the unit in the parameter's name.
inline juce::String valueText(juce::RangedAudioParameter& parameter, float v) {
    const auto name = parameter.getName(100);
    if (name.contains("(Hz)")) {
        if (v >= 1000.0f) return juce::String(v / 1000.0f, 1) + " kHz";
        return juce::String(v, v < 100.0f ? 1 : 0) + " Hz";
    }
    if (name.contains("(s)")) return v < 1.0f ? juce::String(juce::roundToInt(v * 1000.0f)) + " ms" : juce::String(v, 2) + " s";
    const auto& range = parameter.getNormalisableRange();
    if (range.start == 0.0f && range.end == 1.0f) return juce::String(juce::roundToInt(v * 100.0f)) + " %";
    return juce::String(v, 2);
}
}
