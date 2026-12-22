#include "../Source/Engine.h"
#include <cstdio>
using namespace suki;
static int fails = 0;
static void check(bool ok, const char* name) { std::printf("%s %s\n", ok ? "PASS" : "FAIL", name); fails += ! ok; }

int main() {
    const double sr = 48000;
    Sample s; s.rate = sr;
    for (int i = 0; i < 96000; ++i) { float v = 0.5f * (float) std::sin(i * 0.0288) * (0.6f + 0.4f * (i % 7000) / 7000.f); s.ch[0].push_back(v); s.ch[1].push_back(v); }

    auto render = [&](const RegionManager& m) {
        FXProcessor f; f.prepare(sr); std::vector<float> o; float x[2];
        for (int i = 0; i < 96000; ++i) { f.process(s, m, i / sr, 120, x); o.push_back(x[0]); }
        return o;
    };
    const auto dry = render({});
    const char* names[] { "stutter", "reverse", "tape", "throw", "demon", "doubler", "swell" };
    for (int e = 0; e < NumFx; ++e) {
        RegionManager m; Region r; r.start = 0.5; r.end = 1.5; r.fx = 1u << e; m.add(r, 2.0);
        const auto o = render(m);
        float diff = 0, jump = 0, peak = 0, before = 0;
        for (int i = 1; i < 96000; ++i) {
            diff = std::max(diff, std::abs(o[i] - dry[i]));
            peak = std::max(peak, std::abs(o[i]));
            if (i < 24000) before = std::max(before, std::abs(o[i] - dry[i]));
            if (std::abs(i - 24000) < 500 || std::abs(i - 72000) < 500) jump = std::max(jump, std::abs(o[i] - o[i - 1]));
        }
        std::printf("-- %s: diff %.3f, edge step %.4f, peak %.2f\n", names[e], diff, jump, peak);
        check(diff > 0.05f, "changes audio");
        check(before < 1e-5f, "untouched before region");
        check(jump < 0.08f, "no click at region edges");
        check(std::isfinite(peak) && peak < 2.f, "bounded");
    }
    RegionManager m; Region r; r.start = 0; r.end = 0.5; m.add(r, 2.0);
    check(m.add(r, 2.0) < 0, "overlap rejected");
    check(m.paste(r, r.end, 2.0) == 1 && m.r[1].start == 0.5, "paste finds free space");
    m.r[0].mute = true; check(std::abs(render(m)[1000]) < 1e-6f, "mute");
    return fails ? 1 : 0;
}
