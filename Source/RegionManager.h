#pragma once
#include <algorithm>
#include <array>

namespace suki {
enum Fx { Stutter, Reverse, Tape, Throw, Demon, Doubler, Swell, NumFx };

enum Param { StDiv, StRate, StGate, StMix, RvMix, TpSpeed, TpAmount, TpSpinUp,
             ThDiv, ThFeedback, ThTone, ThMix, DmAmount, DmDrive,
             DbWidth, DbDelay, DbDetune, Volume, StPre, RvPre, SwMix, SwSize, NumParams };

struct ParamInfo { const char* name; int fx; float min, max, def; };
inline constexpr ParamInfo info[NumParams] = {
    {"Division (1/n)",Stutter,4,32,8}, {"Rate x",Stutter,0.5f,4,1}, {"Gate",Stutter,0.1f,1,0.8f}, {"Mix",Stutter,0,1,1},
    {"Mix",Reverse,0,1,1},
    {"Speed",Tape,0.5f,1.5f,1}, {"Intensity",Tape,0,1,1}, {"Spin up (0/1)",Tape,0,1,0},
    {"Division (1/n)",Throw,2,16,8}, {"Feedback",Throw,0,0.9f,0.45f}, {"Filter",Throw,0.05f,1,0.5f}, {"Mix",Throw,0,1,0.4f},
    {"Intensity",Demon,0,1,0.6f}, {"Saturation",Demon,0,1,0.4f},
    {"Width",Doubler,0,1,0.8f}, {"Delay ms",Doubler,5,35,16}, {"Detune cents",Doubler,0,30,10},
    {"Region volume",-1,0,2,1},
    {"Build-up (0/1)",Stutter,0,1,1}, {"Build-up (0/1)",Reverse,0,1,1},
    {"Mix",Swell,0,1,0.8f}, {"Tail (seconds)",Swell,0.15f,1.5f,0.6f}};

struct Region {
    double start = 0, end = 0;          // seconds in the sample
    unsigned fx = 0;                    // bit per Fx
    bool mute = false, solo = false;
    std::array<float, NumParams> p {};
    Region() { for (int i = 0; i < NumParams; ++i) p[(size_t) i] = info[i].def; }
    bool has(int f) const { return (fx >> f) & 1u; }
    // A build-up is ADDED before a word and takes its sound from what follows the region.
    bool builds() const { return has(Swell) || (has(Stutter) && p[StPre] > 0.5f) || (has(Reverse) && p[RvPre] > 0.5f); }
};

// Fixed capacity and trivially copyable, so the audio thread can copy it without allocating.
struct RegionManager {
    static constexpr int capacity = 64;
    std::array<Region, capacity> r {};
    int count = 0;

    // Largest free gap around time t, ignoring region `skip`.
    void bounds(double t, int skip, double length, double& lo, double& hi) const {
        lo = 0; hi = length;
        for (int i = 0; i < count; ++i) {
            if (i == skip) continue;
            if (r[(size_t) i].end <= t) lo = std::max(lo, r[(size_t) i].end);
            else hi = std::min(hi, std::max(t, r[(size_t) i].start));
        }
    }
    int find(double t) const {
        for (int i = 0; i < count; ++i)
            if (t >= r[(size_t) i].start && t < r[(size_t) i].end) return i;
        return -1;
    }
    int add(Region n, double length) {
        if (count >= capacity || find(n.start) >= 0) return -1;
        double lo, hi; bounds(n.start, -1, length, lo, hi);
        n.end = std::min(n.end, hi);
        if (n.end - n.start < 0.02) return -1;
        r[(size_t) count] = n;
        return count++;
    }
    void remove(int i) {
        if (i < 0 || i >= count) return;
        for (int k = i; k < count - 1; ++k) r[(size_t) k] = r[(size_t) k + 1];
        --count;
    }
    // Places a copy in the first free space after `from`.
    int paste(Region c, double from, double length) {
        const double size = c.end - c.start;
        for (double t = from; t + size <= length + 1e-9; ) {
            int hit = -1;
            for (int i = 0; i < count; ++i)
                if (r[(size_t) i].start < t + size - 1e-9 && r[(size_t) i].end > t + 1e-9) hit = i;
            if (hit < 0) { c.start = t; c.end = std::min(length, t + size); return add(c, length); }
            t = r[(size_t) hit].end;
        }
        return -1;
    }
};
}
