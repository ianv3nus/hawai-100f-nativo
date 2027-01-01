#include <juce_audio_utils/juce_audio_utils.h>
#include "Limiter.h"
#include "Presets.h"
#include "fx/Effects.h"
#include <array>

namespace {
using hawai::Params;

struct Choice { const char* id; const char* name; int Params::*field; juce::StringArray values; };
struct Number { const char* id; const char* name; double Params::*field; float min, max, centre; };

const float jisAExponent = std::log(0.15f) / std::log(0.5f);
float clamp01(float x) { return juce::jlimit(0.0f, 1.0f, x); }
float jisATaper(float x) { return std::pow(clamp01(x), jisAExponent); }
float attackFromNorm(float x, float lo, float hi) { return lo + (hi - lo) * jisATaper(x); }
float attackToNorm(float v, float lo, float hi) {
    return std::pow(clamp01((v - lo) / (hi - lo)), 1.0f / jisAExponent);
}
float exponentialFromNorm(float x, float lo, float hi) {
    return lo * std::pow(hi / lo, clamp01(x));
}
float exponentialToNorm(float v, float lo, float hi) {
    return clamp01(std::log(juce::jlimit(lo, hi, v) / lo) / std::log(hi / lo));
}
float hpfFromNorm(float x) {
    constexpr float cap = 3.3e-9f, minR = 1000.0f, potR = 2000000.0f;
    const float resistance = minR + potR * jisATaper(1.0f - clamp01(x));
    return 1.0f / (2.0f * juce::MathConstants<float>::pi * resistance * cap);
}
float hpfToNorm(float hz) {
    constexpr float cap = 3.3e-9f, minR = 1000.0f, potR = 2000000.0f;
    const float minHz = 1.0f / (2.0f * juce::MathConstants<float>::pi * (minR + potR) * cap);
    const float maxHz = 1.0f / (2.0f * juce::MathConstants<float>::pi * minR * cap);
    const float resistance = 1.0f / (2.0f * juce::MathConstants<float>::pi * juce::jlimit(minHz, maxHz, hz) * cap);
    return 1.0f - std::pow(clamp01((resistance - minR) / potR), 1.0f / jisAExponent);
}
juce::NormalisableRange<float> parameterRange(const Number& n) {
    using Range = juce::NormalisableRange<float>;
    const juce::String id(n.id);
    if (id == "env1Attack" || id == "env2Attack" || id == "env1Decay" || id == "env2Decay") {
        const float lo = n.min, hi = n.max;
        return Range(lo, hi,
            [lo, hi](float, float, float x) { return attackFromNorm(x, lo, hi); },
            [lo, hi](float, float, float v) { return attackToNorm(v, lo, hi); },
            [lo, hi](float, float, float v) { return juce::jlimit(lo, hi, v); });
    }
    if (id == "cutoff" || id == "lfoRate") {
        const float lo = n.min, hi = n.max;
        return Range(lo, hi,
            [lo, hi](float, float, float x) { return exponentialFromNorm(x, lo, hi); },
            [lo, hi](float, float, float v) { return exponentialToNorm(v, lo, hi); },
            [lo, hi](float, float, float v) { return juce::jlimit(lo, hi, v); });
    }
    if (id == "hpf") {
        return Range(n.min, n.max,
            [](float, float, float x) { return hpfFromNorm(x); },
            [](float, float, float v) { return hpfToNorm(v); },
            [](float lo, float hi, float v) { return juce::jlimit(lo, hi, v); });
    }
    Range range(n.min, n.max);
    if (n.centre > 0) range.setSkewForCentre(n.centre);
    return range;
}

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
        { "env1Attack", "ENV I Attack (s)", &Params::env1Attack, 0.004f, 4.5f, 0.6f },
        { "env1Decay", "ENV I Decay (s)", &Params::env1Decay, 0.006f, 6.0f, 0.9f },
        { "env2Attack", "ENV II Attack (s)", &Params::env2Attack, 0.004f, 4.5f, 0.6f },
        { "env2Decay", "ENV II Decay (s)", &Params::env2Decay, 0.006f, 6.0f, 0.9f },
        { "vcaGain", "VCA Initial Gain", &Params::vcaInitialGain, 0, 1, 0.5f },
        { "hpf", "HPF Cutoff (Hz)", &Params::hpfHz, 10, 48228, 0 },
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
        auto range = parameterRange(n);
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
        for (auto& sample : scopeSamples) sample.store(0.0f, std::memory_order_relaxed);
        loadUserPresetBank();
        for (auto& c : choices()) choiceValues.push_back(state.getRawParameterValue(c.id));
        for (auto& n : numbers()) numberValues.push_back(state.getRawParameterValue(n.id));
        antiClip = state.getRawParameterValue("antiClip");
    }

    const juce::String getName() const override { return "Hawai 100F"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto in = l.getMainInputChannelSet();
        const auto out = l.getMainOutputChannelSet();
        return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
            && (in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay(double sampleRate, int blockSize) override {
        effects.prepare(sampleRate);
        setLatencySamples(effects.setBlockSize(blockSize));
        maxBlock = juce::jmax(128, blockSize);
        dry.assign((size_t) maxBlock, 0.0f);
        left.assign((size_t) maxBlock, 0.0f);
        right.assign((size_t) maxBlock, 0.0f);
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
        // Hosts may exceed the announced block size: work through it in pieces that fit.
        for (int start = 0; start < total; start += maxBlock) {
            const int count = std::min(maxBlock, total - start);
            int pos = 0;
            while (pos < count) {
                while (event != midi.cend() && (*event).samplePosition <= start + pos) { handle((*event).getMessage()); ++event; }
                // 128-sample slices like the web worklet, cut short at the next MIDI event.
                int len = std::min(128, count - pos);
                if (event != midi.cend()) len = std::min(len, std::max(1, (*event).samplePosition - start - pos));
                // Input and output share the buffer, so copy the input before writing.
                if (hasInput) juce::FloatVectorOperations::copy(ext, buffer.getReadPointer(0, start + pos), len);
                voice.process(dry.data() + pos, len, hasInput ? ext : nullptr);
                pos += len;
            }
            for (int n = 0; n < count; ++n)
                dry[(size_t) n] = std::isfinite(dry[(size_t) n]) ? juce::jlimit(-4.0f, 4.0f, dry[(size_t) n]) : 0.0f;

            effects.process(dry.data(), left.data(), right.data(), count);

            for (int n = 0; n < count; ++n) {
                float l = left[(size_t) n] * gain(), r = right[(size_t) n] * gain();
                if (limit) limiter.process(l, r);
                if (outs == 1) buffer.setSample(0, start + n, 0.5f * (l + r));
                else { buffer.setSample(0, start + n, l); buffer.setSample(1, start + n, r); }
            }
            pushScopeSamples(buffer, start, count);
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

    int getUserPresetCount() const { return userPresetBank.getNumChildren(); }
    juce::String getUserPresetName(int index) const {
        if (index < 0 || index >= userPresetBank.getNumChildren()) return {};
        return userPresetBank.getChild(index).getProperty("name").toString();
    }
    juce::String getUserPresetDescription(int index) const {
        if (index < 0 || index >= userPresetBank.getNumChildren()) return {};
        return userPresetBank.getChild(index).getProperty("description").toString();
    }
    void saveUserPreset(const juce::String& requestedName, const juce::String& description) {
        const auto cleanName = requestedName.trim().isEmpty()
            ? "Mi preset " + juce::String(userPresetBank.getNumChildren() + 1)
            : requestedName.trim();
        juce::ValueTree preset("PRESET");
        preset.setProperty("name", cleanName, nullptr);
        preset.setProperty("description", description.trim(), nullptr);
        for (size_t i = 0; i < choices().size(); ++i)
            preset.setProperty(choices()[i].id, (int) choiceValues[i]->load(), nullptr);
        for (size_t i = 0; i < numbers().size(); ++i)
            preset.setProperty(numbers()[i].id, numberValues[i]->load(), nullptr);
        userPresetBank.addChild(preset, 0, nullptr);
        persistUserPresetBank();
    }
    void loadUserPreset(int index) {
        if (index < 0 || index >= userPresetBank.getNumChildren()) return;
        const auto preset = userPresetBank.getChild(index);
        for (auto& c : choices()) {
            if (preset.hasProperty(c.id)) set(c.id, (float) preset.getProperty(c.id));
        }
        for (auto& n : numbers()) {
            if (preset.hasProperty(n.id)) set(n.id, (float) preset.getProperty(n.id));
        }
    }
    void overwriteUserPreset(int index) {
        if (index < 0 || index >= userPresetBank.getNumChildren()) return;
        auto preset = userPresetBank.getChild(index);
        for (size_t i = 0; i < choices().size(); ++i)
            preset.setProperty(choices()[i].id, (int) choiceValues[i]->load(), nullptr);
        for (size_t i = 0; i < numbers().size(); ++i)
            preset.setProperty(numbers()[i].id, numberValues[i]->load(), nullptr);
        persistUserPresetBank();
    }
    void renameUserPreset(int index, const juce::String& requestedName, const juce::String& description) {
        const auto cleanName = requestedName.trim();
        if (index < 0 || index >= userPresetBank.getNumChildren() || cleanName.isEmpty()) return;
        auto preset = userPresetBank.getChild(index);
        preset.setProperty("name", cleanName, nullptr);
        if (description.trim().isNotEmpty()) preset.setProperty("description", description.trim(), nullptr);
        persistUserPresetBank();
    }
    void deleteUserPreset(int index) {
        if (index < 0 || index >= userPresetBank.getNumChildren()) return;
        userPresetBank.removeChild(index, nullptr);
        persistUserPresetBank();
    }

    void getStateInformation(juce::MemoryBlock& data) override {
        auto tree = state.copyState();
        tree.setProperty("program", program, nullptr);
        tree.setProperty("fx", effects.getState(), nullptr);
        if (auto bankXml = userPresetBank.createXml()) tree.setProperty("userPresets", bankXml->toString(), nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary(*xml, data);
    }
    void setStateInformation(const void* data, int size) override {
        if (auto xml = getXmlFromBinary(data, size))
            if (xml->hasTagName(state.state.getType())) {
                auto tree = juce::ValueTree::fromXml(*xml);
                program = juce::jlimit(0, hawai::NUM_PRESETS - 1, (int) tree.getProperty("program", 0));
                const auto fxState = tree.getProperty("fx").toString();
                if (fxState.isNotEmpty()) effects.call("setState", { fxState });
                const auto bankXmlText = tree.getProperty("userPresets").toString();
                if (auto bankXml = juce::XmlDocument::parse(bankXmlText)) {
                    auto restoredBank = juce::ValueTree::fromXml(*bankXml);
                    if (restoredBank.hasType("USER_PRESETS")) {
                        userPresetBank = restoredBank;
                        persistUserPresetBank();
                    }
                }
                state.replaceState(tree);
                if (onStateLoaded && juce::MessageManager::existsAndIsCurrentThread()) onStateLoaded();
            }
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    std::function<void()> onStateLoaded;
    juce::MidiKeyboardState keyboard;
    fx::Effects effects;
    juce::AudioProcessorValueTreeState& parameters() noexcept { return state; }
    void copyScopeSamples(std::array<float, 1024>& destination) const {
        const int write = scopeWritePosition.load(std::memory_order_acquire);
        for (int i = 0; i < 1024; ++i)
            destination[(size_t) i] = scopeSamples[(size_t) ((write + i) & 1023)].load(std::memory_order_relaxed);
    }
    bool isModifiedTopology() const { return choiceValues.size() > 5 && choiceValues[5]->load() > 0.5f; }

private:
    void pushScopeSamples(const juce::AudioBuffer<float>& buffer, int start, int count) {
        int write = scopeWritePosition.load(std::memory_order_relaxed);
        const int channels = buffer.getNumChannels();
        for (int i = 0; i < count; ++i) {
            const float left = buffer.getSample(0, start + i);
            const float right = channels > 1 ? buffer.getSample(1, start + i) : left;
            scopeSamples[(size_t) write].store(0.5f * (left + right), std::memory_order_relaxed);
            write = (write + 1) & 1023;
        }
        scopeWritePosition.store(write, std::memory_order_release);
    }
    juce::File userPresetFile() const {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("Hawai100F").getChildFile("user-presets.xml");
    }
    void loadUserPresetBank() {
        const auto file = userPresetFile();
        if (auto xml = juce::XmlDocument::parse(file)) {
            auto loaded = juce::ValueTree::fromXml(*xml);
            if (loaded.hasType("USER_PRESETS")) userPresetBank = loaded;
        }
    }
    void persistUserPresetBank() {
        const auto file = userPresetFile();
        file.getParentDirectory().createDirectory();
        if (auto xml = userPresetBank.createXml()) file.replaceWithText(xml->toString());
    }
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
    juce::ValueTree userPresetBank { "USER_PRESETS" };
    std::array<std::atomic<float>, 1024> scopeSamples {};
    std::atomic<int> scopeWritePosition { 0 };
    std::vector<std::atomic<float>*> choiceValues, numberValues;
    std::atomic<float>* antiClip = nullptr;
    hawai::Voice voice;
    hawai::Limiter limiter;
    std::vector<float> dry, left, right;
    float ext[128] {};
    int maxBlock = 128;
    int program = 0;
};

#include "EffectsPanel.h"
#include "Kawai100FPanel.h"

// Preset management lives on its own tab so the original hardware faceplate
// remains untouched. Built-in order follows the web selector; user patches
// are shared by Standalone and VST3 through the same application-data bank.
class PresetPanel final : public juce::Component {
public:
    explicit PresetPanel(HawaiProcessor& p) : processor(p) {
        addAndMakeVisible(presetList);
        addAndMakeVisible(name);
        addAndMakeVisible(description);
        addAndMakeVisible(saveButton);
        addAndMakeVisible(overwriteButton);
        addAndMakeVisible(renameButton);
        addAndMakeVisible(deleteButton);
        name.setText("Mi preset", juce::dontSendNotification);
        description.setTextToShowWhenEmpty(juce::String::fromUTF8("Descripci\303\263n opcional"), juce::Colours::grey);
        presetList.onChange = [this] {
            const int id = presetList.getSelectedId();
            if (id >= 1 && id <= hawai::NUM_PRESETS) {
                processor.setCurrentProgram(id - 1);
                name.setText(processor.getProgramName(id - 1), juce::dontSendNotification);
                description.clear();
            } else if (id > hawai::NUM_PRESETS) {
                const int index = id - hawai::NUM_PRESETS - 1;
                processor.loadUserPreset(index);
                name.setText(processor.getUserPresetName(index), juce::dontSendNotification);
                description.setText(processor.getUserPresetDescription(index), juce::dontSendNotification);
            }
        };
        saveButton.onClick = [this] {
            processor.saveUserPreset(name.getText(), description.getText());
            refresh();
            presetList.setSelectedId(hawai::NUM_PRESETS + 1, juce::sendNotification);
        };
        overwriteButton.onClick = [this] {
            const int id = presetList.getSelectedId();
            if (id > hawai::NUM_PRESETS) {
                processor.overwriteUserPreset(id - hawai::NUM_PRESETS - 1);
                name.setText(processor.getUserPresetName(id - hawai::NUM_PRESETS - 1), juce::dontSendNotification);
            }
        };
        renameButton.onClick = [this] {
            const int id = presetList.getSelectedId();
            if (id > hawai::NUM_PRESETS) {
                processor.renameUserPreset(id - hawai::NUM_PRESETS - 1, name.getText(), description.getText());
                refresh();
                presetList.setSelectedId(id, juce::dontSendNotification);
            }
        };
        deleteButton.onClick = [this] {
            const int id = presetList.getSelectedId();
            if (id > hawai::NUM_PRESETS) {
                processor.deleteUserPreset(id - hawai::NUM_PRESETS - 1);
                refresh();
                presetList.setSelectedId(1, juce::sendNotification);
            }
        };
        refresh();
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff10151b));
        g.setColour(juce::Colour(0xffc8ceca));
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("BANCO DE PRESETS", getLocalBounds().reduced(16).removeFromTop(28),
                   juce::Justification::centredLeft);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(16);
        area.removeFromTop(42);
        presetList.setBounds(area.removeFromTop(32).removeFromLeft(420));
        area.removeFromTop(12);
        name.setBounds(area.removeFromTop(30).removeFromLeft(300));
        area.removeFromTop(8);
        description.setBounds(area.removeFromTop(30).removeFromLeft(420));
        area.removeFromTop(12);
        auto buttons = area.removeFromTop(30);
        saveButton.setBounds(buttons.removeFromLeft(100));
        buttons.removeFromLeft(8);
        overwriteButton.setBounds(buttons.removeFromLeft(100));
        buttons.removeFromLeft(8);
        renameButton.setBounds(buttons.removeFromLeft(100));
        buttons.removeFromLeft(8);
        deleteButton.setBounds(buttons.removeFromLeft(100));
    }

private:
    void refresh() {
        const int previous = presetList.getSelectedId();
        presetList.clear(juce::dontSendNotification);
        presetList.addSectionHeading(juce::String::fromUTF8("Manual 100F \302\267 registros originales"));
        for (int i = 0; i < 10; ++i)
            presetList.addItem(processor.getProgramName(i), i + 1);
        if (processor.getUserPresetCount() > 0) {
            presetList.addSectionHeading("Mis presets");
            for (int i = 0; i < processor.getUserPresetCount(); ++i)
                presetList.addItem(processor.getUserPresetName(i), hawai::NUM_PRESETS + i + 1);
        }
        presetList.addSectionHeading(juce::String::fromUTF8("F\303\241brica / Demo"));
        for (int i = 10; i < hawai::NUM_PRESETS; ++i)
            presetList.addItem(processor.getProgramName(i), i + 1);
        const int maxId = hawai::NUM_PRESETS + processor.getUserPresetCount();
        const int selected = previous >= 1 && previous <= maxId ? previous : 1;
        presetList.setSelectedId(selected, juce::dontSendNotification);
        if (selected > hawai::NUM_PRESETS) {
            const int index = selected - hawai::NUM_PRESETS - 1;
            name.setText(processor.getUserPresetName(index), juce::dontSendNotification);
            description.setText(processor.getUserPresetDescription(index), juce::dontSendNotification);
        } else {
            name.setText(processor.getProgramName(selected - 1), juce::dontSendNotification);
            description.clear();
        }
    }

    HawaiProcessor& processor;
    juce::ComboBox presetList;
    juce::TextEditor name, description;
    juce::TextButton saveButton { "Guardar" }, overwriteButton { "Actualizar" },
        renameButton { "Renombrar" }, deleteButton { "Eliminar" };
};

// These controls are exposed in the web version's lower settings strip.
// They stay outside the hardware faceplate because they are circuit/model options.
class CircuitPanel final : public juce::Component {
public:
    explicit CircuitPanel(juce::AudioProcessorValueTreeState& state) {
        topology.addItem("Original", 1);
        topology.addItem("470 ohm mod", 2);
        mains.addItem(juce::String::fromUTF8("220 V \302\267 50 Hz"), 1);
        mains.addItem(juce::String::fromUTF8("100 V \302\267 60 Hz"), 2);
        mains.addItem("Sin zumbido", 3);
        mainsAmount.setSliderStyle(juce::Slider::LinearHorizontal);
        mainsAmount.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 22);
        mainsAmount.setRange(0.0, 1.0, 0.001);
        addAndMakeVisible(topology);
        addAndMakeVisible(mains);
        addAndMakeVisible(mainsAmount);
        topologyAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, "topologyMode", topology);
        mainsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, "mainsMode", mains);
        amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, "mainsAmount", mainsAmount);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff10151b));
        g.setColour(juce::Colour(0xffc8ceca));
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("AJUSTES DE CIRCUITO", getLocalBounds().reduced(16).removeFromTop(28),
                   juce::Justification::centredLeft);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(20);
        area.removeFromTop(42);
        topology.setBounds(area.removeFromTop(30).removeFromLeft(260));
        area.removeFromTop(14);
        mains.setBounds(area.removeFromTop(30).removeFromLeft(260));
        area.removeFromTop(8);
        mainsAmount.setBounds(area.removeFromTop(28).removeFromLeft(360));
    }

