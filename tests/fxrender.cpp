// Renders effect configurations (tests/fx-configs.json) with the native graph.
// Usage: fxrender configs.json out.f32
#include "../src/fx/Effects.h"
#include <cstdio>

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    const auto configs = juce::JSON::parse(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]));
    FILE* out = std::fopen(argv[2], "wb");
    const int sr = 48000;
    for (int c = 0; c < configs.size(); ++c) {
        const auto& cfg = configs[c];
        fx::Effects effects;
        const double before = juce::Time::getMillisecondCounterHiRes();
        effects.call("setState", { juce::JSON::toString(cfg["state"], true) });
        const double setup = juce::Time::getMillisecondCounterHiRes() - before;
        const int total = sr * 6 / 128 * 128;
        std::vector<float> in((size_t) total, 0.0f), l((size_t) total), r((size_t) total);
        uint32_t seed = 1;
        for (int i = 0; i < sr * 2; ++i) {
            seed = seed * 1664525u + 1013904223u;
            in[(size_t) i] = (float) (0.5 * (std::fmod(i * 110.0 / sr, 1.0) * 2 - 1) + 0.1 * ((seed >> 8) / 8388608.0 - 1));
        }
        const double start = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < total; i += 128) effects.process(in.data() + i, l.data() + i, r.data() + i, 128);
        const double ms = juce::Time::getMillisecondCounterHiRes() - start;
        std::fwrite(l.data(), sizeof(float), l.size(), out);
        std::fwrite(r.data(), sizeof(float), r.size(), out);
        std::printf("%-22s load %5.1f%% setup %4.0f ms %s\n", cfg["name"].toString().toRawUTF8(), ms / 60.0, setup, effects.lastError.toRawUTF8());
    }
    std::fclose(out);
}
