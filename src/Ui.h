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
                          juce::Slider::SliderStyle, juce::Slider&) override {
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

// A vertical fader bound to a parameter, with its name above and its value below.
class Fader : public juce::Component {
public:
    Fader(juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& name)
        : parameter(*state.getParameter(id)), title(name) {
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible(slider);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, id, slider);
        slider.setDoubleClickReturnValue(true, parameter.convertFrom0to1(parameter.getDefaultValue()));
    }
    void paint(juce::Graphics& g) override {
        auto area = getLocalBounds();
        g.setColour(text);
        g.setFont(font(11.0f, true));
        g.drawFittedText(title, area.removeFromTop(16), juce::Justification::centred, 1);
        g.setColour(dim);
        g.setFont(font(11.0f));
        g.drawText(valueText(), area.removeFromBottom(16), juce::Justification::centred);
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedTop(20).withTrimmedBottom(20)); }

private:
    // The parameter's value with its unit, read from the unit in the parameter's name.
    juce::String valueText() const {
        const float v = parameter.convertFrom0to1(parameter.getValue());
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
    juce::RangedAudioParameter& parameter;
    juce::String title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A selector with every position visible, like the slide switches of a hardware synth.
class Switch : public juce::Component {
public:
    Switch(juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& name,
           juce::StringArray labels, bool horizontalLayout = false)
        : title(name), horizontal(horizontalLayout),
          attachment(*state.getParameter(id), [this] (float v) { show(juce::roundToInt(v)); }) {
        for (int i = 0; i < labels.size(); ++i) {
            auto* b = buttons.add(new juce::TextButton(labels[i]));
            b->setConnectedEdges(horizontal ? ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < labels.size() - 1 ? juce::Button::ConnectedOnRight : 0))
                                            : ((i > 0 ? juce::Button::ConnectedOnTop : 0) | (i < labels.size() - 1 ? juce::Button::ConnectedOnBottom : 0)));
            b->setWantsKeyboardFocus(false);
            b->onClick = [this, i] { attachment.setValueAsCompleteGesture((float) i); };
            addAndMakeVisible(b);
        }
        attachment.sendInitialUpdate();
    }
    void paint(juce::Graphics& g) override {
        g.setColour(text);
        g.setFont(font(11.0f, true));
        g.drawFittedText(title, getLocalBounds().removeFromTop(16), juce::Justification::centred, 1);
    }
    void resized() override {
        auto area = getLocalBounds().withTrimmedTop(20);
        const int n = buttons.size();
        if (horizontal) {
            area = area.withHeight(juce::jmin(area.getHeight(), 30));
            const float w = (float) area.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
                buttons[i]->setBounds(area.getX() + juce::roundToInt(w * i), area.getY(),
                                      juce::roundToInt(w * (i + 1)) - juce::roundToInt(w * i), area.getHeight());
        } else {
            const int h = juce::jmin(28, area.getHeight() / n);
            for (auto* b : buttons) b->setBounds(area.removeFromTop(h));
        }
    }

private:
    void show(int index) {
        for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState(i == index, juce::dontSendNotification);
    }
    juce::String title;
    bool horizontal;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
};
}
