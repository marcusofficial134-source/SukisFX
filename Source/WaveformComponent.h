#pragma once
#include "PluginProcessor.h"

namespace suki {
inline juce::Colour fxColour(int f) {
    const juce::uint32 c[] { 0xff9b5cff, 0xff2f8bff, 0xffe05cc8, 0xff5c6cff, 0xffc84bff, 0xff3ee6ff, 0xffffb347 };
    return juce::Colour(c[f]);
}
inline const char* const fxNames[] { "STUTTER", "REVERSE", "TAPE", "THROW", "DEMON", "DOUBLER", "REV VERB" };
}

// Paint the current effect by dragging on empty space. Drag a region to move it, its edges to resize.
// Eraser: click or drag over regions. Wheel zooms, shift-wheel or the overview strip scrolls.
class WaveformComponent : public juce::Component {
public:
    explicit WaveformComponent(SukiProcessor& p) : proc(p) {}
    std::function<void()> onSelect;
    std::function<void(const suki::RegionManager&)> onUndoPoint;
    int selected = -1, brush = suki::Stutter;
    bool snap = true, erase = false;

    void paint(juce::Graphics& g) override {
        g.setColour(juce::Colour(0xff15151b)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 10);
        const auto s = proc.getSample();
        g.setColour(juce::Colours::grey);
        if (s == nullptr) { g.drawText("Import or drop a WAV/AIFF, or press Record", getLocalBounds(), juce::Justification::centred); return; }
        const double len = s->length(), beat = 60.0 / proc.bpm.load(), visible = len / zoom;
        start = juce::jlimit(0.0, len - visible, start);
        const float bottom = (float) waveBottom();
        for (int k = (int) (start / beat); k * beat <= start + visible; ++k) {
            const float x = toX(k * beat);
            const bool bar = k % 4 == 0;
            g.setColour(juce::Colours::white.withAlpha(bar ? 0.2f : 0.07f)); g.drawVerticalLine((int) x, 18, bottom);
            if (bar) { g.setColour(juce::Colours::grey); g.drawText(juce::String(k / 4 + 1), (int) x + 3, 2, 40, 14, juce::Justification::left); }
        }
        const auto m = proc.getRegions();
        for (int i = 0; i < m.count; ++i) {
            const auto& r = m.r[(size_t) i];
            const auto area = juce::Rectangle<float>(toX(r.start), 18, toX(r.end) - toX(r.start), bottom - 18);
            int first = 0; while (first < suki::NumFx - 1 && ! r.has(first)) ++first;
            const auto colour = r.fx != 0 ? suki::fxColour(first) : juce::Colours::grey;
            g.setColour(colour.withAlpha(r.mute ? 0.08f : 0.3f)); g.fillRoundedRectangle(area, 4);
            g.setColour(i == selected ? juce::Colours::white : colour); g.drawRoundedRectangle(area, 4, i == selected ? 2.0f : 1.0f);
            if (r.solo || r.mute) g.drawText(r.solo ? "SOLO" : "MUTE", area.reduced(4).removeFromTop(14), juce::Justification::left);
            for (int f = 0; f < suki::NumFx; ++f)          // one lane per effect
                if (r.has(f)) { g.setColour(suki::fxColour(f)); g.fillRoundedRectangle(area.getX(), bottom + 4 + (float) f * 6, area.getWidth(), 4, 2); }
        }
        const float mid = (18 + bottom) * 0.5f, half = (bottom - 18) * 0.45f;
        const double px = visible / getWidth();
        juce::Path shape; std::vector<float> peaks;
        for (int x = 0; x <= getWidth(); x += 2) peaks.push_back(half * peak(*s, toTime((float) x), toTime((float) x + 2)) + 0.5f);
        shape.startNewSubPath(0, mid);
        for (size_t i = 0; i < peaks.size(); ++i) shape.lineTo((float) i * 2, mid - peaks[i]);
        for (size_t i = peaks.size(); i-- > 0;) shape.lineTo((float) i * 2, mid + peaks[i]);
        shape.closeSubPath();
        g.setColour(juce::Colour(0xffb9b0dc)); g.fillPath(shape);

        for (int i = 0; i < m.count; ++i) {
            const auto& r = m.r[(size_t) i];
            if (! r.builds()) continue;
            const int f = r.has(suki::Swell) ? suki::Swell : r.has(suki::Stutter) ? suki::Stutter : suki::Reverse;
            const auto colour = suki::fxColour(f);
            // what will be added, computed with the same code as the audio
            g.setColour(colour.brighter(0.4f).withAlpha(0.85f));
            for (float x = juce::jmax(0.0f, toX(r.start)); x < juce::jmin((float) getWidth(), toX(r.end)); x += 3) {
                float a = 0;
                for (int k = 0; k < 6; ++k) {
                    const double t = toTime(x) + px * 3 * k / 6 - r.start;
                    if (t >= 0 && t < r.end - r.start) a = juce::jmax(a, std::abs(suki::buildUp(*s, r, 0, t, proc.bpm.load())));
                }
                const float h = half * juce::jmin(1.0f, a);
                g.fillRoundedRectangle(x, mid - h, 2.0f, 2 * h + 1, 1.0f);
            }
            // where the sound is taken from, with an arrow back into the build-up
            const double source = f == suki::Swell ? 0.5 : f == suki::Stutter ? suki::slice(r, proc.bpm.load()) : r.end - r.start;
            const auto box = juce::Rectangle<float>(toX(r.end), mid - half, toX(r.end + source) - toX(r.end), 2 * half);
            g.setColour(colour.withAlpha(0.16f)); g.fillRect(box);
            g.setColour(colour); g.drawRect(box, 1.0f);
            g.drawText("SURSA", (int) box.getX() + 3, (int) box.getBottom() - 16, 60, 14, juce::Justification::left);
            g.drawArrow({ box.getCentreX(), mid - half + 8, (toX(r.start) + toX(r.end)) * 0.5f, mid - half + 8 }, 2.0f, 9.0f, 9.0f);
        }
        g.setColour(juce::Colours::white.withAlpha(0.6f));
        g.drawText("Click pe inceputul cuvantului = build-up inaintea lui. Trage = alegi lungimea.",
                   getLocalBounds().withTop(20).withHeight(16).reduced(8, 0), juce::Justification::right);
        const float top = (float) getHeight() - 30;
        g.setColour(juce::Colour(0xff6d6882));
        for (int x = 0; x < getWidth(); x += 2) {
            const float v = 13 * peak(*s, len * x / getWidth(), len * (x + 2) / getWidth());
            g.drawVerticalLine(x, top + 14 - v, top + 15 + v);
        }
        g.setColour(juce::Colour(0xff3ee6ff));
        g.drawRoundedRectangle((float) (start / len) * getWidth(), top, (float) getWidth() / (float) zoom, 29, 4, 1.5f);
        g.fillRect(toX(proc.position), 0.0f, 2.0f, bottom);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        grabKeyboardFocus();
        mode = None;
        const auto s = proc.getSample(); if (s == nullptr) return;
        if (e.y > getHeight() - 32) { mode = Scroll; mouseDrag(e); return; }
        if (e.y < 18) { proc.position = juce::jlimit(0.0, s->length(), toTime(e.position.x)); return; }
        before = proc.getRegions(); changed = false;
        if (erase) { mode = Erase; mouseDrag(e); return; }
        const double t = toTime(e.position.x);
        selected = before.find(t);
        if (selected >= 0) {
            const auto& r = before.r[(size_t) selected];
            anchor = t - r.start;
            mode = e.position.x - toX(r.start) < 8 ? Left : toX(r.end) - e.position.x < 8 ? Right : Move;
        } else { anchor = quantise(t); mode = Draw; }
        if (onSelect) onSelect();
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        const auto s = proc.getSample(); if (s == nullptr || mode == None) return;
        const double len = s->length();
        if (mode == Scroll) { start = len * e.position.x / getWidth() - len / zoom * 0.5; repaint(); return; }
        auto m = proc.getRegions();
        const double t = juce::jlimit(0.0, len, toTime(e.position.x));
        if (mode == Erase) {
            const int hit = m.find(t);
            if (hit >= 0) { m.remove(hit); selected = -1; commit(m); if (onSelect) onSelect(); }
        } else if (mode == Draw) {
            if (e.getDistanceFromDragStart() < 4) return;
            suki::Region r; r.fx = 1u << brush;
            r.start = juce::jmin(anchor, quantise(t)); r.end = juce::jmax(anchor, quantise(t));
            selected = m.add(r, len);
            if (selected >= 0) { commit(m); mode = t < anchor ? Left : Right; if (onSelect) onSelect(); }
        } else if (selected >= 0 && selected < m.count && e.getDistanceFromDragStart() >= 4) {
            auto& r = m.r[(size_t) selected];
            double lo, hi; m.bounds((r.start + r.end) * 0.5, selected, len, lo, hi);
            if (mode == Left)  r.start = juce::jlimit(lo, r.end - 0.02, quantise(t));
            if (mode == Right) r.end = juce::jlimit(r.start + 0.02, hi, quantise(t));
            if (mode == Move) {
                const double size = r.end - r.start;
                r.start = juce::jlimit(lo, juce::jmax(lo, hi - size), quantise(t - anchor)); r.end = r.start + size;
            }
            commit(m);
        }
        repaint();
    }
    // A single click with a build-up effect places one beat of build-up that ends at the click.
    void mouseUp(const juce::MouseEvent& e) override {
        const auto s = proc.getSample();
        const bool buildBrush = brush == suki::Stutter || brush == suki::Reverse || brush == suki::Swell;
        if (s == nullptr || mode != Draw || selected >= 0 || ! buildBrush || e.getDistanceFromDragStart() >= 4) return;
        auto m = proc.getRegions();
        suki::Region r; r.fx = 1u << brush;
        r.end = juce::jlimit(0.0, s->length(), toTime(e.position.x));
        double lo, hi; m.bounds(r.end - 0.001, -1, s->length(), lo, hi);
        r.start = juce::jmax(lo, r.end - 60.0 / proc.bpm.load());
        selected = m.add(r, s->length());
        if (selected >= 0) { commit(m); if (onSelect) onSelect(); repaint(); }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        const auto s = proc.getSample(); if (s == nullptr) return;
        if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY))
            start -= (w.deltaX + w.deltaY) * s->length() / zoom * 0.3;
        else {
            const double t = toTime(e.position.x);
            zoom = juce::jlimit(1.0, 64.0, zoom * std::pow(2.0, (double) w.deltaY));
            start = t - e.position.x / getWidth() * s->length() / zoom;
        }
        repaint();
    }

