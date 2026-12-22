#include "PluginEditor.h"

void SukiProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int channels = getTotalNumInputChannels(), n = buffer.getNumSamples();
    if (channels == 0) return;

    bool hostPlaying = false; double ppq = 0, tempo = bpm.load();
    if (auto* head = getPlayHead())
        if (auto info = head->getPosition()) {
            hostPlaying = info->getIsPlaying();
            if (auto b = info->getBpm()) tempo = *b;
            if (auto q = info->getPpqPosition()) ppq = *q;
        }
    bpm = tempo;
    if (rec.active) { rec.push(buffer, channels); return; }   // input is monitored while recording

    const juce::SpinLock::ScopedTryLockType guard(lock);
    if (! guard.isLocked() || sample == nullptr) return;
    audioRegions = regions;                                    // fixed-size copy, no allocation

    const bool follow = sync && hostPlaying;
    if (! follow && ! playing) return;                         // stopped: pass the input through

    const double len = sample->length(), step = 1.0 / hostRate;
    double pos = follow ? ppq * 60.0 / tempo : position.load();
    const float gain = master.load();
    for (int i = 0; i < n; ++i) {
        if (loop) pos = std::fmod(std::max(0.0, pos), len);
        float out[2] { 0, 0 };
        if (pos >= 0 && pos < len) {
            fx.process(*sample, audioRegions, pos, tempo, out);
            const float fade = (float) juce::jlimit(0.0, 1.0, std::min(pos, len - pos) / 0.003);
            out[0] *= fade * gain; out[1] *= fade * gain;
        }
        if (channels == 1) buffer.setSample(0, i, 0.5f * (out[0] + out[1]));
        else for (int c = 0; c < 2; ++c) buffer.setSample(c, i, out[c]);
        pos += step;
    }
    position = std::min(pos, len);
    if (! follow && ! loop && pos >= len) { playing = false; position = 0; }
}

bool SukiProcessor::load(const juce::File& file) {
    juce::AudioFormatManager formats; formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples < 2 || reader->lengthInSamples > reader->sampleRate * 600) return false;
    const int n = (int) reader->lengthInSamples;
    juce::AudioBuffer<float> b(2, n);
    reader->read(&b, 0, n, 0, true, true);
    auto s = std::make_shared<suki::Sample>(); s->rate = reader->sampleRate;
    for (int c = 0; c < 2; ++c) {
        const int src = juce::jmin(c, (int) reader->numChannels - 1);
        s->ch[c].assign(b.getReadPointer(src), b.getReadPointer(src) + n);
    }
    setRegions({}); setSample(s);
    return true;
}

void SukiProcessor::stopRecording() {
    { const juce::SpinLock::ScopedLockType l(lock); rec.active = false; }
    const int n = rec.length.load();
    if (n < 2) return;
    auto s = std::make_shared<suki::Sample>(); s->rate = rec.rate;
    for (int c = 0; c < 2; ++c) s->ch[c].assign(rec.buffer.getReadPointer(c), rec.buffer.getReadPointer(c) + n);
    setRegions({}); setSample(s);
}

// The audio is stored in the project, so a saved Live set reopens complete.
void SukiProcessor::getStateInformation(juce::MemoryBlock& dest) {
    juce::ValueTree t("Suki");
    t.setProperty("loop", loop.load(), nullptr).setProperty("sync", sync.load(), nullptr).setProperty("master", master.load(), nullptr);
    t.appendChild(suki::PresetManager::toTree(regions), nullptr);
    if (sample != nullptr) {
        t.setProperty("rate", sample->rate, nullptr);
        for (int c = 0; c < 2; ++c)
            t.setProperty("ch" + juce::String(c), juce::var(juce::MemoryBlock(sample->ch[c].data(), sample->ch[c].size() * sizeof(float))), nullptr);
    }
    juce::MemoryOutputStream out(dest, false);
    t.writeToStream(out);
}

void SukiProcessor::setStateInformation(const void* data, int size) {
    const auto t = juce::ValueTree::readFromData(data, (size_t) size);
    if (! t.hasType("Suki")) return;
    loop = (bool) t["loop"]; sync = (bool) t["sync"]; master = (float) t["master"];
    auto* a = t["ch0"].getBinaryData(); auto* b = t["ch1"].getBinaryData();
    if (a != nullptr && b != nullptr && a->getSize() == b->getSize()) {
        auto s = std::make_shared<suki::Sample>(); s->rate = t["rate"];
        const juce::MemoryBlock* blocks[] { a, b };
        for (int c = 0; c < 2; ++c) {
            auto* f = static_cast<const float*>(blocks[c]->getData());
            s->ch[c].assign(f, f + blocks[c]->getSize() / sizeof(float));
        }
        setSample(s);
    }
    setRegions(suki::PresetManager::fromTree(t.getChildWithName("Regions")));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SukiProcessor(); }
