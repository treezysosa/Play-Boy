# PLAY BOY 1.0.0

**Create the melody. Play it your way.**

Windows 10/11 x64 VST3 instrument with a local MIDI generator and a synthesized preview piano. Normal use requires no network connection, account or external model. This repository contains development source. Check the Windows workflow for the build result on your specific revision. FL Studio compatibility and installer behaviour require hands-on validation.

## Install and try it

1. In a successful **Windows VST3** workflow, download and extract **PlayBoy-Windows-x64**. Close the DAW. Run the unsigned installer if you trust the build, or copy the entire PLAY BOY.vst3 bundle to the system Common Files VST3 folder. Keep the directory structure intact.
2. In FL Studio, open Options → Manage plugins → Find installed plugins. Add PLAY BOY as a generator. Keep audio processing enabled while previewing.
3. Choose a genre on the right. Set mood, root, scale and style. Choose Loop or Song. Selecting a bar length generates immediately. Other musical settings take effect on Generate. Existing notes stay editable while you set up a different sound.
4. Click Generate, then Play Preview. Loop repeats until Stop. Song plays once unless Settings → Repeat song is on. The host clock supplies tempo, with a 120 BPM fallback. Manual accepts 40–240 BPM. Preview starts at the beginning of the pattern independently of the host play position. Stopping or seeking the host cancels active preview by default. Settings → Follow transport starts the phrase from its beginning when the host starts or seeks. It does not seek within the phrase. In this mode closing the editor leaves playback running. Stop or Panic holds until the next start or seek. Missing host clock fields revert to 120 BPM and 4/4. Meter changes apply on generation.
5. Edit the notes, use Regenerate Similar for a small pitch variation or select another of the eight slots. Switching slots stops the sequence.
6. Click Export MIDI, save a .mid, then open the target instrument's Piano Roll in FL Studio and use its File → Import MIDI file command. Choose the melody track. This works without routing audio from PLAY BOY. Use the same procedure for FLEX, Serum, Omnisphere or any other instrument that receives Piano Roll notes. Check the project tempo and clip length after import because a host can ignore tempo events or trim trailing silence.

### Transfer options

Export writes a single-track type 0 Standard MIDI File at 960 ticks per quarter note. Events use the selected MIDI channel. Note-offs precede new attacks at equal times. The end-of-track event includes intentional trailing rests. The file holds a tempo snapshot and one meter, with no accompaniment or preview audio.

Copy MIDI places a Unicode file list (CF_HDROP) on the Windows clipboard. Paste into Explorer or another file destination. Direct paste into a DAW piano roll depends on its clipboard formats. Drag MIDI starts a JUCE external file drag once the pointer moves. A successful drag start does not verify that the destination imported the file. Use Export if either transfer fails. Temporary files stay under %TEMP%/PlayBoy MIDI so clipboard references survive editor closure. Delete them when no longer needed.

### Live routing

Live output starts disabled. Under Settings, enable Live MIDI and select a channel from 1–16. Start preview. In hosts with VST3 event routing, connect the instrument's MIDI output to the receiving instrument's MIDI input. In FL Studio check the wrapper's MIDI output port and match it to the destination wrapper's input port if both are exposed. Native instruments may lack this route. Use file import when no event route is available. Mute Piano if you want only the destination instrument. Avoid feeding the output back to the generator.

JUCE 8.0.6 supports a stereo synth with an event output bus. Its VST3 client forwards events only when the bus is enabled and the host supplies an output event list. Amber indicates enabled output and green indicates recent events submitted to JUCE. The counter measures generated messages handed to the processor buffer, without confirming delivery to the host. Incoming keyboard notes audition locally. Panic clears voices and releases tracked outgoing notes on the next processed block. A host that suspends processing or unloads without another block must handle outstanding notes itself.

## Editor

PLAY BOY opens at 70% (840 × 560 logical pixels) or smaller when the desktop has less room. Click **SIZE** next to the logo to choose **Auto fit** or a preset from 50% to 100%. Try 60% (720 × 480) if FL Studio clips the bottom. This scales the entire editor, including the keyboard and footer. The piano roll + and − controls still zoom only the timeline.

The SIZE menu saves your preference locally under %APPDATA%/PLAY BOY/EditorSize.txt. Opening on a smaller desktop can temporarily limit that preference to leave room for the host. Auto fit uses the current display when selected. The corner handle still supports manual resizing from 600 × 400 to 2400 × 1600. Dragging does not replace your saved menu preference.

