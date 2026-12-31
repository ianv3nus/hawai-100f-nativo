// Renders every preset through the C++ voice and compares against the TypeScript reference.
#include "../src/Presets.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(int argc, char** argv) {
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) return 2;
    double worst = 0;
    int failed = 0;
    for (int i = 0; i < hawai::NUM_PRESETS + 2; ++i) {
        hawai::Params params;
        const char* name = hawai::applyPreset(i < hawai::NUM_PRESETS ? i : 0, params);
        if (i >= hawai::NUM_PRESETS) params.source = hawai::SRC_AUDIO_IN;
        if (i == hawai::NUM_PRESETS + 1) params.footage = hawai::FT_LOW, params.envTrigger = hawai::TRIG_LFO;
        hawai::Voice v;
        v.prepare(48000, params);
        std::vector<float> out(128 * 1500), ref(out.size()), ext(128);
        for (int b = 0; b < 1500; ++b) {
            if (b == 0) v.noteOn(48, 1);
            if (b == 300) v.noteOff(1);
            if (b == 700) v.noteOn(55, 2);
            if (b == 800) v.noteOn(60, 3);
            if (b == 900) v.setPitchBend(0.5);
            if (b == 1000) v.noteOff(3);
            if (b == 1100) v.noteOff(2);
            for (int n = 0; n < 128; ++n) ext[(size_t) n] = (float) (0.5 * std::sin((b * 128 + n) * 0.03));
            v.process(out.data() + b * 128, 128, i >= hawai::NUM_PRESETS ? ext.data() : nullptr);
        }
        if (std::fread(ref.data(), sizeof(float), ref.size(), f) != ref.size()) return 2;
        double diff = 0, pk = 0;
        for (size_t n = 0; n < out.size(); ++n) {
            diff = std::max(diff, (double) std::abs(out[n] - ref[n]));
            pk = std::max(pk, (double) std::abs(ref[n]));
        }
        worst = std::max(worst, diff);
        if (diff > 1e-4) { ++failed; std::printf("FAIL %d %s diff=%g peak=%g\n", i, name, diff, pk); }
    }
    std::printf("%d renders, worst difference %g, failures %d\n", hawai::NUM_PRESETS + 2, worst, failed);
    return failed ? 1 : 0;
}
