#include "PluginEditor.h"
using namespace suki;

static constexpr int amountParam[NumFx] { StMix, RvMix, TpAmount, ThMix, DmAmount, DbWidth, SwMix };

SukiEditor::SukiEditor(SukiProcessor& p) : AudioProcessorEditor(p), proc(p), wave(p) {
    look.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff24242d));
    look.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff7a45e0));
    look.setColour(juce::Slider::trackColourId, juce::Colour(0xff7a45e0));
    look.setColour(juce::Slider::thumbColourId, juce::Colour(0xff3ee6ff));
    look.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff34323f));
    setLookAndFeel(&look);
    addAndMakeVisible(wave); wave.setWantsKeyboardFocus(true);
    wave.onSelect = [this] { refresh(); };
    wave.onUndoPoint = [this](const RegionManager& m) { pushUndo(m); };
    for (auto* b : { &import_, &record, &play, &pause, &stop, &loopB, &syncB, &snapB, &saveB, &openB,
                     &copyB, &pasteB, &dupB, &delB, &muteB, &soloB,
                     &eraseB, &undoB, &redoB, &clearB, &assignB }) addAndMakeVisible(b);
    eraseB.setClickingTogglesState(true);
    eraseB.onClick = [this] { wave.erase = eraseB.getToggleState(); };
    undoB.onClick = [this] { step(undo, redo); };
    redoB.onClick = [this] { step(redo, undo); };
    clearB.onClick = [this] { pushUndo(proc.getRegions()); proc.setRegions({}); wave.selected = -1; refresh(); };
    assignB.onClick = [this] { edit([this](Region& r) { r.fx ^= 1u << wave.brush; }); };
    for (auto* b : { &loopB, &syncB, &snapB }) b->setClickingTogglesState(true);
    loopB.setToggleState(proc.loop, juce::dontSendNotification);
    syncB.setToggleState(proc.sync, juce::dontSendNotification);
    snapB.setToggleState(true, juce::dontSendNotification);
    loopB.onClick = [this] { proc.loop = loopB.getToggleState(); };
    syncB.onClick = [this] { proc.sync = syncB.getToggleState(); };
    snapB.onClick = [this] { wave.snap = snapB.getToggleState(); };
    play.onClick = [this] { proc.playing = true; };
    pause.onClick = [this] { proc.playing = false; };
    stop.onClick = [this] { proc.playing = false; proc.position = 0; };
    record.onClick = [this] {
        if (proc.rec.active) { proc.stopRecording(); wave.selected = -1; undo.clear(); redo.clear(); refresh(); }
        else proc.startRecording();
    };
    import_.onClick = [this] { chooseFile("Import audio", "*.wav;*.aif;*.aiff", false,
        [this](juce::File f) { if (proc.load(f)) { wave.selected = -1; undo.clear(); redo.clear(); refresh(); } }); };
    saveB.onClick = [this] { chooseFile("Save preset", "*.sukipreset", true, [this](juce::File f) {
        if (auto xml = PresetManager::toTree(proc.getRegions()).createXml()) xml->writeTo(f.withFileExtension("sukipreset")); }); };
    openB.onClick = [this] { chooseFile("Open preset", "*.sukipreset", false, [this](juce::File f) {
        if (auto xml = juce::parseXML(f)) { pushUndo(proc.getRegions()); proc.setRegions(PresetManager::fromTree(juce::ValueTree::fromXml(*xml))); wave.selected = -1; refresh(); } }); };
    copyB.onClick = [this] { copy(); };
    pasteB.onClick = [this] { paste(false); };
    dupB.onClick = [this] { paste(true); };
    delB.onClick = [this] { remove(); };
    muteB.onClick = [this] { edit([](Region& r) { r.mute = ! r.mute; }); };
    soloB.onClick = [this] { edit([](Region& r) { r.solo = ! r.solo; }); };

    for (int f = 0; f < NumFx; ++f) {
        fxB[f].setButtonText(fxNames[f]); addAndMakeVisible(fxB[f]);
        fxB[f].setColour(juce::TextButton::buttonOnColourId, fxColour(f).darker(0.5f));
        fxB[f].onClick = [this, f] { setBrush(f); };
        auto& k = amounts[f];
        k.setRange(0, 1, 0.01); k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        k.setColour(juce::Slider::rotarySliderFillColourId, fxColour(f));
        k.onDragStart = [this] { pushUndo(proc.getRegions()); };
        k.onValueChange = [this, f] { edit([this, f](Region& r) { r.p[(size_t) amountParam[f]] = (float) amounts[f].getValue(); }, false); };
        addAndMakeVisible(k);
    }
    for (int i = 0; i < NumParams; ++i) {
        auto& s = sliders[i];
        s.setRange(info[i].min, info[i].max, (i == StDiv || i == ThDiv || i == TpSpinUp || i == StPre || i == RvPre) ? 1.0 : 0.01);
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
        s.onValueChange = [this, i] { edit([this, i](Region& r) { r.p[(size_t) i] = (float) sliders[i].getValue(); }, false); };
        s.onDragStart = [this] { pushUndo(proc.getRegions()); };
        labels[i].setText(info[i].name, juce::dontSendNotification);
        addChildComponent(s); addChildComponent(labels[i]);
    }
    master.setRange(0, 1.5, 0.01); master.setValue(proc.master, juce::dontSendNotification);
    master.onValueChange = [this] { proc.master = (float) master.getValue(); };
    masterLabel.setText("Master", juce::dontSendNotification);
    addAndMakeVisible(master); addAndMakeVisible(masterLabel); addAndMakeVisible(bpmLabel);
    presets.setTextWhenNothingSelected("Factory presets");
    presets.addItemList(PresetManager::names(), 1);
    presets.onChange = [this] {
        const auto s = proc.getSample(); const int id = presets.getSelectedId();
        if (s == nullptr || id == 0) return;
        auto m = proc.getRegions(); pushUndo(m); PresetManager::apply(id - 1, m, s->length()); proc.setRegions(m); refresh();
    };
    addAndMakeVisible(presets);
    setResizable(true, true); setResizeLimits(900, 600, 1800, 1200);
    setSize(1040, 680);
    refresh(); startTimerHz(30);
}

