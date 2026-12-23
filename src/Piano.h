#pragma once
#include <array>
#include <cmath>
namespace pb {
struct Piano {
    struct Voice {
        int key = -1;
        double phase = 0, step = 0, level = 0, hammer = 0;
        bool release = false;
    };
    std::array<Voice, 48> voices{};
    double rate = 44100, releaseFactor = 0, decay = 0, attackDecay = 0;
    void prepare(double hz) {
        rate = hz;
        releaseFactor = exp(-50 / rate);
        decay = exp(-1.6 / rate);
        attackDecay = exp(-19 / rate);
        clear();
    }
    void clear() { voices.fill({}); }
    void note(int pitch, int velocity) {
        Voice *free = &voices[0];
        for (auto &v : voices) {
            if (v.key == pitch)
                v.release = true;
            if (v.level < free->level)
                free = &v;
        }
        if (velocity)
            *free = {pitch, 0, 440 * exp2((pitch - 69) / 12.) / rate, velocity / 127., 1, false};
    }
    float sample() {
        double sum = 0;
        for (auto &v : voices)
            if (v.key >= 0) {
                double x = v.phase * 6.283185307;
                double value = sin(x) + .34 * sin(1.001 * x) + (.29 + .2 * v.hammer) * sin(x * 2.002);
                if (v.step < .12)
                    value += v.level * (.22 * sin(x * 3.007) + .18 * v.hammer * sin(x * 4.016));
                if (v.step < .06)
                    value += v.hammer * .14 * sin(x * 7.06);
                sum += v.level * value;
                v.phase += v.step;
                v.hammer *= attackDecay;
                v.level *= v.release ? releaseFactor : decay;
                if (v.level < .0001)
                    v = {};
            }
        return float(sum * .115);
    }
};
} // namespace pb
