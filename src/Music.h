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
    std::array<int, 16> chords{0, 4, 5, 3};
    int chordCycle = 4;
    Notes notes;
};
// Chord membership is defined in pitch classes. Degree numbers are relative to
// the selected scale, so changing key never requires a table of absolute notes.
struct Chord {
    int degree, root, third, fifth;
    bool contains(int pitch) const {
        const int distance = ((pitch - root) % 12 + 12) % 12;
        return distance == 0 || distance == third || distance == fifth;
    }
    const char *quality() const {
        if (third == 4 && fifth == 7)
            return "";
        if (third == 3 && fifth == 7)
            return "m";
        if (third == 3 && fifth == 6)
            return "dim";
        if (third == 4 && fifth == 8)
            return "aug";
        if (third == 2 && fifth == 7)
            return "sus2";
        if (third == 5 && fifth == 7)
            return "sus4";
        if (third < 0 && fifth == 7)
            return "5";
        return "(set)";
    }
};
inline Chord chordOn(const ScaleMap &scale, int degree) {
    const int size = int(scale.tones.size());
    degree %= size;
    const int root = scale.pitch(degree);
    auto interval = [&](int d) { return (scale.pitch(degree + d) - root) % 12; };
    if (size == 7)
        return {degree, root % 12, interval(2), interval(4)};
    // Sparse scales may lack a third or a fifth. Never borrow a missing pitch.
    auto available = [&](std::initializer_list<int> preferences) {
        for (int x : preferences)
            for (int i = 1; i < size; ++i)
                if (interval(i) == x)
                    return x;
        return -1;
    };
    return {degree, root % 12, available({4, 3, 2, 5}), available({7, 6, 8})};
}
inline Chord chordAt(const Pattern &p, const ScaleMap &scale, int bar) {
    const auto &s = p.s;
    if (s[Harmony] == 2)
        return chordOn(scale, p.chords[bar % p.chordCycle]);
    // Select a harmonic function for each phrase position. Prefer stable
    // triads, but fall back to available scale tones for unusual scales.
    const int phase = bar % 4;
    const bool finalSong = s[Song] && bar == s.bars() - 1;
    if (!phase || finalSong)
        return chordOn(scale, 0);
    const bool dominant = phase == 3 || (s[Song] && bar == s.bars() - 2);
    const bool preparation = phase == 2 || (s[Song] && bar == s.bars() - 3);
    const int size = int(scale.tones.size());
    int best = 0, score = -10000;
    // Keep harmonic choices independent of the note density and swing controls.
    std::mt19937 choice(unsigned(s[Seed]) ^ (unsigned(s[Genre]) + 1) * 2654435761u ^
                        unsigned(phase + 4 * (s[Song] ? bar / 4 : 0)));
    for (int d = 1; d < size; ++d) {
        auto chord = chordOn(scale, d);
        int offset = scale.tones[d] - scale.tones.front();
        int rank = int(choice() % 24);
        if (chord.fifth == 7)
            rank += 12;
        if (chord.third == 3 || chord.third == 4)
            rank += 9;
        if (dominant)
            rank += offset == 7 ? 52 : offset >= 10 ? 23 : 0;
        else if (preparation)
            rank += offset == 5 ? 35 : offset == 2 ? 30 : 0;
        else
            rank += offset == 8 || offset == 9 ? 30 : offset == 3 || offset == 4 ? 27 : 0;
        if (rank > score) {
            best = d;
            score = rank;
        }
    }
    return chordOn(scale, best);
}
// Project a contour onto the current harmony, favouring nearby inversions.
// The cost uses semitones, not just scale steps (important for pentatonics).
inline int voiceLead(const ScaleMap &scale, const Chord &chord, int wanted, int previous,
                     bool requireChord, bool first, bool expressive) {
    const int count = int(scale.tones.size());
    const int from = scale.pitch(previous), target = scale.pitch(wanted);
    int best = wanted, cost = 100000;
    for (int d = -count; d <= count + 4; d++) {
        const int pitch = scale.pitch(d);
        if (requireChord && !chord.contains(pitch))
            continue;
        int leap = abs(pitch - from);
        int value = 3 * abs(pitch - target);
        if (!first) {
            value += leap + max(0, leap - (expressive ? 7 : 5)) * 6;
            if (d == previous && wanted != previous)
                value += 5;
        }
        if (value < cost) {
            cost = value;
            best = d;
        }
    }
    return best;
}
inline void retune(Pattern &p, const Settings &before) {
    int shift = p.s[Key] - before[Key];
    if (shift > 6)
        shift -= 12;
    if (shift < -6)
        shift += 12;
    const ScaleMap map(p.s);
    for (auto &n : p.notes) {
        int pitch = n.pitch + shift;
        if (pitch < 0)
            pitch += 12;
        if (pitch > 127)
            pitch -= 12;
        n.pitch = map.nearest(pitch);
    }
}

