// The subset of Web Audio used by the pedalboard and RV-4, rendered in blocks of 128.
#pragma once
#include "Convolver.h"
#include "Impulse.h"
#include "Mod.h"
#include "Ps3.h"
#include <array>
#include <map>
#include <set>

namespace fx {

constexpr int BLOCK = 128;

struct Bus {
    int channels = 1;
    float data[2][BLOCK] {};
    void clear(int n) { channels = n; for (int c = 0; c < 2; ++c) std::fill(data[c], data[c] + BLOCK, 0.0f); }
    // Web Audio "speakers" mixing.
    void add(const Bus& s) {
        if (channels == s.channels) { for (int c = 0; c < channels; ++c) juce::FloatVectorOperations::add(data[c], s.data[c], BLOCK); }
        else if (channels == 2) { for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::add(data[c], s.data[0], BLOCK); }
        else for (int i = 0; i < BLOCK; ++i) data[0][i] += 0.5f * (s.data[0][i] + s.data[1][i]);
    }
};

struct Source { int node, out; };

struct Param {
    double value = 0, target = 0, coeff = 1;
    std::vector<Source> inputs;
    float block[BLOCK] {};
    bool varies = false;
    void init(double v) { value = target = v; }
    void render(double mod[BLOCK] = nullptr) {
        varies = mod != nullptr || value != target;
        for (int i = 0; i < BLOCK; ++i) {
            if (value != target) {
                value += (target - value) * coeff;
                if (std::abs(value - target) < 1e-7 * (std::abs(target) + 1e-3)) value = target;
            }
            block[i] = (float) (value + (mod != nullptr ? mod[i] : 0.0));
        }
    }
};

enum class Type { Gain, Biquad, Delay, Shaper, Osc, Splitter, Merger, Compressor, Convolver, Ps3, Phaser, Flanger };

struct Node {
    Type type;
    double sr = 48000;
    std::map<std::string, Param> params;
    std::vector<std::vector<Source>> inputs;
    std::vector<Bus> outputs;
    int explicitChannels = 0;
    bool active = false;
    Node(Type t, int numIn, int numOut) : type(t), inputs((size_t) numIn), outputs((size_t) numOut) {}
    virtual ~Node() = default;
    virtual void process(const std::vector<Bus>& in) = 0;
    virtual void release() {}
    float p(const char* n, int i) { return params.at(n).block[i]; }
};

struct GainNode : Node {
    GainNode() : Node(Type::Gain, 1, 1) { params["gain"].init(1); }
    void process(const std::vector<Bus>& in) override {
        auto& o = outputs[0];
        o.channels = in[0].channels;
        const float* g = params.at("gain").block;
        for (int c = 0; c < o.channels; ++c) juce::FloatVectorOperations::multiply(o.data[c], in[0].data[c], g, BLOCK);
    }
};

struct BiquadNode : Node {
    std::string kind = "lowpass";
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[2][4] {};
    float lastF = -1, lastQ = 0, lastG = 0;
    std::string lastKind;
    BiquadNode() : Node(Type::Biquad, 1, 1) { params["frequency"].init(350); params["Q"].init(1); params["gain"].init(0); }
    void coefficients(double f, double q, double g) {
        const double pi = 3.141592653589793;
        const double w = 2 * pi * std::clamp(f, 10.0 * 0.5, sr * 0.4999) / sr, c = std::cos(w), s = std::sin(w);
        const double A = std::pow(10.0, g / 40);
        const double aQ = s / (2 * std::max(1e-4, q)), aDb = s / (2 * std::pow(10.0, q / 20));
        const double aS = s / 2 * std::sqrt(2.0), k = 2 * std::sqrt(A) * aS;
        double n0 = 1, n1 = 0, n2 = 0, d0 = 1, d1 = 0, d2 = 0;
        if (kind == "lowpass")       { n0 = (1 - c) / 2; n1 = 1 - c; n2 = n0; d0 = 1 + aDb; d1 = -2 * c; d2 = 1 - aDb; }
        else if (kind == "highpass") { n0 = (1 + c) / 2; n1 = -(1 + c); n2 = n0; d0 = 1 + aDb; d1 = -2 * c; d2 = 1 - aDb; }
        else if (kind == "bandpass") { n0 = aQ; n1 = 0; n2 = -aQ; d0 = 1 + aQ; d1 = -2 * c; d2 = 1 - aQ; }
        else if (kind == "allpass")  { n0 = 1 - aQ; n1 = -2 * c; n2 = 1 + aQ; d0 = 1 + aQ; d1 = -2 * c; d2 = 1 - aQ; }
        else if (kind == "peaking")  { n0 = 1 + aQ * A; n1 = -2 * c; n2 = 1 - aQ * A; d0 = 1 + aQ / A; d1 = -2 * c; d2 = 1 - aQ / A; }
        else if (kind == "lowshelf") {
            n0 = A * ((A + 1) - (A - 1) * c + k); n1 = 2 * A * ((A - 1) - (A + 1) * c); n2 = A * ((A + 1) - (A - 1) * c - k);
            d0 = (A + 1) + (A - 1) * c + k; d1 = -2 * ((A - 1) + (A + 1) * c); d2 = (A + 1) + (A - 1) * c - k;
        } else {
            n0 = A * ((A + 1) + (A - 1) * c + k); n1 = -2 * A * ((A - 1) + (A + 1) * c); n2 = A * ((A + 1) + (A - 1) * c - k);
            d0 = (A + 1) - (A - 1) * c + k; d1 = 2 * ((A - 1) - (A + 1) * c); d2 = (A + 1) - (A - 1) * c - k;
        }
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
    void process(const std::vector<Bus>& in) override {
        auto& o = outputs[0];
        o.channels = in[0].channels;
        if (kind != lastKind) { lastKind = kind; lastF = -1; }
        const float *f = params.at("frequency").block, *q = params.at("Q").block, *g = params.at("gain").block;
        for (int i = 0; i < BLOCK; ++i) {
            if (f[i] != lastF || q[i] != lastQ || g[i] != lastG) { lastF = f[i]; lastQ = q[i]; lastG = g[i]; coefficients(f[i], q[i], g[i]); }
            for (int c = 0; c < o.channels; ++c) {
                const double x = in[0].data[c][i];
                double y = b0 * x + b1 * z[c][0] + b2 * z[c][1] - a1 * z[c][2] - a2 * z[c][3];
                if (! std::isfinite(y) || std::abs(y) < 1e-18) y = 0;
                z[c][1] = z[c][0]; z[c][0] = x; z[c][3] = z[c][2]; z[c][2] = y;
                o.data[c][i] = (float) y;
            }
        }
    }
};

struct DelayNode : Node {
    std::vector<float> buf[2];
    int size = 0, w = 0, channels = 1;
    double maxTime;
    explicit DelayNode(double max) : Node(Type::Delay, 1, 1), maxTime(max) { params["delayTime"].init(0); }
    void allocate() {
        if (size > 0) return;
        size = (int) std::ceil(maxTime * sr) + 2 * BLOCK + 4;
        for (auto& b : buf) b.assign((size_t) size, 0.0f);
    }
    void release() override { size = 0; for (auto& b : buf) std::vector<float>().swap(b); }
    void process(const std::vector<Bus>& in) override {
        allocate();
        widen(in[0].channels);
        outputs[0].channels = channels;
        for (int i = 0; i < BLOCK; ++i) {
            for (int c = 0; c < channels; ++c) buf[c][(size_t) w] = in[0].data[std::min(c, in[0].channels - 1)][i];
            double r = w - std::clamp((double) p("delayTime", i) * sr, 0.0, maxTime * sr);
            while (r < 0) r += size;
            const int i0 = (int) r % size, i1 = (i0 + 1) % size;
            const float frac = (float) (r - std::floor(r));
            for (int c = 0; c < channels; ++c) outputs[0].data[c][i] = buf[c][(size_t) i0] + (buf[c][(size_t) i1] - buf[c][(size_t) i0]) * frac;
            w = (w + 1) % size;
        }
    }
    void widen(int n) {
        if (n <= channels) return;
        buf[1] = buf[0];
        channels = 2;
    }
};

// Waveshaper with optional 2x oversampling (linear-phase half-band filters).
struct ShaperNode : Node {
    static constexpr int H = 64;
    std::vector<float> curve;
    bool twice = false;
    float interp[2 * H] {};
    float upHist[2][2 * H] {}, downHist[2][4 * H] {};
    int upPos[2] {}, downPos[2] {};
    ShaperNode() : Node(Type::Shaper, 1, 1) {
        const double pi = 3.141592653589793;
        double sum = 0;
        for (int k = 0; k < 2 * H; ++k) {
            const double t = k - H + 0.5, x = (k + 0.5) / (2 * H);
            const double win = 0.42 - 0.5 * std::cos(2 * pi * x) + 0.08 * std::cos(4 * pi * x);
            interp[k] = (float) (std::sin(pi * t) / (pi * t) * win);
            sum += interp[k];
        }
        for (float& v : interp) v = (float) (v / sum);
    }
    float shape(float x) const {
        const int n = (int) curve.size();
        if (n == 0) return x;
        const double v = 0.5 * (n - 1) * (x + 1.0);
        if (v <= 0) return curve.front();
        if (v >= n - 1) return curve.back();
        const int k = (int) v;
        return (float) (curve[(size_t) k] + (v - k) * (curve[(size_t) k + 1] - curve[(size_t) k]));
    }
    void process(const std::vector<Bus>& in) override {
        auto& o = outputs[0];
        o.channels = in[0].channels;
        for (int c = 0; c < o.channels; ++c) {
            for (int i = 0; i < BLOCK; ++i) {
                if (! twice) { o.data[c][i] = shape(in[0].data[c][i]); continue; }
                // Up: the even sample is the input delayed by H, the odd one is interpolated half a sample later.
                int& u = upPos[c];
                upHist[c][u] = in[0].data[c][i];
                float mid = 0;
                for (int k = 0; k < 2 * H; ++k) mid += interp[k] * upHist[c][(u - k + 2 * H) % (2 * H)];
                const float even = upHist[c][(u - H + 2 * H) % (2 * H)];
                u = (u + 1) % (2 * H);
                // Down: same half-band filter centred H input samples back.
                int& d = downPos[c];
                downHist[c][d] = shape(even);
                downHist[c][d + 1] = shape(mid);
                const int centre = (d - 2 * H + 4 * H) % (4 * H);
                float acc = 0;
                for (int k = 0; k < 2 * H; ++k) acc += interp[k] * downHist[c][(centre + 2 * (H - k) - 1 + 8 * H) % (4 * H)];
                o.data[c][i] = 0.5f * (downHist[c][centre] + acc);
                d = (d + 2) % (4 * H);
            }
        }
    }
};

struct OscNode : Node {
    std::string kind = "sine";
    double phase = 0;
    bool running = false;
    OscNode() : Node(Type::Osc, 0, 1) { params["frequency"].init(440); }
    void process(const std::vector<Bus>&) override {
        auto& o = outputs[0];
        o.channels = 1;
        for (int i = 0; i < BLOCK; ++i) {
            double v = 0;
            if (running) {
                if (kind == "triangle") v = phase < 0.25 ? 4 * phase : phase < 0.75 ? 2 - 4 * phase : 4 * phase - 4;
                else v = std::sin(2 * 3.141592653589793 * phase);
                phase += p("frequency", i) / sr;
                phase -= std::floor(phase);
            }
            o.data[0][i] = (float) v;
        }
    }
};

struct SplitterNode : Node {
    SplitterNode() : Node(Type::Splitter, 1, 2) { explicitChannels = 2; }
    void process(const std::vector<Bus>& in) override {
        for (int c = 0; c < 2; ++c) { outputs[(size_t) c].channels = 1; std::copy(in[0].data[c], in[0].data[c] + BLOCK, outputs[(size_t) c].data[0]); }
    }
};

struct MergerNode : Node {
    MergerNode() : Node(Type::Merger, 2, 1) { explicitChannels = 1; }
    void process(const std::vector<Bus>& in) override {
        outputs[0].channels = 2;
        for (int c = 0; c < 2; ++c) std::copy(in[(size_t) c].data[0], in[(size_t) c].data[0] + BLOCK, outputs[0].data[c]);
    }
};

// Port of the browser's DynamicsCompressorNode (look-ahead, soft knee, adaptive release).
struct CompressorNode : Node {
    double detector = 0, gainState = 1, maxAttackDiff = -1, rate = 1, scaledDesired = 1;
    std::vector<float> look[2];
    int pos = 0;
    CompressorNode() : Node(Type::Compressor, 1, 1) {
        params["threshold"].init(-24); params["knee"].init(30); params["ratio"].init(12);
        params["attack"].init(0.003); params["release"].init(0.25);
        explicitChannels = 2;
    }
    double thrLin = 0, kneeDb = 0, yKneeDb = 0, k = 5, slope = 1, lastThr = 1e9, lastKnee = 0, lastRatio = 0;
    static double toDb(double x) { return 20 * std::log10(std::max(x, 1e-9)); }
    static double toLin(double db) { return std::pow(10.0, db / 20); }
    double kneeCurve(double x, double kk) const { return x < thrLin ? x : thrLin + (1 - std::exp(-kk * (x - thrLin))) / kk; }
    void shape(double thr, double knee, double ratio) {
        if (thr == lastThr && knee == lastKnee && ratio == lastRatio) return;
        lastThr = thr; lastKnee = knee; lastRatio = ratio;
        thrLin = toLin(thr);
        slope = 1 / ratio;
        kneeDb = thr + knee;
        // Find the knee sharpness whose slope at the end of the knee is 1 / ratio.
        const double x = toLin(kneeDb);
        double lo = 0.1, hi = 10000;
        k = 5;
        for (int i = 0; i < 15; ++i) {
            const double x2 = x * 1.001;
            const double m = (toDb(kneeCurve(x2, k)) - toDb(kneeCurve(x, k))) / (toDb(x2) - toDb(x));
            if (m < slope) hi = k; else lo = k;
            k = std::sqrt(lo * hi);
        }
        yKneeDb = toDb(kneeCurve(x, k));
    }
    double saturate(double x) const {
        return toDb(x) < kneeDb ? kneeCurve(x, k) : toLin(yKneeDb + slope * (toDb(x) - kneeDb));
    }
    // Envelope speed for the next 32 samples.
    void updateRate(double attackFrames, double releaseFrames) {
        const double pi2 = 1.5707963267948966;
        scaledDesired = std::asin(std::clamp(detector, 0.0, 1.0)) / pi2;
        const bool releasing = scaledDesired > gainState;
        double diff = scaledDesired > 0 ? toDb(gainState / scaledDesired) : (releasing ? -1 : 1);
        if (releasing) {
            maxAttackDiff = -1;
            const double x = 0.25 * (std::clamp(diff, -12.0, 0.0) + 12);
            const double y1 = releaseFrames * 0.09, y2 = releaseFrames * 0.16, y3 = releaseFrames * 0.42, y4 = releaseFrames * 0.98;
            const double a = 0.9999999999999998 * y1 + 1.8432219684323923e-16 * y2 - 1.9373394351676423e-16 * y3 + 8.824516011816245e-18 * y4;
            const double b = -1.5788320352845888 * y1 + 2.3305837032074286 * y2 - 0.9141194204840429 * y3 + 0.1623677525612032 * y4;
            const double c = 0.5334142869106424 * y1 - 1.272736789213631 * y2 + 0.9258856042207512 * y3 - 0.18656310191776226 * y4;
            const double d = 0.08783463138207234 * y1 - 0.1694162967925622 * y2 + 0.08588057951595272 * y3 - 0.00429891410546283 * y4;
            const double e = -0.042416883008123074 * y1 + 0.1115693827987602 * y2 - 0.09764676325265872 * y3 + 0.028494263462021576 * y4;
            const double frames = a + b * x + c * x * x + d * x * x * x + e * x * x * x * x;
            rate = toLin(5.0 / frames);
        } else {
            if (maxAttackDiff == -1 || maxAttackDiff < diff) maxAttackDiff = diff;
            rate = 1 - std::pow(0.25 / std::max(0.5, maxAttackDiff), 1 / attackFrames);
        }
    }
    void process(const std::vector<Bus>& in) override {
        const int n = (int) (0.006 * sr);
        if ((int) look[0].size() != n) for (auto& l : look) l.assign((size_t) n, 0.0f);
        shape(p("threshold", 0), std::max(0.0f, p("knee", 0)), std::max(1.0f, p("ratio", 0)));
        const double attackFrames = std::max(0.001f, p("attack", 0)) * sr, releaseFrames = p("release", 0) * sr;
        const double satFrames = 0.0025 * sr;
        const double makeup = std::pow(1 / saturate(1.0), 0.6);
        outputs[0].channels = 2;
        for (int i = 0; i < BLOCK; ++i) {
            if (i % 32 == 0) updateRate(attackFrames, releaseFrames);
            if (rate < 1) gainState += (scaledDesired - gainState) * rate;
            else gainState = std::min(1.0, gainState * rate);
            const double peak = std::max(std::abs(in[0].data[0][i]), std::abs(in[0].data[1][i]));
            const double attenuation = peak <= 0.0001 ? 1.0 : saturate(peak) / peak;
            const double detectorRate = attenuation > detector ? toLin(std::max(2.0, -toDb(attenuation)) / satFrames) - 1 : 1;
            detector = std::min(1.0, detector + (attenuation - detector) * detectorRate);
            const float gain = (float) (makeup * std::sin(1.5707963267948966 * gainState));
            for (int c = 0; c < 2; ++c) {
                outputs[0].data[c][i] = look[c][(size_t) pos] * gain;
                look[c][(size_t) pos] = in[0].data[c][i];
            }
            pos = (pos + 1) % n;
        }
    }
};

struct ConvolverNode : Node {
    std::unique_ptr<std::array<Convolver, 2>> engine;
    ConvolverNode() : Node(Type::Convolver, 1, 1) { explicitChannels = 2; }
    void process(const std::vector<Bus>& in) override {
        outputs[0].channels = 2;
        if (! engine) { outputs[0].clear(2); return; }
        for (int c = 0; c < 2; ++c) (*engine)[(size_t) c].process(in[0].data[c], outputs[0].data[c]);
    }
};

struct Ps3Node : Node {
    Ps3 ps3;
    Ps3Node() : Node(Type::Ps3, 1, 1) { explicitChannels = 2; }
    void process(const std::vector<Bus>& in) override {
        outputs[0].channels = 2;
        ps3.process(in[0].data[0], in[0].data[1], outputs[0].data[0], outputs[0].data[1], BLOCK);
    }
};

// Phaser and flanger: stereo in, stereo out.
template <class Fx, Type T> struct ModNode : Node {
    Fx fx;
    ModNode() : Node(T, 1, 1) { explicitChannels = 2; }
    void process(const std::vector<Bus>& in) override {
        outputs[0].channels = 2;
        fx.process(in[0].data[0], in[0].data[1], outputs[0].data[0], outputs[0].data[1], BLOCK);
    }
};
using PhaserNode = ModNode<Phaser, Type::Phaser>;
using FlangerNode = ModNode<Flanger, Type::Flanger>;

// Node 1 is the input (a gain fed by the synth), node 2 the destination.
class Graph {
public:
    static constexpr int INPUT = 1, OUTPUT = 2;
    std::map<int, std::unique_ptr<Node>> nodes;

