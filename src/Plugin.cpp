#include "Roll.h"
#include "EditorSize.h"
#include <deque>
#include <bitset>
bool copyFileList(const wchar_t *, void *);
namespace pb {
const StringArray genres{"Hip Hop",
                         "Detroit Hip Hop",
                         "Milwaukee Hip Hop",
                         "Atlanta Trap",
                         "Trap",
                         "West Coast Hip Hop",
                         "Florida Hip Hop",
                         "Pop",
                         "Funk",
                         "Disco",
                         "Country",
                         "Rock",
                         "Indie Rock",
                         "City Pop",
                         "Soul",
                         "70s Soul",
                         "Boom Bap",
                         "Custom"};
const StringArray moodsList{"Dark",      "Melancholic", "Aggressive", "Smooth",
                            "Soulful",   "Dreamy",      "Energetic",  "Playful",
                            "Uplifting", "Mysterious",  "Laid-back",  "Romantic"};
const StringArray roots{"C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B"};
const StringArray scales{"Major",         "Natural Minor",    "Harmonic Minor",
                         "Melodic Minor", "Major Pentatonic", "Minor Pentatonic",
                         "Blues",         "Dorian",           "Phrygian",
                         "Lydian",        "Mixolydian",       "Chromatic",
                         "User Scale"};
const StringArray styles{"Automatic",      "Lead Melody", "Catchy Hook", "Repetitive Motif",
                         "Arpeggiated",    "Emotional",   "Rhythmic",    "Ambient",
                         "Counter Melody", "Minimal",     "Experimental"};
const StringArray toolsList{
    "Simpler",     "Complex +", "Syncopate",       "Melodic",          "Rhythm",       "Notes",
    "Octave +",    "Octave -",  "Variation",       "Repeat motif",     "Humanize",     "Invert",
    "Transpose +", "Displace",  "Call & response", "Expand intervals", "Vary lengths", "Octave jumps",
    "Contrast",    "Quantize",  "Duplicate",       "Delete",           "Reverse"};
const StringArray skins{"Amethyst", "Ocean", "Cherry", "Forest", "Honey",
                        "Rose",     "Steel", "Indigo", "Copper", "Lagoon"};
constexpr int colors[] = {0x7654d1, 0x247ece, 0xbc3454, 0x29805c, 0xb8831a,
                          0xca4c90, 0x607088, 0x4149a8, 0xbc6122, 0x06878e};
struct Panel final : Component, private Timer {
    Processor &proc;
    Bank &bank;
    Roll roll;
    Keyboard keyboard;
    using Fn = std::function<void()>;
    struct Button {
        Rectangle<int> r;
        Fn click;
        int knob;
    };
    std::vector<Button> buttons;
    std::deque<Bank> undo, redo, history;
    std::unique_ptr<FileChooser> chooser;
    String status = "Ready";
    int rev = 0, preset = -1, drag = -1, initial = 0, scroll = 0, lastSent = 0;
    bool led = false, dragFile = false;
    File prefs = File::getSpecialLocation(File::userApplicationDataDirectory)
                     .getChildFile("PLAY BOY/Favourites.txt");
    StringArray favourites;
    File sizePreference = prefs.getSiblingFile("EditorSize.txt");
    std::function<void(int)> resizeWindow;
    void chooseWindowSize() {
        StringArray choices{"Auto fit"};
        int checked = 0;
        const int saved = sizePreference.loadFileAsString().getIntValue();
        for (int percent : editorSize::percentages) {
            if (!percent)
                continue;
            if (saved == percent)
                checked = choices.size();
            choices.add(String(percent) + "%    " + String(12 * percent) + " x " + String(8 * percent));
        }
        menu(
            choices,
            [this](int index) {
                int percent = editorSize::percentages[index];
                sizePreference.getParentDirectory().createDirectory();
                bool stored = sizePreference.replaceWithText(String(percent));
                resizeWindow(percent);
                report(stored ? "Window size saved" : "Size changed for this session only");
            },
            checked);
    }
    Pattern &pat() { return bank.current(); }
    Panel(Processor &p) : proc(p), bank(p.bank), roll(p), keyboard(p) {
        ScopedLock lock(proc.state);
        prefs.readLines(favourites);
        if (bank.randomSkin)
            bank.skin = Random::getSystemRandom().nextInt(10);
        addAndMakeVisible(roll);
        addAndMakeVisible(keyboard);
        roll.setBounds(192, 283, 812, 282);
        keyboard.setBounds(192, 611, 812, 64);
        roll.editChord = [this](int bar) {
            ScopedLock lock(proc.state);
            editChord(bar);
        };
        roll.commit = [this](Pattern next) {
            ScopedLock lock(proc.state);
            apply(next);
        };
        sync(true);
        startTimerHz(30);
    }
    ~Panel() override {
        roll.off();
        if (!proc.follow.load())
            proc.command = 2;
    }
    void sync(bool fit = false) {
        rev = proc.revision;
        roll.editing = false;
        roll.view = pat();
        roll.selection.clear();
        if (fit) {
            roll.fit();
            scroll = clamp(scroll, max(0, pat().s[Genre] - 15), min(2, pat().s[Genre]));
        }
        repaint();
    }
    int previousCursor = -1;
    double previousTempo = -1;
    void timerCallback() override {
        ScopedLock lock(proc.state);
        if (rev != proc.revision) {
            undo.clear();
            redo.clear();
            history.clear();
            sync(true);
        }
        int n = proc.sent;
        bool now = n != lastSent;
        lastSent = n;
        if (led != now) {
            led = now;
            repaint();
        }
        int cursor = proc.cursor;
        if (cursor != previousCursor) {
            roll.repaint();
            keyboard.repaint();
        }
        if ((cursor < 0) != (previousCursor < 0))
            repaint(380, 570, 190, 40);
        previousCursor = cursor;
        double bpm = tempo();
        if (now || bpm != previousTempo)
            repaint(0, 757, 1200, 43);
        previousTempo = bpm;
    }
    void report(String msg) {
        status = msg;
        repaint();
    }
    void remember() {
        undo.push_back(bank);
        if (undo.size() > 48)
            undo.pop_front();
        redo.clear();
    }
    void restore(bool back) {
        auto &from = back ? undo : redo;
        auto &to = back ? redo : undo;
        if (from.empty()) {
            report("No further steps");
            return;
        }
        to.push_back(bank);
        bank = from.back();
        from.pop_back();
        proc.publish();
        sync(true);
        report(back ? "Undo" : "Redo");
    }
    bool apply(Pattern next, bool fit = false) {
        if (next.notes.size() > 32768) {
            sync();
            report("Pattern exceeds 32768 notes");
            return false;
        }
        tidy(next);
        if (!compatible(pat(), next)) {
            sync();
            StringArray conflicts;
            for (int bit = 0; bit < 7; ++bit)
                if (pat().s[Locks] & (1 << bit)) {
                    auto test = pat();
                    test.s[Locks] = 1 << bit;
                    test.s[Protected] = 0;
                    if (!compatible(test, next))
                        conflicts.add(StringArray{"notes", "rhythm", "motif", "key", "scale", "octave",
                                                  "velocity"}[bit]);
                }
            auto test = pat();
            test.s[Locks] = 0;
            if (!compatible(test, next))
                conflicts.add("protected bars");
            report("Blocked by " + conflicts.joinIntoString(", "));
            return false;
        }
        remember();
        pat() = std::move(next);
        proc.publish();
        sync(fit);
        report("Updated");
        return true;
    }
    void run(bool random = true, int length = -1) {
        auto p = pat();
        auto &s = p.s;
        if (random && !s[Hold])
            s[Seed] = Random::getSystemRandom().nextInt(2147483647);
        int meter = proc.meter;
        s[Num] = meter / 100;
        s[Den] = meter % 100;
        if (length >= 0)
            s[Bars] = length;
        regenerate(p);
        const ScaleMap map(p.s);
        if (std::any_of(p.notes.begin(), p.notes.end(),
                        [&](Note n) { return n.pitch != map.nearest(n.pitch); })) {
            report("Unlock out-of-scale notes or protected bars first");
            return;
        }
        if (apply(p, true)) {
            history.push_front(bank);
            if (history.size() > 20)
                history.pop_back();
            report(s[Style] == 8 ? "Complementary phrase" : "Generated");
        }
    }
    void change(int id, int value) {
        auto p = pat();
        p.s[id] = value;
        if (!compatible(pat(), p)) {
            report("Unlock this setting first");
            return;
        }
        if (id == Key || id == Scale || (id == Custom && p.s[Scale] == 12)) {
            retune(p, pat().s);
            if (id != Key)
                fitChords(p);
            if (apply(p, true))
                report("Retuned to selected key and scale");
            return;
        }
        if ((id == Genre || id == Song) && p.s[Harmony] == 1) {
            fitChords(p);
            if (apply(p))
                report("Harmony updated - Generate for new phrasing");
            return;
        }
        remember();
        pat().s[id] = value;
        if (id == Song)
            proc.publish();
        roll.view.s = pat().s;
        report(id == Locks || id == Hold ? "Locks updated" : "Ready - Generate to apply");
    }
    String name(int i) { return genres[i / 3] + " / " + StringArray{"Pulse", "Hook", "Orbit"}[i % 3]; }
    void factoryLoad(int i) {
        auto p = pat();
        p.s = factory(i);
        for (int control : {Locks, Protected, Hold})
            p.s[control] = pat().s[control];
        if (p.s[Hold])
            p.s[Seed] = pat().s[Seed];
        p.s[Num] = proc.meter / 100;
        p.s[Den] = proc.meter % 100;
        regenerate(p);
        const ScaleMap map(p.s);
        if (std::any_of(p.notes.begin(), p.notes.end(),
                        [&](Note n) { return n.pitch != map.nearest(n.pitch); })) {
            report("Unlock out-of-scale notes or protected bars first");
            return;
        }
        if (apply(p, true)) {
            preset = i;
            scroll = clamp(i / 3 - 8, 0, 2);
            report("Factory preset loaded");
        }
    }
    void menu(StringArray items, std::function<void(int)> cb, int checked = -1) {
        PopupMenu m;
        for (int i = 0; i < items.size(); i++)
            m.addItem(i + 1, items[i], true, i == checked);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(
                            Rectangle<int>(1, 1).withPosition(Desktop::getMousePosition())),
                        [safe = SafePointer<Panel>(this), cb](int r) {
                            if (safe && r) {
                                ScopedLock lock(safe->proc.state);
                                cb(r - 1);
                                safe->repaint();
                            }
                        });
    }
    void choose(int id, StringArray list) {
        menu(list, [this, id](int i) { change(id, i); }, pat().s[id]);
    }
    void presets() {
        StringArray list;
        int last = preset;
        if (last >= 0)
            list.add("Toggle favourite for " + name(last));
        std::vector<int> ids;
        for (int pass : {1, 0})
            for (int i = 0; i < 54; i++)
                if (favourites.contains(name(i)) == bool(pass)) {
                    list.add((pass ? "* " : "") + name(i));
                    ids.push_back(i);
                }
        menu(list, [this, ids, last](int i) {
            if (i || last < 0)
                factoryLoad(ids[i - (last >= 0 ? 1 : 0)]);
            else {
                auto n = name(last);
                if (favourites.contains(n))
                    favourites.removeString(n);
                else
                    favourites.add(n);
                prefs.getParentDirectory().createDirectory();
                report(prefs.replaceWithText(favourites.joinIntoString("\n"))
                           ? "Favourites updated"
                           : "Cannot save favourites");
            }
        });
    }
    void number(String title, int value, int low, int high, std::function<void(int)> cb) {
        auto *w = new AlertWindow(title, "Enter " + String(low) + " to " + String(high),
                                  MessageBoxIconType::NoIcon, this);
        w->addTextEditor("value", String(value));
        w->addButton("OK", 1, KeyPress(KeyPress::returnKey));
        w->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        w->enterModalState(
            true,
            ModalCallbackFunction::create([safe = SafePointer<Panel>(this), w, low, high, cb](int r) {
                if (!safe || !r)
                    return;
                ScopedLock lock(safe->proc.state);
                auto text = w->getTextEditorContents("value");
                auto v = text.getLargeIntValue();
                if (text.isEmpty() || !text.containsOnly("0123456789") || v < low || v > high)
                    safe->report("Invalid value");
                else
                    cb(int(v));
                safe->repaint();
            }),
            true);
    }
    void fitHarmony(Pattern p) {
        fitChords(p);
        if (apply(p, true))
            report("Fitted notes to chords");
    }
    void editChord(int bar) {
        ScaleMap map(pat().s);
        StringArray items;
        for (int i = 0; i < int(map.tones.size()); ++i)
            items.add(chordLabel(chordOn(map, i), true));
        menu(
            items,
            [this, bar](int degree) {
                auto p = pat();
                if (bar >= p.s.bars())
                    return;
                ScaleMap scale(p.s);
                // Freeze the full plan before editing one bar. Keep other bars intact.
                auto old = p;
                for (int j = 0; j < p.s.bars(); ++j)
                    p.chords[j] = chordAt(old, scale, j).degree;
                // Keep hidden bars when temporarily editing a shortened cycle.
                p.chordCycle = old.s[Harmony] == 2 ? max(old.chordCycle, p.s.bars()) : p.s.bars();
                p.chords[bar] = degree;
                p.s[Harmony] = 2;
                fitChords(p, bar);
                if (apply(p, true))
                    report("Updated chord in bar " + String(bar + 1));
            },
            chordAt(pat(), map, bar).degree);
    }
    void progression() {
        auto &p = pat();
        ScaleMap scale(p.s);
        StringArray items;
        for (int j = 0; j < p.s.bars(); j++)
            items.add("Bar " + String(j + 1) + "    " + chordLabel(chordAt(p, scale, j), true));
        menu(items, [this](int bar) { editChord(bar); });
    }
    void harmonyMenu() {
        menu(
            {"Off", "Auto", "Custom", "Edit progression...", "Fit melody to chords", "Chord weight..."},
            [this](int i) {
                if (i == 3) {
                    progression();
                    return;
                }
                if (i == 5) {
                    number("Chord weight", pat().s[Weight], 0, 100,
                           [this](int v) { change(Weight, v); });
                    return;
                }
                auto p = pat();
                if (i < 3)
                    p.s[Harmony] = i;
                if (!p.s[Harmony]) {
                    if (i == 4) {
                        report("Choose Auto or Custom harmony first");
                        return;
                    }
                    change(Harmony, 0);
                    return;
                }
                fitHarmony(p);
            },
            pat().s[Harmony]);
    }
    void advanced() {
        auto &s = pat().s;
        StringArray list{"Skin: " + skins[bank.skin],
                         "Random skin on open: " + String(bank.randomSkin ? "On" : "Off"),
                         "Live MIDI: " + String(bank.output ? "On" : "Off"),
                         "Output channel: " + String(bank.channel),
                         "Repeat song: " + String(bank.repeatSong ? "On" : "Off"),
                         "Enter seed",
                         "Copy seed",
                         "Custom scale",
                         "Chord progression",
                         "Chord weight: " + String(s[Weight]),
                         "Development: " + String(s[Development]),
                         "Subdivision",
                         "Phrase ending",
                         "Generation history",
                         "Follow transport: " + String(bank.follow ? "On" : "Off")};
        menu(list, [this](int i) {
            auto &set = pat().s;
            switch (i) {
            case 0:
                menu(skins, [this](int v) { bank.skin = v; }, bank.skin);
                break;
            case 1:
                bank.randomSkin ^= 1;
                break;
            case 2:
                bank.output ^= 1;
                proc.publish();
                break;
            case 3:
                number("Channel", bank.channel, 1, 16, [this](int v) {
                    bank.channel = v;
                    proc.publish();
                });
                break;
            case 4:
                bank.repeatSong ^= 1;
                proc.publish();
                break;
            case 5:
                number("Seed", set[Seed], 0, 2147483647, [this](int v) {
                    change(Seed, v);
                    pat().s[Hold] = 1;
                    run(false);
                });
                break;
            case 6:
                SystemClipboard::copyTextToClipboard(String(set[Seed]));
                break;
            case 7: {
                StringArray notes;
                for (int j = 0; j < 12; j++)
                    notes.add(String((set[Custom] >> j) & 1 ? "On  " : "Off  ") +
                              roots[(j + set[Key]) % 12]);
                menu(notes, [this](int j) {
                    int v = pat().s[Custom] ^ (1 << j);
                    if (!v)
                        report("Scale needs a pitch");
                    else
                        change(Custom, v);
                });
                break;
            }
            case 8:
                progression();
                break;
            case 9:
            case 10: {
                int id = i == 9 ? Weight : Development;
                number("Percent", set[id], 0, 100, [this, id](int v) { change(id, v); });
                break;
            }
            case 11:
                choose(Division, {"1/16", "1/8", "1/8 triplet", "Dotted 1/16", "1/16 triplet"});
                break;
            case 12:
                choose(Ending, {"Automatic", "Root", "Return", "Open"});
                break;
            case 14:
                bank.follow = !bank.follow;
                proc.controls();
                report(bank.follow ? "Armed for next transport start" : "Follow transport off");
                break;
            case 13: {
                StringArray entries;
                for (auto &b : history)
                    entries.add(genres[b.current().s[Genre]] + " / " + String(b.current().s[Seed]));
                if (entries.isEmpty())
                    report("History empty");
                else
                    menu(entries, [this](int j) {
                        if (j < int(history.size()))
                            apply(history[j].current(), true);
                    });
                break;
            }
            }
        });
    }
    double tempo() {
        double h = proc.hostBpm;
        return bank.host ? (h > 0 ? h : 120.) : bank.tempo;
    }
    bool writeMidi(File f) {
        auto data = midi(pat(), tempo(), bank.channel);
        if (f.replaceWithData(data.data(), data.size()))
            return true;
        report("Cannot write " + f.getFileName());
        return false;
    }
    void transfer(bool external) {
        auto dir = File::getSpecialLocation(File::tempDirectory).getChildFile("PlayBoy MIDI");
        dir.createDirectory();
        auto f = dir.getChildFile(Uuid().toString() + ".mid");
        if (!writeMidi(f))
            return;
        if (external)
            report(
                DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this)
                    ? "Drag started"
                    : "Drag failed - use Export");
        else
            report(copyFileList(f.getFullPathName().toWideCharPointer(),
                                getPeer() ? getPeer()->getNativeHandle() : nullptr)
                       ? "MIDI file copied"
                       : "Clipboard failed - use Export");
    }
    void file(int mode) {
        String ext = mode == 2 ? ".mid" : ".playboy";
        chooser = std::make_unique<FileChooser>(
            mode == 0   ? "Load bank"
            : mode == 1 ? "Save bank"
                        : "Export MIDI",
            File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Play Boy" + ext),
            "*" + ext);
        chooser->launchAsync(
            FileBrowserComponent::canSelectFiles |
                (mode ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                      : FileBrowserComponent::openMode),
            [safe = SafePointer<Panel>(this), mode, ext](const FileChooser &c) {
                auto f = c.getResult();
                if (!safe || f == File{})
                    return;
                auto &self = *safe.getComponent();
                ScopedLock lock(self.proc.state);
                if (mode == 2) {
                    if (self.writeMidi(f.withFileExtension(ext)))
                        self.report("MIDI exported");
                } else if (mode == 1)
                    self.report(self.bank.save()->writeTo(f.withFileExtension(ext)) ? "Saved bank"
                                                                                    : "Save failed");
                else {
                    Bank next;
                    auto x = parseXML(f);
                    if (!x || !next.read(*x)) {
                        self.report("Invalid bank");
                        return;
                    }
                    self.remember();
                    self.bank = next;
                    self.proc.publish();
                    self.sync(true);
                    self.report("Loaded bank");
                }
            });
    }
    void action(int i) {
        auto p = pat();
        if (i == Delete && roll.selection.empty()) {
            report("Select notes first");
            return;
        }
        if (i == RepeatPhrase && (p.notes.empty() || p.notes.front().start >= p.s.bar())) {
            report("Repeat needs notes in bar 1");
            return;
        }
        transform(p, Action(i), roll.grid, roll.selection);
        if (p.notes == pat().notes) {
            report("No change - check selection, grid or locks");
            return;
        }
        apply(p);
    }
    Rectangle<int> hover, pressed;
    void mouseMove(const MouseEvent &e) override {
        Rectangle<int> target;
        int knob = -1;
        for (const auto &b : buttons)
            if (b.r.contains(e.getPosition())) {
                target = b.r;
                knob = b.knob;
                break;
            }
        if (hover == target)
            return;
        repaint(hover.expanded(3));
        hover = target;
        repaint(hover.expanded(3));
        setMouseCursor(hover.isEmpty() ? MouseCursor::NormalCursor
                       : knob >= 0     ? MouseCursor::UpDownResizeCursor
                                       : MouseCursor::PointingHandCursor);
    }
    void mouseExit(const MouseEvent &) override {
        repaint(hover.expanded(3));
        hover = {};
    }
    void mouseUp(const MouseEvent &e) override {
        repaint(pressed.expanded(3));
        pressed = {};
        drag = -1;
        dragFile = false;
        mouseMove(e);
    }
    void paint(Graphics &g) override {
        ScopedLock lock(proc.state);
        buttons.clear();
        auto &s = pat().s;
        int accent = colors[bank.skin];
        roll.accent = ink(accent);
        constexpr int green = 0x54e8b5, panel = 0x252631;
        auto metal = [&](Rectangle<int> r, int rgb, float radius) {
            auto c = ink(rgb);
            g.setColour(ink(0x10131f));
            g.fillRoundedRectangle(r.expanded(1).translated(0, 1).toFloat(), radius);
            ColourGradient grad(c.brighter(.34f), 0, float(r.getY()), c.darker(.32f), 0,
                                float(r.getBottom()), false);
            grad.addColour(.48, c);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(r.toFloat(), radius);
            g.setColour(Colours::white.withAlpha(.3f));
            g.drawRoundedRectangle(r.reduced(1).toFloat(), radius, 1);
        };
        auto button = [&](int x, int y, int w, int h, String title, Fn fn, int rgb = 0, int knob = -1) {
            Rectangle<int> r{x, y, w, h};
            auto face = r.translated(0, pressed == r ? 2 : 0);
            if (rgb == green) {
                g.setColour(ink(green).withAlpha(.22f));
                g.fillRoundedRectangle(r.expanded(2).toFloat(), 7);
            }
            metal(face, rgb ? rgb : accent, 5);
            if (hover == r || pressed == r) {
                g.setColour(pressed == r ? Colours::black.withAlpha(.2f)
                                         : Colours::white.withAlpha(.12f));
                g.fillRoundedRectangle(face.toFloat(), 5);
                g.setColour(ink(0xf1f2f6));
                g.drawRoundedRectangle(face.toFloat(), 5, 1);
            }
            label(g, title, face.reduced(3), h > 36 ? 16 : 13, rgb == green ? 0x10131f : 0xf1f2f6);
            buttons.push_back({r, fn, knob});
        };
        metal(getLocalBounds(), 0xb8bbc5, 11);
        for (int x : {10, 1190})
            for (int y : {10, 790}) {
                g.setColour(ink(0x545563));
                g.fillEllipse(float(x - 4), float(y - 4), 8, 8);
                g.setColour(ink(0xc0c2ce));
                g.drawLine(x - 2, y + 2, x + 2, y - 2);
            }
        Path crown;
        crown.startNewSubPath(25, 25);
        crown.lineTo(39, 36);
        crown.lineTo(50, 15);
        crown.lineTo(61, 36);
        crown.lineTo(75, 25);
        crown.lineTo(68, 54);
        crown.lineTo(32, 54);
        crown.closeSubPath();
        ColourGradient gold(ink(0xffefae), 0, 15, ink(0xa66411), 0, 54, false);
        gold.addColour(.55, ink(0xe8b541));
        g.setGradientFill(gold);
        g.fillPath(crown);
        g.setColour(ink(0x714c14));
        g.strokePath(crown, PathStrokeType(2));
        g.setColour(ink(0xffdf81));
        g.drawLine(33, 49, 67, 49, 2);
        for (float x : {40.f, 50.f, 60.f}) {
            g.setColour(ink(0x794506));
            g.fillEllipse(x - 2, 40, 4, 4);
        }
        label(g, "PLAY BOY", {81, 9, 202, 44}, 43, 0x111321);
        label(g, "PLAY BOY", {80, 7, 202, 44}, 43, 0xeeeeff);
        label(g, "MIDI MELODY GENERATOR  /  VST3", {74, 51, 213, 16}, 12, panel);
        button(
            292, 21, 84, 36, "SIZE " + String(juce::roundToInt(getParentWidth() / 12.0)) + "%",
            [this] { chooseWindowSize(); }, 0x4149a8);
        label(g, preset < 0 ? "FACTORY PRESETS" : "LAST FACTORY PRESET", {400, 3, 178, 16}, 11, panel);
        button(383, 21, 28, 36, "<", [this] { factoryLoad(preset < 0 ? 53 : (preset + 53) % 54); });
        button(
            417, 21, 145, 36,
            preset < 0 ? String("Browse presets")
                       : (favourites.contains(name(preset)) ? "* " : "") + name(preset),
            [this] { presets(); }, panel);
        button(568, 21, 28, 36, ">", [this] { factoryLoad((preset + 1) % 54); });
        metal({611, 18, 255, 42}, panel, 6);
        label(g, "MIDI OUT", {630, 20, 65, 38}, 12);
        g.setColour(ink(led ? green : bank.output ? 0xe8b541 : 0x565964));
        g.fillEllipse(620, 34, 9, 9);
        label(g, genres[s[Genre]], {697, 20, 162, 38}, 15);
        label(g, "Create the melody. Play it your way.", {610, 62, 258, 15}, 12, panel);
        button(881, 21, 83, 36, "SAVE", [this] { file(1); });
        button(971, 21, 83, 36, "LOAD", [this] { file(0); });
        button(1061, 21, 116, 36, "SETTINGS", [this] { advanced(); });
        metal({13, 80, 166, 601}, panel, 10);
        metal({187, 80, 822, 163}, panel, 10);
        metal({1016, 80, 171, 601}, panel, 10);
        button(22, 92, 148, 58, "GENERATE", [this] { run(); }, green);
        button(22, 159, 148, 48, "REGENERATE SIMILAR", [this] { action(Similar); });
        button(22, 216, 148, 48, "COPY MIDI", [this] { transfer(false); });
        button(22, 273, 148, 48, "EXPORT MIDI", [this] { file(2); });
        button(22, 330, 148, 48, "DRAG MIDI", [this] {
            dragFile = true;
            report("Drag from button to host");
        });
        label(g, "BAR LENGTH", {22, 390, 148, 20});
        for (int i = 0; i < 3; i++)
            button(
                22 + 51 * i, 414, 46, 32, String(4 << i), [this, i] { run(false, i); },
                s[Bars] == i ? green : 0);
        label(g, "MODE", {22, 456, 148, 20});
        for (int i = 0; i < 2; i++)
            button(
                22 + i * 76, 480, 72, 33, i ? "SONG" : "LOOP", [this, i] { change(Song, i); },
                s[Song] == i ? green : 0);
        label(g, "PATTERN SLOTS", {22, 526, 148, 20});
        for (int i = 0; i < 8; i++)
            button(
                22 + 38 * (i % 4), 550 + 40 * (i / 4), 33, 34, String::charToString('A' + i),
                [this, i] {
                    bank.slot = i;
                    proc.publish();
                    sync(true);
                    report("Pattern " + String::charToString('A' + i));
                },
                bank.slot == i ? green : 0);
        for (int i = 0; i < 11; i++) {
            g.setColour(ink(0x10131f));
            g.fillRoundedRectangle(30.f + i * 12, 643, 6, 22, 3);
        }
        int col = 0;
        auto selector = [&](String title, int id, StringArray values, int w) {
            int x = 196 + col;
            label(g, title, {x, 86, w, 18}, 12);
            button(x, 106, w, 28, values[s[id]], [this, id, values] { choose(id, values); }, 0x10131f);
            col += w + 5;
        };
        selector("MOOD", Mood, moodsList, 122);
        selector("KEY", Key, roots, 70);
        selector("SCALE", Scale, scales, 139);
        selector("MELODY STYLE", Style, styles, 145);
        label(g, "TEMPO", {692, 86, 104, 18}, 12);
        button(
            692, 106, 104, 28, bank.host ? "HOST" : String(bank.tempo) + " BPM",
            [this] {
                menu({"Host", "Manual"}, [this](int i) {
                    if (!i) {
                        bank.host = 1;
                        proc.controls();
                    } else
                        number("BPM", bank.tempo, 40, 240, [this](int v) {
                            bank.host = 0;
                            bank.tempo = v;
                            proc.controls();
                        });
                });
            },
            0x10131f);
        auto knob = [&](int x, int y, int w, int id, String title, int val, int maximum, int d) {
            Rectangle<int> r{x, y, w, d + 39};
            label(g, title, {x, y, w, 17}, 12);
            int cx = r.getCentreX(), cy = y + 19 + d / 2;
            if (r == hover || r == pressed) {
                g.setColour(ink(0x54e8b5));
                g.drawEllipse(cx - d * .61f, cy - d * .61f, d * 1.22f, d * 1.22f, 1.f);
            }
            metal({cx - d / 2, cy - d / 2, d, d}, 0x8d919f, d / 2.f);
            float a = 4.8f * val / maximum - 2.4f;
            Path arc;
            arc.addCentredArc(cx, cy, d * .56f, d * .56f, 0, -2.4f, 2.4f, true);
            g.setColour(ink(0x10131f));
            g.strokePath(arc, PathStrokeType(3));
            arc.clear();
            arc.addCentredArc(cx, cy, d * .56f, d * .56f, 0, -2.4f, a, true);
            g.setColour(ink(accent).brighter(.6f));
            g.strokePath(arc, PathStrokeType(2));
            g.setColour(ink(accent));
            g.drawLine(cx, cy, cx + std::sin(a) * d * .44f, cy - std::cos(a) * d * .44f, 4);
            label(g, String(val) + (maximum == 100 ? "%" : ""), {x, y + d + 21, w, 16}, 12);
            buttons.push_back({r, [] {}, id});
        };
        for (int i = 0; i < 8; i++)
            knob(195 + 76 * i, 145, 76, Swing + i,
                 StringArray{"Swing", "Complexity", "Density", "Octave", "Humanize", "Motif repeat",
                             "Syncopation", "Rest"}[i],
                 s[Swing + i], i == 3 ? 8 : 100, 47);
        button(813, 91, 183, 29, "Harmony / " + StringArray{"Off", "Auto", "Custom"}[s[Harmony]],
               [this] { harmonyMenu(); });
        button(813, 127, 183, 29,
               "Locks  " + String(int(std::bitset<7>(s[Locks]).count())) + "     Bars  " +
                   String(int(std::bitset<16>(s[Protected]).count())),
               [this] {
                   StringArray items{"Notes", "Rhythm", "Motif",    "Key",
                                     "Scale", "Octave", "Velocity", "Clear protected bars"};
                   for (int i = 0; i < 7; i++)
                       if (pat().s[Locks] & (1 << i))
                           items.set(i, "Locked: " + items[i]);
                   menu(items, [this](int i) {
                       if (i == 7)
                           change(Protected, 0);
                       else
                           change(Locks, pat().s[Locks] ^ (1 << i));
                   });
               });
        button(
            813, 163, 183, 29, "Seed  " + String(s[Seed]),
            [this] {
                number("Seed", pat().s[Seed], 0, 2147483647, [this](int v) {
                    change(Seed, v);
                    run(false);
                });
            },
            0x10131f);
        button(813, 199, 86, 30, "Hold", [this] { change(Hold, !pat().s[Hold]); }, s[Hold] ? green : 0);
        button(905, 199, 91, 30, "Random", [this] {
            change(Seed, Random::getSystemRandom().nextInt(2147483647));
            run(false);
        });
        button(192, 250, 42, 26, "-", [this] {
            roll.zoom = max(1, roll.zoom / 2);
            roll.offset = min(roll.offset, pat().s.length() - pat().s.length() / roll.zoom);
        });
        button(240, 250, 42, 26, "+", [this] { roll.zoom = min(16, roll.zoom * 2); });
        button(288, 250, 60, 26, "FIT", [this] { roll.fit(); });
        static constexpr std::array<int, 6> steps{1, 120, 240, 320, 480, 960};
        static const StringArray grids{"Free", "1/32", "1/16", "1/8 triplet", "1/8", "1/4"};
        int currentGrid = int(std::find(steps.begin(), steps.end(), roll.grid) - steps.begin());
        button(354, 250, 116, 26, "Grid  " + grids[currentGrid], [this, currentGrid] {
            menu(
                grids,
                [this](int i) {
                    roll.grid = steps[i];
                    roll.repaint();
                },
                currentGrid);
        });
        button(
            476, 250, 114, 26, "Scale snap", [this] { roll.snap = !roll.snap; }, roll.snap ? green : 0);
        button(596, 250, 104, 26, "Select all", [this] {
            for (int i = 0; i < int(pat().notes.size()); i++)
                roll.selection.insert(i);
        });
        button(706, 250, 129, 26, "EDIT / MORE",
               [this] { menu(toolsList, [this](int i) { action(i); }); });
        button(841, 250, 163, 26, "HISTORY", [this] {
            StringArray entries;
            for (auto &b : history)
                entries.add(String(b.current().s[Seed]));
            if (entries.isEmpty())
                report("History empty");
            else
                menu(entries, [this](int j) {
                    if (j < int(history.size()))
                        apply(history[j].current(), true);
                });
        });
        label(g, "GENRE BANK", {1024, 88, 155, 20}, 14);
        button(1025, 114, 153, 22, "Scroll up", [this] { scroll = max(0, scroll - 1); }, 0x4149a8);
        for (int i = 0; i < 16; ++i) {
            int id = i + scroll;
            Rectangle<int> row{1025, 142 + i * 31, 153, 28};
            bool chosen = s[Genre] == id;
            if (chosen)
                metal(row, accent, 4);
            else {
                g.setColour(ink(row == hover ? 0x393950 : 0x171924));
                g.fillRoundedRectangle(row.toFloat(), 4);
            }
            label(g, String(id + 1).paddedLeft('0', 2), row.withWidth(27), 11,
                  chosen ? 0xffffff : 0xa8a4d5);
            g.setColour(ink(0xf1f2f6));
            g.setFont(Font(FontOptions(13, Font::bold)));
            g.drawFittedText(genres[id], row.withTrimmedLeft(29).withTrimmedRight(4),
                             Justification::centredLeft, 1);
            buttons.push_back({row, [this, id] { change(Genre, id); }, -1});
        }
        button(1025, 642, 153, 26, "Scroll down", [this] { scroll = min(2, scroll + 1); }, 0x4149a8);
        metal({191, 570, 813, 39}, panel, 6);
        button(
            197, 575, 83, 28, "PIANO",
            [this] {
                bank.power ^= 1;
                proc.controls();
            },
            bank.power ? green : 0);
        metal({290, 575, 28, 28}, 0x8d919f, 14);
        float angle = 4.8f * bank.volume / 100 - 2.4f;
        g.setColour(ink(green));
        g.drawLine(304, 589, 304 + std::sin(angle) * 12, 589 - std::cos(angle) * 12, 3);
        label(g, "Vol " + String(bank.volume), {320, 575, 60, 28});
        buttons.push_back({{285, 575, 95, 28}, [] {}, Count});
        button(
            387, 575, 173, 28, "PLAY PREVIEW", [this] { proc.command = 1; },
            proc.cursor >= 0 ? green : 0);
        button(567, 575, 97, 28, "STOP", [this] { proc.command = 2; });
        button(
            671, 575, 155, 28, "AUDITION", [this] { roll.audition = !roll.audition; },
            roll.audition ? green : 0);
        button(
            833, 575, 165, 28, "MIDI PANIC",
            [this] {
                proc.keys.allNotesOff(0);
                proc.command = 2;
            },
            0x963c56);
        for (int i = 0; i < 11; i++)
            button(17 + 83 * i, 694, 78, 50, toolsList[i], [this, i] { action(i); });
        button(931, 694, 78, 50, "UNDO", [this] { restore(true); }, panel);
        button(1014, 694, 78, 50, "REDO", [this] { restore(false); }, panel);
        button(
            1097, 694, 84, 50, "RESET",
            [this] {
                Pattern p;
                generate(p);
                apply(p, true);
            },
            panel);
        metal({16, 757, 1168, 31}, 0x10131f, 5);
        auto field = [&](int x, int w, String title, int color = 0xf1f2f6) {
            label(g, title, {x + 2, 759, w - 4, 26}, 13, color);
            g.setColour(ink(0x383a50));
            g.drawVerticalLine(x + w, 763, 782);
        };
        field(20, 65, "v1.0.0", 0xb8bbc5);
        field(85, 153, genres[s[Genre]]);
        field(238, 110, String(s.bars()) + " bars  " + String(s[Num]) + "/" + String(s[Den]));
        field(348, 70, s[Song] ? "SONG" : "LOOP");
        field(418, 88, String(int(pat().notes.size())) + " notes");
        field(506, 116, String(tempo(), 1) + " BPM");
        field(622, 340, status, status.startsWith("Blocked") ? 0xe8b541 : green);
        label(g,
              (bank.output ? "MIDI CH " + String(bank.channel) : String("MIDI OFF")) + "   /   " +
                  String(proc.sent.load()) + " events",
              {964, 759, 213, 26}, 13, bank.output ? green : 0xb8bbc5);
    }
    void mouseDown(const MouseEvent &e) override {
        ScopedLock lock(proc.state);
        drag = -1;
        dragFile = false;
        for (auto b : buttons)
            if (b.r.contains(e.getPosition())) {
                pressed = b.r;
                drag = b.knob;
                if (drag >= 0) {
                    remember();
                    initial = drag == Count ? bank.volume : pat().s[drag];
                }
                b.click();
                repaint();
                break;
            }
    }
    void mouseDrag(const MouseEvent &e) override {
        ScopedLock lock(proc.state);
        if (dragFile && e.getDistanceFromDragStart() > 5) {
            dragFile = false;
            transfer(true);
        }
        if (drag < 0)
            return;
        int value = clamp(initial - e.getDistanceFromDragStartY() / (drag == Octave ? 10 : 1), 0,
                          drag == Octave ? 8 : 100);
        if (drag == Count) {
            bank.volume = value;
            proc.controls();
        } else if (drag == Octave && (pat().s[Locks] & Register))
            report("Octave locked");
        else {
            pat().s[drag] = value;
            roll.view.s = pat().s;
            report("Generate to apply");
        }
        repaint();
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) override {
        if (e.x > 1015) {
            scroll = clamp(scroll + (w.deltaY < 0 ? 1 : -1), 0, 2);
            repaint();
        }
    }
};
class Editor final : public AudioProcessorEditor {
    Panel panel;
    void fitScreen(int preference) {
        const auto &displays = Desktop::getInstance().getDisplays();
        auto *display = isShowing() ? displays.getDisplayForRect(getScreenBounds())
                                    : displays.getDisplayForPoint(Desktop::getMousePosition());
        auto area = display ? display->userArea : Rectangle<int>(1200, 800);
        auto percent = editorSize::initialPercent(area.getWidth(), area.getHeight(), preference);
        setSize(percent * 12, percent * 8);
    }

  public:
    Editor(Processor &p) : AudioProcessorEditor(p), panel(p) {
        addAndMakeVisible(panel);
        panel.setSize(1200, 800);
        setResizable(true, true);
        setResizeLimits(600, 400, 2400, 1600);
        getConstrainer()->setFixedAspectRatio(1.5);
        panel.resizeWindow = [this](int percent) {
            if (percent)
                setSize(12 * percent, 8 * percent);
            else
                fitScreen(0);
        };
        fitScreen(panel.sizePreference.loadFileAsString().getIntValue());
    }
    void resized() override {
        panel.setTransform(AffineTransform::scale(getWidth() / 1200.f, getHeight() / 800.f));
        panel.repaint();
    }
};
AudioProcessorEditor *Processor::createEditor() {
    return new Editor(*this);
}
} // namespace pb
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() {
    return new pb::Processor();
}
