// The window: a header with the sounds, three pages and a 37-key keyboard.
// Everything is laid out at 1280 x 720 and scaled to whatever size the window has.
#pragma once
#include "SynthPanel.h"

class HawaiEditor : public juce::AudioProcessorEditor, private juce::Timer {
    static constexpr int W = 1280, H = 720;

public:
    explicit HawaiEditor(HawaiProcessor& p)
        : AudioProcessorEditor(p), processor(p), synth(p.parameters()), pedals(p.effects), rack(p.effects),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard) {
        setLookAndFeel(&look);
        addAndMakeVisible(root);

        for (int i = 0; i < p.getNumPrograms(); ++i) presets.addItem(p.getProgramName(i), i + 1);
        presets.setSelectedId(p.getCurrentProgram() + 1, juce::dontSendNotification);
        presets.onChange = [this] { choose(presets.getSelectedId() - 1); };
        previous.onClick = [this] { choose(processor.getCurrentProgram() - 1); };
        next.onClick = [this] { choose(processor.getCurrentProgram() + 1); };
        save.onClick = [this] { saveSound(); };
        open.onClick = [this] { openSound(); };
        antiClipAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.parameters(), "antiClip", antiClip);

        for (auto* c : std::initializer_list<juce::Component*> { &previous, &presets, &next, &save, &open, &antiClip, &synth, &pedals, &rack, &keys })
            root.addAndMakeVisible(c);
        int index = 0;
        for (auto* tab : { &synthTab, &pedalTab, &rackTab }) {
            tab->setClickingTogglesState(false);
            tab->onClick = [this, index] { showPage(index); };
            root.addAndMakeVisible(tab);
            ++index;
        }
        for (auto* b : { &previous, &next, &save, &open, &synthTab, &pedalTab, &rackTab }) b->setWantsKeyboardFocus(false);

        keys.setAvailableRange(36, 72); // three octaves, C to C
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setKeyPressBaseOctave(4);

        root.paintHeader = [] (juce::Graphics& g) {
            g.setColour(ui::text);
            g.setFont(ui::font(26.0f, true));
            g.drawText("HAWAI", 16, 10, 100, 32, juce::Justification::left);
            g.setColour(ui::accent);
            g.drawText("100F", 116, 10, 80, 32, juce::Justification::left);
        };
        layout();
        showPage(0);
        sendLookAndFeelChange(); // children built before the look was set

        processor.onStateLoaded = [this] { refresh(); };
        setResizable(true, true);
        getConstrainer()->setFixedAspectRatio((double) W / H);
        setResizeLimits(W * 3 / 4, H * 3 / 4, W * 2, H * 2);
        // Start as large as fits comfortably on the screen.
        double scale = 1.0;
        if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jlimit(0.75, 1.0, juce::jmin(display->userArea.getWidth() / (double) W,
                                                       (display->userArea.getHeight() - 80) / (double) H));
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
    struct Root : juce::Component {
        std::function<void(juce::Graphics&)> paintHeader;
        void paint(juce::Graphics& g) override { if (paintHeader) paintHeader(g); }
    };

    void layout() {
        root.setBounds(0, 0, W, H);
        previous.setBounds(210, 12, 30, 30);
        presets.setBounds(244, 12, 300, 30);
        next.setBounds(548, 12, 30, 30);
        save.setBounds(590, 12, 84, 30);
        open.setBounds(680, 12, 84, 30);
        antiClip.setBounds(790, 12, 110, 30);
        synthTab.setBounds(956, 12, 100, 30);
        pedalTab.setBounds(1060, 12, 100, 30);
        rackTab.setBounds(1164, 12, 100, 30);
        const juce::Rectangle<int> page(0, 52, W, 546);
        synth.setBounds(page);
        pedals.setBounds(page);
        rack.setBounds(page);
        keys.setBounds(8, 606, W - 16, 106);
        keys.setKeyWidth((float) keys.getWidth() / 22.0f); // 22 white keys
    }

    void showPage(int index) {
        synth.setVisible(index == 0);
        pedals.setVisible(index == 1);
        rack.setVisible(index == 2);
        synthTab.setToggleState(index == 0, juce::dontSendNotification);
        pedalTab.setToggleState(index == 1, juce::dontSendNotification);
        rackTab.setToggleState(index == 2, juce::dontSendNotification);
    }

    void choose(int program) {
        const int count = processor.getNumPrograms();
        processor.setCurrentProgram((program + count) % count);
        presets.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    void refresh() {
        presets.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
        pedals.rebuild();
        rack.rebuild();
    }

    // A sound file holds the synth, the pedals and the rack.
    void saveSound() {
        chooser = std::make_unique<juce::FileChooser>("Guardar sonido", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.hawai");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                 | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& c) {
                const auto file = c.getResult();
                if (file == juce::File()) return;
                juce::MemoryBlock data;
                processor.getStateInformation(data);
                if (! file.withFileExtension("hawai").replaceWithData(data.getData(), data.getSize()))
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Guardar", "No se pudo guardar el archivo.");
            });
    }

    void openSound() {
        chooser = std::make_unique<juce::FileChooser>("Abrir sonido", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.hawai");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& c) {
                juce::MemoryBlock data;
                if (c.getResult().existsAsFile() && c.getResult().loadFileAsData(data))
                    processor.setStateInformation(data.getData(), (int) data.getSize());
            });
    }

    // The computer keyboard plays notes, so the keyboard takes the focus when nothing else has it.
    void timerCallback() override {
        if (isShowing() && juce::Component::getCurrentlyFocusedComponent() == nullptr) keys.grabKeyboardFocus();
    }

    HawaiProcessor& processor;
    ui::Look look;
    Root root;
    juce::ComboBox presets;
    juce::TextButton previous { "<" }, next { ">" }, save { "Guardar" }, open { "Abrir" },
        synthTab { "Sinte" }, pedalTab { "Pedalera" }, rackTab { "RV-4" };
    juce::ToggleButton antiClip { "Anti-clip" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> antiClipAttachment;
    SynthPanel synth;
    PedalPanel pedals;
    RackPanel rack;
    juce::MidiKeyboardComponent keys;
    std::unique_ptr<juce::FileChooser> chooser;
};
