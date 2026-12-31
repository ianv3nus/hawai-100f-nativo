#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include <vector>

// HAWAI 100F — vector faceplate. Control travel remains vertical;
// the original-style slider caps are horizontal and wider than tall.
class Kawai100FPanel final : public juce::Component
{
public:
    explicit Kawai100FPanel(juce::AudioProcessorValueTreeState& s) : apvts(s)
    {
        buildSliders(); buildChoices();\n        rangeKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);\n        rangeKnob.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);\n        rangeKnob.setRotaryParameters(-2.35f,2.35f,true);\n        rangeKnob.setLookAndFeel(&rotaryLook);\n        addAndMakeVisible(rangeKnob);\n        rangeAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"footage",rangeKnob);\n        rangeLabel.setText("RANGE",juce::dontSendNotification);\n        rangeLabel.setJustificationType(juce::Justification::centred);\n        rangeLabel.setColour(juce::Label::textColourId,ink);\n        addAndMakeVisible(rangeLabel);
        addAndMakeVisible(antiClip);
        antiClip.setButtonText("ANTI-CLIP");
        antiClip.setColour(juce::ToggleButton::textColourId, ink);
        antiClip.setColour(juce::ToggleButton::tickColourId, blue);
        antiClipAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts,"antiClip",antiClip);
        setSize(1800,650);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff090b0d));
        auto p=getLocalBounds().toFloat().reduced(5.0f);
        g.setColour(juce::Colour(0xff25282a)); g.fillRoundedRectangle(p,5.0f);
        g.setColour(juce::Colour(0xff090a0b)); g.fillRect(p.removeFromTop(62.0f));
        g.setColour(blue); g.fillRect(10.0f,62.0f,(float)getWidth()-20.0f,3.0f);
        g.setColour(ink); g.setFont(juce::Font(juce::FontOptions(30.0f,juce::Font::bold)));
        g.drawText("HAWAI",28,12,175,38,juce::Justification::left);
        g.setColour(blue); g.drawText("100F",194,12,110,38,juce::Justification::left);
        g.setColour(juce::Colour(0xffc4c7c5)); g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText("MONOPHONIC ANALOG SYNTHESIZER",30,43,280,13,juce::Justification::left);
        g.setColour(ink); g.setFont(juce::Font(juce::FontOptions(12.0f,juce::Font::bold)));
        g.drawText("INIT PATCH",getWidth()/2-70,22,140,22,juce::Justification::centred);
        g.setColour(blue); g.drawRoundedRectangle((float)getWidth()/2-95.0f,14.0f,190.0f,34.0f,3.0f,1.2f);
        g.setColour(ink); g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText("SAVE     LOAD     SETTINGS",getWidth()-330,22,290,22,juce::Justification::centredRight);

        // Original-style panel groups: blue section rules, white legends and dividers.
        const Section sections[] = {
          {"ENV I",18,82,250,242},{"ENV II",274,82,250,242},{"VCO",530,82,300,242},
          {"AUDIO INPUT / NOISE",836,82,150,242},{"VCF",992,82,330,242},
          {"VCA",1328,82,170,242},{"HPF",1504,82,150,242},{"POWER",1660,82,120,242},
          {"VOLUME",18,332,190,285},{"PORTAMENTO",214,332,210,285},
          {"LFO",430,332,240,285},{"DELAY VIB.",676,332,190,285},
          {"VCO MODULATION",872,332,430,285},{"VCF MODULATION",1308,332,472,285}
        };
        for (const auto& s:sections) {
            g.setColour(juce::Colour(0xff101315)); g.fillRect((float)s.x,(float)s.y,(float)s.w,(float)s.h);
            g.setColour(juce::Colour(0xff596166)); g.drawRect((float)s.x,(float)s.y,(float)s.w,(float)s.h,1.0f);
            g.setColour(blue); g.fillRect((float)s.x+10.0f,(float)s.y+28.0f,(float)s.w-20.0f,2.0f);
            g.setColour(ink); g.setFont(juce::Font(juce::FontOptions(13.0f,juce::Font::bold)));
            g.drawText(s.name,s.x+8,s.y+5,s.w-16,20,juce::Justification::centred);
        }

        // White signal-flow paths and arrowheads are functional diagram artwork, not decoration.
        g.setColour(juce::Colour(0xffe7e8e4));
        g.drawLine(670,170,836,170,2.0f); arrow(g,836,170,1);
        g.drawLine(986,170,992,170,2.0f); arrow(g,992,170,1);
        g.drawLine(1322,170,1328,170,2.0f); arrow(g,1328,170,1);
        g.drawLine(1498,170,1504,170,2.0f); arrow(g,1504,170,1);
        g.drawLine(1654,170,1660,170,2.0f); arrow(g,1660,170,1);
        g.drawLine(90,310,90,326,1.5f); arrow(g,90,310,-1);
        g.drawLine(640,310,640,326,1.5f); arrow(g,640,310,-1);
        g.drawLine(1100,310,1100,326,1.5f); arrow(g,1100,310,-1);
        g.drawLine(1500,310,1500,326,1.5f); arrow(g,1500,310,-1);
        g.drawLine(870,500,872,500,1.5f);
        g.drawLine(1302,500,1308,500,1.5f);

        g.setColour(juce::Colour(0xffaeb5b6)); g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("LOW   64'   32'   16'   8'   4'   2'",550,112,260,15,juce::Justification::centred);
        g.drawText("SAW / RECTANGLE",550,292,260,14,juce::Justification::centred);
        g.drawText("KYBD TRIG  /  LFO TRIG",24,306,490,12,juce::Justification::centred);
        g.drawText("EXP.P CV  •  LFO  •  ENV I  •  VCO",1320,590,445,14,juce::Justification::centred);
        g.setColour(juce::Colour(0xffd34b42)); g.fillEllipse(1707,115,15,15);
        g.setColour(ink); g.setFont(juce::Font(juce::FontOptions(9.0f,juce::Font::bold)));
        g.drawText("POWER",1670,95,100,14,juce::Justification::centred);
        g.setColour(juce::Colour(0xffc7c8c3)); g.drawRoundedRectangle(1700,145,30,66,3.0f,1.0f);
        g.drawLine(1715,153,1715,175,2.0f);
        g.setColour(juce::Colour(0xff8c9699)); g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("HAWAI 100F  •  37-KEY MONOPHONIC SYNTHESIZER",20,getHeight()-17,getWidth()-40,12,juce::Justification::centred);
    }

    void resized() override
    {
        const float sx=(float)getWidth()/1800.0f, sy=(float)getHeight()/650.0f;
        auto R=[&](int x,int y,int w,int h){return juce::Rectangle<int>(juce::roundToInt(x*sx),juce::roundToInt(y*sy),juce::roundToInt(w*sx),juce::roundToInt(h*sy));};
        for(size_t i=0;i<sliders.size();++i) {
            const auto& d=sliderDefs[i]; auto r=R(d.x,d.y,58,168);
            sliders[i]->setBounds(r);
            sliderLabels[i]->setBounds(R(d.x-15,d.y-18,88,16));
        }
        for(size_t i=0;i<combos.size();++i) {
            const auto& d=choiceDefs[i];
            choiceLabels[i]->setBounds(R(d.x,d.y-17,d.w,14));
            combos[i]->setBounds(R(d.x,d.y,d.w,23));
        }
        antiClip.setBounds(R(1515,24,105,25));\n        rangeKnob.setBounds(R(565,145,112,112));\n        rangeLabel.setBounds(R(565,125,112,16));
    }