private:
    enum Mode { None, Draw, Move, Left, Right, Erase, Scroll };
    int waveBottom() const { return getHeight() - 82; }
    static float peak(const suki::Sample& s, double t0, double t1) {
        const auto n = (double) s.ch[0].size();
        const auto a = (size_t) juce::jlimit(0.0, n - 1, t0 * s.rate), b = (size_t) juce::jlimit(0.0, n, t1 * s.rate);
        float p = 0;
        for (size_t i = a; i < b; ++i) p = juce::jmax(p, std::abs(s.ch[0][i]), std::abs(s.ch[1][i]));
        return juce::jmin(1.0f, p);
    }
    void commit(const suki::RegionManager& m) {
        if (! changed && onUndoPoint) onUndoPoint(before);
        changed = true; proc.setRegions(m);
    }
    double toTime(float x) const { const auto s = proc.getSample(); return s ? start + x / getWidth() * s->length() / zoom : 0; }
    float toX(double t) const { const auto s = proc.getSample(); return s ? (float) ((t - start) / (s->length() / zoom) * getWidth()) : 0; }
    double quantise(double t) const { const double grid = 15.0 / proc.bpm.load(); return snap ? std::round(t / grid) * grid : t; }
    SukiProcessor& proc;
    suki::RegionManager before;
    double zoom = 1, start = 0, anchor = 0;
    Mode mode = None;
    bool changed = false;
};
