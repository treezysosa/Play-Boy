#pragma once
#include "Music.h"
#include <set>
namespace pb {
enum Action {
    Simpler,
    Complex,
    Syncopate,
    Melodic,
    Rhythm,
    Pitches,
    Up,
    Down,
    Variation,
    RepeatPhrase,
    Human,
    Invert,
    Transpose,
    Displace,
    Response,
    Interval,
    Gate,
    Octaves,
    Contrast,
    Quantize,
    Duplicate,
    Delete,
    Reverse,
    Similar
};
inline void transform(Pattern &p, Action a, int grid, const std::set<int> &selected = {}) {
    auto &s = p.s;
    // Repeating an empty source must never erase later bars.
    if (a == RepeatPhrase && (p.notes.empty() || p.notes.front().start >= s.bar()))
        return;
    ScaleMap scale(s);
    std::mt19937 rng(s[Seed]);
    Notes result;
    int i = -1, anchor = p.notes.empty() ? 60 : p.notes.front().pitch;
    for (auto n : p.notes) {
        ++i;
        const bool source = a == RepeatPhrase && n.start < s.bar();
        if ((!selected.empty() && !selected.count(i)) || (s.frozen(n) && !source)) {
            result.push_back(n);
            continue;
        }
        auto shift = [&](int delta) { n.pitch = scale.nearest(n.pitch + delta); };
        switch (a) {
        case Simpler:
            if (i % 2)
                continue;
            break;
        case Complex:
            if (n.len >= 2) {
                const int duration = n.len;
                n.len /= 2;
                result.push_back(n);
                n.start += n.len;
                n.len = duration - n.len;
                shift(3);
            }
            break;
        case Syncopate:
            if (n.start % 480 < 120)
                n.start += 240;
            break;
        case Melodic:
            n.pitch = scale.nearest((n.pitch + anchor) / 2);
            break;
        case Rhythm:
            n.start += (int(rng() % 3) - 1) * grid;
            break;
        case Pitches:
            shift(int(rng() % 11) - 5);
            break;
        case Up:
            if (n.pitch <= 115)
                n.pitch += 12;
            break;
        case Down:
            if (n.pitch >= 12)
                n.pitch -= 12;
            break;
        case Variation:
            if (i % 3 == 1)
                shift(4);
            break;
        case Similar:
            if (i % 4 == 2)
                shift(rng() % 2 ? 3 : -3);
            break;
        case RepeatPhrase:
            if (n.start >= s.bar()) {
                if (!selected.empty())
                    result.push_back(n);
                continue;
            }
            for (int j = 1; j < s.bars(); j++) {
                auto copy = n;
                copy.start += j * s.bar();
                if (!s.frozen(copy))
                    result.push_back(copy);
            }
            break;
        case Human:
            n.start += int(rng() % 51) - 25;
            n.vel += int(rng() % 17) - 8;
            break;
        case Invert:
            n.pitch = scale.nearest(2 * anchor - n.pitch);
            break;
        case Transpose:
            shift(2);
            break;
        case Displace:
            n.start = (n.start + grid) % s.length();
            break;
        case Response:
            if (n.start / s.bar() % 2)
                shift(-5);
            break;
        case Interval:
            shift((n.pitch - anchor) / 2);
            break;
        case Gate:
            n.len = n.len * (i % 2 ? 3 : 5) / 4;
            break;
        case Octaves:
            if (i % 3 == 1)
                shift(12);
            break;
        case Contrast:
            if (n.start >= s.length() / 2)
                n.pitch = scale.nearest(2 * anchor + 7 - n.pitch);
            break;
        case Quantize:
            // The phrase end is exclusive. Use the last valid subdivision
            // instead of letting tidy() create a one-tick tail.
            n.start = min((n.start + grid / 2) / grid, (s.length() - 1) / grid) * grid;
            break;
        case Duplicate:
            if (n.start + grid < s.length()) {
                result.push_back(n);
                n.start += grid;
            }
            break;
        case Delete:
            continue;
        case Reverse:
            n.start = s.length() - n.end();
            break;
        }
        result.push_back(n);
    }
    p.notes = result;
    tidy(p);
}
inline bool compatible(const Pattern &old, const Pattern &fresh) {
    auto &s = old.s;
    int l = s[Locks];
    auto &t = fresh.s;
    if (((l & Root) && s[Key] != t[Key]) ||
        ((l & Mode) && (s[Scale] != t[Scale] || s[Custom] != t[Custom])) ||
        ((l & Register) && s[Octave] != t[Octave]))
        return false;
    if ((l & (Pitch | Timing | Velocity | Register)) && old.notes.size() != fresh.notes.size())
        return false;
    if (l & (Pitch | Timing | Velocity | Register))
        for (size_t i = 0; i < old.notes.size(); i++) {
            auto a = old.notes[i], b = fresh.notes[i];
            if (((l & Pitch) && a.pitch != b.pitch) ||
                ((l & Timing) && (a.start != b.start || a.len != b.len)) ||
                ((l & Velocity) && a.vel != b.vel) || ((l & Register) && a.pitch / 12 != b.pitch / 12))
                return false;
        }
    if ((s[Protected] || (l & Motif)) && s.bar() != t.bar())
        return false;
    if (s[Protected] && (s[Protected] >> t.bars()))
        return false;
    Notes a, b;
    for (auto n : old.notes)
        if (s.frozen(n))
            a.push_back(n);
    for (auto n : fresh.notes)
        if (s.frozen(n))
            b.push_back(n);
    return a == b;
}
inline void regenerate(Pattern &p) {
    auto before = p;
    generate(p);
    auto &s = p.s;
    int l = s[Locks];
    if (l & (Pitch | Timing | Velocity | Register)) {
        if (p.notes.empty() || before.notes.empty()) {
            p.notes = before.notes;
            return;
        }
        auto pool = p.notes;
        p.notes = before.notes;
        for (size_t i = 0; i < p.notes.size(); i++) {
            auto &n = p.notes[i];
            if (s.frozen(n))
                continue;
            auto f = pool[i % pool.size()];
            if (!(l & Pitch) && (!(l & Register) || n.pitch / 12 == f.pitch / 12))
                n.pitch = f.pitch;
            if (!(l & Velocity))
                n.vel = f.vel;
            if (!(l & Timing) && pool.size() == p.notes.size()) {
                n.start = f.start;
                n.len = f.len;
            }
        }
    } else if (l & Motif || s[Protected]) {
        auto &v = p.notes;
        v.erase(std::remove_if(v.begin(), v.end(), [&](Note n) { return s.frozen(n); }), v.end());
        for (auto n : before.notes)
            if (s.frozen(n))
                v.push_back(n);
    }
    tidy(p);
}
} // namespace pb
