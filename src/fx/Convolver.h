// Zero-latency convolution: small partitions for the start of the impulse, large ones
// (with their work spread across blocks) for the long tail.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <memory>
#include <vector>

namespace fx {

class Partitioned {
    using C = std::complex<float>;
public:
    // Convolves ir[from, to) in blocks of `size` (a power of two).
    void prepare(const std::vector<float>& ir, int from, int to, int size) {
        P = size;
        const int order = (int) std::log2((double) P * 2);
        fft = std::make_unique<juce::dsp::FFT>(order);
        to = std::min(to, (int) ir.size());
        count = to > from ? (to - from + P - 1) / P : 0;
        work.assign((size_t) P * 4, 0.0f);
        H.assign((size_t) count, std::vector<C>((size_t) P + 1));
        X.assign((size_t) count, std::vector<C>((size_t) P + 1));
        for (int k = 0; k < count; ++k) {
            std::fill(work.begin(), work.end(), 0.0f);
            for (int i = 0; i < P && from + k * P + i < to; ++i) work[(size_t) i] = ir[(size_t) (from + k * P + i)];
            forward(H[(size_t) k]);
        }
        acc.assign((size_t) P + 1, C());
        history.assign((size_t) P, 0.0f);
        overlap.assign((size_t) P, 0.0f);
        write = 0; done = 0;
    }
    bool empty() const { return count == 0; }

    // Takes P new input samples.
    void push(const float* in) {
        std::fill(work.begin(), work.end(), 0.0f);
        std::copy(history.begin(), history.end(), work.begin());
        std::copy(in, in + P, work.begin() + P);
        std::copy(in, in + P, history.begin());
        write = (write + count - 1) % count;
        forward(X[(size_t) write]);
        std::fill(acc.begin(), acc.end(), C());
        done = 0;
    }
    void accumulate(int partitions) {
        for (; partitions > 0 && done < count; --partitions, ++done) {
            const auto& h = H[(size_t) done];
            const auto& x = X[(size_t) ((write + done) % count)];
            for (int i = 0; i <= P; ++i) {
                const float ar = h[(size_t) i].real(), ai = h[(size_t) i].imag(), br = x[(size_t) i].real(), bi = x[(size_t) i].imag();
                acc[(size_t) i] += C(ar * br - ai * bi, ar * bi + ai * br);
            }
        }
    }
    // Produces P output samples for the last pushed block.
    void pull(float* out) {
        accumulate(count);
        std::fill(work.begin(), work.end(), 0.0f);
        std::copy(reinterpret_cast<const float*>(acc.data()), reinterpret_cast<const float*>(acc.data() + acc.size()), work.begin());
        fft->performRealOnlyInverseTransform(work.data());
        std::copy(work.begin() + P, work.begin() + P * 2, out);
    }
    int partitions() const { return count; }

private:
    void forward(std::vector<C>& dest) {
        fft->performRealOnlyForwardTransform(work.data(), true);
        auto* c = reinterpret_cast<const C*>(work.data());
        std::copy(c, c + P + 1, dest.begin());
    }
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<std::vector<C>> H, X;
    std::vector<C> acc;
    std::vector<float> work, history, overlap;
    int P = 128, count = 0, write = 0, done = 0;
};

// One input channel to one output channel, processed in blocks of 128.
class Convolver {
    static constexpr int B = 128, T = 2048, SLICES = T / B;
public:
    void prepare(const std::vector<float>& ir) {
        head.prepare(ir, 0, 2 * T, B);
        tail.prepare(ir, 2 * T, (int) ir.size(), T);
        in.assign(T, 0.0f); ready.assign(T, 0.0f); next.assign(T, 0.0f);
        slice = 0;
    }
    void process(const float* input, float* output) {
        if (head.empty()) { std::fill(output, output + B, 0.0f); return; }
        head.push(input);
        head.pull(output);
        if (tail.empty()) return;
        for (int i = 0; i < B; ++i) output[i] += ready[(size_t) (slice * B + i)];
        std::copy(input, input + B, in.begin() + slice * B);
        tail.accumulate((tail.partitions() + SLICES - 1) / SLICES);
        if (++slice == SLICES) {
            // The block computed during this period plays during the next one.
            slice = 0;
            if (started) tail.pull(next.data());
            std::swap(ready, next);
            tail.push(in.data());
            started = true;
        }
    }
private:
    Partitioned head, tail;
    std::vector<float> in, ready, next;
    int slice = 0;
    bool started = false;
};

} // namespace fx
