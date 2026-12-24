#include "../src/Midi.h"
#include "../src/Tools.h"
#include "../src/Piano.h"
#include <iostream>
#include <stdexcept>
#define CHECK(x)                                                                                        \
    if (!(x))                                                                                           \
    throw std::runtime_error(#x)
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
int main() {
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
