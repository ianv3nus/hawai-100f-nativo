// Port of kawaiLimiter.worklet.ts: fixed -6 dB headroom, peak ceiling at -1 dBFS.
#pragma once
#include <algorithm>
#include <cmath>

namespace hawai {
class Limiter {
public:
    void prepare(double sampleRate) { release = std::exp(-1 / (sampleRate * 0.14)); gain = 1; }
    float process(float in) {
        const double headroom = 0.5011872336272722, ceiling = 0.8912509381337456;
        const double s = in * headroom, peak = std::abs(s);
        const double target = peak > ceiling ? ceiling / peak : 1.0;
        if (target < gain) gain = target;
        else {
            gain = 1.0 - (1.0 - gain) * release;
            if (gain > 0.9999) gain = 1.0;
        }
        return (float) std::clamp(s * gain, -ceiling, ceiling);
    }
private:
    double release = 0.999, gain = 1;
};
}
