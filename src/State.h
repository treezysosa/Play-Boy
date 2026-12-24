#pragma once
#include "Midi.h"
#include <juce_audio_utils/juce_audio_utils.h>
namespace pb {
using namespace juce;
struct Bank {
    std::array<Pattern, 8> slots;
    int slot = 0, skin = 0, randomSkin = 0, tempo = 120, host = 1, channel = 1, output = 0, power = 1,
        volume = 65, repeatSong = 0;
    bool follow = false;
    Pattern &current() { return slots[slot]; }
    Bank() {
        for (auto &p : slots) {
            p.s[Seed] += int(&p - slots.data());
            generate(p);
        }
    }
    std::unique_ptr<XmlElement> save() const {
        auto x = std::make_unique<XmlElement>("PlayBoy1");
        x->setAttribute("followTransport", follow);
        int i = 0;
        for (int v : {slot, skin, randomSkin, tempo, host, channel, output, power, volume, repeatSong})
            x->setAttribute("v" + String(i++), v);
        for (auto &p : slots) {
            auto *y = x->createNewChildElement("Pattern");
            i = 0;
            for (int v : p.s)
                y->setAttribute("s" + String(i++), v);
            y->setAttribute("chordCycle", p.chordCycle);
            for (int v : p.chords)
                y->setAttribute("s" + String(i++), v);
            for (auto n : p.notes) {
                auto *z = y->createNewChildElement("Note");
                z->setAttribute("t", n.start);
                z->setAttribute("p", n.pitch);
                z->setAttribute("l", n.len);
                z->setAttribute("v", n.vel);
            }
        }
        return x;
    }
    bool read(const XmlElement &x) {
        if (!x.hasTagName("PlayBoy1") || x.getNumChildElements() != 8)
            return false;
        int i = 0;
        follow = x.getBoolAttribute("followTransport", false);
        for (int *v :
             {&slot, &skin, &randomSkin, &tempo, &host, &channel, &output, &power, &volume, &repeatSong})
            *v = x.getIntAttribute("v" + String(i++), -1);
        if (!isPositiveAndBelow(slot, 8) || !isPositiveAndBelow(skin, 10) || tempo < 40 || tempo > 240 ||
            channel < 1 || channel > 16 || volume < 0 || volume > 100)
            return false;
        constexpr int limits[Count] = {17,  11,  11,   12,         10,  2,   1,     100, 100,
                                       100, 8,   100,  100,        100, 100, 100,   4,   3,
                                       2,   100, 4095, 2147483647, 1,   127, 65535, 64,  64};
        i = 0;
        for (auto &p : slots) {
            auto *y = x.getChildElement(i++);
            if (y->getNumChildElements() > 32768)
                return false;
            for (int j = 0; j < Count; j++) {
                int v = y->getIntAttribute("s" + String(j), -1);
                if (v < 0 || v > limits[j])
                    return false;
                p.s[j] = v;
            }
            if (!p.s[Custom] || !p.s[Num] || !isPowerOfTwo(p.s[Den]) || !p.s[Den])
                return false;
            // Older banks contain just four repeating chord degrees.
            p.chordCycle = y->getIntAttribute("chordCycle", 4);
            if (p.chordCycle != 4 && p.chordCycle != 8 && p.chordCycle != 16)
                return false;
            int k = Count;
            for (auto &v : p.chords) {
                v = y->getIntAttribute("s" + String(k), k < Count + p.chordCycle ? -1 : 0);
                ++k;
                if (!isPositiveAndBelow(v, 12))
                    return false;
            }
            p.notes.clear();
            for (auto *z : y->getChildIterator()) {
                Note n{z->getIntAttribute("t"), z->getIntAttribute("p"), z->getIntAttribute("l"),
                       z->getIntAttribute("v")};
                if (!isPositiveAndBelow(n.start, p.s.length()) || !isPositiveAndBelow(n.pitch, 128) ||
                    n.len < 1 || n.len > p.s.length() - n.start || n.vel < 1 || n.vel > 127)
                    return false;
                p.notes.push_back(n);
            }
            tidy(p);
        }
        return true;
    }
};
} // namespace pb
