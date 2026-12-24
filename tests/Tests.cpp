#include "../src/Midi.h"
#include "../src/EditorSize.h"
#include "../src/Tools.h"
#include "../src/Piano.h"
#include <iostream>
#include <stdexcept>
#define CHECK(x)                                                                                        \
    do {                                                                                                \
        if (!(x))                                                                                       \
            throw std::runtime_error(#x);                                                               \
    } while (false)
using namespace pb;
void checkMidi(const Pattern &p) {
    auto file = midi(p, 120, 3);
    CHECK(file.at(13) == 192);
    CHECK(file.at(26) == 7 && file.at(27) == 161 && file.at(28) == 32);
    CHECK(file.at(33) == p.s[Num]);
    CHECK((1 << file.at(34)) == p.s[Den]);
    size_t i = 37;
    int tick = 0;
    auto delta = [&] {
        int d = 0;
        while (file.at(i) & 128)
            d = d * 128 + (file.at(i++) & 127);
        tick += d * 128 + file.at(i++);
    };
    int on[128] = {};
    for (auto e : events(p)) {
        delta();
        CHECK(e.tick == tick);
        CHECK(file.at(i++) == (e.velocity ? 146 : 130));
        CHECK(file.at(i++) == e.pitch);
        CHECK(file.at(i++) == e.velocity);
        CHECK(on[e.pitch] == (e.velocity ? 0 : 1));
        on[e.pitch] = e.velocity ? 1 : 0;
    }
    delta();
    CHECK(tick == p.s.length());
    CHECK(file.at(i) == 255 && file.at(i + 1) == 47 && file.at(i + 2) == 0 && file.size() == i + 3);
}
void checkRegisterAndGrid() {
    int cases = 0;
    for (int id = 0; id < 54; ++id)
        for (int root = 0; root < 12; ++root) {
            Pattern reference;
            reference.s = factory(id);
            reference.s[Key] = root;
            reference.s[Ending] = 1;
            generate(reference);
            CHECK(!reference.notes.empty());
            for (int octave : {0, 8}) {
                auto p = reference;
                p.s[Octave] = octave;
                generate(p);
                CHECK(p.notes.size() == reference.notes.size());
                int delta = p.notes.front().pitch - reference.notes.front().pitch;
                CHECK(delta % 12 == 0);
                for (size_t j = 0; j < p.notes.size(); ++j) {
                    auto expected = reference.notes[j];
                    expected.pitch += delta;
                    CHECK(p.notes[j] == expected);
                }
                CHECK(p.notes.back().pitch % 12 == root);
                for (int grid : {120, 240, 320, 480, 960}) {
                    auto edit = p;
                    transform(edit, Quantize, grid);
                    for (auto n : edit.notes) {
                        CHECK(n.start % grid == 0);
                        CHECK(n.len > 0 && n.end() <= edit.s.length());
                    }
                }
                ++cases;
            }
        }
    std::cout << cases << " register and grid cases passed\n";
}
void checkEditBoundaries() {
    Pattern p;
    p.s[Protected] = 1 << 7;
    auto shortened = p;
    shortened.s[Bars] = 0;
    CHECK(!compatible(p, shortened));
    auto changed = p;
    changed.s[Num] = 1;
    changed.s[Den] = 64;
    CHECK(!changed.s.frozen({p.s.length() - 1, 60, 1, 80}));
    CHECK(!compatible(p, changed));
    p.s[Protected] = 0;
    p.notes = {{p.s.bar() + 5, 60, 241, 90}};
    auto original = p.notes;
    transform(p, RepeatPhrase, 240);
    CHECK(p.notes == original);
    transform(p, Complex, 240);
    CHECK(p.notes.size() == 2);
    CHECK(p.notes[0].end() == p.notes[1].start);
    CHECK(p.notes[1].end() == original.front().end());
    p.s[Locks] = Motif;
    p.s[Protected] = 1 << 1;
    p.notes.insert(p.notes.begin(), {0, 60, 240, 80});
    auto before = p;
    transform(p, RepeatPhrase, 240);
    CHECK(compatible(before, p));
    CHECK(p.notes.size() == before.notes.size() + p.s.bars() - 2);
    CHECK(p.notes.back().start == p.s.length() - p.s.bar());
}
void checkVoicePool() {
    Piano piano;
    piano.prepare(48000);
    for (int pitch = 0; pitch < 128; ++pitch)
        piano.note(pitch, 100);
    CHECK(piano.activeVoices == 48);
    for (int pitch = 0; pitch < 128; ++pitch)
        piano.note(pitch, 0);
    for (int i = 0; i < 16000; ++i)
        CHECK(std::abs(piano.sample()) <= 1.f);
    CHECK(piano.activeVoices == 0 && piano.silent);
    piano.note(60, 80);
    CHECK(piano.activeVoices == 1 && !piano.silent);
    piano.clear();
    CHECK(piano.activeVoices == 0 && piano.silent);
}

void checkHarmony() {
    // Independent major/minor pitch-class expectations for all roots and modes.
    constexpr int major[] = {0, 2, 4, 5, 7, 9, 11};
    constexpr int minor[] = {0, 2, 3, 5, 7, 8, 10};
    int cases = 0, anchors = 0;
    for (int root = 0; root < 12; ++root)
        for (int kind : {0, 1})
            for (int style = 0; style < 11; ++style)
                for (int mode : {0, 1})
                    for (int harmony : {1, 2}) {
                        Pattern p;
                        auto &s = p.s;
                        s[Scale] = kind;
                        s[Key] = root;
                        s[Style] = style;
                        s[Song] = mode;
                        s[Bars] = 2;
                        s[Harmony] = harmony;
                        s[Genre] = (root + style) % 18;
                        s[Seed] = 987 + root + style;
                        s[Swing] = s[Humanize] = 0;
                        p.chordCycle = 16;
                        for (int i = 0; i < 16; ++i)
                            p.chords[i] = (i * 3) % 7;
                        generate(p);
                        CHECK(!p.notes.empty());
                        ScaleMap map(s);
                        const int *steps = kind ? minor : major;
                        int last = -1, end = 0;
                        for (auto n : p.notes) {
                            CHECK(n.start >= end);
                            end = n.end();
                            int bar = n.start / s.bar();
                            int pc = (n.pitch - root + 12) % 12;
                            CHECK(std::find(steps, steps + 7, pc) != steps + 7);
                            int degree = chordAt(p, map, bar).degree;
                            if (harmony == 2)
                                CHECK(degree == p.chords[bar]);
                            if (last != bar || n.start % ppq == 0 || style == 4 || n == p.notes.back()) {
                                CHECK(pc == steps[degree] || pc == steps[(degree + 2) % 7] ||
                                      pc == steps[(degree + 4) % 7]);
                                ++anchors;
                            }
                            last = bar;
                        }
                        if (harmony == 1 && mode)
                            CHECK(chordAt(p, map, 15).degree == 0);
                        if (harmony == 1 && !mode)
                            CHECK(chordAt(p, map, 0).degree == chordAt(p, map, 4).degree);
                        ++cases;
                    }
    for (int scale = 0; scale < 13; ++scale) {
        Pattern p;
        p.s[Scale] = scale;
        p.s[Custom] = 0x211;
        p.s[Weight] = 100;
        generate(p);
        ScaleMap map(p.s);
        for (auto n : p.notes) {
            CHECK(chordAt(p, map, n.start / p.s.bar()).contains(n.pitch));
            CHECK(map.nearest(n.pitch) == n.pitch);
        }
    }
    Pattern p;
    generate(p);
    auto before = p;
    p.s[Key] = 11;
    retune(p, before.s);
    for (size_t i = 0; i < p.notes.size(); ++i) {
        auto expected = before.notes[i];
        --expected.pitch;
        CHECK(p.notes[i] == expected);
    }
    p.s[Weight] = 100;
    fitChords(p, 1);
    for (size_t i = 0; i < p.notes.size(); ++i) {
        auto n = p.notes[i];
        CHECK(n.start == before.notes[i].start && n.len == before.notes[i].len &&
              n.vel == before.notes[i].vel);
        if (n.start / p.s.bar() == 1)
            CHECK(chordAt(p, ScaleMap(p.s), 1).contains(n.pitch));
        else
            CHECK(n.pitch == before.notes[i].pitch - 1);
    }
    std::cout << cases << " harmony cases, " << anchors << " chord checks passed\n";
}

int main() {
    checkHarmony();
    CHECK(editorSize::initialPercent(1920, 1040, 0) == 70);
    CHECK(editorSize::initialPercent(1366, 728, 0) == 70);
    CHECK(editorSize::initialPercent(1024, 640, 0) == 62);
    CHECK(editorSize::initialPercent(800, 560, 100) == 52);
    CHECK(editorSize::initialPercent(1920, 1040, 55) == 55);
    CHECK(editorSize::initialPercent(1920, 1040, 999) == 70);
    CHECK(editorSize::initialPercent(640, 480, 0) == 50);
    checkRegisterAndGrid();
    checkEditBoundaries();
    checkVoicePool();
    // Vary just one profile at a time. Preset seeds must not mask identical output.
    for (auto field : {Genre, Mood, Style}) {
        std::vector<Notes> outputs;
        int count = field == Genre ? 18 : field == Mood ? 12 : 11;
        for (int i = 0; i < count; ++i) {
            Pattern sample;
            sample.s[field] = i;
            sample.s[Bars] = 2;
            generate(sample);
            CHECK(!sample.notes.empty());
            CHECK(std::find(outputs.begin(), outputs.end(), sample.notes) == outputs.end());
            outputs.push_back(sample.notes);
        }
    }
    for (int j = 0; j < 54; j++)
        for (int bars = 0; bars < 3; bars++)
            for (int mode : {0, 1})
                for (int scale = 0; scale < 13; scale++) {
                    Pattern p;
                    p.s = factory(j);
                    auto &s = p.s;
                    s[Bars] = bars;
                    s[Song] = mode;
                    s[Scale] = scale;
                    s[Key] = j % 12;
                    s[Style] = j % 11;
                    s[Custom] = 32;
                    if (j % 2) {
                        s[Num] = 7;
                        s[Den] = 8;
                    }
                    CHECK(s.length() == (4 << bars) * (j % 2 ? 3360 : 3840));
                    generate(p);
                    auto old = p.notes;
                    generate(p);
                    CHECK(old == p.notes);
                    CHECK(!old.empty());
                    ScaleMap map(s);
                    for (auto n : p.notes) {
                        CHECK(map.nearest(n.pitch) == n.pitch);
                        CHECK(n.start >= 0 && n.len > 0 && n.end() <= s.length());
                        CHECK(n.vel > 0 && n.vel <= 127);
                    }
                    checkMidi(p);
                }
    Pattern p;
    generate(p);
    for (int a = 0; a <= Similar; a++) {
        auto copy = p;
        transform(copy, Action(a), 240);
        checkMidi(copy);
    }
    for (int l : {Pitch, Timing, Velocity, Register, Motif}) {
        auto copy = p;
        copy.s[Locks] = l;
        copy.s[Protected] = 4;
        auto before = copy;
        copy.s[Seed]++;
        regenerate(copy);
        CHECK(compatible(before, copy));
    }
    p.s[Rest] = 100;
    generate(p);
    CHECK(p.notes.empty());
    checkMidi(p);
    Piano piano;
    piano.prepare(48000);
    piano.note(60, 100);
    piano.note(67, 90);
    double sum = 0;
    for (int i = 0; i < 4800; i++)
        sum += std::abs(piano.sample());
    CHECK(sum > 1);
    piano.clear();
    CHECK(piano.sample() == 0);
    std::cout << "4212 generation and MIDI cases passed\n";
}
