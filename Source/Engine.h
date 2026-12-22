#pragma once
#include "RegionManager.h"
#include <cmath>
#include <vector>

namespace suki {
struct Sample {
    std::vector<float> ch[2];
    double rate = 44100;
    double length() const { return (double) ch[0].size() / rate; }
    float read(int c, double sec) const {
        const double x = sec * rate;
        if (x < 0 || x >= (double) ch[0].size()) return 0;
        const auto i = (size_t) x;
        const float a = ch[c][i], b = i + 1 < ch[c].size() ? ch[c][i + 1] : 0.f;
        return a + (b - a) * (float) (x - (double) i);
    }
};

struct Delay {
    std::vector<float> d; size_t w = 0;
    void prepare(double seconds, double sr) { d.assign((size_t) (seconds * sr) + 4, 0.f); w = 0; }
    void push(float v) { d[w] = v; w = (w + 1) % d.size(); }
    float tap(double samples) const {
        double x = (double) w - 1.0 - samples;
        while (x < 0) x += (double) d.size();
        const auto i = (size_t) x % d.size();
        const float f = (float) (x - std::floor(x));
        return d[i] + (d[(i + 1) % d.size()] - d[i]) * f;
    }
};

class FXProcessor {
public:
    static constexpr double pi = 3.14159265358979323846;
    void prepare(double sampleRate) {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c) { pitch[c].prepare(0.2, sr); dbl[c].prepare(0.1, sr); echo[c].prepare(4.0, sr); lp[c] = 0; }
        grain = lfo = 0; delaySamples = sr * 0.25; feedback = 0.4f; tone = 0.5f;
    }

    // Renders one stereo frame of the sample at time `pos` (seconds).
    void process(const Sample& s, const RegionManager& m, double pos, double bpm, float out[2]) {
        const int idx = m.find(pos);
        const Region* r = idx >= 0 ? &m.r[(size_t) idx] : nullptr;
        bool solo = false;
        for (int i = 0; i < m.count; ++i) solo = solo || m.r[(size_t) i].solo;

        const float dry[2] { s.read(0, pos), s.read(1, pos) };
        float v[2] { dry[0], dry[1] }, w = 0, send = 0;
        if (r != nullptr) {
            const double t = pos - r->start, len = r->end - r->start;
            w = edge(t, len);
            timeFx(s, *r, t, len, bpm, v);
        }
        voiceFx(r, v);

        const float gate = r ? (r->mute || (solo && ! r->solo) ? 0.f : r->p[Volume]) : (solo ? 0.f : 1.f);
        const float outside = solo ? 0.f : 1.f;
        for (int c = 0; c < 2; ++c)
            out[c] = dry[c] * (1 - w) * outside + v[c] * w * gate;

        // Throw: the send follows the region, the tail rings on afterwards.
        if (r != nullptr && r->has(Throw)) {
            delaySamples = std::min(3.9 * sr, 240.0 / (bpm * std::round(r->p[ThDiv])) * sr);
            feedback = r->p[ThFeedback]; tone = r->p[ThTone];
            send = w * r->p[ThMix] * (gate > 0 ? 1.f : 0.f);
        }
        for (int c = 0; c < 2; ++c) {
            lp[c] += tone * (echo[c].tap(delaySamples - 1) - lp[c]);
            echo[c].push(v[c] * send + lp[c] * feedback);
            out[c] += lp[c];
        }
    }

private:
    float edge(double t, double len) const {
        const double fade = std::min(0.005, len * 0.5);
        return (float) std::clamp(std::min(t, len - t) / fade, 0.0, 1.0);
    }

    // Stutter, tape and reverse remap time, so they are exact at region edges and on loops.
    void timeFx(const Sample& s, const Region& r, double t, double len, double bpm, float v[2]) const {
        double x = t; float gain = 1;
        if (r.has(Tape)) {
            const double u = t / len, k = r.p[TpAmount];
            const double curve = r.p[TpSpinUp] > 0.5f ? (1 - k) * u + k * u * u * 0.5 : u - k * u * u * 0.5;
            x = std::min(len, len * curve * r.p[TpSpeed]);
        }
        // Build-up: the region plays the start of what comes AFTER it, rising into the vocal.
        const bool build = (r.has(Stutter) && r.p[StPre] > 0.5f) || (r.has(Reverse) && r.p[RvPre] > 0.5f);
        const float rise = build ? 0.3f + 0.7f * (float) (t / len) : 1.f;
        double in = x, slice = len; float sg = 1;
        if (r.has(Stutter)) {
            slice = std::max(0.01, 240.0 / (bpm * std::round(r.p[StDiv]) * r.p[StRate]));
            in = std::fmod(x, slice);
            const double open = slice * r.p[StGate];
            sg = in < open ? edge(in, open) : 0.f;
        }
        const float sm = r.has(Stutter) ? r.p[StMix] : 0.f, rm = r.has(Reverse) ? r.p[RvMix] : 0.f;
        const double from = build ? r.end : r.start;
        for (int c = 0; c < 2; ++c) {
            const float plain = s.read(c, r.start + x) * (1 - sm) + s.read(c, from + in) * sg * rise * sm;
            float back = 0;
            if (rm > 0) {
                const double at = build ? r.end + (r.has(Stutter) ? slice : len) - in
                                        : r.end - in - 1.0 / s.rate;
                back = s.read(c, at) * (r.has(Stutter) ? sg : 1.f) * rise;
            }
            v[c] = (plain * (1 - rm) + back * rm) * gain;
        }
    }

    // Demon and doubler use delay lines, which are always fed to avoid stale audio.
    void voiceFx(const Region* r, float v[2]) {
        for (int c = 0; c < 2; ++c) pitch[c].push(v[c]);
        if (r != nullptr && r->has(Demon)) {
            const double amt = r->p[DmAmount];
            const double ratio = std::pow(2.0, -amt);            // up to one octave down
            const double window = 0.06 * sr;
            grain = std::fmod(grain + (1 - ratio) / window, 1.0);
            const float drive = 1 + 8 * r->p[DmDrive];
            for (int c = 0; c < 2; ++c) {
                const double g2 = std::fmod(grain + 0.5, 1.0);
                const float a = (float) std::pow(std::sin(pi * grain), 2.0);
                const float y = pitch[c].tap(grain * window) * a + pitch[c].tap(g2 * window) * (1 - a);
                v[c] = std::tanh(y * drive) / std::tanh(drive);
            }
        }
        for (int c = 0; c < 2; ++c) dbl[c].push(v[c]);
        if (r != nullptr && r->has(Doubler)) {
            constexpr double hz = 0.7;
            lfo = std::fmod(lfo + hz / sr, 1.0);
            // Delay modulation depth that gives the requested peak detune.
            const double depth = (std::pow(2.0, r->p[DbDetune] / 1200.0) - 1) / (2 * pi * hz) * sr;
            const double base = r->p[DbDelay] * 0.001 * sr, m = depth * std::sin(2 * pi * lfo);
            const float a = dbl[0].tap(base + m), b = dbl[1].tap(base * 1.37 - m);
            const float wd = r->p[DbWidth];
            const float l = v[0], rr = v[1];
            v[0] = 0.7f * (l + a * (0.5f + 0.5f * wd) + b * 0.5f * (1 - wd));
            v[1] = 0.7f * (rr + b * (0.5f + 0.5f * wd) + a * 0.5f * (1 - wd));
        }
    }

    double sr = 44100, grain = 0, lfo = 0, delaySamples = 11025;
    float feedback = 0.4f, tone = 0.5f, lp[2] {};
    Delay pitch[2], dbl[2], echo[2];
};
}
