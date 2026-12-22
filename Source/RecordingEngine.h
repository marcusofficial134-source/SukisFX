#pragma once
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>

// Preallocated capture buffer (60 s). push() runs on the audio thread and never allocates.
struct RecordingEngine {
    juce::AudioBuffer<float> buffer;
    std::atomic<int> length { 0 };
    std::atomic<bool> active { false };
    double rate = 44100;
    void prepare(double sr) { active = false; rate = sr; length = 0; buffer.setSize(2, (int) (sr * 60)); }
    void push(const juce::AudioBuffer<float>& in, int channels) {
        const int at = length.load(), n = juce::jmin(in.getNumSamples(), buffer.getNumSamples() - at);
        for (int c = 0; c < 2; ++c) buffer.copyFrom(c, at, in, juce::jmin(c, channels - 1), 0, n);
        length = at + n;
    }
};