// Correct an existing line without regenerating its timing or expression.
inline void fitChords(Pattern &p, int onlyBar = -1) {
    if (!p.s[Harmony])
        return;
    const ScaleMap map(p.s);
    int lastBar = -1, previous = -1;
    Chord chord{};
    const int beat = 3840 / p.s[Den];
    for (auto &n : p.notes) {
        int bar = n.start / p.s.bar();
        bool first = bar != lastBar;
        if (first)
            chord = chordAt(p, map, bar);
        lastBar = bar;
        if (onlyBar < 0 || bar == onlyBar) {
            int desired = map.nearest(n.pitch);
            bool anchor =
                first || n.start % beat <= min(50, beat / 4) || p.s[Weight] == 100 || p.s[Style] == 4;
            if (anchor && !chord.contains(desired)) {
                int cost = 100000;
                for (int pitch = max(0, desired - 12); pitch <= min(127, desired + 12); pitch++) {
                    if (!chord.contains(pitch))
                        continue;
                    int value = 4 * abs(pitch - desired) + (previous >= 0 ? abs(pitch - previous) : 0);
                    if (value < cost) {
                        desired = pitch;
                        cost = value;
                    }
                }
            }
            n.pitch = desired;
        }
        previous = n.pitch;
    }
}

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
        int section = b / 4;
        const Chord harmony = chordAt(p, scale, b);
        bool firstAttack = true;
        int answer = section == 1 ? 2 : section == 2 ? -3 : 0;
        int evolve = s[Development] / 2 + g.dev + s[Song] * 20 + section * 4;
        // Turn around a stable tone on a weak step, resolving on the next attack.
        bool resolve = false;
        int resolution = 0;
        for (int t = 0, k = 0; t < s.bar(); t += step, k++) {
            bool accent = (g.mask >> (t / 240 % 16)) & 1;
            bool strong = t % (3840 / s[Den]) == 0;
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
            if (style == 4)
                degree = (s[Harmony] ? harmony.degree : 0) + 2 * (k % 3);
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
            if (s[Harmony]) {
                const bool targetChord = firstAttack || strong || style == 4 || s[Weight] == 100 ||
                                         (!resolve && chance(s[Weight] + g.chord - m.tension - 17));
                degree = voiceLead(scale, harmony, degree, previous, targetChord, p.notes.empty(),
                                   style == 10);
            }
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
            if (start < (b + 1) * s.bar()) {
                if (!p.notes.empty()) {
                    auto &last = p.notes.back();
                    last.len = min(last.len, start - last.start);
                }
                firstAttack = false;
                p.notes.push_back(
                    {start, scale.pitch(base + degree), min(gate, (b + 1) * s.bar() - start), vel});
            }
        }
    }
    if (!p.notes.empty()) {
        auto &n = p.notes.back();
        int ending = s[Ending];
        const int lastBar = n.start / s.bar();
        if (ending == 0 && s[Harmony]) {
            const Chord chord = chordAt(p, scale, lastBar);
            int target = s[Song] && chord.degree == 0 ? scale.pitch(base) : p.notes.front().pitch;
            int best = n.pitch, score = 100000;
            const int from = p.notes.size() > 1 ? p.notes[p.notes.size() - 2].pitch : n.pitch;
            for (int d = -size; d <= size + 4; d++) {
                int candidate = scale.pitch(base + d);
                if (!chord.contains(candidate))
                    continue;
                int cost = abs(candidate - target) + abs(candidate - from) +
                           max(0, abs(candidate - from) - 7) * 5;
                if (s[Song] && ((candidate - chord.root) % 12 == 0))
                    cost -= 10;
                if (cost < score) {
                    best = candidate;
                    score = cost;
                }
            }
            n.pitch = best;
        } else {
            if (!ending)
                ending = s[Song] ? 1 : 2;
            if (ending != 3)
                n.pitch = ending == 1 ? scale.pitch(base) : p.notes.front().pitch;
        }
        if (s[Song])
            n.len = (lastBar + 1) * s.bar() - n.start;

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