private:
    juce::ComboBox topology, mains;
    juce::Slider mainsAmount;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> topologyAttachment, mainsAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;
};

// Lightweight output monitor with the same waveform / spectrum switch as the web scope.
class ScopePanel final : public juce::Component, private juce::Timer {
public:
    explicit ScopePanel(HawaiProcessor& p) : processor(p) {
        addAndMakeVisible(modeButton);
        modeButton.onClick = [this] {
            fftMode = !fftMode;
            modeButton.setButtonText(fftMode ? "FFT" : "ONDA");
            repaint();
        };
        startTimerHz(15);
    }

    void paint(juce::Graphics& g) override {
        auto area = getLocalBounds().reduced(14);
        g.fillAll(juce::Colour(0xff090c10));
        g.setColour(juce::Colour(0xffc8ceca));
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("MONITOR DE AUDIO", area.removeFromTop(28), juce::Justification::centredLeft);
        area.removeFromTop(8);
        g.setColour(juce::Colour(0xff19212b));
        for (int i = 1; i < 4; ++i) {
            const float y = area.getY() + area.getHeight() * (float) i / 4.0f;
            g.drawHorizontalLine((int) y, (float) area.getX(), (float) area.getRight());
        }
        g.drawHorizontalLine(area.getCentreY(), (float) area.getX(), (float) area.getRight());

        std::array<float, 1024> samples {};
        processor.copyScopeSamples(samples);
        const auto trace = processor.isModifiedTopology()
            ? juce::Colour(0xff34d399) : juce::Colour(0xff46b2e8);
        g.setColour(trace);
        if (!fftMode) {
            juce::Path path;
            for (int i = 0; i < 1024; ++i) {
                const float x = (float) area.getX() + (float) i * (float) area.getWidth() / 1023.0f;
                const float y = (float) area.getCentreY() - juce::jlimit(-1.0f, 1.0f, samples[(size_t) i]) * (float) area.getHeight() * 0.44f;
                if (i == 0) path.startNewSubPath(x, y); else path.lineTo(x, y);
            }
            g.strokePath(path, juce::PathStrokeType(1.8f));
        } else {
            constexpr int bins = 56, window = 256;
            const float barWidth = (float) area.getWidth() / (float) bins;
            for (int bin = 0; bin < bins; ++bin) {
                const int k = 1 + (int) (std::pow((float) (bin + 1) / (float) bins, 1.8f) * 120.0f);
                double real = 0.0, imag = 0.0;
                for (int n = 0; n < window; ++n) {
                    const float sample = samples[(size_t) (n * 4)] * (0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * (float) n / (float) (window - 1)));
                    const float phase = 2.0f * juce::MathConstants<float>::pi * (float) k * (float) n / (float) window;
                    real += sample * std::cos(phase);
                    imag -= sample * std::sin(phase);
                }
                const float magnitude = juce::jlimit(0.0f, 1.0f, (float) (std::sqrt(real * real + imag * imag) / 128.0));
                const float height = magnitude * (float) area.getHeight();
                g.fillRect((float) area.getX() + (float) bin * barWidth,
                           (float) area.getBottom() - height,
                           juce::jmax(1.0f, barWidth - 1.0f), height);
            }
        }
    }

    void resized() override {
        modeButton.setBounds(getWidth() - 78, 14, 64, 24);
    }

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    HawaiProcessor& processor;
    juce::TextButton modeButton { "ONDA" };
    bool fftMode = false;
};