void SukiEditor::edit(std::function<void(Region&)> change, bool undoPoint) {
    auto m = proc.getRegions();
    if (wave.selected < 0 || wave.selected >= m.count) return;
    if (undoPoint) pushUndo(m);
    change(m.r[(size_t) wave.selected]);
    proc.setRegions(m); refresh();
}
void SukiEditor::pushUndo(const RegionManager& m) {
    undo.push_back(m); redo.clear();
    if (undo.size() > 50) undo.erase(undo.begin());
}
void SukiEditor::step(std::vector<RegionManager>& from, std::vector<RegionManager>& to) {
    if (from.empty()) return;
    to.push_back(proc.getRegions());
    proc.setRegions(from.back()); from.pop_back();
    wave.selected = -1; refresh();
}
void SukiEditor::setBrush(int f) { wave.brush = f; wave.erase = false; eraseB.setToggleState(false, juce::dontSendNotification); refresh(); }

// The side panel shows the current brush effect's settings for the selected region.
void SukiEditor::refresh() {
    const auto m = proc.getRegions();
    const bool on = wave.selected >= 0 && wave.selected < m.count;
    const Region r = on ? m.r[(size_t) wave.selected] : Region {};
    for (int f = 0; f < NumFx; ++f) {
        fxB[f].setToggleState(f == wave.brush, juce::dontSendNotification);
        int uses = 0; for (int i = 0; i < m.count; ++i) uses += m.r[(size_t) i].has(f) ? 1 : 0;
        fxB[f].setButtonText(juce::String(fxNames[f]) + "  " + juce::String(uses));
        amounts[f].setValue(r.p[(size_t) amountParam[f]], juce::dontSendNotification);
        amounts[f].setEnabled(on && r.has(f));
    }
    assignB.setButtonText(juce::String(on && r.has(wave.brush) ? "Remove " : "Add ") + fxNames[wave.brush]);
    assignB.setEnabled(on);
    muteB.setToggleState(r.mute, juce::dontSendNotification);
    soloB.setToggleState(r.solo, juce::dontSendNotification);
    for (int i = 0; i < NumParams; ++i) {
        const bool show = on && (i == Volume || (info[i].fx == wave.brush && r.has(wave.brush)));
        sliders[i].setValue(r.p[(size_t) i], juce::dontSendNotification);
        sliders[i].setVisible(show); labels[i].setVisible(show);
    }
    resized(); repaint();
}

