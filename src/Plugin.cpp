#include <juce_audio_utils/juce_audio_utils.h>
#include "Limiter.h"
#include "Presets.h"

namespace {
using hawai::Params;

struct Choice { const char* id; const char* name; int Params::*field; juce::StringArray values; };
struct Number { const char* id; const char* name; double Params::*field; float min, max, centre; };

const std::vector<Choice>& choices() {
    static const std::vector<Choice> c {
        { "source", "Source", &Params::source, { "Audio In", "VCO", "Noise" } },
        { "footage", "VCO Range", &Params::footage, { "LOW", "64", "32", "16", "8", "4", "2" } },
        { "vcoWave", "VCO Wave", &Params::vcoWave, { "Saw", "Square" } },
        { "portamentoMode", "Portamento Mode", &Params::portamentoMode, { "A", "B", "C" } },
        { "vcfModSource", "VCF Mod Source", &Params::vcfModSource, { "EXP", "SAW", "SQ" } },
        { "topologyMode", "VCF Topology", &Params::topologyMode, { "Original", "470 ohm mod" } },
        { "lfoWave", "LFO Wave", &Params::lfoWave, { "Triangle", "Saw", "Square" } },
        { "vcoEnvSource", "VCO Env Source", &Params::vcoEnvSource, { "ENV I", "ENV II" } },
        { "envTrigger", "Env Trigger", &Params::envTrigger, { "Keyboard", "LFO" } },
        { "env1Mode", "ENV I Mode", &Params::env1Mode, { "ADR", "AD", "AR" } },
        { "env2Mode", "ENV II Mode", &Params::env2Mode, { "ADR", "AD", "AR" } },
        { "vcaModSource", "VCA Mod Source", &Params::vcaModSource, { "Keyboard", "ENV II" } },
        { "mainsMode", "Mains Hum", &Params::mainsMode, { "220V 50Hz", "100V 60Hz", "Off" } },
    };
    return c;
}

const std::vector<Number>& numbers() {
    static const std::vector<Number> n {
        { "tune", "Tune (semitones)", &Params::tuneSemitones, -7, 7, 0 },
        { "portamento", "Portamento", &Params::portamentoTime, 0, 1, 0.5f },
        { "cutoff", "VCF Cutoff (Hz)", &Params::cutoffHz, 16, 20000, 640 },
        { "peak", "VCF Peak", &Params::peak, 0, 1, 0.5f },
        { "vcfExp", "VCF Exp", &Params::vcfExp, 0, 1, 0.5f },
        { "vcfLfo", "VCF LFO", &Params::vcfLfo, 0, 1, 0.5f },
        { "vcfEnv", "VCF ENV I", &Params::vcfEnvI, 0, 1, 0.5f },
        { "lfoRate", "LFO Rate (Hz)", &Params::lfoRateHz, 0.03f, 50, 1.22f },
        { "delayVib", "VCO Delay Vibrato", &Params::vcoDelayVib, 0, 1, 0.5f },
        { "vcoLfo", "VCO LFO", &Params::vcoLfo, 0, 1, 0.5f },
        { "vcoEnv", "VCO Env", &Params::vcoEnv, 0, 1, 0.5f },
        { "env1Attack", "ENV I Attack (s)", &Params::env1Attack, 0.001f, 1.4f, 0.2f },
        { "env1Decay", "ENV I Decay (s)", &Params::env1Decay, 0.02f, 2.2f, 0.5f },
        { "env2Attack", "ENV II Attack (s)", &Params::env2Attack, 0.001f, 1.4f, 0.2f },
        { "env2Decay", "ENV II Decay (s)", &Params::env2Decay, 0.02f, 2.2f, 0.5f },
        { "vcaGain", "VCA Initial Gain", &Params::vcaInitialGain, 0, 1, 0.5f },
        { "hpf", "HPF Cutoff (Hz)", &Params::hpfHz, 10, 16000, 400 },
        { "mainsAmount", "Hum Amount", &Params::mainsAmount, 0, 1, 0.5f },
        { "volume", "Volume", &Params::masterVolume, 0, 1, 0.5f },
    };
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const Params d;
    for (auto& c : choices())
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { c.id, 1 }, c.name, c.values, d.*c.field));
    for (auto& n : numbers()) {
        juce::NormalisableRange<float> range(n.min, n.max);
        if (n.centre > 0) range.setSkewForCentre(n.centre);
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { n.id, 1 }, n.name, range, (float) (d.*n.field),
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                [] (float v, int) { return juce::String(v, std::abs(v) >= 100 ? 0 : 3); })));
    }
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "antiClip", 1 }, "Anti-clip limiter", true));
    return l;
}
}

