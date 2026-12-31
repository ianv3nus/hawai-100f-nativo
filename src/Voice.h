// Synthesizer-100F voice: C++ port of src/audio/kawaiVoice.ts (web version).
// No framework dependencies; tests/render.cpp checks it against the TypeScript original.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>

namespace hawai {

enum Source { SRC_AUDIO_IN, SRC_VCO, SRC_NOISE };
enum Footage { FT_LOW, FT_64, FT_32, FT_16, FT_8, FT_4, FT_2 };
enum VcoWave { VCO_SAW, VCO_SQUARE };
enum LfoWave { LFO_TRI, LFO_SAW, LFO_SQUARE };
enum EnvTrigger { TRIG_KYBD, TRIG_LFO };
enum EnvMode { ENV_ADR, ENV_AD, ENV_AR };
enum PortaMode { PORTA_A, PORTA_B, PORTA_C };
enum Topology { TOPO_FACTORY, TOPO_MOD470 };
enum VcoEnvSource { VCOENV_1, VCOENV_2 };
enum VcfModSource { VCFMOD_EXP, VCFMOD_SAW, VCFMOD_SQ };
enum VcaModSource { VCAMOD_KYBD, VCAMOD_ENV2 };
enum Mains { MAINS_220V50, MAINS_100V60, MAINS_CLEAN };

struct Params {
    int source = SRC_VCO, footage = FT_8, vcoWave = VCO_SAW;
    double tuneSemitones = 0, portamentoTime = 0;
    int portamentoMode = PORTA_A;
    double cutoffHz = 700, peak = 0.36, vcfExp = 0, vcfLfo = 0, vcfEnvI = 0.4;
    int vcfModSource = VCFMOD_EXP, topologyMode = TOPO_FACTORY;
    double lfoRateHz = 5.2;
    int lfoWave = LFO_TRI;
    double vcoDelayVib = 0, vcoLfo = 0, vcoEnv = 0;
    int vcoEnvSource = VCOENV_1, envTrigger = TRIG_KYBD, env1Mode = ENV_ADR;
    double env1Attack = 0.012, env1Decay = 0.44;
    int env2Mode = ENV_AR;
    double env2Attack = 0.008, env2Decay = 0.38, vcaInitialGain = 0;
    int vcaModSource = VCAMOD_ENV2;
    double hpfHz = 20, masterVolume = 0.68;
    int mainsMode = MAINS_CLEAN;
    double mainsAmount = 0.2;
};

class Voice {
    static constexpr int OS = 4, TAPS = 96, MAX_HELD = 128;
    static constexpr double PI = 3.141592653589793, TWO_PI = 2 * PI, LN2 = 0.6931471805599453;
    static constexpr double vcfDrive = 0.62, vcfOutGain = 2.0, kResFactory = 0.88, kResMod = 0.12,
        kMax = 4.45, peakTaper = 1.35, fbHpMinHz = 0.16, fbHpMaxHz = 4, envIOct = 7, lfoVcfOct = 4, vcoVcfOct = 3,
        pedalOct = 4, lfoVcoCents = 1900, envVcoCents = 3600, delayVibCents = 200,
        vibDelay = 0.34, vibFadeSec = 0.25, lowMinHz = 0.03, lowMaxHz = 1000, tuneRange = 7;

    struct Envelope {
        double value = 0;
        enum Stage { IDLE, ATTACK, DECAY, HOLD, RELEASE } stage = IDLE;
        void trigger() { stage = ATTACK; }
        bool isIdle() const { return stage == IDLE && value == 0; }
        double step(bool gate, bool isAd, bool isAr, double atk, double dec, double cut) {
            if (!gate && (stage == ATTACK || stage == HOLD || (stage == DECAY && isAd))) stage = RELEASE;
            if (stage == IDLE) return 0;
            if (stage == HOLD) { value = 1; return 1; }
            if (stage == ATTACK) {
                value += (1.3 - value) * atk;
                if (value >= 1) { value = 1; stage = isAr ? HOLD : DECAY; }
                return value;
            }
            value -= value * (stage == RELEASE && isAd ? cut : dec);
            if (value < 1e-4) { value = 0; stage = IDLE; }
            return value;
        }
    };
    struct Held { int id; int midi; };

public:
    void prepare(double sampleRate, const Params& params) {
        *this = Voice();
        sr = sampleRate;
        osr = sr * OS;
        invSr = 1 / sr;
        smooth = 1 - std::exp(-1 / (0.008 * sr));
        vcaGateCoeff = 1 - std::exp(-1 / (0.002 * sr));
        dcCoeff = std::exp((-TWO_PI * 4) / sr);
        cutCoeff = 1 - std::exp(-1 / (0.004 * sr));
        maxFc = std::min(20000.0, sr * 0.45);
        makeKernel();
        p = params;
        logCutoff = std::log2(p.cutoffHz);
        peak = p.peak;
        vcaBase = vcaLoaded(p.vcaInitialGain);
        envI = p.vcfEnvI;
        hpLog = std::log2(p.hpfHz);
    }

