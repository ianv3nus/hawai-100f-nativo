// Port of bossPs3.worklet.ts.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace fx {

class Ps3 {
    static constexpr int GRAIN = 32768, MASK = GRAIN - 1, HANN = 2048;
    static double fastTanh(double x) {
        if (x <= -3) return -1;
        if (x >= 3) return 1;
        return (x * (27 + x * x)) / (27 + 9 * x * x);
    }
    struct Shifter {
        std::vector<float> buf = std::vector<float>(GRAIN, 0.0f);
        int w = 0;
        double phase = 0;
        double read(double pos) const {
            if (pos < 0) pos += GRAIN; else if (pos >= GRAIN) pos -= GRAIN;
            const int i0 = (int) pos, i1 = (i0 + 1) & MASK;
            const double a = buf[(size_t) i0];
            return a + (buf[(size_t) i1] - a) * (pos - i0);
        }
        double process(double in, double ratio, double window, bool reverse, const float* hann) {
            buf[(size_t) w] = (float) in;
            const double win = window < 128 ? 128 : window > GRAIN - 256 ? GRAIN - 256 : window;
            const double d = reverse ? (1 + ratio) / win : (1 - ratio) / win;
            double p0 = phase, p1 = p0 + 0.5;
            if (p1 >= 1) p1 -= 1;
            const double s0 = read(w - (48 + p0 * win)), s1 = read(w - (48 + p1 * win));
            const double w0 = hann[(int) (p0 * HANN) & (HANN - 1)];
            p0 += d;
            if (p0 >= 1) p0 -= (int) p0; else if (p0 < 0) p0 += (int) (-p0) + 1;
            phase = p0;
            w = (w + 1) & MASK;
            return s0 * w0 + s1 * (1.0 - w0);
        }
    };

public:
    void prepare(double sampleRate) {
        sr = sampleRate;
        maxDelay = (int) std::ceil(sr * 2.15);
        dL.assign((size_t) maxDelay, 0.0f); dR.assign((size_t) maxDelay, 0.0f);
        for (int i = 0; i < HANN; ++i) hann[i] = (float) (0.5 - 0.5 * std::cos(2 * 3.141592653589793 * i / HANN));
        cPar = 1 - std::exp(-1 / (sr * 0.015));
        cDel = 1 - std::exp(-1 / (sr * 0.055));
        cPitch = 1 - std::exp(-1 / (sr * 0.02));
        cLp = 1 - std::exp(-2 * 3.141592653589793 * 6600 / sr);
        delSamp = std::max(1.0, std::min(maxDelay - 2.0, tDelayMs * sr / 1000));
        winSamp = std::max(128.0, 220 * sr / 1000);
    }

    void setParams(int m, double balance, double feedback, double delayTime, double pitchA, double pitchB, double exp) {
        static const int STEPS[] = { -24, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 24 };
        auto c01 = [] (double v) { return std::clamp(v, 0.0, 1.0); };
        mode = std::clamp(m, 1, 11);
        tBal = c01(balance); tFb = c01(feedback);
        const double t = c01(delayTime);
        tDelayMs = mode == 1 ? 32 + t * 93 : mode == 2 ? 125 + t * 375 : mode == 3 ? 500 + t * 1500
                 : mode == 7 ? 80 + t * 520 : mode == 11 ? t * 400 : t * 500;
        tSemiA = STEPS[(int) std::lround(c01(pitchA) * 26)];
        tSemiB = STEPS[(int) std::lround(c01(pitchB) * 26)];
        tCentsA = (c01(pitchA) - 0.5) * 60; tCentsB = (c01(pitchB) - 0.5) * 60;
        tExp = c01(exp);
    }

    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        const double tgtDel = tDelayMs * sr / 1000;
        const double semiAT = mode == 4 || mode == 8 ? tCentsA / 100 : tSemiA;
        const double semiBT = mode == 8 || mode == 9 ? tCentsB / 100 : tSemiB;
        double windowMs = 45;
        if (mode == 4 || mode == 8 || mode == 9) windowMs = 30;
        else if (mode == 5) windowMs = 22;
        else if (mode == 6) windowMs = 68;
        else if (mode == 7) windowMs = std::max(90.0, std::min(480.0, tDelayMs * 0.85));
        else if (mode == 10) windowMs = 54;
        else if (mode == 11) windowMs = 40;
        const double tgtWin = windowMs * sr / 1000, slowWin = 50 * sr / 1000;
        const double fbMax = mode <= 3 ? 0.9 : mode == 7 ? 0.86 : 0.82;

