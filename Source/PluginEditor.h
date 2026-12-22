#pragma once
#include "WaveformComponent.h"

class SukiEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit SukiEditor(SukiProcessor&);
    ~SukiEditor() override { setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray& f, int, int) override { if (proc.load(f[0])) { wave.selected = -1; refresh(); } }
private:
    void timerCallback() override;
    void refresh();
    void edit(std::function<void(suki::Region&)>, bool undoPoint = true);
    void pushUndo(const suki::RegionManager&);
    void step(std::vector<suki::RegionManager>& from, std::vector<suki::RegionManager>& to);
    void setBrush(int);
    void copy(); void paste(bool duplicate); void remove();
    void chooseFile(const juce::String& title, const juce::String& pattern, bool saving, std::function<void(juce::File)>);

    SukiProcessor& proc;
    juce::LookAndFeel_V4 look;
    WaveformComponent wave;
    juce::TextButton import_ { "Import" }, record { "Record" }, play { "Play" }, pause { "Pause" }, stop { "Stop" },
        loopB { "Loop" }, syncB { "Sync" }, snapB { "Snap" }, saveB { "Save preset" }, openB { "Open preset" },
        copyB { "Copy" }, pasteB { "Paste" }, dupB { "Duplicate" }, delB { "Delete" }, muteB { "Mute" }, soloB { "Solo" },
        eraseB { "Eraser" }, undoB { "Undo" }, redoB { "Redo" }, clearB { "Clear" }, assignB;
    juce::TextButton fxB[suki::NumFx];
    juce::Slider sliders[suki::NumParams], amounts[suki::NumFx], master;
    juce::Rectangle<int> panel;
    std::vector<suki::RegionManager> undo, redo;
    juce::Label labels[suki::NumParams], masterLabel, bpmLabel;
    juce::ComboBox presets;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<suki::Region> clipboard;
};
