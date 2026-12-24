#pragma once
#include "State.h"
#include "Piano.h"
namespace pb {
class Processor final : public AudioProcessor {
  public:
    Bank bank;
    CriticalSection state;
    std::atomic<int> revision{0}, command{0}, meter{404}, cursor{-1}, sent{0};
    std::atomic<bool> follow{false};
    std::atomic<double> hostBpm{0};
    MidiKeyboardState keys;
    Processor()
        : AudioProcessor(BusesProperties().withOutput("Piano", AudioChannelSet::stereo(), true)) {
        publish();
    }
    struct Sequence {
        std::vector<Event> list;
        int length = 0, channel = 1;
        bool output = false, loop = false;
    };
    SpinLock exchange;
    Sequence pending, active;
    bool changed = false;
    std::atomic<int> manual{0}, gain{65};
    void controls() {
        follow = bank.follow;
        manual = bank.host ? 0 : bank.tempo;
        gain = bank.power ? bank.volume : 0;
    }
    void publish() {
        controls();
        auto &p = bank.current();
        Sequence next{events(p), p.s.length(), bank.channel, bool(bank.output),
                      !p.s[Song] || bool(bank.repeatSong)};
        SpinLock::ScopedLockType lock(exchange);
        std::swap(next, pending);
        changed = true;
    }
    // Keep host input separate from the outgoing VST event bus.
    MidiBuffer incoming;
    Piano piano;
    double rate = 44100, tick = 0;
    size_t index = 0;
    bool running = false, wasPlaying = false, flushAfterPrepare = false;
    int64_t expected = -1;
    std::array<bool, 128> sounding{};
    std::atomic<bool> lights[128]{};
    void prepareToPlay(double hz, int) override {
        incoming.ensureSize(65536);
        rate = hz;
        piano.prepare(rate);
        running = false;
        cursor = -1;
        index = 0;
        tick = 0;
        // Releasing resources cannot send MIDI. Flush held notes on the next callback.
        flushAfterPrepare = true;
        command = 0;
        wasPlaying = false;
        expected = -1;
    }
    void releaseResources() override {
        piano.clear();
        running = false;
        cursor = -1;
        for (auto &light : lights)
            light = false;
        command = 2;
    }
    void stop(MidiBuffer &m, int pos) {
        for (int i = 0; i < 128; i++) {
            if (sounding[i]) {
                m.addEvent(MidiMessage::noteOff(active.channel, i), pos);
                ++sent;
            }
            sounding[i] = false;
            lights[i] = false;
        }
        piano.clear();
        running = false;
        cursor = -1;
        tick = 0;
        index = 0;
    }
    void processBlockBypassed(AudioBuffer<float> &a, MidiBuffer &m) override {
        command.exchange(0);
        a.clear();
        m.clear();
        stop(m, 0);
    }
    void processBlock(AudioBuffer<float> &audio, MidiBuffer &m) override {
        ScopedNoDenormals safe;
        audio.clear();
        int frames = audio.getNumSamples();
        if (!frames)
            return;
        // Missing optional clock fields must not carry values from a previous block.
        auto *head = getPlayHead();
        auto info = head ? head->getPosition() : Optional<AudioPlayHead::PositionInfo>{};
        double bpmNow = info ? info->getBpm().orFallback(0.) : 0.;
        hostBpm = (bpmNow > 0 && bpmNow <= 1000) ? bpmNow : 0.;
        int currentMeter = 404;
        if (info)
            if (auto sig = info->getTimeSignature())
                if (sig->numerator > 0 && sig->numerator <= 64 && sig->denominator > 0 &&
                    sig->denominator <= 64 && isPowerOfTwo(sig->denominator))
                    currentMeter = sig->numerator * 100 + sig->denominator;
        meter = currentMeter;
        bool playing = info && info->getIsPlaying();
        auto sample = info ? info->getTimeInSamples() : Optional<int64_t>{};
        bool jumped = playing && wasPlaying && sample && expected >= 0 && *sample != expected;
        bool reset = wasPlaying && (!playing || jumped);
        bool startFromHost = follow.load() && playing && (!wasPlaying || jumped);
        expected = sample ? *sample + frames : -1;
        wasPlaying = playing;
        keys.processNextMidiBuffer(m, 0, frames, true);
        incoming.clear();
        incoming.swapWith(m);
        auto input = incoming.begin();
        {
            SpinLock::ScopedTryLockType lock(exchange);
            if (lock.isLocked() && changed) {
                stop(m, 0);
                std::swap(active, pending);
                changed = false;
            }
        }
        if (flushAfterPrepare) {
            stop(m, 0);
            flushAfterPrepare = false;
        }
        int cmd = command.exchange(0);
        if (!cmd && startFromHost)
            cmd = 1;
        if (reset || cmd) {
            stop(m, 0);
            running = cmd == 1 && active.length > 0;
        }
        double bpm = manual.load();
        if (!bpm)
            bpm = hostBpm.load();
        if (!(bpm > 0 && bpm <= 1000))
            bpm = 120;
        double speed = ppq * bpm / (60 * rate);
        float vol = gain.load() * .01f;
        if (!running && piano.silent && input == incoming.end())
            return;
        for (int i = 0; i < frames; i++) {
            while (input != incoming.end() && (*input).samplePosition <= i) {
                auto event = *input;
                ++input;
                if (event.numBytes > 3)
                    continue;
                auto msg = event.getMessage();
                if (msg.isNoteOnOrOff())
                    piano.note(msg.getNoteNumber(), msg.isNoteOn() ? msg.getVelocity() : 0);
                if (msg.isAllNotesOff() || msg.isAllSoundOff())
                    stop(m, i);
            }
            if (running) {
                auto dispatch = [&] {
                    while (index < active.list.size() && active.list[index].tick <= tick + 1e-6) {
                        auto e = active.list[index++];
                        piano.note(e.pitch, e.velocity);
                        lights[e.pitch] = e.velocity != 0;
                        if (active.output) {
                            sounding[e.pitch] = e.velocity != 0;
                            m.addEvent(e.velocity ? MidiMessage::noteOn(active.channel, e.pitch,
                                                                        (uint8)e.velocity)
                                                  : MidiMessage::noteOff(active.channel, e.pitch),
                                       i);
                            ++sent;
                        }
                    }
                };
                dispatch();
                if (tick + 1e-6 >= active.length) {
                    if (active.loop) {
                        tick -= active.length;
                        index = 0;
                        dispatch();
                    } else
                        running = false;
                }
                tick += speed;
            }
            float value = piano.sample() * vol;
            for (int ch = 0; ch < audio.getNumChannels(); ch++)
                audio.setSample(ch, i, value);
        }
        cursor = running ? int(tick) : -1;
    }
    AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "PLAY BOY"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.25; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String &) override {}
    void getStateInformation(MemoryBlock &b) override {
        ScopedLock lock(state);
        copyXmlToBinary(*bank.save(), b);
    }
    void setStateInformation(const void *d, int n) override {
        if (auto x = getXmlFromBinary(d, n)) {
            Bank next;
            if (next.read(*x)) {
                ScopedLock lock(state);
                bank = std::move(next);
                publish();
                ++revision;
            }
        }
    }
};
} // namespace pb
