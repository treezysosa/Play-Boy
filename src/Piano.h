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
    int activeVoices = 0;
    bool silent = true;
    void clear() {
        voices.fill({});
        activeVoices = 0;
        silent = true;
    }
    void note(int pitch, int velocity) {
        int quietest = 0;
        for (int i = 0; i < activeVoices; ++i) {
            if (voices[i].key == pitch)
                voices[i].release = true;
            if (voices[i].level < voices[quietest].level)
                quietest = i;
        }
        if (!velocity)
            return;
        silent = false;
        int slot = activeVoices < int(voices.size()) ? activeVoices++ : quietest;
        voices[slot] = {pitch, 0, 440 * exp2((pitch - 69) / 12.) / rate, velocity / 127., 1, false};
    }
    float sample() {
        if (silent)
            return 0;
        double sum = 0;
        // Only visit sounding voices. Keep their order when a release ends.
        for (int i = 0; i < activeVoices; ++i) {
            auto &v = voices[i];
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
            if (v.level < .0001) {
                --activeVoices;
                for (int j = i; j < activeVoices; ++j)
                    voices[j] = voices[j + 1];
                --i;
            }
        }
        silent = activeVoices == 0;
        // Soft knee for large simultaneous clusters. Leave quiet voices unchanged.
        double level = std::abs(sum) * .115;
        if (level <= .8)
            return float(sum * .115);
        return float(std::copysign(1. - .2 / (1. + 5. * (level - .8)), sum));
    }
};
} // namespace pb
