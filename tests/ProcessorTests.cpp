#include "../src/Processor.h"
#include <stdexcept>
using namespace pb;
#define CHECK(x)                                                                                        \
    if (!(x))                                                                                           \
    throw std::runtime_error(#x)
int main() {
    ScopedJuceInitialiser_GUI init;
    Processor processor;
    {
        std::unique_ptr<AudioProcessorEditor> editor(processor.createEditor());
        CHECK(editor->getWidth() == 1200 && editor->getHeight() == 800);
        auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        FileOutputStream output(File::getCurrentWorkingDirectory().getChildFile("Editor.png"));
        CHECK(output.openedOk() && PNGImageFormat().writeImageToStream(image, output));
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
