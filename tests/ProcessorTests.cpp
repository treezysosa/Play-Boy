#include "../src/Processor.h"
#include <stdexcept>
#include <iostream>
#include <chrono>
using namespace pb;
#define CHECK(x)                                                                                        \
    do {                                                                                                \
        if (!(x))                                                                                       \
            throw std::runtime_error(#x);                                                               \
    } while (false)
struct HostClock final : AudioPlayHead {
    PositionInfo pos;
    Optional<PositionInfo> getPosition() const override { return pos; }
    void set(int sample, bool playing, double bpm = 120) {
        pos.setTimeInSamples(sample);
        pos.setIsPlaying(playing);
        pos.setBpm(bpm);
        pos.setTimeSignature(TimeSignature{7, 8});
    }
};

// Parse the actual SMF with an independent reader, without synthesising missing releases.
void checkMidiReadback() {
    int cases = 0;
    for (int preset = 0; preset < 54; ++preset)
        for (int length = 0; length < 3; ++length)
            for (int mode : {0, 1})
                for (int numerator : {4, 7}) {
                    Pattern p;
                    p.s = factory(preset);
                    p.s[Bars] = length;
                    p.s[Song] = mode;
                    p.s[Num] = numerator;
                    p.s[Den] = numerator == 4 ? 4 : 8;
                    generate(p);
                    // Test both explicit trailing silence and empty patterns.
                    if (mode == 0) {
                        int cutoff = p.s.length() - p.s.bar();
                        p.notes.erase(std::remove_if(p.notes.begin(), p.notes.end(),
                                                     [&](Note n) { return n.end() > cutoff; }),
                                      p.notes.end());
                    }
                    if (preset == 53 && mode == 0)
                        p.notes.clear();
                    int channel = 1 + preset % 16;
                    double bpm = 40 + 3 * preset;
                    auto data = midi(p, bpm, channel);
                    MemoryInputStream stream(data.data(), data.size(), false);
                    MidiFile file;
                    int type = -1;
                    CHECK(file.readFrom(stream, false, &type));
                    CHECK(type == 0 && file.getTimeFormat() == ppq && file.getNumTracks() == 1);
                    auto *track = file.getTrack(0);
                    CHECK(track && track->getEndTime() == p.s.length());
                    int tempos = 0, meters = 0, ends = 0;
                    std::array<int, 128> active{};
                    active.fill(-1);
                    Notes actual;
                    for (int i = 0; i < track->getNumEvents(); ++i) {
                        const auto &msg = track->getEventPointer(i)->message;
                        int time = int(msg.getTimeStamp());
                        if (msg.isTempoMetaEvent()) {
                            CHECK(time == 0 &&
                                  std::abs(msg.getTempoSecondsPerQuarterNote() - 60. / bpm) < 1.e-6);
                            ++tempos;
                        } else if (msg.isTimeSignatureMetaEvent()) {
                            int n = 0, d = 0;
                            msg.getTimeSignatureInfo(n, d);
                            CHECK(time == 0 && n == p.s[Num] && d == p.s[Den]);
                            ++meters;
                        } else if (msg.isEndOfTrackMetaEvent()) {
                            CHECK(time == p.s.length());
                            ++ends;
                        } else {
                            CHECK(msg.isNoteOnOrOff() && msg.getChannel() == channel);
                            int pitch = msg.getNoteNumber();
                            int &index = active[pitch];
                            if (msg.isNoteOn()) {
                                CHECK(index < 0);
                                index = int(actual.size());
                                actual.push_back({time, pitch, 0, msg.getVelocity()});
                            } else {
                                CHECK(index >= 0);
                                actual[index].len = time - actual[index].start;
                                index = -1;
                            }
                        }
                    }
                    CHECK(tempos == 1 && meters == 1 && ends == 1);
                    CHECK(std::all_of(active.begin(), active.end(), [](int i) { return i == -1; }));
                    auto order = [](Note a, Note b) {
                        return a.start == b.start ? a.pitch < b.pitch : a.start < b.start;
                    };
                    std::sort(actual.begin(), actual.end(), order);
                    std::sort(p.notes.begin(), p.notes.end(), order);
                    CHECK(actual == p.notes);
                    ++cases;
                }
    std::cout << cases << " SMF readback cases passed\n";
}

void checkBundle(String path) {
    HostClock clock;
    VST3PluginFormat format;
    OwnedArray<PluginDescription> types;
    format.findAllTypesForFile(types, path);
    CHECK(types.size() == 1);
    auto instance = format.createInstanceFromDescription(*types[0], 48000, 512);
    CHECK(instance && instance->acceptsMidi() && instance->producesMidi());
    CHECK(instance->getTotalNumOutputChannels() == 2);
    instance->setPlayHead(&clock);

    // Populate the pinned JUCE VST3 host's component-state envelope.
    Bank bank;
    auto legacy = bank.save();
    for (auto *slot : legacy->getChildIterator()) {
        slot->removeAttribute("chordCycle");
        for (int index = 4; index < 16; index++)
            slot->removeAttribute("s" + String(Count + index));
    }
    Bank reloaded;
    CHECK(reloaded.read(*legacy));
    CHECK(reloaded.current().chordCycle == 4);
    bank.slots[2].s[Harmony] = 2;
    bank.slots[2].s[Bars] = 2;
    bank.slots[2].chordCycle = 16;
    bank.slots[2].chords[15] = 6;
    bank.slot = 6;
    bank.skin = 7;
    bank.slots[3].s[Custom] = 0x291;
    bank.slots[3].s[Scale] = 12;
    bank.slots[3].s[Protected] = 5;
    bank.slots[3].s[Locks] = Pitch | Velocity;
    bank.slots[3].chords = {1, 2, 0, 3};
    bank.slots[7].notes.clear();
    bank.output = 1;
    bank.channel = 11;
    bank.follow = true;
    bank.current().notes = {{0, 60, 20, 100}, {20, 67, 960, 80}};
    MemoryBlock component, state;
    AudioProcessor::copyXmlToBinary(*bank.save(), component);
    XmlElement wrapper("VST3PluginState");
    wrapper.createNewChildElement("IComponent")->addTextElement(component.toBase64Encoding());
    AudioProcessor::copyXmlToBinary(wrapper, state);
    instance->setStateInformation(state.getData(), int(state.getSize()));
    // Save through the VST3 wrapper and discard the original instance before restoring.
    MemoryBlock project;
    instance->getStateInformation(project);
    instance->setPlayHead(nullptr);
    instance.reset();
    instance = format.createInstanceFromDescription(*types[0], 48000, 512);
    CHECK(instance != nullptr);
    instance->setPlayHead(&clock);
    instance->setStateInformation(project.getData(), int(project.getSize()));
    MemoryBlock restored;
    instance->getStateInformation(restored);
    auto envelope = AudioProcessor::getXmlFromBinary(restored.getData(), int(restored.getSize()));
    CHECK(envelope && envelope->getChildByName("IComponent"));
    MemoryBlock payload;
    CHECK(payload.fromBase64Encoding(envelope->getChildByName("IComponent")->getAllSubText()));
    auto actual = AudioProcessor::getXmlFromBinary(payload.getData(), int(payload.getSize()));
    CHECK(actual && bank.save()->isEquivalentTo(actual.get(), true));
    std::cout << "All eight slots and global settings restored in fresh VST3 instance\n";
    instance->prepareToPlay(48000, 512);
    AudioBuffer<float> audio(2, 512);
    MidiBuffer events;
    clock.set(0, true);
    instance->processBlock(audio, events);
    CHECK(audio.getMagnitude(0, 512) > 0);
    CHECK(events.getNumEvents() == 3);
    int i = 0;
    for (auto item : events) {
        auto msg = item.getMessage();
        CHECK(msg.getChannel() == 11);
        CHECK(item.samplePosition == (i ? 500 : 0));
        CHECK(msg.getNoteNumber() == (i == 2 ? 67 : 60));
        CHECK(msg.isNoteOff() == (i == 1));
        if (i != 1)
            CHECK(std::abs(int(msg.getVelocity()) - (i ? 80 : 100)) <= 1);
        ++i;
    }
    events.clear();
    clock.set(512, false);
    instance->processBlock(audio, events);
    CHECK(events.getNumEvents() == 1);
    auto release = (*events.begin()).getMessage();
    CHECK(release.isNoteOff() && release.getChannel() == 11 && release.getNoteNumber() == 67);
    instance->releaseResources();
    instance->setPlayHead(nullptr);
}

void checkTransport() {
    HostClock clock;
    Processor p;
    p.setPlayHead(&clock);
    p.prepareToPlay(48000, 512);
    auto &b = p.bank;
    b.follow = true;
    b.output = 1;
    b.channel = 16;
    b.current().notes = {{0, 60, 30, 110}, {30, 64, 500, 80}};
    p.publish();
    AudioBuffer<float> audio(2, 500);
    MidiBuffer m;
    auto block = [&](int start, bool play, double bpm = 120) {
        clock.set(start, play, bpm);
        m.clear();
        p.processBlock(audio, m);
    };
    block(0, true);
    CHECK(p.meter == 708 && m.getNumEvents() == 1);
    block(500, true, 60);
    CHECK(m.isEmpty());
    block(1000, true, 60);
    CHECK(m.getNumEvents() == 2 && (*m.begin()).samplePosition == 0);
    block(0, true);
    CHECK(m.getNumEvents() == 2 && (*m.begin()).getMessage().isNoteOff());
    b.channel = 3;
    p.publish();
    block(500, true);
    CHECK(m.getNumEvents() == 1 && (*m.begin()).getMessage().getChannel() == 16);
    p.command = 1;
    block(1000, true);
    CHECK((*m.begin()).getMessage().getChannel() == 3);
    p.command = 2;
    block(1500, true);
    CHECK(m.getNumEvents() == 1 && (*m.begin()).getMessage().isNoteOff());
    block(2000, true);
    CHECK(m.isEmpty());
    p.command = 1;
    p.processBlockBypassed(audio, m);
    block(2500, false);
    CHECK(m.isEmpty() && p.cursor == -1);
    p.setPlayHead(nullptr);
    p.processBlock(audio, m);
    CHECK(p.hostBpm == 0 && p.meter == 404);
    p.command = 1;
    m.clear();
    p.processBlock(audio, m);
    CHECK(m.getNumEvents() == 1 && (*m.begin()).getMessage().isNoteOn());
    p.releaseResources();
    p.prepareToPlay(44100, 512);
    m.clear();
    p.processBlock(audio, m);
    CHECK(m.getNumEvents() == 1 && (*m.begin()).getMessage().isNoteOff());
    CHECK((*m.begin()).getMessage().getChannel() == 3);
}

// Exercise real callback sizes and note lifetimes without an audio device.
void stressPlayback() {
    using Clock = std::chrono::steady_clock;
    for (int rate : {44100, 48000, 96000})
        for (int block : {64, 257, 1024}) {
            Processor p;
            p.prepareToPlay(rate, block);
            auto &b = p.bank;
            b.host = 0;
            b.tempo = 240;
            b.output = 1;
            AudioBuffer<float> audio(2, block);
            MidiBuffer m;
            std::array<bool, 128> active{};
            double seconds = 0;
            int frames = 0, attacks = 0;
            for (int genre = 0; genre < 18; genre++) {
                b.current().s = factory(genre * 3);
                b.current().s[Bars] = 0;
                b.current().s[Density] = 90;
                generate(b.current());
                b.channel = 1 + genre % 16;
                p.publish();
                p.command = 1;
                int iterations = rate * (genre == 0 ? 5 : 1) / block;
                for (int i = 0; i <= iterations; i++) {
                    m.clear();
                    if (i == iterations)
                        p.command = 2;
                    auto start = Clock::now();
                    p.processBlock(audio, m);
                    seconds += std::chrono::duration<double>(Clock::now() - start).count();
                    frames += block;
                    for (auto event : m) {
                        auto msg = event.getMessage();
                        CHECK(event.samplePosition >= 0 && event.samplePosition < block);
                        CHECK(msg.getChannel() == b.channel && msg.isNoteOnOrOff());
                        auto &on = active[msg.getNoteNumber()];
                        CHECK(on != msg.isNoteOn());
                        on = msg.isNoteOn();
                        if (on)
                            ++attacks;
                    }
                    for (int j = 0; j < block; j++) {
                        float sample = audio.getSample(0, j);
                        CHECK(std::isfinite(sample) && std::abs(sample) <= 1.f);
                        CHECK(sample == audio.getSample(1, j));
                    }
                }
                CHECK(std::none_of(active.begin(), active.end(), [](bool v) { return v; }));
            }
            CHECK(attacks > 0);
            std::cout << "Rate " << rate << " block " << block << " attacks " << attacks
                      << " callback time / audio duration " << 100 * seconds * rate / frames << "%\n";
        }
}

int main(int argc, char **argv) {
    ScopedJuceInitialiser_GUI init;
    if (argc == 2 && String(argv[1]) == "--readback") {
        checkMidiReadback();
        return 0;
    }
    if (argc == 2 && String(argv[1]) == "--stress") {
        stressPlayback();
        return 0;
    }
    if (argc == 2) {
        checkBundle(String::fromUTF8(argv[1]));
        return 0;
    }
    checkTransport();
    Processor processor;
    {
        std::unique_ptr<AudioProcessorEditor> editor(processor.createEditor());
        CHECK(editor->getWidth() >= 600 && editor->getWidth() <= 840);
        CHECK(editor->getWidth() * 2 == editor->getHeight() * 3);
        CHECK(editor->getConstrainer()->getMinimumWidth() == 600);
        CHECK(editor->getConstrainer()->getMinimumHeight() == 400);
        auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        FileOutputStream output(File::getCurrentWorkingDirectory().getChildFile("Editor.png"));
        CHECK(output.openedOk() && PNGImageFormat().writeImageToStream(image, output));
        for (int w : {600, 660, 720, 780, 840, 900, 960, 1080, 1200, 1500, 1800, 2400}) {
            editor->setSize(w, w * 2 / 3);
            auto snapshot = editor->createComponentSnapshot(editor->getLocalBounds());
            CHECK(snapshot.getWidth() == w && snapshot.getHeight() == w * 2 / 3);
            // Check that the scaled panel still covers the controls near both corners.
            for (auto point : {Point<int>(96, 120), Point<int>(1130, 710)}) {
                auto pixel = snapshot.getPixelAt(point.x * w / 1200, point.y * w / 1200);
                CHECK(pixel.isOpaque() && pixel.getBrightness() > 0.15f);
            }
            FileOutputStream preview(
                File::getCurrentWorkingDirectory().getChildFile("Editor-" + String(w) + ".png"));
            CHECK(preview.openedOk() && PNGImageFormat().writeImageToStream(snapshot, preview));
        }
    }
    processor.prepareToPlay(48000, 512);
    auto &b = processor.bank;
    b.output = 1;
    b.channel = 7;
    b.host = 0;
    b.tempo = 120;
    b.power = 0;
    b.current().s[Bars] = 0;
    b.current().s[Song] = 1;
    b.current().notes = {{0, 60, 20, 100}, {20, 60, 20, 80}, {15340, 72, 20, 90}};
    processor.publish();
    MemoryBlock saved;
    processor.getStateInformation(saved);
    b.current().notes.clear();
    processor.setStateInformation(saved.getData(), int(saved.getSize()));
    CHECK(b.current().notes.size() == 3);
    processor.command = 1;
    AudioBuffer<float> audio(2, 512);
    MidiBuffer m;
    std::vector<int> times;
    for (int block = 0; block <= 750; block++) {
        m.clear();
        processor.processBlock(audio, m);
        CHECK(audio.getMagnitude(0, 512) == 0);
        for (auto item : m) {
            CHECK(item.getMessage().getChannel() == 7);
            times.push_back(block * 512 + item.samplePosition);
        }
    }
    CHECK(times == std::vector<int>({0, 500, 500, 1000, 383500, 384000}));
    CHECK(processor.cursor == -1);
    processor.command = 1;
    m.clear();
    processor.processBlock(audio, m);
    m.clear();
    processor.processBlockBypassed(audio, m);
    CHECK(m.getNumEvents() == 1 && (*m.begin()).getMessage().isNoteOff());
    b.power = 1;
    processor.controls();
    m.clear();
    m.addEvent(MidiMessage::noteOn(1, 64, (uint8)100), 256);
    processor.processBlock(audio, m);
    CHECK(audio.getMagnitude(0, 256) == 0);
    CHECK(audio.getMagnitude(256, 256) > 0);
}
