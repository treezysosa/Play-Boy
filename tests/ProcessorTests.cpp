#include "../src/Processor.h"
#include <stdexcept>
#include <iostream>
#include <chrono>
using namespace pb;
#define CHECK(x)                                                                                        \
    if (!(x))                                                                                           \
    throw std::runtime_error(#x)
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
        CHECK(editor->getWidth() == 1200 && editor->getHeight() == 800);
        auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        FileOutputStream output(File::getCurrentWorkingDirectory().getChildFile("Editor.png"));
        CHECK(output.openedOk() && PNGImageFormat().writeImageToStream(image, output));
        for (int w : {900, 1500, 1800, 2400}) {
            editor->setSize(w, w * 2 / 3);
            auto snapshot = editor->createComponentSnapshot(editor->getLocalBounds());
            CHECK(snapshot.getWidth() == w && snapshot.getHeight() == w * 2 / 3);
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