class HawaiProcessor : public juce::AudioProcessor {
public:
    HawaiProcessor()
        : AudioProcessor(BusesProperties()
              .withInput("Audio In", juce::AudioChannelSet::mono(),
                         juce::PluginHostType::getPluginLoadedAs() == wrapperType_Standalone)
              .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          state(*this, nullptr, "hawai100f", layout()) {
        for (auto& c : choices()) choiceValues.push_back(state.getRawParameterValue(c.id));
        for (auto& n : numbers()) numberValues.push_back(state.getRawParameterValue(n.id));
        antiClip = state.getRawParameterValue("antiClip");
    }

    const juce::String getName() const override { return "Hawai 100F"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto in = l.getMainInputChannelSet();
        const auto out = l.getMainOutputChannelSet();
        return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
            && (in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay(double sampleRate, int) override {
        voice.prepare(sampleRate, current());
        limiter.prepare(sampleRate);
        keyboard.reset();
    }
    void releaseResources() override {}
    void reset() override { voice.allNotesOff(); }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals noDenormals;
        const int total = buffer.getNumSamples();
        keyboard.processNextMidiBuffer(midi, 0, total, true);
        voice.setParams(current());
        const bool limit = antiClip->load() > 0.5f;
        const bool hasInput = getTotalNumInputChannels() > 0;
        const int outs = getTotalNumOutputChannels();

        auto event = midi.cbegin();
        int pos = 0;
        while (pos < total) {
            while (event != midi.cend() && (*event).samplePosition <= pos) { handle((*event).getMessage()); ++event; }
            // 128-sample slices like the web worklet, cut short at the next MIDI event.
            int len = std::min(128, total - pos);
            if (event != midi.cend()) len = std::min(len, std::max(1, (*event).samplePosition - pos));
            // Input and output share the buffer, so copy the input before writing.
            if (hasInput) juce::FloatVectorOperations::copy(ext, buffer.getReadPointer(0, pos), len);
            voice.process(mono, len, hasInput ? ext : nullptr);
            for (int n = 0; n < len; ++n) {
                float s = std::isfinite(mono[n]) ? juce::jlimit(-4.0f, 4.0f, mono[n]) : 0.0f;
                s *= gain();
                mono[n] = limit ? limiter.process(s) : s;
            }
            for (int ch = 0; ch < outs; ++ch) buffer.copyFrom(ch, pos, mono, len);
            pos += len;
        }
        while (event != midi.cend()) { handle((*event).getMessage()); ++event; }
    }

    int getNumPrograms() override { return hawai::NUM_PRESETS; }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName(int i) override { Params p; return juce::String::fromUTF8(hawai::applyPreset(i, p)); }
    void changeProgramName(int, const juce::String&) override {}
    void setCurrentProgram(int i) override {
        if (i < 0 || i >= hawai::NUM_PRESETS) return;
        program = i;
        Params p = current();
        hawai::applyPreset(i, p);
        for (auto& c : choices()) set(c.id, (float) (p.*c.field));
        for (auto& n : numbers()) set(n.id, (float) (p.*n.field));
    }

    void getStateInformation(juce::MemoryBlock& data) override {
        auto tree = state.copyState();
        tree.setProperty("program", program, nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary(*xml, data);
    }
    void setStateInformation(const void* data, int size) override {
        if (auto xml = getXmlFromBinary(data, size))
            if (xml->hasTagName(state.state.getType())) {
                auto tree = juce::ValueTree::fromXml(*xml);
                program = juce::jlimit(0, hawai::NUM_PRESETS - 1, (int) tree.getProperty("program", 0));
                state.replaceState(tree);
            }
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    juce::MidiKeyboardState keyboard;

private:
    Params current() const {
        Params p;
        for (size_t i = 0; i < choiceValues.size(); ++i) p.*choices()[i].field = juce::roundToInt(choiceValues[i]->load());
        for (size_t i = 0; i < numberValues.size(); ++i) p.*numbers()[i].field = numberValues[i]->load();
        return p;
    }
    float gain() const { return numberValues.back()->load() * 0.6f; }
    void set(const char* id, float value) {
        if (auto* p = state.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
    }
    void handle(const juce::MidiMessage& m) {
        const int id = m.getChannel() * 128 + m.getNoteNumber();
        if (m.isNoteOn()) voice.noteOn(m.getNoteNumber(), id);
        else if (m.isNoteOff()) voice.noteOff(id);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) voice.allNotesOff();
        else if (m.isPitchWheel()) voice.setPitchBend((m.getPitchWheelValue() - 8192) / 8192.0);
    }

    juce::AudioProcessorValueTreeState state;
    std::vector<std::atomic<float>*> choiceValues, numberValues;
    std::atomic<float>* antiClip = nullptr;
    hawai::Voice voice;
    hawai::Limiter limiter;
    float mono[128] {}, ext[128] {};
    int program = 0;
};

// First-stage panel: preset list, every control, and a playable keyboard.
class HawaiEditor : public juce::AudioProcessorEditor {
public:
    explicit HawaiEditor(HawaiProcessor& p)
        : AudioProcessorEditor(p), processor(p), controls(p),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard) {
        for (int i = 0; i < p.getNumPrograms(); ++i) presets.addItem(p.getProgramName(i), i + 1);
        presets.setSelectedId(p.getCurrentProgram() + 1, juce::dontSendNotification);
        presets.onChange = [this] { processor.setCurrentProgram(presets.getSelectedId() - 1); };
        addAndMakeVisible(presets);
        addAndMakeVisible(controls);
        addAndMakeVisible(keys);
        setResizable(true, true);
        setSize(640, 700);
    }
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff0d1014)); }
    void resized() override {
        auto area = getLocalBounds().reduced(8);
        presets.setBounds(area.removeFromTop(28));
        keys.setBounds(area.removeFromBottom(90));
        controls.setBounds(area.reduced(0, 8));
    }
private:
    HawaiProcessor& processor;
    juce::ComboBox presets;
    juce::GenericAudioProcessorEditor controls;
    juce::MidiKeyboardComponent keys;
};

juce::AudioProcessorEditor* HawaiProcessor::createEditor() { return new HawaiEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HawaiProcessor(); }