        for (int i = 0; i < n; ++i) {
            const double xL = inL[i], xR = inR[i];
            bal += (tBal - bal) * cPar;
            fb += (tFb * fbMax - fb) * cPar;
            delSamp += (tgtDel - delSamp) * cDel;
            winSamp += (tgtWin - winSamp) * cDel;
            semiA += (semiAT - semiA) * cPitch;
            semiB += (semiBT - semiB) * cPitch;
            expPos += (tExp - expPos) * cPar;
            if ((i & 15) == 0) {
                if (std::abs(semiA - lastA) > 1e-4) { lastA = semiA; ratioA = std::pow(2.0, semiA / 12); }
                if (std::abs(semiB - lastB) > 1e-4) { lastB = semiB; ratioB = std::pow(2.0, semiB / 12); }
                if (mode == 11) {
                    const double s = semiA + (semiB - semiA) * expPos;
                    if (std::abs(s - lastS) > 1e-4) { lastS = s; ratioS = std::pow(2.0, s / 12); }
                }
            }
            const double inDelL = xL + fastTanh(fbL * 1.1) * 0.86 * fb;
            const double inDelR = xR + fastTanh(fbR * 1.1) * 0.86 * fb;
            dL[(size_t) wIdx] = (float) inDelL;
            dR[(size_t) wIdx] = (float) inDelR;

            double wetL = 0, wetR = 0;
            auto srcL = [&] { return delSamp > 64 ? read(dL) : inDelL; };
            auto srcR = [&] { return delSamp > 64 ? read(dR) : inDelR; };
            if (mode <= 3) { wetL = read(dL); wetR = read(dR); }
            else if (mode == 4) {
                const double l = srcL(), r = srcR();
                wetL = a.process(l, ratioA, winSamp, false, hann);
                wetR = b.process(r, 1 / ratioA, winSamp * 1.06, false, hann);
            } else if (mode <= 7) {
                const double l = srcL(), r = srcR();
                wetL = a.process(l, ratioA, winSamp, mode == 7, hann);
                wetR = mode == 7 ? b.process(r, ratioA * 1.003, winSamp * 0.97, true, hann) : wetL;
            } else if (mode <= 10) {
                const double l = srcL(), r = srcR();
                const double pA = a.process(l, ratioA, mode == 9 ? slowWin : winSamp, false, hann);
                const double pB = b.process(r, ratioB, mode == 8 ? winSamp * 1.08 : mode == 10 ? winSamp * 1.04 : winSamp, false, hann);
                const double m = mode == 8 ? 0.78 : mode == 9 ? 0.76 : 0.74, s = mode == 8 ? 0.26 : 0.24;
                wetL = pA * m + pB * s;
                wetR = pB * m + pA * s;
            } else {
                wetL = wetR = a.process(srcL(), ratioS, winSamp, false, hann);
            }

            const double dcL = wetL - dcInL + 0.995 * dcOutL;
            dcInL = wetL; dcOutL = std::abs(dcL) < 1e-18 ? 0 : dcL;
            lpL += (dcOutL - lpL) * cLp; fbL = std::abs(lpL) < 1e-18 ? 0 : lpL;
            const double dcR = wetR - dcInR + 0.995 * dcOutR;
            dcInR = wetR; dcOutR = std::abs(dcR) < 1e-18 ? 0 : dcR;
            lpR += (dcOutR - lpR) * cLp; fbR = std::abs(lpR) < 1e-18 ? 0 : lpR;
            wIdx = wIdx + 1 >= maxDelay ? 0 : wIdx + 1;

            const double dry = bal <= 0.5 ? 1.0 : (1.0 - bal) * 2.0, wet = bal >= 0.5 ? 1.0 : bal * 2.0;
            outL[i] = (float) (fastTanh((xL * dry + wetL * wet) * 0.92) * 1.08);
            outR[i] = (float) (fastTanh((xR * dry + wetR * wet) * 0.92) * 1.08);
        }
    }

private:
    double read(const std::vector<float>& buf) const {
        const double d = std::clamp(delSamp, 1.0, maxDelay - 2.0);
        double pos = wIdx - d;
        if (pos < 0) pos += maxDelay;
        const int i0 = (int) pos, i1 = i0 + 1 >= maxDelay ? 0 : i0 + 1;
        const double v = buf[(size_t) i0];
        return v + (buf[(size_t) i1] - v) * (pos - i0);
    }
    double sr = 48000, cPar = 0, cDel = 0, cPitch = 0, cLp = 0;
    int maxDelay = 0, wIdx = 0, mode = 7;
    std::vector<float> dL, dR;
    float hann[HANN] {};
    Shifter a, b;
    double tBal = 0.5, tFb = 0.48, tDelayMs = 314, tSemiA = 12, tSemiB = 7, tCentsA = 15, tCentsB = -15, tExp = 0;
    double bal = 0.5, fb = 0.48, delSamp = 4410, winSamp = 4410, semiA = 12, semiB = 7, expPos = 0;
    double lastA = 999, lastB = 999, lastS = 999, ratioA = 2, ratioB = 1.498, ratioS = 2;
    double fbL = 0, fbR = 0, lpL = 0, lpR = 0, dcInL = 0, dcOutL = 0, dcInR = 0, dcOutR = 0;
};

} // namespace fx
