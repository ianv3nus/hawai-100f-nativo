// Port of rv4ImpulseGen.ts, plus the normalisation the browser's ConvolverNode applies.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace fx {

struct Impulse { std::vector<float> ch[2]; int channels = 2; };

struct Mulberry32 {
    uint32_t a;
    double operator()() {
        a += 0x6d2b79f5u;
        uint32_t t = (a ^ (a >> 15)) * (1u | a);
        t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }
};

inline Impulse makeImpulse(double sr, const std::string& kind, double rev, double damp, bool light, bool mono) {
    const double PI = 3.141592653589793;
    Impulse out;
    out.channels = mono ? 1 : 2;
    double dur = kind == "gate" ? std::max(0.12, 0.14 + rev * 0.88)
               : kind == "se"   ? std::max(0.45, 0.52 + rev * 1.95)
               : kind == "room" ? std::max(0.3, 0.32 + rev * 2.2)
               : kind == "hall" ? std::max(0.6, 0.8 + rev * 3.8)
                                : std::max(0.4, 0.48 + rev * 3.8);
    if (light) dur = std::min(dur, 2.2);
    const int length = (int) std::min(std::floor(sr * dur), sr * 5);
    Mulberry32 randL { (uint32_t) (kind[0] * 197 + 13) }, randR { (uint32_t) (kind[0] * 313 + 71) };
    const double alpha = 0.08 + (1 - damp) * 0.72;
    const double density = kind == "plate" ? 0.92 : kind == "hall" ? 0.9 : kind == "vocal" ? 0.85
                         : kind == "gate" ? 0.94 : kind == "live" ? 0.78 : 0.7;
    const double invLen = 1.0 / length;
    const int tailFade = (int) std::min((double) (length >> 2), std::floor(sr * 0.02)), tailStart = length - tailFade;
    const double atkSec = kind == "gate" ? 0.004 : kind == "se" ? 0.015 : kind == "hall" ? 0.036 : kind == "plate" ? 0.008
                        : kind == "vocal" ? 0.022 : kind == "live" ? 0.015 : 0.005;
    const double atkInv = 1 / (sr * atkSec);
    const double curve = kind == "hall" ? 1.75 : kind == "plate" ? 2.35 : kind == "vocal" ? 2.1 : kind == "live" ? 1.9 : 2.8;

    for (int c = 0; c < out.channels; ++c) {
        auto& arr = out.ch[c];
        arr.assign((size_t) length, 0.0f);
        Mulberry32& rand = c == 0 ? randL : randR;
        double lp = 0;
        const int early = kind == "room" ? 8 : kind == "live" ? 12 : kind == "hall" ? 10 : 5;
        const double chPhase = c == 0 ? 0 : 0.8;
        for (int i = 0; i < length; ++i) {
            const double t = i * invLen;
            const double r1 = rand();
            const double white = (r1 * 2 - 1) * (rand() < density ? 1 : 0.35);
            const double atk = i * atkInv < 1 ? i * atkInv : 1;
            double env;
            if (kind == "gate") env = t < 0.86 ? atk * (0.94 + 0.06 * (1 - t)) : std::max(0.0, 1 - (t - 0.86) / 0.14);
            else if (kind == "se") env = atk * (0.58 + 0.42 * std::sin(t * PI * 5.0 + chPhase)) * std::pow(1 - t, 1.35);
            else env = atk * std::pow(1 - t, curve);
            if (i > tailStart && tailFade > 0) env *= (double) (length - i) / tailFade;
            const double tailAlpha = alpha * (1 - t * damp * 0.78);
            lp += (tailAlpha > 0.05 ? tailAlpha : 0.05) * (white - lp);
            arr[(size_t) i] = (float) (lp * env * 0.46);
        }
        auto add = [&] (int pos, double v) { arr[(size_t) pos] = (float) (arr[(size_t) pos] + v); };
        auto tap = [&] (int pos, double amp) {
            if (pos >= 1 && pos < length - 1) { add(pos - 1, amp * 0.25); add(pos, amp * 0.5); add(pos + 1, amp * 0.25); }
            else if (pos >= 0 && pos < length) add(pos, amp);
        };
        if (kind == "se") {
            const double taps[] = { 0.06, 0.13, 0.21, 0.31, 0.44, 0.59, 0.74 };
            for (int r = 0; r < 7; ++r) {
                const double jitter = (c == 0 ? 0 : 0.018) + (rand() - 0.5) * 0.012;
                const int pos = (int) std::floor(length * std::min(0.95, taps[r] + jitter));
                tap(pos, (rand() * 2 - 1) * 0.4 * std::pow(0.86, r));
            }
        } else {
            for (int r = 0; r < early; ++r) {
                const double spread = kind == "hall" ? 0.022 : 0.012;
                const int pos = (int) std::floor(sr * (0.006 + (r + rand() * 0.65) * spread));
                tap(pos, (rand() * 2 - 1) * 0.3 * std::pow(0.84, r));
            }
        }
        double peak = 0;
        for (float v : arr) peak = std::max(peak, (double) std::abs(v));
        if (peak > 0.72) for (float& v : arr) v = (float) (v * (0.72 / peak));
    }

    // ConvolverNode.normalize (default true), as specified by Web Audio.
    double power = 0;
    for (int c = 0; c < out.channels; ++c) for (float v : out.ch[c]) power += (double) v * v;
    power = std::sqrt(power / ((double) out.channels * length));
    if (! std::isfinite(power) || power < 0.000125) power = 0.000125;
    const float scale = (float) (1 / power * 0.00125 * 44100.0 / sr);
    for (int c = 0; c < out.channels; ++c) for (float& v : out.ch[c]) v *= scale;
    return out;
}

} // namespace fx
