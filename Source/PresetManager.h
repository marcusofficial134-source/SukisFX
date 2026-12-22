#pragma once
#include "RegionManager.h"
#include <juce_data_structures/juce_data_structures.h>

namespace suki {
struct PresetManager {
    static juce::StringArray names() {
        return { "Vocal Chaos", "Reverse Memories", "Glitch Mode", "Demon Voice", "Stutter Flow", "Tape Dreams", "Hyperactive" };
    }
    // Factory presets cycle their FX chains over the existing regions (or make four).
    static void apply(int preset, RegionManager& m, double length) {
        auto b = [](int f) { return 1u << f; };
        const unsigned chains[7][4] = {
            { b(Stutter), b(Reverse) | b(Throw), b(Tape), b(Demon) | b(Doubler) },
            { b(Reverse), b(Reverse) | b(Throw), b(Doubler), b(Reverse) | b(Doubler) },
            { b(Stutter), b(Stutter) | b(Reverse), b(Stutter) | b(Tape), b(Reverse) },
            { b(Demon), b(Demon) | b(Doubler), b(Demon) | b(Throw), b(Demon) },
            { b(Stutter), b(Stutter) | b(Throw), b(Stutter), b(Stutter) | b(Doubler) },
            { b(Tape), b(Tape) | b(Throw), b(Doubler), b(Tape) | b(Doubler) },
            { b(Stutter), b(Doubler), b(Stutter) | b(Demon), b(Throw) } };
        const bool made = m.count == 0;
        if (made)
            for (int i = 0; i < 4; ++i) { Region r; r.start = length * i / 4; r.end = length * (i + 1) / 4; m.add(r, length); }
        for (int i = 0; i < m.count; ++i) {
            Region fresh; auto& r = m.r[(size_t) i];
            fresh.start = r.start; fresh.end = r.end; fresh.fx = chains[preset][i % 4];
            if (preset == 2) fresh.p[StDiv] = i % 2 ? 32.f : 16.f;
            if (preset == 6) { fresh.p[StDiv] = 16; fresh.p[StRate] = 2; }
            if (preset == 5) fresh.p[TpAmount] = 0.6f;
            if (made) fresh.p[StPre] = fresh.p[RvPre] = 0; // full-length regions stay on their own audio
            r = fresh;
        }
    }
    static juce::ValueTree toTree(const RegionManager& m) {
        juce::ValueTree t("Regions");
        for (int i = 0; i < m.count; ++i) {
            const auto& r = m.r[(size_t) i];
            juce::ValueTree c("R");
            c.setProperty("start", r.start, nullptr).setProperty("end", r.end, nullptr)
             .setProperty("fx", (int) r.fx, nullptr).setProperty("mute", r.mute, nullptr).setProperty("solo", r.solo, nullptr);
            for (int p = 0; p < NumParams; ++p) c.setProperty("p" + juce::String(p), r.p[(size_t) p], nullptr);
            t.appendChild(c, nullptr);
        }
        return t;
    }
    static RegionManager fromTree(const juce::ValueTree& t) {
        RegionManager m;
        for (auto c : t) {
            if (m.count >= RegionManager::capacity) break;
            auto& r = m.r[(size_t) m.count++];
            r.start = c["start"]; r.end = c["end"]; r.fx = (unsigned) (int) c["fx"];
            r.mute = c["mute"]; r.solo = c["solo"];
            for (int p = 0; p < NumParams; ++p)
                r.p[(size_t) p] = juce::jlimit(info[p].min, info[p].max, (float) c.getProperty("p" + juce::String(p), info[p].def));
        }
        return m;
    }
};
}
