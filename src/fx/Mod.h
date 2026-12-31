// C++ port of the web's phaser.worklet.ts and flanger.worklet.ts.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace fx {

constexpr double MOD_TAU = 6.283185307179586;
inline double triWave(double p) { return p < 0.25 ? p * 4 : p < 0.75 ? 2 - p * 4 : p * 4 - 4; }
inline double tiny(double x) { return x > -1e-18 && x < 1e-18 ? 0.0 : x; }

// Order: stages biPhase invertR rate rate2 depth depth2 feedback q startL startR step dry wet
class Phaser {
public:
    static constexpr int N = 14;
    void prepare(double sampleRate) {
        sr = sampleRate; smooth = 1 - std::exp(-1 / (0.02 * sr));
        for (int i = 0; i < 2048; ++i) lut[i] = (float) std::sin(MOD_TAU * i / 2048);
    }
    void setParams(const double* v) {
        const int n = std::clamp((int) v[0], 1, 8);
        if (n != stages) { for (int c = 0; c < 2; ++c) for (int i = std::min(n, stages); i < 8; ++i) z1[c][i] = z2[c][i] = 0; stages = n; }
        bi = v[1] != 0; inv = v[2] != 0;
        const double r1 = std::clamp(v[3], 0.01, 20.0), d1 = std::max(0.0, v[5]);
        t[0] = r1; t[1] = v[4] < 0 ? r1 * 0.62 + 0.08 : std::clamp(v[4], 0.01, 20.0);
        t[2] = d1; t[3] = v[6] < 0 ? d1 * 0.85 : v[6];
        t[4] = std::clamp(v[7], -0.92, 0.92); t[5] = std::clamp(v[8], 0.1, 12.0);
        for (int i = 6; i < 11; ++i) t[i] = v[i + 3];
        if (! snapped) { std::copy(t, t + 11, cur); snapped = true; }
    }
    void process(const float* inL, const float* inR, float* outL, float* outR, int frames) {
        double inPeak = 0;
        for (int i = 0; i < frames; ++i) inPeak = std::max({ inPeak, (double) std::abs(inL[i]), (double) std::abs(inR[i]) });
        if (sleeping && inPeak < 1e-5) {
            std::copy(t, t + 11, cur);
            p1 += cur[0] / sr * frames; p1 -= std::floor(p1);
            if (bi) { p2 += cur[1] / sr * frames; p2 -= std::floor(p2); }
            std::fill(outL, outL + frames, 0.0f); std::fill(outR, outR + frames, 0.0f);
            return;
        }
        if (sleeping) { sleeping = false; silent = 0; }
        double outPeak = 0;
        for (int i = 0; i < frames; ++i) {
            for (int k = 0; k < 11; ++k) cur[k] += (t[k] - cur[k]) * smooth;
            p1 += cur[0] * (1 / sr); if (p1 >= 1) p1 -= 1;
            const double lfo1 = wave(p1 * MOD_TAU, 0);
            double lfo2 = 0;
            if (bi) { p2 += cur[1] * (1 / sr); if (p2 >= 1) p2 -= 1; lfo2 = triWave(p2); }
            const double m1 = lfo1 * cur[2], m2 = lfo2 * cur[3], invTwoQ = 0.5 / cur[5];
            for (int c = 0; c < 2; ++c) {
                const double x = c == 0 ? inL[i] : inR[i], sign = c == 1 && inv ? -1 : 1;
                double sig = x + fb[c] * cur[4];
                for (int s = 0; s < stages; ++s) {
                    const double fc = std::clamp(cur[6 + c] + s * cur[8] + sign * (bi && s >= 4 ? m2 : m1), 40.0, sr * 0.45);
                    const double w0 = fc * (MOD_TAU * (1 / sr)), alpha = wave(w0, 0) * invTwoQ, a = 1 / (1 + alpha);
                    const double b = (1 - alpha) * a, d = -2 * wave(w0, 512) * a, y = b * sig + z1[c][s];
                    z1[c][s] = d * sig + z2[c][s] - d * y;
                    z2[c][s] = sig - b * y;
                    sig = y;
                }
                if (! std::isfinite(sig)) { sig = 0; clear(); } else sig = tiny(sig);
                fb[c] = sig;
                const float y = (float) (x * cur[9] + sig * cur[10]);
                (c == 0 ? outL : outR)[i] = y;
                outPeak = std::max(outPeak, std::abs(x * cur[9] + sig * cur[10]));
            }
        }
        for (int c = 0; c < 2; ++c) for (int s = 0; s < stages; ++s) { z1[c][s] = tiny(z1[c][s]); z2[c][s] = tiny(z2[c][s]); }
        if (inPeak < 1e-5 && outPeak < 1e-6) { silent += frames; if (silent >= (int) (sr * 0.5)) { clear(); sleeping = true; } }
        else silent = 0;
    }
private:
    double wave(double rad, int offset) const {
        const double x = rad * (2048 / MOD_TAU) + offset, f = std::floor(x);
        const int i = (int) f & 2047;
        const double a = lut[i];
        return a + (lut[(i + 1) & 2047] - a) * (x - f);
    }
    void clear() { std::memset(z1, 0, sizeof z1); std::memset(z2, 0, sizeof z2); fb[0] = fb[1] = 0; }
    double sr = 48000, smooth = 0, t[11] {}, cur[11] {}, z1[2][8] {}, z2[2][8] {}, fb[2] {}, p1 = 0, p2 = 0;
    float lut[2048] {};
    int stages = 4, silent = 0;
    bool bi = false, inv = false, sleeping = false, snapped = false;
};

