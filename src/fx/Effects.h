// Pedalboard + RV-4: the web code (web/dsp.js) driving fx::Graph.
#pragma once
#include "Graph.h"
#include <juce_events/juce_events.h>
#include <juce_javascript/juce_javascript.h>
#include <functional>

namespace fx {

class Effects : private juce::Timer {
public:
    Effects();
    ~Effects() override;

    // Rebuilds the graph when the sample rate changes (effect settings are kept).
    void prepare(double sampleRate);
    // Audio thread: any block size. Adds no latency while blocks are multiples of 128.
    void process(const float* mono, float* left, float* right, int numSamples);

    // Control side (any thread except audio). `call` runs a hawai.* function from web/bridge.ts.
    void call(const juce::String& function, const std::vector<juce::var>& args = {});
    juce::String getState();
    const juce::var& definitions() const { return defs; }
    void tick(double milliseconds);
    juce::String lastError;
    // Call before processing: chooses the zero-latency path when the host block size allows it.
    int setBlockSize(int samples) { buffered = samples % BLOCK != 0; fill = 0; return buffered ? BLOCK : 0; }

private:
    void timerCallback() override { tick(juce::Time::getMillisecondCounterHiRes() - startMs); }
    void registerNative();
    void commit();
    void run(const juce::String& code);
    Node& node(int id) { return *staged.at(id); }
    void queue(std::function<void()> f) { commands.push_back(std::move(f)); }

    juce::CriticalSection scriptLock, audioLock;
    std::unique_ptr<juce::JavascriptEngine> engine;
    std::unique_ptr<Graph> graph;
    std::map<int, Node*> staged;
    std::vector<std::unique_ptr<Node>> trash;
    std::vector<std::function<void()>> commands;
    std::map<std::string, std::shared_ptr<const Impulse>> impulses;
    juce::var defs;
    juce::String state;
    double sr = 0, startMs = 0;
    int nextId = 3;
    bool topologyChanged = false;

    float inFifo[BLOCK] {}, outL[BLOCK] {}, outR[BLOCK] {};
    int fill = 0;
    bool buffered = false;
};

} // namespace fx
