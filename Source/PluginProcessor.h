#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "PresetManager.h"
#include "RecordingEngine.h"

class SukiProcessor : public juce::AudioProcessor {
public:
    SukiProcessor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
    void prepareToPlay(double sr, int) override { hostRate = sr; fx.prepare(sr); rec.prepare(sr); }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto o = l.getMainOutputChannelSet();
        return o == l.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Sukis FX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // Message thread only.
    suki::RegionManager getRegions() const { return regions; }
    void setRegions(const suki::RegionManager& m) { const juce::SpinLock::ScopedLockType l(lock); regions = m; }
    std::shared_ptr<const suki::Sample> getSample() const { return sample; }
    void setSample(std::shared_ptr<const suki::Sample> s) {
        { const juce::SpinLock::ScopedLockType l(lock); sample.swap(s); }
        position = 0; // the old sample is released here, outside the lock
    }
    bool load(const juce::File&);
    void startRecording() { playing = false; rec.length = 0; rec.active = true; }
    void stopRecording();

    RecordingEngine rec;
    std::atomic<bool> playing { false }, loop { true }, sync { true };
    std::atomic<double> position { 0 }, bpm { 120 };
    std::atomic<float> master { 1.0f };

private:
    juce::SpinLock lock;
    suki::RegionManager regions, audioRegions;
    std::shared_ptr<const suki::Sample> sample;
    suki::FXProcessor fx;
    double hostRate = 44100;
};
