#pragma once
#include "Music.h"
namespace pb {
struct Event {
    int tick, pitch, velocity;
};
inline std::vector<Event> events(const Pattern &p) {
    std::vector<Event> out;
    for (auto n : p.notes) {
        out.push_back({n.start, n.pitch, n.vel});
        out.push_back({n.end(), n.pitch, 0});
    }
    std::sort(out.begin(), out.end(), [](auto a, auto b) {
        return a.tick == b.tick ? a.velocity < b.velocity : a.tick < b.tick;
    });
    return out;
}
using Bytes = std::vector<uint8_t>;
inline Bytes midi(const Pattern &p, double bpm, int channel) {
    int micros = int(std::round(60000000 / clamp(bpm, 1., 1000.)));
    micros = min(16777215, micros);
    Bytes data = {'M',
                  'T',
                  'h',
                  'd',
                  0,
                  0,
                  0,
                  6,
                  0,
                  0,
                  0,
                  1,
                  3,
                  192,
                  'M',
                  'T',
                  'r',
                  'k',
                  0,
                  0,
                  0,
                  0,
                  0,
                  255,
                  81,
                  3,
                  uint8_t(micros >> 16),
                  uint8_t(micros >> 8),
                  uint8_t(micros),
                  0,
                  255,
                  88,
                  4,
                  uint8_t(p.s[Num]),
                  uint8_t(std::log2(p.s[Den])),
                  24,
                  8};
    int last = 0;
    auto delta = [&](int tick) {
        int d = tick - last;
        last = tick;
        for (int shift : {21, 14, 7})
            if (d >> shift)
                data.push_back(128 | ((d >> shift) & 127));
        data.push_back(d & 127);
    };
    for (auto e : events(p)) {
        delta(e.tick);
        data.insert(data.end(), {uint8_t((e.velocity ? 144 : 128) + channel - 1), uint8_t(e.pitch),
                                 uint8_t(e.velocity)});
    }
    delta(p.s.length());
    data.insert(data.end(), {255, 47, 0});
    for (int i = 0; i < 4; i++)
        data[21 - i] = uint8_t((data.size() - 22) >> (8 * i));
    return data;
}
} // namespace pb