- Drag knobs vertically. Piano volume and power affect only local audio. The keyboard plays velocity-sensitive notes. The audition toggle controls roll clicks.
- Click an empty grid cell to insert. Click a note to select it. Shift-click toggles group membership. Drag the body to move or the right edge to change length. Alt-drag anywhere on a short note to resize. Drag a velocity stem to set the selection's velocity. Right-click a note to delete. Click a bar number to protect or release that bar.
- Scroll for pitch, Shift-scroll or use horizontal scrolling for time after zooming. Fit resets the horizontal view and frames the pitches. Grid values are ticks. Free uses one tick. Scale snap governs inserted and moved pitches. Quantize snaps starts. Duplicate adds a copy one grid interval later. Same-pitch overlaps are trimmed at the next onset.
- Bottom tools apply to selected notes or the phrase when selection is empty. Delete requires a selection. Edit / More adds inversion around the first pitch, upward transposition, grid displacement, alternating-bar responses, interval expansion, length variation, octave jumps, contrasting second half, quantization, duplication and reversal. Repeat motif uses bar one. Simpler drops alternating notes. Complex splits notes. Reset replaces the current pattern with defaults.
- Notes, rhythm, velocity and octave locks protect the ordered pitch, onset/duration, velocity and pitch-register sequences. They can constrain note count during regeneration. Motif protects bar one. Protected bars use note start positions. Key and scale locks prevent changing those settings. Incompatible edits are rejected as a whole. Unlock before shortening protected material. Loading a whole bank and undo/redo restore their own locks.
- A–H hold independent notes, meter, seed, harmony and musical settings. Save and Load use .playboy XML banks and include global controls. DAW state uses the same schema. Editor history retains 20 generations and up to 48 undo snapshots for the current editor session. Factory favourites are local to the Windows user. Use the preset menu to toggle the last chosen factory preset. Settings provides ten skins and optional random selection on editor open.

## Musical model

The 18 profiles in src/Music.h each have Pulse, Hook and Orbit starting presets. Profiles combine a repeating 16-step accent mask with gate, activity, repetition, contour, register, development, chord preference, dynamics, breath and leap biases. Custom starts with neutral biases. All profiles share the same musical controls.

Patterns last 4, 8 or 16 bars in the meter sampled on generation, defaulting to 4/4. Each bar contains 3840 × numerator ÷ denominator ticks. Melody and rests share this fixed span. The opening bar supplies motif steps. Four-bar sections introduce an answer, contrast and return as space allows. Song increases development and sustains the closing pitch. Loop favours motif reuse. Ending can target the tonic, first note or an open ending.

| Control | Effect |
| --- | --- |
| Density and rest | Density sets step activity before genre and mood biases. Rest removes candidates. Zero density or 100% rest gives silence. |
| Swing and syncopation | Swing delays alternating subdivisions by up to a third of a step. Syncopation shifts probability away from quarter beats. |
| Complexity and octave | Complexity expands scale-degree jumps. Octave sets the home register before genre and contour offsets. |
| Humanize | Adds up to 50 ticks of delay and increases velocity spread. |
| Motif repeat and development | Reuse opening-bar decisions or favour section changes. Style and song settings bias the balance. |
| Subdivision | Straight sixteenths or eighths, eighth or sixteenth triplets, or dotted sixteenths. Independent of the editing grid. |
| Harmony and chord weight | Off, Auto or Custom. With harmony enabled, the first attack of a bar and notes on beat positions target the active chord. Weight controls how often other attacks do the same. At 100% all generated pitches target chord tones with Automatic ending. Only melody notes are emitted. |
| Mood and style | Mood changes arc, pace, velocity, leap range and tension. Styles alter contour, attack rate, repetition, duration or degree selection. Counter uses contrary motion with optional harmony. Without harmony it gives a complementary phrase. |
| Seed | Generate advances the seed unless Hold is enabled. Enter a seed for immediate generation. Random chooses a new seed and generates immediately. Hold before generating to reuse it. Reproduction requires matching version, meter, settings and any locked source material. |

The melodic minor scale uses ascending intervals in both directions. User Scale uses relative semitones from the current root. Toggle pitches in Settings → Custom scale, then choose User Scale. At least one pitch must remain. Changing the key immediately transposes the existing pattern by the shortest root interval. Changing the scale remaps existing pitches and refits beat accents when harmony is enabled. Undo restores the previous pattern. Locks can block a change. When intentionally editing chromatic notes with scale snap off, use Fit melody to chords to return to the selected scale.

## Working with chords

