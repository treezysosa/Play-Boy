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
inline String pitchLabel(int pitch) {
    static const StringArray names{"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    return names[(pitch % 12 + 12) % 12];
}
inline String chordLabel(Chord chord, bool detail = false) {
    String name = pitchLabel(chord.root) + chord.quality();
    if (!detail)
        return name;
    String notes = pitchLabel(chord.root);
    for (int interval : {chord.third, chord.fifth})
        if (interval > 0)
            notes += "  " + pitchLabel(chord.root + interval);
    return name + "     [ " + notes + " ]";
}
class Roll : public Component {
  public:
    Processor &proc;
    std::function<void(Pattern)> commit;
    std::function<void(int)> editChord;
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
        label(g, "BAR", {0, 0, 45, 19}, 11, 0xb8bbc5);
        label(g, "VEL", {0, bottom, 45, 44}, 11, 0xb8bbc5);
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
        const int first = offset / bar;
        const int last = min(view.s.bars() - 1, timeAt(getWidth() - 1) / bar);
        if (grid > 1 && width() * grid >= 3) {
            g.setColour(ink(0x403858));
            for (int t = (offset + grid - 1) / grid * grid; t <= timeAt(getWidth() - 1); t += grid)
                g.drawVerticalLine(x(t), 20, float(bottom));
        }
        const ScaleMap map(view.s);
        for (int n = first; n <= last; ++n) {
            int left = max(46, x(n * bar)), right = min(getWidth(), x((n + 1) * bar));
            bool locked = (view.s[Protected] >> n) & 1;
            g.setColour(locked ? ink(0x654816) : ink(n % 2 ? 0x302d49 : 0x242338));
            g.fillRect(left, 0, right - left, 19);
            if (locked) {
                g.setColour(ink(0xe8b541).withAlpha(.11f));
                g.fillRect(left, 20, right - left, bottom - 20);
            }
            if (right - left >= 18)
                label(g, String(n + 1), {left, 0, 25, 19}, 13, locked ? 0xffde85 : 0xf1f2f6);
            if (view.s[Harmony] && right - left >= 40) {
                const auto chord = chordAt(view, map, n);
                label(g, chordLabel(chord), {left + 21, 0, right - left - 22, 19}, 14, 0x54e8b5);
            }
            for (int t = n * bar; t < (n + 1) * bar; t += beat) {
                int px = x(t);
                if (px < 46 || px >= getWidth())
                    continue;
                g.setColour(ink(t % bar == 0 ? 0x887ea8 : 0x554969));
                g.drawVerticalLine(px, 20, float(getHeight()));
            }
        }
        g.setColour(ink(0x676080));
        g.drawHorizontalLine(bottom, 0, float(getWidth()));
        g.reduceClipRegion(46, 20, getWidth() - 46, getHeight() - 20);
        int i = 0;
        for (auto n : view.notes) {
            auto c = selection.count(i++) ? ink(0x54e8b5) : accent.brighter(.4f);
            int w = max(3, x(n.end()) - x(n.start) - 1);
            g.setColour(c);
            if (n.pitch <= top && n.pitch > top - rows) {
                Rectangle<float> note(float(x(n.start)), float(y(n.pitch)), float(w),
                                      max(2.f, height() - 1));
                g.fillRoundedRectangle(note, 1.5f);
                if (w > 27 && height() >= 11)
                    label(g, MidiMessage::getMidiNoteName(n.pitch, true, true, 3), note.toNearestInt(),
                          10, 0x10131f);
                g.setColour(c.brighter(.45f));
                g.drawHorizontalLine(y(n.pitch), note.getX() + 1, note.getRight() - 1);
            }
            g.setColour(c);
            int h = 1 + n.vel * 40 / 127;
            g.fillRect(x(n.start), getHeight() - h, 3, h);
            g.fillEllipse(float(x(n.start) - 1), float(getHeight() - h - 1), 5, 4);
        }
        int tick = proc.cursor;
        if (tick >= 0) {
            g.setColour(ink(0x36a9ff));
            g.fillRect(x(tick), 20, 2, getHeight() - 20);
        }
    }
    std::vector<int> auditionChord;
    void off() {
        for (int pitch : auditionChord)
            proc.keys.noteOff(1, pitch, 0);
        auditionChord.clear();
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
            if (e.y >= 20 && e.y < getHeight() - 44)
                play(pitch);
            return;
        }
        if (e.y < 20) {
            int barIndex = t / view.s.bar();
            if (editChord && view.s[Harmony] && e.x >= max(46, x(barIndex * view.s.bar())) + 21) {
                if (e.mods.isRightButtonDown()) {
                    off();
                    auto chord = chordAt(view, ScaleMap(view.s), barIndex);
                    for (int interval : {0, chord.third, chord.fifth})
                        if (interval >= 0) {
                            int key = 48 + chord.root + interval;
                            auditionChord.push_back(key);
                            proc.keys.noteOn(1, key, .62f);
                        }
                } else
                    editChord(barIndex);
                return;
            }
            auto p = view;
            p.s[Protected] ^= 1 << (t / p.s.bar());
            commit(p);
            return;
        }
        velocity = e.y >= getHeight() - 44;
        int i = 0;
        int nearest = 6;
        for (auto n : view.notes) {
            int distance = abs(x(n.start) + 1 - e.x);
            if (velocity
                    ? distance < nearest
                    : n.pitch == pitch && e.x >= x(n.start) && e.x < max(x(n.start) + 3, x(n.end()))) {
                nearest = distance;
                hit = i;
                // Leave a draggable body even for short notes at 16-bar zoom.
                const int handle = clamp((x(n.end()) - x(n.start)) / 3, 1, 6);
                resizing = !velocity && (e.mods.isAltDown() || x(n.end()) - e.x <= handle);
                if (!velocity)
                    break;
            }
            ++i;
        }
        if (hit < 0) {
            selection.clear();
            repaint();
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