// Order: rate base depth fbL fbR dry wet invertR dampHz
class Flanger {
public:
    static constexpr int N = 9, SIZE = 8192;
    void prepare(double sampleRate) { sr = sampleRate; smooth = 1 - std::exp(-1 / (0.02 * sr)); damp(7200); }
    void setParams(const double* v) {
        const double maxSec = (SIZE - 8) / sr, base = std::clamp(v[1], 0.0001, maxSec);
        t[0] = std::clamp(v[0], 0.01, 20.0); t[1] = base;
        t[2] = std::clamp(v[2], 0.0, std::max(0.0, std::min(base - 0.00008, maxSec - base)));
        t[3] = std::clamp(v[3], -0.92, 0.92); t[4] = std::clamp(v[4], -0.92, 0.92);
        t[5] = v[5]; t[6] = v[6]; inv = v[7] != 0;
        if (v[8] >= 0) damp(v[8]);
        if (! snapped) { std::copy(t, t + 7, cur); snapped = true; }
    }
    void process(const float* inL, const float* inR, float* outL, float* outR, int frames) {
        double inPeak = 0;
        for (int i = 0; i < frames; ++i) inPeak = std::max({ inPeak, (double) std::abs(inL[i]), (double) std::abs(inR[i]) });
        if (sleeping && inPeak < 1e-5) {
            std::copy(t, t + 7, cur);
            phase += cur[0] / sr * frames; phase -= std::floor(phase);
            std::fill(outL, outL + frames, 0.0f); std::fill(outR, outR + frames, 0.0f);
            return;
        }
        if (sleeping) { sleeping = false; silent = 0; }
        double outPeak = 0;
        for (int i = 0; i < frames; ++i) {
            for (int k = 0; k < 7; ++k) cur[k] += (t[k] - cur[k]) * smooth;
            phase += cur[0] * (1 / sr); if (phase >= 1) phase -= 1;
            const double lfo = triWave(phase);
            for (int c = 0; c < 2; ++c) {
                const double d = std::clamp((cur[1] + (c == 1 && inv ? -lfo : lfo) * cur[2]) * sr, 1.0, (double) (SIZE - 4));
                lp[c] += coeff * (read(buf[c], w - d) - lp[c]);
                lp[c] = std::isfinite(lp[c]) ? tiny(lp[c]) : 0.0;
                const double x = c == 0 ? inL[i] : inR[i], wv = x + lp[c] * cur[3 + c];
                buf[c][w] = std::isfinite(wv) ? (float) wv : 0.0f;
                const double y = x * cur[5] + lp[c] * cur[6];
                (c == 0 ? outL : outR)[i] = (float) y;
                outPeak = std::max(outPeak, std::abs(y));
            }
            w = (w + 1) & (SIZE - 1);
        }
        if (inPeak < 1e-5 && outPeak < 1e-6) {
            silent += frames;
            if (silent >= (int) (sr * 0.5)) { std::memset(buf, 0, sizeof buf); lp[0] = lp[1] = 0; sleeping = true; }
        } else silent = 0;
    }
private:
    void damp(double hz) { coeff = 1 - std::exp(-MOD_TAU * std::clamp(hz, 200.0, sr * 0.45) / sr); }
    static double read(const float* b, double pos) {
        while (pos < 0) pos += SIZE;
        while (pos >= SIZE) pos -= SIZE;
        const int i = (int) pos;
        const double f = pos - i, y0 = b[(i - 1) & (SIZE - 1)], y1 = b[i], y2 = b[(i + 1) & (SIZE - 1)], y3 = b[(i + 2) & (SIZE - 1)];
        return ((( 0.5 * (y3 - y0) + 1.5 * (y1 - y2)) * f + (y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3)) * f + 0.5 * (y2 - y0)) * f + y1;
    }
    double sr = 48000, smooth = 0, coeff = 0.6, t[7] {}, cur[7] {}, lp[2] {}, phase = 0;
    float buf[2][SIZE] {};
    int w = 0, silent = 0;
    bool inv = false, sleeping = false, snapped = false;
};

} // namespace fx