private:
    struct Section { const char* name; int x,y,w,h; };
    struct SliderDef { const char* id; const char* label; int x,y; };
    struct ChoiceDef { const char* id; const char* label; int x,y,w; };
    static constexpr SliderDef sliderDefs[] = {
      {"env1Attack","ATTACK",38,145},{"env1Decay","DECAY",145,145},
      {"env2Attack","ATTACK",294,145},{"env2Decay","DECAY",401,145},
      {"tune","TUNE",748,145},{"cutoff","CUTOFF",1080,145},{"peak","PEAK",1200,145},
      {"vcaGain","GAIN",1385,145},{"hpf","CUT OFF",1545,145},
      {"volume","VOLUME",82,435},{"portamento","PORTAMENTO",330,435},
      {"lfoRate","FREQUENCY",485,435},{"delayVib","DELAY VIB.",730,435},
      {"vcoLfo","LFO",930,435},{"vcoEnv","ENV",1045,435},{"vcfLfo","LFO",1190,435},
      {"vcfEnv","ENV I",1390,435},{"vcfExp","EXP.P CV",1570,435}
    };
    static constexpr ChoiceDef choiceDefs[] = {
      {"source","SOURCE",550,270,115},
      {"vcoWave","WAVEFORM",685,270,125},{"portamentoMode","MODE",235,435,70},
      {"vcfModSource","VCF SOURCE",1010,245,270},{"lfoWave","WAVEFORM",535,565,115},
      {"vcoEnvSource","VCO ENV SOURCE",900,565,160},{"envTrigger","TRIGGER",280,285,180},
      {"env1Mode","ENV I MODE",28,270,205},{"env2Mode","ENV II MODE",285,270,205},
      {"topologyMode","FILTER MODE",1020,270,240},{"vcaModSource","VCA SOURCE",1360,270,120},
      {"mainsMode","MAINS MODE",1680,565,90}
    };

    class RotaryLook final : public juce::LookAndFeel_V4 {\n    public:\n      void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float start,float end,juce::Slider&) override {\n        auto b=juce::Rectangle<float>((float)x+12,(float)y+12,(float)w-24,(float)h-24);\n        g.setColour(juce::Colour(0xff07090a)); g.fillEllipse(b.expanded(2));\n        g.setColour(juce::Colour(0xff687176)); g.drawEllipse(b,1.2f);\n        auto a=start+pos*(end-start); auto c=b.getCentre();\n        juce::Path arc; arc.addCentredArc(c.x,c.y,b.getWidth()*0.5f,b.getHeight()*0.5f,0,start,a,true);\n        g.setColour(juce::Colour(0xff168ac5)); g.strokePath(arc,juce::PathStrokeType(3.0f));\n        juce::Path pointer; pointer.startNewSubPath(c.x,c.y); pointer.lineTo(c.x+std::sin(a)*b.getWidth()*0.36f,c.y-std::cos(a)*b.getHeight()*0.36f);\n        g.setColour(juce::Colour(0xffe7e8e3)); g.strokePath(pointer,juce::PathStrokeType(3.0f));\n      }\n    };\n    class FaderLook final : public juce::LookAndFeel_V4 {
    public:
      void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float,float,juce::Slider::SliderStyle,juce::Slider&) override {
        const float cx=x+w*0.5f;
        juce::Rectangle<float> track(cx-2.0f,(float)y+5.0f,4.0f,(float)h-12.0f);
        g.setColour(juce::Colour(0xff050607)); g.fillRoundedRectangle(track,2.0f);
        g.setColour(juce::Colour(0xff8b9292)); g.drawRoundedRectangle(track,2.0f,0.8f);
        // Wide, low cap; vertical travel is unchanged.
        juce::Rectangle<float> cap(cx-22.0f,pos-7.0f,44.0f,14.0f);
        g.setColour(juce::Colours::black.withAlpha(0.7f)); g.fillRoundedRectangle(cap.translated(1.0f,2.0f),2.0f);
        g.setColour(juce::Colour(0xffb9bdb9)); g.fillRoundedRectangle(cap,2.0f);
        g.setColour(juce::Colour(0xfff1f1eb)); g.drawLine(cap.getX()+4,cap.getY()+3,cap.getRight()-4,cap.getY()+3,1.0f);
      }
    };
    void arrow(juce::Graphics& g,float x,float y,int dir) {
        juce::Path p; p.startNewSubPath(x-6,y-dir*5); p.lineTo(x,y); p.lineTo(x+6,y-dir*5);
        g.strokePath(p,juce::PathStrokeType(2.0f));
    }
    void buildSliders() {
      for(const auto& d:sliderDefs) {
        auto s=std::make_unique<juce::Slider>(); s->setSliderStyle(juce::Slider::LinearVertical);
        s->setTextBoxStyle(juce::Slider::NoTextBox,false,0,0); s->setLookAndFeel(&faderLook); s->setTooltip(d.label);
        auto l=std::make_unique<juce::Label>(); l->setText(d.label,juce::dontSendNotification);
        l->setFont(juce::Font(juce::FontOptions(9.0f,juce::Font::bold))); l->setJustificationType(juce::Justification::centred);
        l->setColour(juce::Label::textColourId,ink); addAndMakeVisible(*l); sliderLabels.push_back(std::move(l));
        addAndMakeVisible(*s); sliderAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,d.id,*s));
        sliders.push_back(std::move(s));
      }
    }
    void buildChoices() {
      for(const auto& d:choiceDefs) {
        auto c=std::make_unique<juce::ComboBox>(); c->setTooltip(d.label);
        c->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff171b1d));
        c->setColour(juce::ComboBox::textColourId,ink); c->setColour(juce::ComboBox::outlineColourId,juce::Colour(0xff687176));
        c->setColour(juce::ComboBox::arrowColourId,blue); addAndMakeVisible(*c);
        choiceAttachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,d.id,*c)); combos.push_back(std::move(c));
        auto l=std::make_unique<juce::Label>(); l->setText(d.label,juce::dontSendNotification);
        l->setFont(juce::Font(juce::FontOptions(8.0f,juce::Font::bold))); l->setColour(juce::Label::textColourId,ink);
        l->setJustificationType(juce::Justification::centred); addAndMakeVisible(*l); choiceLabels.push_back(std::move(l));
      }
    }
    juce::AudioProcessorValueTreeState& apvts;
    const juce::Colour ink{0xffe7e8e3},blue{0xff168ac5};
    FaderLook faderLook;\n    RotaryLook rotaryLook;\n    juce::Slider rangeKnob;\n    juce::Label rangeLabel;\n    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rangeAttachment;
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::Label>> sliderLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::Label>> choiceLabels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> choiceAttachments;
    juce::ToggleButton antiClip;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> antiClipAttachment;
};
