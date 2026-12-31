// Port of kawaiLimiter.worklet.ts: fixed -6 dB headroom, peak ceiling at -1 dBFS.
#pragma once
#include <algorithm>
#include <cmath>

namespace hawai {
class Limiter {
public:
    void prepare(double sampleRate) { release = std::exp(-1 / (sampleRate * 0.14)); gain = 1; }
    // Stereo-linked, like the worklet.
    void process(float& l, float& r) {
        const double headroom = 0.5011872336272722, ceiling = 0.8912509381337456;
        const double sl = l * headroom, sr = r * headroom, peak = std::max(std::abs(sl), std::abs(sr));
        const double target = peak > ceiling ? ceiling / peak : 1.0;
        if (target < gain) gain = target;
        else {
            gain = 1.0 - (1.0 - gain) * release;
            if (gain > 0.9999) gain = 1.0;
        }
        l = (float) std::clamp(sl * gain, -ceiling, ceiling);
        r = (float) std::clamp(sr * gain, -ceiling, ceiling);
    }
private:
    double release = 0.999, gain = 1;
};
}