void SukiEditor::copy() {
    const auto m = proc.getRegions();
    if (wave.selected >= 0 && wave.selected < m.count) clipboard = std::make_unique<Region>(m.r[(size_t) wave.selected]);
}
void SukiEditor::paste(bool duplicate) {
    if (duplicate) copy();
    const auto s = proc.getSample();
    if (s == nullptr || clipboard == nullptr) return;
    auto m = proc.getRegions();
    const auto old = m;
    const int i = m.paste(*clipboard, duplicate ? clipboard->end : proc.position.load(), s->length());
    if (i >= 0) { pushUndo(old); proc.setRegions(m); wave.selected = i; refresh(); }
}
void SukiEditor::remove() {
    auto m = proc.getRegions(); if (wave.selected < 0) return; pushUndo(m); m.remove(wave.selected); proc.setRegions(m); wave.selected = -1; refresh();
}
bool SukiEditor::keyPressed(const juce::KeyPress& k) {
    const bool cmd = k.getModifiers().isCommandDown();
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) remove();
    else if (cmd && k.getKeyCode() == 'C') copy();
    else if (cmd && k.getKeyCode() == 'Z') { if (k.getModifiers().isShiftDown()) step(redo, undo); else step(undo, redo); }
    else if (cmd && k.getKeyCode() == 'V') paste(false);
    else if (cmd && k.getKeyCode() == 'D') paste(true);
    else return false;
    return true;
}
void SukiEditor::chooseFile(const juce::String& title, const juce::String& pattern, bool saving, std::function<void(juce::File)> done) {
    chooser = std::make_unique<juce::FileChooser>(title, juce::File {}, pattern);
    const int flags = juce::FileBrowserComponent::canSelectFiles
        | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
    chooser->launchAsync(flags, [done](const juce::FileChooser& c) { if (c.getResult() != juce::File {}) done(c.getResult()); });
}
void SukiEditor::timerCallback() {
    if (proc.rec.active && proc.rec.length >= proc.rec.buffer.getNumSamples()) { proc.stopRecording(); wave.selected = -1; undo.clear(); redo.clear(); refresh(); }
    record.setButtonText(proc.rec.active ? "Stop rec " + juce::String(proc.rec.length / proc.rec.rate, 1) : juce::String("Record"));
    bpmLabel.setText(juce::String(proc.bpm.load(), 1) + " BPM", juce::dontSendNotification);
    wave.repaint();
}
void SukiEditor::paint(juce::Graphics& g) {
    g.setGradientFill({ juce::Colour(0xff1d1928), 0, 0, juce::Colour(0xff101014), 0, (float) getHeight(), false });
    g.fillAll();
    g.setColour(juce::Colour(0xffb18cff)); g.setFont(26.0f);
    g.drawText(juce::String::fromUTF8("SUKI\xe2\x80\x99S FX"), 16, 10, 140, 32, juce::Justification::left);
    g.setColour(juce::Colour(0xff1c1b24)); g.fillRoundedRectangle(panel.toFloat(), 10);
}
void SukiEditor::resized() {
    auto a = getLocalBounds().reduced(12);
    auto top = a.removeFromTop(32); top.removeFromLeft(150);
    presets.setBounds(top.removeFromLeft(180).reduced(3));
    for (auto* b : { &saveB, &openB, &syncB }) b->setBounds(top.removeFromLeft(96).reduced(3));
    bpmLabel.setBounds(top.removeFromLeft(90));
    master.setBounds(top.removeFromRight(180)); masterLabel.setBounds(top.removeFromRight(60));
    auto bar = a.removeFromTop(38).withTrimmedTop(6);
    juce::TextButton* tools[] { &import_, &record, &play, &pause, &stop, &loopB, &snapB, &eraseB, &undoB, &redoB, &clearB };
    const int bw = bar.getWidth() / 11;
    for (auto* b : tools) b->setBounds(bar.removeFromLeft(bw).reduced(2));
    a.removeFromTop(8);
    auto cards = a.removeFromBottom(108).withTrimmedTop(8);
    const int cw = cards.getWidth() / NumFx;
    for (int f = 0; f < NumFx; ++f) {
        auto card = cards.removeFromLeft(cw).reduced(3);
        fxB[f].setBounds(card.removeFromTop(32)); amounts[f].setBounds(card);
    }
    panel = a.removeFromRight(280).withTrimmedLeft(8);
    wave.setBounds(a);
    auto side = panel.reduced(8);
    assignB.setBounds(side.removeFromTop(30));
    auto row = side.removeFromBottom(28);
    for (auto* b : { &muteB, &soloB }) b->setBounds(row.removeFromLeft(row.getWidth() / (b == &muteB ? 2 : 1)).reduced(2));
    row = side.removeFromBottom(28);
    const int rw = row.getWidth() / 4;
    for (auto* b : { &copyB, &pasteB, &dupB, &delB }) b->setBounds(row.removeFromLeft(rw).reduced(2));
    side.removeFromTop(8);
    for (int i = 0; i < NumParams; ++i) {
        if (! sliders[i].isVisible()) continue;
        auto cell = side.removeFromTop(44);
        labels[i].setBounds(cell.removeFromTop(18)); sliders[i].setBounds(cell);
    }
}
juce::AudioProcessorEditor* SukiProcessor::createEditor() { return new SukiEditor(*this); }