1. Choose a key and scale, select Harmony > Auto and use the Automatic phrase ending. Generate a phrase. The bar ruler displays each chord in green. The automatic plan uses scale-based chord functions, with a repeating four-bar cycle for loops and a return to the home chord at the end of songs. Changing the seed may change the harmony. Hold the seed for consistent results.
2. Click a chord name to see the available chords and their individual pitches. Right-click and hold the name to audition that chord on the local piano. The number beside it still protects the bar. Harmony > Edit progression offers the same choices when the labels are small.
3. Changing one chord captures the progression as Custom and fits that bar's accents. Edit up to 16 bars independently. Shorter custom cycles repeat when the pattern is extended. A saved four-degree bank from an earlier version continues to repeat every four bars.
4. Choose Harmony > Fit melody to chords to correct an existing line without generating new attacks. Try moderate chord weight for passing tones, or 100% for strict chord membership. Explicit Root and Return endings override chord targeting for the last note. The generator favours nearby chord inversions and shortens overlapping notes at the next attack or bar boundary. Existing locked notes keep their original values.
5. Export MIDI to transfer the melody alone. The chord labels guide the line and allow individual audition. No chord accompaniment is mixed into preview or export. With unusual scales a missing chord tone is omitted. The label (set) identifies a voicing without a standard triad name. The menu lists its exact pitches.

Existing saved MIDI is restored as written. Regenerating an older seed uses the revised engine and may yield a different phrase.

## Build and test

