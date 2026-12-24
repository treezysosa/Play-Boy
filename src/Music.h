#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>
#include <cstdint>
namespace pb {
constexpr int ppq = 960;
using std::clamp;
using std::max;
using std::min;
struct Note {
    int start, pitch, len, vel;
    int end() const { return start + len; }
    bool operator==(Note b) const {
        return start == b.start && pitch == b.pitch && len == b.len && vel == b.vel;
    }
};
using Notes = std::vector<Note>;
enum Control {
    Genre,
    Mood,
    Key,
    Scale,
    Style,
    Bars,
    Song,
    Swing,
    Complexity,
    Density,
    Octave,
    Humanize,
    Repeat,
    Sync,
    Rest,
    Development,
    Division,
    Ending,
    Harmony,
    Weight,
    Custom,
    Seed,
    Hold,
    Locks,
    Protected,
    Num,
    Den,
    Count
};
enum Lock { Pitch = 1, Timing = 2, Motif = 4, Root = 8, Mode = 16, Register = 32, Velocity = 64 };
struct Settings : std::array<int, Count> {
    Settings() {
        fill(0);
        at(Bars) = 1;
        at(Scale) = 1;
        at(Octave) = 4;
        at(Num) = at(Den) = 4;
        at(Seed) = 42;
        at(Custom) = 2741;
        at(Harmony) = 1;
        for (int i : {Complexity, Density, Repeat, Sync, Development, Weight})
            at(i) = 50;
        at(Rest) = 10;
        at(Humanize) = 12;
    }
    int bars() const { return 4 << at(Bars); }
    int bar() const { return ppq * 4 * at(Num) / at(Den); }
    int length() const { return bars() * bar(); }
    bool frozen(Note n) const {
        // A change of meter may put an old onset outside the 16-bit bar mask.
        if (n.start < 0)
            return false;
        const int index = n.start / bar();
        return (index < 16 && (at(Protected) & (1 << index))) || ((at(Locks) & Motif) && index == 0);
    }
};
struct ScaleMap {
    int key;
    std::vector<int> tones;
    ScaleMap(const Settings &s) : key(s[Key]) {
        static constexpr int masks[] = {2741, 1453, 2477, 2733, 661,  1193,
                                        1257, 1709, 1451, 2773, 1717, 4095};
        int mask = s[Scale] == 12 ? s[Custom] : masks[s[Scale]];
        for (int i = 0; i < 12; i++)
            if (mask & (1 << i))
                tones.push_back(i);
        if (tones.empty())
            tones.push_back(0);
    }
    int pitch(int d) const {
        int size = int(tones.size()), r = (d % size + size) % size;
        return key + tones[r] + 12 * ((d - r) / size);
    }
    int nearest(int p) const {
        p = clamp(p, 0, 127);
        for (int i = 0; i <= 11; i++)
            for (int q : {p - i, p + i})
                if (q >= 0 && q < 128 &&
                    std::find(tones.begin(), tones.end(), (q - key + 12) % 12) != tones.end())
                    return q;
        return key;
    }
};
// Offbeat template (16 steps), activity, gate, repeat bias, contour, chord bias,
// octave, dynamic range, breath, development, maximum leap.
struct Profile {
    int mask, density, gate, repeat, slope, chord, oct, dynamics, rest, dev, leap;
};
constexpr Profile profiles[] = {
    {0x4949, 4, 95, 16, 1, 4, 0, 14, 3, 4, 2},      {0xa525, 22, 62, 7, 2, -4, 0, 23, -4, 18, 4},
    {0x9295, 20, 68, 15, 3, 1, 0, 18, -3, 12, 3},   {0x4109, -15, 170, 23, -2, 8, -1, 10, 15, -6, 2},
    {0x8941, -6, 77, 12, -3, -9, 0, 22, 10, 18, 4}, {0x2529, 9, 111, 10, 2, 7, 0, 16, 1, 9, 3},
    {0xaaa5, 19, 65, 6, 3, 1, 0, 25, -5, 16, 4},    {0x1515, 3, 133, 19, 2, 15, 0, 10, 3, 3, 2},
    {0xaaaa, 19, 48, 12, 1, 8, 0, 24, -6, 8, 3},    {0x5555, 17, 83, 17, 3, 11, 0, 15, -4, 5, 3},
    {0x4545, 3, 128, 8, 1, 20, 0, 16, 6, 7, 2},     {0x5151, 11, 105, 13, 2, 5, -1, 20, -1, 11, 5},
    {0x4925, 5, 140, 3, -2, -4, 0, 18, 2, 20, 4},   {0x9525, 8, 119, 4, 2, 22, 0, 13, 1, 12, 2},
    {0x2149, -3, 162, 6, -1, 24, 0, 21, 5, 10, 3},  {0x4921, -4, 148, 12, 2, 21, -1, 19, 7, 12, 3},
    {0x4941, 1, 86, 21, -1, 6, -1, 22, 5, 3, 2},    {0x1111, 0, 100, 0, 0, 0, 0, 15, 0, 0, 3}};
struct Feel {
    int arc, pace, level, reach, tension;
};
constexpr Feel moods[] = {{-2, -7, -8, 3, 15},  {-1, -10, -13, 2, 6}, {3, 18, 19, 5, 17},
                          {1, -4, -7, 1, -8},   {2, 0, 3, 3, -10},    {3, -15, -19, 4, 4},
                          {4, 20, 13, 4, 3},    {2, 11, 6, 5, 7},     {5, 7, 8, 3, -14},
                          {-3, -6, -11, 4, 24}, {-1, -13, -9, 1, -3}, {2, -9, -10, 2, -15}};
inline Settings factory(int i) {
    Settings s;
    s[Genre] = i / 3;
    s[Mood] = (i / 3 + i % 3 * 4) % 12;
    s[Style] = i % 3 == 0 ? 0 : i % 3 == 1 ? 2 : 4;
    s[Scale] = s[Genre] == 10 ? 4 : s[Genre] == 7 || s[Genre] == 9 ? 0 : 1;
    s[Seed] = 1000 + i;
    s[Swing] = s[Genre] == 16 ? 42 : i % 3 * 10;
    return s;
}
struct Pattern {
    Settings s;
    std::array<int, 4> chords{0, 4, 5, 3};
    Notes notes;
};
inline void tidy(Pattern &p) {
    std::stable_sort(p.notes.begin(), p.notes.end(), [](Note a, Note b) { return a.start < b.start; });
    int next[128];
    std::fill_n(next, 128, p.s.length());
    for (auto i = p.notes.rbegin(); i != p.notes.rend(); ++i) {
        auto &n = *i;
        n.pitch = clamp(n.pitch, 0, 127);
        n.start = clamp(n.start, 0, p.s.length() - 1);
        n.vel = clamp(n.vel, 1, 127);
        n.len = min(max(1, n.len), next[n.pitch] - n.start);
        next[n.pitch] = n.start;
    }
    p.notes.erase(std::remove_if(p.notes.begin(), p.notes.end(), [](Note n) { return !n.len; }),
                  p.notes.end());
}
inline void generate(Pattern &p) {
    auto &s = p.s;
    ScaleMap scale(s);
    auto g = profiles[s[Genre]];
    auto m = moods[s[Mood]];
    std::mt19937 rng(s[Seed]);
    auto draw = [&](int range) { return int(rng() % range); };
    auto chance = [&](int pct) { return draw(100) < pct; };
    int style = s[Style], step = std::array<int, 5>{240, 480, 320, 360, 160}[s[Division]],
        size = int(scale.tones.size());
    int base = (s[Octave] + 1 + g.oct) * size;
    int activity = s[Density] + g.density + m.pace +
                   (style == 6   ? 20
                    : style == 7 ? -23
                    : style == 9 ? -30
                                 : 0);
    int reach = 1 + (g.leap + m.reach) * s[Complexity] / 100 + (style == 10 ? 4 : 0);
    struct Step {
        bool hit;
        int degree;
    };
    std::vector<Step> motif;
    int degree = 0;
    p.notes.clear();
    for (int b = 0; b < s.bars(); b++) {
        int section = b / 4, phase = b % 4;
        int chord = s[Harmony] == 2 ? p.chords[phase] : std::array<int, 4>{0, 5, 3, 4}[phase];
        int answer = section == 1 ? 2 : section == 2 ? -3 : 0;
        int evolve = s[Development] / 2 + g.dev + s[Song] * 20 + section * 4;
        // Turn around a stable tone on a weak step, resolving on the next attack.
        bool resolve = false;
        int resolution = 0;
        for (int t = 0, k = 0; t < s.bar(); t += step, k++) {
            bool accent = (g.mask >> (t / 240 % 16)) & 1;
            bool strong = t % 960 == 0;
            bool repeat = b && chance(s[Repeat] + g.repeat +
                                      (style == 2   ? 17
                                       : style == 3 ? 40
                                                    : 0) -
                                      evolve / 3);
            bool hit =
                repeat ? motif[k].hit
                       : chance(activity + (accent ? 25 : -15) + (strong ? 60 - s[Sync] : s[Sync] - 50) -
                                (style == 8 && strong ? 30 : 0));
            hit = (hit && chance(100 - s[Rest] - g.rest)) || (!t && !b && s[Rest] < 100);
            if (b == 0)
                motif.push_back({hit, degree});
            if (!hit || s[Rest] == 100 || s[Density] == 0)
                continue;
            int target =
                (m.arc + g.slope) * (t < s.bar() / 2 ? 1 : -1) / 2 + answer + (style == 1 ? 3 : 0);
            const int previous = degree;
            int move = draw(reach) + 1;
            degree += degree < target ? move : -move;
            if (chance(25))
                degree += draw(3) - 1;
            if (repeat)
                degree = motif[k].degree + (chance(evolve) ? answer : 0);
            if (s[Harmony] && chance(s[Weight] + g.chord - m.tension + (strong ? 24 : -17))) {
                int best = degree, dist = 100;
                for (int j = -4; j <= 4; j++)
                    for (int offset : {0, 2, 4}) {
                        int d = chord + j * size + offset;
                        if (abs(d - degree) < dist) {
                            best = d;
                            dist = abs(d - degree);
                        }
                    }
                degree = best;
            }
            if (style == 4)
                degree = (s[Harmony] ? chord : 0) + 2 * (k % 3);
            if (style == 8)
                degree = -degree;
            if (resolve) {
                degree = resolution;
                resolve = false;
            } else if (!strong && !repeat && style != 4 && style != 8 &&
                       chance(15 + s[Complexity] / 4)) {
                if (abs(previous - degree) == 2) {
                    resolution = degree;
                    degree = (previous + degree) / 2;
                    resolve = true;
                } else if (previous == degree) {
                    resolution = previous;
                    degree += draw(2) ? 1 : -1;
                    resolve = true;
                }
            }
            degree = clamp(degree, -size, size + 4);
            if (!b)
                motif[k].degree = degree;
            int start =
                b * s.bar() + t + (k % 2 ? s[Swing] * step / 300 : 0) + draw(1 + s[Humanize] / 2);
            int gate = step *
                       (g.gate + (style == 7   ? 190
                                  : style == 5 ? 80
                                  : style == 6 ? -25
                                               : 0)) /
                       100;
            int vel = 76 + m.level + (accent ? 14 : 0) + draw(g.dynamics + s[Humanize] / 4);
            if (start < (b + 1) * s.bar())
                p.notes.push_back({start, scale.pitch(base + degree), gate, vel});
        }
    }
    if (!p.notes.empty()) {
        auto &n = p.notes.back();
        int ending = s[Ending] == 0 ? (s[Song] || g.chord > 12 || m.tension < 0 ? 1 : 2) : s[Ending];
        if (ending != 3)
            n.pitch = ending == 1 ? scale.pitch(base) : p.notes.front().pitch;
        if (s[Song])
            n.len = s.length() - n.start;

        // Preserve intervals by moving the entire phrase the minimum number of
        // octaves into the MIDI range before normalising same-pitch overlaps.
        const auto bounds = std::minmax_element(p.notes.begin(), p.notes.end(),
                                                [](Note a, Note b) { return a.pitch < b.pitch; });
        const int low = bounds.first->pitch, high = bounds.second->pitch;
        const int shift = low < 0      ? 12 * ((11 - low) / 12)
                          : high > 127 ? -12 * ((high - 127 + 11) / 12)
                                       : 0;
        if (shift)
            for (auto &note : p.notes) {
                note.pitch += shift;
                // Very sparse custom scales can span more than the full keyboard.
                while (note.pitch < 0)
                    note.pitch += 12;
                while (note.pitch > 127)
                    note.pitch -= 12;
            }
    }
    tidy(p);
}
} // namespace pb
