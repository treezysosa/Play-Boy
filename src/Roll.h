#pragma once
#include "Processor.h"
#include "Tools.h"
namespace pb {
inline Colour ink(int rgb) {
    return Colour(0xff000000u | unsigned(rgb));
}
inline void label(Graphics &g, String text, Rectangle<int> r, float size = 13, int color = 0xf1f2f6) {
    g.setColour(ink(color));
    g.setFont(Font(FontOptions(size, Font::bold)));
    g.drawFittedText(text, r, Justification::centred, 1);
}
class Roll : public Component {
  public:
    Processor &proc;
    std::function<void(Pattern)> commit;
    std::set<int> selection;
    Pattern view, original;
    int grid = 240, top = 78, rows = 25, zoom = 1, offset = 0, held = -1, hit = -1;
    bool snap = true, audition = true, resizing = false, velocity = false, editing = false;
    Colour accent = ink(0x7654d1);
    Roll(Processor &pr) : proc(pr) {}
    void fit() {
        zoom = 1;
        offset = 0;
        int low = 127, high = 0;
        for (auto n : view.notes) {
            low = min(low, n.pitch);
            high = max(high, n.pitch);
        }
        rows = clamp(high - low + 6, 20, 128);
        top = clamp((high + low + rows) / 2, rows - 1, 127);
    }
    float width() const { return float(getWidth() - 46) * zoom / view.s.length(); }
    float height() const { return (getHeight() - 64.f) / rows; }
    int x(int t) const { return 46 + int((t - offset) * width()); }
    int y(int p) const { return 20 + int((top - p) * height()); }
    int timeAt(int px) const { return clamp(int((px - 46) / width()) + offset, 0, view.s.length() - 1); }
    int pitchAt(int py) const { return clamp(top - int((py - 20) / height()), 0, 127); }
    void paint(Graphics &g) override {
        g.fillAll(ink(0x10131f));
        int bottom = getHeight() - 44;
        for (int i = 0; i < rows; i++) {
            int p = top - i;
            bool dark = MidiMessage::isMidiNoteBlack(p);
            int h = y(p - 1) - y(p);
            g.setColour(ink(dark ? 0x1b162c : 0x27203e));
            g.fillRect(46, y(p), getWidth() - 46, h);
            g.setColour(ink(dark ? 0x383644 : 0xb8bbc5));
            g.fillRect(0, y(p), 45, h - 1);
            if (p % 12 == 0)
                label(g, MidiMessage::getMidiNoteName(p, true, true, 3), {0, y(p), 44, h}, 11, 0x10131f);
        }
        int bar = view.s.bar(), beat = 3840 / view.s[Den];
        for (int t = 0; t < view.s.length(); t += max(1, beat / 4)) {
            int px = x(t);
            if (px < 46 || px >= getWidth())
                continue;
            g.setColour(ink(t % bar == 0 ? 0x887ea8 : t % beat == 0 ? 0x514567 : 0x352f49));
            g.drawVerticalLine(px, 20, float(getHeight()));
            if (t % bar == 0)
                label(g, String(1 + t / bar), {px, 0, 24, 19}, 13,
                      (view.s[Protected] >> (t / bar)) & 1 ? 0xe8b541 : 0xf1f2f6);
        }
        g.reduceClipRegion(46, 20, getWidth() - 46, getHeight() - 20);
        int i = 0;
        for (auto n : view.notes) {
            auto c = selection.count(i++) ? ink(0x54e8b5) : accent.brighter(.4f);
            int w = max(3, x(n.end()) - x(n.start) - 1);
            g.setColour(c);
            if (n.pitch <= top && n.pitch > top - rows)
                g.fillRoundedRectangle(float(x(n.start)), float(y(n.pitch)), float(w),
                                       max(2.f, height() - 1), 2.f);
            int h = 1 + n.vel * 40 / 127;
            g.fillRect(x(n.start), getHeight() - h, 4, h);
        }
        int tick = proc.cursor;
        if (tick >= 0) {
            g.setColour(ink(0x36a9ff));
            g.fillRect(x(tick), 20, 2, getHeight() - 20);
        }
    }
    void off() {
        if (held >= 0)
            proc.keys.noteOff(1, held, 0);
        held = -1;
    }
    void play(int pitch) {
        off();
        proc.keys.noteOn(1, held = pitch, .8f);
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) override {
        if (e.mods.isShiftDown() || w.deltaX != 0)
            offset = clamp(offset - int((w.deltaY + w.deltaX) * view.s.bar() * 2), 0,
                           view.s.length() - view.s.length() / zoom);
        else
            top = clamp(top - int(w.deltaY * 10), rows - 1, 127);
        repaint();
    }
    void mouseDown(const MouseEvent &e) override {
        editing = false;
        hit = -1;
        int t = timeAt(e.x), pitch = pitchAt(e.y);
        if (e.x < 46) {
            play(pitch);
            return;
        }
        if (e.y < 20) {
            auto p = view;
            p.s[Protected] ^= 1 << (t / p.s.bar());
            commit(p);
            return;
        }
        velocity = e.y >= getHeight() - 44;
        int i = 0;
        for (auto n : view.notes) {
            if (velocity ? abs(x(n.start) - e.x) < 6 : n.pitch == pitch && t >= n.start && t < n.end()) {
                hit = i;
                // Leave a draggable body even for short notes at 16-bar zoom.
                const int handle = clamp((x(n.end()) - x(n.start)) / 3, 1, 6);
                resizing = !velocity && (e.mods.isAltDown() || x(n.end()) - e.x <= handle);
                break;
            }
            ++i;
        }
        if (hit < 0) {
            selection.clear();
            if (!velocity) {
                auto p = view;
                int start = t / grid * grid;
                if (snap)
                    pitch = ScaleMap(p.s).nearest(pitch);
                p.notes.push_back({start, pitch, grid == 1 ? ppq / 4 : grid, 96});
                commit(p);
                if (audition)
                    play(pitch);
            }
            return;
        }
        if (e.mods.isShiftDown() && selection.erase(hit)) {
            repaint();
            return;
        }
        if (!e.mods.isShiftDown() && !selection.count(hit))
            selection.clear();
        selection.insert(hit);
        if (e.mods.isRightButtonDown()) {
            auto p = view;
            transform(p, Delete, grid, selection);
            commit(p);
            return;
        }
        original = view;
        editing = true;
        if (audition)
            play(view.notes[hit].pitch);
        if (velocity)
            mouseDrag(e);
        repaint();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (!editing)
            return;
        int dt = int(std::round(e.getDistanceFromDragStartX() / width() / grid)) * grid;
        int dp = int(std::round(-e.getDistanceFromDragStartY() / height()));
        for (auto i : selection) {
            auto n = original.notes[i];
            if (velocity)
                n.vel = clamp((getHeight() - e.y) * 127 / 40, 1, 127);
            else if (resizing)
                n.len = clamp(n.len + dt, 1, view.s.length() - n.start);
            else {
                n.start = clamp(n.start + dt, 0, view.s.length() - n.len);
                n.pitch = clamp(n.pitch + dp, 0, 127);
                if (snap)
                    n.pitch = ScaleMap(view.s).nearest(n.pitch);
            }
            view.notes[i] = n;
        }
        repaint();
    }
    void mouseUp(const MouseEvent &) override {
        off();
        if (editing) {
            editing = false;
            if (view.notes != original.notes)
                commit(view);
        }
    }
};
class Keyboard : public MidiKeyboardComponent {
    Processor &proc;

  public:
    Keyboard(Processor &p) : MidiKeyboardComponent(p.keys, horizontalKeyboard), proc(p) {
        setAvailableRange(24, 108);
        setLowestVisibleKey(36);
        setKeyWidth(18);
    }
    void drawWhiteNote(int n, Graphics &g, Rectangle<float> r, bool down, bool over, Colour line,
                       Colour text) override {
        MidiKeyboardComponent::drawWhiteNote(n, g, r, down || proc.lights[n], over, line, text);
    }
    void drawBlackNote(int n, Graphics &g, Rectangle<float> r, bool down, bool over,
                       Colour fill) override {
        MidiKeyboardComponent::drawBlackNote(n, g, r, down || proc.lights[n], over, fill);
    }
};
} // namespace pb