Install Visual Studio 2022 Desktop development with C++, a Windows SDK, CMake 3.22+ and Inno Setup 6. Configure with network access for the hash-pinned JUCE 8.0.6 archive or set FETCHCONTENT_SOURCE_DIR_JUCE to a verified local checkout. The installer script assumes the default fetched location.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" installer.iss
```

The VST3 bundle goes under build/PlayBoy_artefacts/Release/VST3 and the installer under Output. For isolated C++ music tests use a separate build directory with -DENGINE_ONLY=ON. This does not produce a plugin. The additional Windows processor test checks bank restoration, sample offsets, muted MIDI output, song boundaries and bypass releases.

Before release, scan in FL Studio on both Windows versions, verify 100/150/200% display scaling, compare the exported file against edited notes and trailing rests, test drag and clipboard destinations, and monitor live note-offs across Stop, bypass, seek, preset changes, panic and unload. Test project reopen, installation and uninstall on clean systems. Validate the bundle with a VST3 validator. These manual checks are separate from CI.

The VST3Routing test loads the compiled bundle into a JUCE VST3 host. It checks channel 11 output alongside stereo audio, velocity, sample offsets and stop. The hosted Windows CI runner also checks CF_HDROP with a Unicode file path. This test replaces the clipboard and is excluded from normal local builds.

### FL Studio verification procedure

1. Record the FL Studio build, Windows version, audio driver, sample rate and buffer size. Scan the complete VST3 folder. Open PLAY BOY, enable Hold and record the seed.
2. At 120 BPM in 4/4, generate eight bars. Verify a 16-second loop. At 90 BPM verify approximately 21.33 seconds. Switch to Song and check the preview stops. Switch to 7/8, regenerate and verify 28 quarter notes.
3. Export a phrase ending in a rest. Import into FLEX and compare pitch, velocity, release times and the final rest. Try Copy into Explorer, then drag separately from PLAY BOY to the intended target. Record which destinations accept each operation.
4. With an external VST instrument, match the wrapper ports when available. Enable Live MIDI and Follow transport. Listen first with both instruments, then mute Piano. Check the external instrument continues. Change channels, stop, seek, bypass, switch patterns and hit Panic during long notes. Check that notes release on the old channel.
5. Save and reopen the project. Confirm all eight slots, custom scale, locks, routing preferences and the edited pattern survive. Record failures separately from the JUCE host test.

## Distribution

JUCE modules are dual licensed under AGPLv3 and commercial terms. Review [JUCE 8.0.6 licensing](https://github.com/juce-framework/JUCE/blob/8.0.6/LICENSE.md), bundled module notices, VST3 SDK terms and Inno Setup licensing before distributing. Choose a compatible licence and satisfy its source and notice obligations or obtain the necessary commercial rights. No commercial licence, signing identity or redistribution grant is supplied here. The piano uses procedural synthesis without sample assets.

The hosted Windows workflow also installs the built package on a clean disposable runner, compares both installed bundle files against the build using SHA-256, runs the JUCE routing test against the installed plugin and checks that uninstall removes the bundle. This covers the Windows Server runner image. Consumer Windows 10/11 and FL Studio still require the checks above. The installer is unsigned.

## Performance and test scope

PlaybackStress exercises all 18 genre profiles at 44.1, 48 and 96 kHz with 64, 257 and 1024 sample buffers. It checks event order, MIDI channels, loop transitions, peak bounds, finite stereo audio and note releases after stopping. The Windows log reports elapsed callback time as a percentage of simulated audio duration. This average excludes the DAW, audio driver and UI. It cannot predict individual missed deadlines or system-wide CPU usage. Playback also checks audio device restart and renders the editor at twelve sizes from 600 × 400 to 2400 × 1600. The engine suite varies each genre, mood and style independently while holding seed and other inputs constant. Distinct output is a regression check. Musical quality still calls for listening in context.

### Project reopen and import checks

The Windows VST3Routing test saves host state, destroys the first plugin instance, restores the state in a new instance, compares all eight slots and global settings, and checks audio and MIDI after reopening. MidiReadback uses the JUCE file parser with automatic note repair disabled. Its 648 cases cover all presets, phrase lengths, modes and both 4/4 and 7/8. It checks pitches, velocities, lengths, start ticks, channel, tempo, meter and the exact end marker, including silent patterns.

For an FL Studio comparison, save a fresh project with a different pattern in A and G, an empty H, a protected bar and a custom scale. Leave G selected. Export G before closing. Reopen the project and confirm that the selected slot, notes, locks, scale, empty slot and routing survive. Export G again at the same tempo. Compare the two files in PowerShell with `Get-FileHash .\before.mid, .\after.mid`. Matching hashes confirm identical exports. Import into an empty FLEX Piano Roll and check the notes and final rest separately. Record the FL Studio version and project timebase if the host rounds note positions. The automated JUCE checks cannot establish FL Studio's project or import behaviour.

### Reading the editor

The header shows the last factory preset chosen in this editor session. An asterisk marks a favourite. The genre display shows the current slot's genre independently. The footer displays the pattern meter, transport mode, note count, tempo, status and outgoing channel. The MIDI counter represents events sent to the host buffer.

The grid selector uses musical divisions. Free removes subdivision lines and allows single-tick timing edits. Beat and bar markers remain visible. Gold columns are protected bars. Zoom in to see pitch names on notes with enough space. Drag a velocity stem to adjust it. The build archive includes Windows snapshots from 600 to 2400 pixels wide for layout review.

### Register and editing boundaries

When a requested octave would exceed MIDI pitch limits, the engine shifts the entire phrase by the smallest whole-octave adjustment that fits. This preserves relative intervals and pitch classes. Extremely wide custom scales can require additional octave shifts on individual notes. Existing saved notes stay intact. Regenerating earlier seeds at extreme octaves can produce different pitches after this correction.

Quantize uses the last valid grid point if the nearest point would be the exclusive phrase end. Same-pitch collisions still follow the existing overlap rule. Repeat motif reads the first bar even when locked, skips protected destinations and leaves the pattern alone if bar one is empty. With a selection it copies only selected first-bar notes and retains later material subject to overlap handling. Unprotect a bar before shortening a pattern past it. If a meter change would move protected boundaries, unlock them before generating.

## Release candidate checks

The Windows workflow verifies the SHA-256 digest of the official [Tracktion pluginval 1.0.4](https://github.com/Tracktion/pluginval/releases/tag/v1.0.4) Windows download and runs strictness level 5 on the built VST3. This external tool runs only during validation. The VST3 runs offline. After installation, routing and removal checks, the workflow stages a candidate with the installer at the ZIP root, the bundle in Manual, and CTest and pluginval results in QA. BUILD.json records the revision and signing status.

For a manual validator run in PowerShell 7, build Release and execute `./tests/ValidatePlugin.ps1` from the repository root. This downloads the validator. To check an extracted candidate on Windows, run `Get-FileHash .\PlayBoy-1.0.0-x64.exe` and compare the SHA-256 with the matching entry in SHA256SUMS.txt. The manifest detects changed files. Authenticity still depends on obtaining the archive from a trusted source.

Release review must cover real FL Studio sessions on Windows 10 and 11, listening results, distribution rights and publisher signing. This workflow creates a test artifact only. It does not publish a GitHub release.

## Private beta

Extract the complete candidate ZIP. Follow START-HERE.txt and use a copy of BETA-REPORT.txt to record each Windows and FL Studio configuration. Begin with a new project. The optional read-only check runs in 64-bit Windows PowerShell from the extracted folder.

```powershell
.\Check-PlayBoy.ps1
```

The default location is the system Common Files VST3 folder. To check a custom install, supply the full bundle directory and optionally the path to FL64.exe.

```powershell
.\Check-PlayBoy.ps1 -Bundle 'D:\VST3\PLAY BOY.vst3' -FLExecutable 'D:\Audio\FL Studio\FL64.exe'
```

The script compares the installer, plugin binary and metadata to the included manifest. **Match** means identical file contents. **Different** can indicate an older installation. **Missing** may indicate a custom path. **Not detected** means the specified executable or standard Image-Line folder did not yield a version. Use Help > About in FL Studio to confirm. The check neither runs the plugin nor verifies publisher identity. It does not transmit results or inspect projects. If your local policy prevents running the script, complete the report by hand. Do not change security settings for this check.

Keep test reports private and remove personal details before sharing. Record actual Windows 10 and 11 sessions separately. Mark untested cases explicitly. Release review still needs listening results, distribution rights and publisher signing.