    // Recomputes the render order; call after any topology change.
    void compile() {
        std::set<int> live;
        std::vector<int> stack { OUTPUT };
        while (! stack.empty()) {
            const int id = stack.back();
            stack.pop_back();
            if (! live.insert(id).second) continue;
            forEachSource(*nodes.at(id), [&] (const Source& s) { stack.push_back(s.node); });
        }
        for (auto& [id, n] : nodes) {
            const bool now = live.count(id) > 0;
            if (! now && n->active) n->release();
            n->active = now;
        }
        // Depth-first from the output. A connection that closes a loop reads the previous block,
        // which is how the browser behaves (each trip round a feedback loop takes 128 samples more).
        order.clear();
        std::set<int> visited;
        visit(OUTPUT, visited);
        for (int id : live) if (auto* d = nodes.at(id).get(); d->type == Type::Delay) static_cast<DelayNode*>(d)->allocate();
    }

    // Renders one block: `input` is mono, the result is stereo.
    void render(const float* input, float* left, float* right) {
        for (int id : order) {
            Node& n = *nodes.at(id);
            gather(n);
            if (id == INPUT) { scratch[0].channels = 1; std::copy(input, input + BLOCK, scratch[0].data[0]); }
            renderParams(n);
            n.process(scratch);
        }
        const Bus& o = nodes.at(OUTPUT)->outputs[0];
        std::copy(o.data[0], o.data[0] + BLOCK, left);
        std::copy(o.data[o.channels - 1], o.data[o.channels - 1] + BLOCK, right);
    }

private:
    template <typename F> static void forEachSource(const Node& n, F&& f) {
        for (auto& port : n.inputs) for (auto& s : port) f(s);
        for (auto& [name, p] : n.params) for (auto& s : p.inputs) f(s);
    }
    void visit(int id, std::set<int>& visited) {
        if (! visited.insert(id).second) return;
        Node& n = *nodes.at(id);
        forEachSource(n, [&] (const Source& s) { visit(s.node, visited); });
        order.push_back(id);
    }
    void gather(Node& n) {
        scratch.resize(n.inputs.size());
        for (size_t port = 0; port < n.inputs.size(); ++port) {
            int channels = n.explicitChannels;
            if (channels == 0) { channels = 1; for (auto& s : n.inputs[port]) channels = std::max(channels, nodes.at(s.node)->outputs[(size_t) s.out].channels); }
            scratch[port].clear(channels);
            for (auto& s : n.inputs[port]) {
                const Bus& b = nodes.at(s.node)->outputs[(size_t) s.out];
                if (n.type == Type::Splitter) for (int c = 0; c < b.channels; ++c) juce::FloatVectorOperations::add(scratch[port].data[c], b.data[c], BLOCK);
                else scratch[port].add(b);
            }
        }
    }
    void renderParams(Node& n) {
        for (auto& [name, p] : n.params) {
            if (p.inputs.empty()) { p.render(); continue; }
            double mod[BLOCK] {};
            for (auto& s : p.inputs) {
                const Bus& b = nodes.at(s.node)->outputs[(size_t) s.out];
                for (int i = 0; i < BLOCK; ++i) mod[i] += b.channels == 1 ? b.data[0][i] : 0.5f * (b.data[0][i] + b.data[1][i]);
            }
            p.render(mod);
        }
    }
    std::vector<int> order;
    std::vector<Bus> scratch = std::vector<Bus>(2);
};

} // namespace fx