    void setParams(const Params& params) { p = params; }
    void setPitchBend(double b) { bend = clamp(b, -1, 1); }

    void noteOn(int midi, int id) {
        const bool legato = heldCount > 0;
        removeId(id);
        if (heldCount == MAX_HELD) removeAt(0);
        held[heldCount++] = { id, midi };
        targetNote = midi;
        gliding = p.portamentoTime > 0.005 && (p.portamentoMode == PORTA_A || legato);
        if (!legato) sinceAttack = 0;
        if (p.envTrigger == TRIG_KYBD && (!legato || p.portamentoMode != PORTA_B)) trigger();
        else if (!legato && p.envTrigger == TRIG_LFO) { lfoPhase = 0; lfoGateWas = false; }
    }

    void noteOff(int id) {
        if (!removeId(id)) return;
        if (heldCount > 0 && held[heldCount - 1].midi != targetNote) {
            targetNote = held[heldCount - 1].midi;
            gliding = p.portamentoTime > 0.005;
        }
    }

    void allNotesOff() { heldCount = 0; }

    // Real-time safe: no allocations. `ext` may be null (nothing patched to AUDIO IN).
    void process(float* out, int numSamples, const float* ext) {
        const double maxVcoFreq = sr * 0.45;
        const bool square = p.vcoWave == VCO_SQUARE, modSquare = p.vcfModSource == VCFMOD_SQ,
                   isExpMod = p.vcfModSource == VCFMOD_EXP, isLfoTrig = p.envTrigger == TRIG_LFO,
                   isLow = p.footage == FT_LOW;
        const int srcId = p.source == SRC_VCO ? 0 : p.source == SRC_NOISE ? 1 : ext ? 2 : 3;
        static constexpr double footage[] = { 1, 0.125, 0.25, 0.5, 1, 2, 4 };
        const double footageMul = footage[p.footage];
        const double lowBase = isLow ? lowMinHz * std::pow(lowMaxHz / lowMinHz,
            clamp((p.tuneSemitones + tuneRange) / (2 * tuneRange), 0, 1)) : 0;
        const bool vcoEnvIs1 = p.vcoEnvSource == VCOENV_1, vcaModIsEnv2 = p.vcaModSource == VCAMOD_ENV2;
        const double hum = p.mainsMode == MAINS_CLEAN ? 0 : clamp(p.mainsAmount, 0, 1) * (p.mainsMode == MAINS_220V50 ? 1 : 0.7);
        const bool humActive = hum != 0;
        const double mainsInc = (p.mainsMode == MAINS_100V60 ? 60 : 50) * invSr, driftInc = 0.17 * invSr;
        const double lfoInc = clamp(p.lfoRateHz, 0.03, 50) * invSr;
        // 560 kOhm + 2 MOhm(A) into 2 uF
        const double glideTau = p.portamentoTime > 0.005 ? (560000.0 + 2000000.0 * jisA(p.portamentoTime)) * 2e-6 : 0;
        const double glide = glideTau > 0.001 ? 1 - std::exp(-invSr / glideTau) : 1;
        const double kRes = p.topologyMode == TOPO_MOD470 ? kResMod : kResFactory, kSpan = kMax - kRes;
        const bool e1Ad = p.env1Mode == ENV_AD, e1Ar = p.env1Mode == ENV_AR;
        const bool e2Ad = p.env2Mode == ENV_AD, e2Ar = p.env2Mode == ENV_AR;
        const double e1A = 1 - std::exp(-invSr / (std::max(0.004, p.env1Attack) / 1.466));
        const double e1D = 1 - std::exp(-invSr / (std::max(0.006, p.env1Decay) / 3));
        const double e2A = 1 - std::exp(-invSr / (std::max(0.004, p.env2Attack) / 1.466));
        const double e2D = 1 - std::exp(-invSr / (std::max(0.006, p.env2Decay) / 3));
        const double tLogCut = std::log2(clamp(p.cutoffHz, 16, 20000)), tPeak = clamp(p.peak, 0, 1),
                     tEnvI = p.vcfEnvI, tVca = vcaLoaded(p.vcaInitialGain), tHp = std::log2(clamp(p.hpfHz, 10, 16000));
        // PEAK feedback capacitor: the corner follows the pot.
        const double fbCoeff = 1 - std::exp((-TWO_PI * (fbHpMinHz + (fbHpMaxHz - fbHpMinHz) * jisA(tPeak))) / osr);
        const double vcoLfoDepth = p.vcoLfo * p.vcoLfo * lfoVcoCents;
        const double delayVibDepth = p.vcoDelayVib * p.vcoDelayVib * delayVibCents;
        const double vcoEnvDepth = std::pow(p.vcoEnv, 1.5) * envVcoCents;
        const double vcfLfoDepth = p.vcfLfo * lfoVcfOct;
        const double vcfExpOct = isExpMod ? p.vcfExp * pedalOct : 0;
        const double vcoFm = isExpMod ? 0 : p.vcfExp * vcoVcfOct;
        const double bendSemis = bend * 2, invVibFade = 1 / vibFadeSec;

        const bool canSleep = heldCount == 0
            && (!humActive || kRes + kSpan * std::pow(tPeak, peakTaper) < 3.6)
            && srcId != 2 && tVca == 0 && vcaBase < 1e-6 && vcaGate < 1e-6
            && env1.isIdle() && env2.isIdle()
            && std::abs(hpS1) < 1e-6 && std::abs(hpS2) < 1e-6 && std::abs(dcY) < 1e-6 && std::abs(dcX) < 1e-6;

        if (canSleep) {
            if (silentBlocks >= 8) {
                if (silentBlocks == 8) {
                    s1 = s2 = s3 = s4 = fbLp = hpS1 = hpS2 = dcX = dcY = 0;
                    std::fill(ring, ring + TAPS, 0.0);
                    ringPos = 0;
                    silentBlocks = 9;
                }
                for (int n = 0; n < numSamples; ++n) {
                    double v = 0;
                    if (humActive) {
                        driftPhase += driftInc;
                        mainsPhase += mainsInc;
                        if (mainsPhase >= 1) mainsPhase -= 1;
                        const double w = TWO_PI * mainsPhase, sinW = std::sin(w), ripple = 2 * sinW * std::cos(w);
                        v = hum * (0.0012 * ripple + 0.0007 * sinW + 0.0004 * noise());
                    }
                    out[n] = (float) v;
                }
                lfoPhase = std::fmod(lfoPhase + lfoInc * numSamples, 1.0);
                lfoGateWas = false;
                sinceAttack += invSr * numSamples;
                logCutoff = tLogCut; peak = tPeak; envI = tEnvI; vcaBase = 0; vcaGate = 0; hpLog = tHp;
                pitch = targetNote;
                gliding = false;
                return;
            }
            ++silentBlocks;
        } else {
            silentBlocks = 0;
        }

        for (int n = 0; n < numSamples; ++n) {
            lfoPhase += lfoInc;
            if (lfoPhase >= 1) lfoPhase -= 1;
            const double ph = lfoPhase, tri = 1 - 4 * std::abs(ph - 0.5);
            const double lfo = p.lfoWave == LFO_SQUARE ? (ph < 0.5 ? 1 : -1) : p.lfoWave == LFO_SAW ? 2 * ph - 1 : tri;

            const bool keyDown = heldCount > 0;
            bool gate = keyDown;
            if (isLfoTrig) {
                gate = keyDown && ph < 0.5;
                if (gate && !lfoGateWas) trigger();
            }
            lfoGateWas = gate;

            const double e1 = env1.step(gate, e1Ad, e1Ar, e1A, e1D, cutCoeff);
            const double e2 = env2.step(gate, e2Ad, e2Ar, e2A, e2D, cutCoeff);

            if (gliding) {
                pitch += (targetNote - pitch) * glide;
                if (std::abs(targetNote - pitch) < 0.002) gliding = false;
            }
            if (!gliding) pitch = targetNote;

            sinceAttack += invSr;
            const double vibFade = clamp((sinceAttack - vibDelay) * invVibFade, 0, 1);

            double sinW = 0, ripple = 0, humCents = 0;
            if (humActive) {
                driftPhase += driftInc;
                mainsPhase += mainsInc;
                if (mainsPhase >= 1) mainsPhase -= 1;
                const double w = TWO_PI * mainsPhase;
                sinW = std::sin(w);
                ripple = 2 * sinW * std::cos(w);
                humCents = hum * (2.5 * ripple + 3 * std::sin(TWO_PI * driftPhase));
            }

            const double cents = lfo * vcoLfoDepth + tri * vibFade * delayVibDepth
                               + (vcoEnvIs1 ? e1 : e2) * vcoEnvDepth + humCents;
            double freq = isLow ? lowBase * pow2((pitch - 60 + bendSemis) / 12)
                                : 440 * std::pow(2.0, (pitch + p.tuneSemitones + bendSemis - 69) / 12) * footageMul;
            freq = clamp(freq * pow2(cents / 1200), 0.01, maxVcoFreq);
            const double dt = freq / osr;

            logCutoff += (tLogCut - logCutoff) * smooth;
            peak += (tPeak - peak) * smooth;
            envI += (tEnvI - envI) * smooth;
            vcaBase += (tVca - vcaBase) * smooth;

            const double baseLog = logCutoff + envI * e1 * envIOct + lfo * vcfLfoDepth + vcfExpOct
                                 + (humActive ? hum * 0.02 * ripple : 0);
            const double fixedG = vcoFm == 0 ? std::tan(clamp(pow2(baseLog), 8, maxFc) * PI / osr) : 0;
            const double k = kRes + kSpan * std::pow(peak, peakTaper);
            const double extNow = ext ? (double) ext[n] : 0;
            const double humIn = humActive ? hum * 0.0015 * (sinW + 0.6 * ripple) : 0;
            int rPos = ringPos;

            for (int os = 0; os < OS; ++os) {
                vcoPhase += dt;
                if (vcoPhase >= 1) vcoPhase -= 1;

                double src = 0;
                if (srcId == 0) src = wave(square, vcoPhase, dt);
                else if (srcId == 1) src = noise() * 1.2;
                else if (srcId == 2) src = lastExt + (extNow - lastExt) * (os + 1) / OS;

                const double g = vcoFm == 0 ? fixedG
                    : std::tan(clamp(pow2(baseLog + wave(modSquare, vcoPhase, dt) * vcoFm), 8, maxFc) * PI / osr);

                const double x = src * vcfDrive + noise() * 2e-5 + humIn;
                const double fbIn = x + k * fbLp;
                const double t0 = tanhXdX(fbIn - k * s4), t1 = tanhXdX(s1), t2 = tanhXdX(s2),
                             t3 = tanhXdX(s3), t4 = tanhXdX(s4);
                const double d1 = 1 / (1 + g * t1), d2 = 1 / (1 + g * t2), d3 = 1 / (1 + g * t3), d4 = 1 / (1 + g * t4);
                const double a1 = s1 * d1, c1 = g * t0 * d1;
                const double a2 = s2 * d2, c2 = g * t1 * d2;
                const double a3 = s3 * d3, c3 = g * t2 * d3;
                const double a4 = s4 * d4, c4 = g * t3 * d4;
                const double A = a4 + c4 * (a3 + c3 * (a2 + c2 * a1));
                const double C = c4 * c3 * c2 * c1;
                const double y4 = (A + C * fbIn) / (1 + C * k);
                const double u = fbIn - k * y4;
                const double y1 = a1 + c1 * u, y2 = a2 + c2 * y1, y3 = a3 + c3 * y2;
                s1 = 2 * y1 - s1;
                s2 = 2 * y2 - s2;
                s3 = 2 * y3 - s3;
                s4 = 2 * y4 - s4;
                fbLp += fbCoeff * (y4 - fbLp);

                if (!std::isfinite(y4)) {
                    s1 = s2 = s3 = s4 = fbLp = 0;
                    ring[rPos] = 0;
                } else {
                    ring[rPos] = y4;
                }
                if (++rPos == TAPS) rPos = 0;
            }
            ringPos = rPos;
            lastExt = extNow;

            double y = 0;
            int ki = 0;
            for (int j = rPos; j < TAPS; ++j, ++ki) y += kernel[ki] * ring[j];
            for (int j = 0; j < rPos; ++j, ++ki) y += kernel[ki] * ring[j];

            vcaGate += ((keyDown ? 1 : 0) - vcaGate) * vcaGateCoeff;
            const double cv = vcaModIsEnv2 ? e2 : vcaGate;
            const double v = (std::tanh(y * vcfOutGain * 0.7) / 0.7) * clamp(vcaBase + cv, 0, 1);

            hpLog += (tHp - hpLog) * smooth;
            const double hg = std::tan(std::min(pow2(hpLog), maxVcoFreq) * PI / sr);
            const double R2 = 1.6;
            const double hp = (v - (R2 + hg) * hpS1 - hpS2) / (1 + R2 * hg + hg * hg);
            const double bp = hg * hp + hpS1;
            hpS1 = hg * hp + bp;
            const double lp = hg * bp + hpS2;
            hpS2 = hg * bp + lp;

            dcY = hp - dcX + dcCoeff * dcY;
            dcX = hp;
            out[n] = (float) (humActive ? dcY + hum * (0.0012 * ripple + 0.0007 * sinW + 0.0004 * noise()) : dcY);
        }
    }

private:
    static double clamp(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
    static double jisA(double x) { return std::pow(clamp(x, 0, 1), std::log(0.15) / std::log(0.5)); }
    // 50 kOhm(B) VCA GAIN pot loaded by 470 kOhm
    static double vcaLoaded(double v) { const double x = clamp(v, 0, 1); return x * 470.0 / (470.0 + 50.0 * x * (1 - x)); }
    static double pow2(double x) { return std::exp(x * LN2); }
    static double tanhXdX(double x) {
        const double a = x * x;
        return ((a + 105) * a + 945) / ((15 * a + 420) * a + 945);
    }
    static double polyBlep(double t, double dt) {
        if (t < dt) { const double x = t / dt; return x + x - x * x - 1; }
        if (t > 1 - dt) { const double x = (t - 1) / dt; return x * x + x + x + 1; }
        return 0;
    }
    static double wave(bool square, double phase, double dt) {
        if (!square) return 2 * phase - 1 - polyBlep(phase, dt);
        double v = phase < 0.5 ? 1 : -1;
        v += polyBlep(phase, dt);
        double p2 = phase + 0.5;
        if (p2 >= 1) p2 -= 1;
        return v - polyBlep(p2, dt);
    }
    double noise() {
        uint32_t x = seed;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        seed = x;
        return (double) (int32_t) x / 2147483648.0;
    }
    void makeKernel() {
        const double fc = 0.45 / OS;
        double sum = 0;
        for (int i = 0; i < TAPS; ++i) {
            const double n = i - (TAPS - 1) / 2.0;
            const double sinc = n == 0 ? 2 * fc : std::sin(TWO_PI * fc * n) / (PI * n);
            const double w = 0.42 - 0.5 * std::cos((TWO_PI * i) / (TAPS - 1)) + 0.08 * std::cos((4 * PI * i) / (TAPS - 1));
            kernel[i] = sinc * w;
            sum += kernel[i];
        }
        for (double& h : kernel) h /= sum;
    }
    void trigger() { env1.trigger(); env2.trigger(); }
    void removeAt(int i) {
        for (; i + 1 < heldCount; ++i) held[i] = held[i + 1];
        --heldCount;
    }
    bool removeId(int id) {
        for (int i = 0; i < heldCount; ++i)
            if (held[i].id == id) { removeAt(i); return true; }
        return false;
    }

    Params p;
    double sr = 48000, osr = 192000, invSr = 1.0 / 48000, smooth = 0, vcaGateCoeff = 0,
           dcCoeff = 0, cutCoeff = 0, maxFc = 20000;
    Held held[MAX_HELD] {};
    int heldCount = 0;
    double bend = 0, pitch = 60, targetNote = 60, sinceAttack = 0, lfoPhase = 0, vcoPhase = 0;
    bool gliding = false, lfoGateWas = false;
    Envelope env1, env2;
    double s1 = 0, s2 = 0, s3 = 0, s4 = 0, fbLp = 0, lastExt = 0;
    uint32_t seed = 22222;
    double kernel[TAPS] {}, ring[TAPS] {};
    int ringPos = 0, silentBlocks = 0;
    double logCutoff = 0, peak = 0, vcaBase = 0, vcaGate = 0, envI = 0, hpS1 = 0, hpS2 = 0,
           hpLog = 0, dcX = 0, dcY = 0, mainsPhase = 0, driftPhase = 0;
};

} // namespace hawai
