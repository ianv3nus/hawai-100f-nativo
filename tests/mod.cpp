#include "../src/fx/Mod.h"
#include <cstdio>
#include <vector>
template <class T> void run(const double* a, const double* b, FILE* f) {
    static T fx; fx = T(); fx.prepare(48000); fx.setParams(a);
    float l[128], r[128], ol[128], orr[128];
    for (int n = 0; n < 900; ++n) {
        if (n == 300) fx.setParams(b);
        for (int i = 0; i < 128; ++i) { l[i] = n < 400 || n > 800 ? (float) (0.5 * std::sin((n * 128 + i) * 0.05)) : 0.0f; r[i] = l[i] * 0.7f; }
        fx.process(l, r, ol, orr, 128);
        std::fwrite(ol, 4, 128, f); std::fwrite(orr, 4, 128, f);
    }
}
int main(int, char** argv) {
    FILE* f = std::fopen(argv[1], "wb");
    const double p1[] = { 6,0,0, 3,-1, 480,-1, .36,1, 780,780,220, .65,.65 }, p2[] = { 8,1,1, 2,-1, 500,-1, .6,1.5, 880,960,240, 0,1 };
    const double f1[] = { 1,.004,.002, .5,.5, .72,.62, 0, -1 }, f2[] = { 4,.0015,.0013, .7,-.7, .5,.8, 1, 5000 };
    run<fx::Phaser>(p1, p2, f); run<fx::Flanger>(f1, f2, f);
}