// Tabs with the synth panel, the effects and the settings above a 37-key keyboard.
// Everything is laid out at 1440 x 780 and scaled to whatever size the window has.
class HawaiEditor : public juce::AudioProcessorEditor, private juce::Timer {
    static constexpr int W = 1440, H = 780;

public:
    explicit HawaiEditor(HawaiProcessor& p)
        : AudioProcessorEditor(p), processor(p),
          controls(p.parameters(), [&p] { return ! p.isSuspended(); }, [&p] (bool on) { p.reset(); p.suspendProcessing(! on); }),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard),
          pedals(p.effects), rack(p.effects), presets(p), circuit(p.parameters()), scope(p) {
        setLookAndFeel(&look);
        const juce::Colour back = ui::back;
        keys.setAvailableRange(41, 77); // F2-F5: same 37-note range as the web version
        keys.setScrollButtonsVisible(false);
        keys.setKeyPressBaseOctave(4);
        keys.setColour(juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour(0xffeee9d8));
        keys.setColour(juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour(0xff17191b));
        keys.setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour(0xff444b4d));
        keys.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, ui::accent.withAlpha(0.22f));
        keys.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, ui::accent.withAlpha(0.42f));
        synth.addAndMakeVisible(controls);
        synth.onResize = [this] {
            const float scale = juce::jmin((synth.getWidth() - 12) / (float) Kawai100FPanel::width,
                                           (synth.getHeight() - 12) / (float) Kawai100FPanel::height);
            controls.setTransform(juce::AffineTransform::scale(scale).translated(
                (synth.getWidth() - Kawai100FPanel::width * scale) * 0.5f,
                (synth.getHeight() - Kawai100FPanel::height * scale) * 0.5f));
        };
        tabs.addTab("Sinte", back, &synth, false);
        tabs.addTab("Pedalera", back, &pedals, false);
        tabs.addTab("RV-4", back, &rack, false);
        tabs.addTab("Presets", back, &presets, false);
        tabs.addTab("Circuito", back, &circuit, false);
        tabs.addTab("Monitor", back, &scope, false);
        root.addAndMakeVisible(tabs);
        root.addAndMakeVisible(keys);
        addAndMakeVisible(root);
        root.setBounds(0, 0, W, H);
        tabs.setBounds(0, 0, W, 574);
        keys.setBounds(42, 578, W - 84, H - 578);
        keys.setKeyWidth((float) keys.getWidth() / 22.0f);
        sendLookAndFeelChange(); // children built before the look was set

        processor.onStateLoaded = [this] { pedals.rebuild(); rack.rebuild(); };
        setResizable(true, true);
        getConstrainer()->setFixedAspectRatio((double) W / H);
        setResizeLimits(W * 7 / 10, H * 7 / 10, W * 2, H * 2);
        // Start as large as fits comfortably on the screen.
        double scale = 1.0;
        if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jlimit(0.7, 1.0, juce::jmin(display->userArea.getWidth() / (double) W,
                                                      (display->userArea.getHeight() - 110) / (double) H));
        setSize(juce::roundToInt(W * scale), juce::roundToInt(H * scale));
        startTimerHz(4);
    }
    ~HawaiEditor() override {
        processor.onStateLoaded = nullptr;
        setLookAndFeel(nullptr);
    }
    void paint(juce::Graphics& g) override { g.fillAll(ui::back); }
    void resized() override { root.setTransform(juce::AffineTransform::scale((float) getWidth() / W)); }

private:
    struct Page : juce::Component {
        std::function<void()> onResize;
        void resized() override { if (onResize) onResize(); }
    };
    // The computer keyboard plays notes, so the keyboard takes the focus when nothing else has it.
    void timerCallback() override {
        if (isShowing() && juce::Component::getCurrentlyFocusedComponent() == nullptr) keys.grabKeyboardFocus();
    }

    HawaiProcessor& processor;
    ui::Look look;
    juce::Component root;
    Page synth;
    Kawai100FPanel controls;
    juce::MidiKeyboardComponent keys;
    PedalPanel pedals;
    RackPanel rack;
    PresetPanel presets;
    CircuitPanel circuit;
    ScopePanel scope;
    juce::TooltipWindow tooltips { this, 500 };
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
};

juce::AudioProcessorEditor* HawaiProcessor::createEditor() { return new HawaiEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HawaiProcessor(); }
