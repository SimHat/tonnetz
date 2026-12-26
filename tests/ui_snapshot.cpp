// SPDX-License-Identifier: GPL-3.0-or-later
// Headless tool: renders the editor to PNG files and exercises the processor's MIDI output.
// Usage: tonnetz_ui_snapshot <output-dir>
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>

#include "PluginEditor.h"
#include "KeyboardView.h"
#include "PluginProcessor.h"

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { std::printf ("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

static void save (juce::Component& c, const juce::File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

static void setP (TonnetzProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::String ("."));
    outDir.createDirectory();

    // Optional: load a built .vst3 the way a DAW does and check that notes come out of it.
    if (argc > 2)
    {
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> found;
        format.findAllTypesForFile (found, juce::String (argv[2]));
        CHECK (found.size() == 1);
        if (found.isEmpty()) return 1;
        juce::String error;
        auto plugin = format.createInstanceFromDescription (*found[0], 44100, 512, error);
        CHECK (plugin != nullptr);
        if (plugin == nullptr) { std::printf ("%s\n", error.toRawUTF8()); return 1; }
        plugin->enableAllBuses();
        plugin->prepareToPlay (44100, 512);
        std::printf ("hosted: in %d out %d, midi in %d out %d\n", plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels(),
                     (int) plugin->acceptsMidi(), (int) plugin->producesMidi());
        juce::AudioBuffer<float> audio (juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 512);
        auto run = [&] (const char* label, const juce::MidiMessage& m)
        {
            juce::MidiBuffer midi;
            midi.addEvent (m, 0);
            audio.clear();
            plugin->processBlock (audio, midi);
            juce::String s;
            int count = 0;
            for (auto e : midi) { s << " [" << e.getMessage().getDescription() << " ch" << e.getMessage().getChannel() << "]"; ++count; }
            std::printf ("%s ->%s\n", label, count ? s.toRawUTF8() : " nothing");
            return count;
        };
        for (int ch : { 1, 2 })
        {
            CHECK (run ("note on C4", juce::MidiMessage::noteOn (ch, 60, (juce::uint8) 100)) > 0);
            CHECK (run ("note off C4", juce::MidiMessage::noteOff (ch, 60)) > 0);
        }
        run ("pitch wheel", juce::MidiMessage::pitchWheel (1, 9000));
        auto set = [&] (const char* name, float value01)
        {
            for (auto* prm : plugin->getParameters())
                if (prm->getName (64) == name) { prm->setValue (value01); return; }
            std::printf ("no parameter %s\n", name);
            ++failures;
        };
        auto idle = [&] (const char* label)
        {
            juce::MidiBuffer midi;
            audio.clear();
            plugin->processBlock (audio, midi);
            juce::String s;
            int count = 0;
            for (auto e : midi) if (e.getMessage().isNoteOnOrOff())
            { s << (e.getMessage().isNoteOn() ? " +" : " -") << e.getMessage().getNoteNumber(); ++count; }
            std::printf ("%s ->%s\n", label, count ? s.toRawUTF8() : " nothing");
            return count;
        };
        set ("Hand zones", 1.0f);
        for (int mode = 0; mode < 3; ++mode)
            for (int smooth = 0; smooth < 2; ++smooth)
            {
                const juce::String label = juce::String (mode == 0 ? "notes" : mode == 1 ? "chord" : "root") + (smooth ? ", smooth" : "");
                set ("Right mode", (float) mode / 2.0f);
                set ("Smooth voicing", (float) smooth);
                set ("Right plays from", 60.0f / 84.0f);
                idle ("settle");
                run ((label + ": hold C4").toRawUTF8(), juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
                int changes = 0;
                for (int from : { 62, 64, 67, 69, 72, 60 })
                {
                    set ("Right plays from", (float) from / 84.0f);
                    changes += idle ((label + ": plays from " + juce::String (from)).toRawUTF8()) > 0;
                }
                std::printf ("%s: retriggered on %d of 6 moves\n", label.toRawUTF8(), changes);
                CHECK (changes >= 2); // a single note only moves when the bar passes it // a held key or chord follows the bar in every mode
                run ("release", juce::MidiMessage::noteOff (1, 60));
            }
        std::printf (failures ? "%d FAILURES\n" : "hosted plugin passes notes\n", failures);
        return failures ? 1 : 0;
    }

    TonnetzProcessor proc;
    proc.setPlayConfigDetails (0, 2, 44100, 512);
    proc.prepareToPlay (44100, 512);

    // ---- MIDI engine ---------------------------------------------------------------------------
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        int token = proc.pressPitches ({ 60, 64, 67 });
        proc.processBlock (audio, midi);
        int ons = 0;
        for (auto m : midi) ons += m.getMessage().isNoteOn() ? 1 : 0;
        CHECK (ons == 3);
        auto counts = proc.getPitchClassCounts();
        CHECK (counts[3] == 1 && counts[7] == 1 && counts[10] == 1);

        proc.releasePitches (token);
    }

    // ---- detune: sent as pitch bend, added to the incoming pitch wheel ---------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer flush;
        proc.processBlock (audio, flush);
        auto wheels = [] (const juce::MidiBuffer& m)
        {
            std::vector<int> v;
            for (auto e : m) if (e.getMessage().isPitchWheel() && e.getMessage().getChannel() == 1) v.push_back (e.getMessage().getPitchWheelValue());
            return v;
        };
        setP (proc, ids::detune, 10.0f);
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 0);
        proc.processBlock (audio, on);
        CHECK (! wheels (on).empty() && wheels (on).back() == 8192 + 410); // 10 cents at +-2 semitones
        bool bendBeforeNote = false;
        for (auto e : on) { if (e.getMessage().isPitchWheel()) bendBeforeNote = true; if (e.getMessage().isNoteOn()) break; }
        CHECK (bendBeforeNote);
        juce::MidiBuffer w;
        w.addEvent (juce::MidiMessage::pitchWheel (1, 9000), 0);
        proc.processBlock (audio, w);
        CHECK (wheels (w) == std::vector<int> { 9410 });
        setP (proc, ids::bendRange, 12.0f);
        juce::MidiBuffer r;
        proc.processBlock (audio, r);
        CHECK (wheels (r) == std::vector<int> { 9068 });
        setP (proc, ids::detune, 0.0f);
        juce::MidiBuffer z;
        proc.processBlock (audio, z);
        CHECK (wheels (z) == std::vector<int> { 9000 }); // back to the wheel alone
        juce::MidiBuffer done;
        done.addEvent (juce::MidiMessage::pitchWheel (1, 8192), 0);
        done.addEvent (juce::MidiMessage::noteOff (1, 60), 1);
        proc.processBlock (audio, done);
        CHECK (wheels (done) == std::vector<int> { 8192 });
        setP (proc, ids::bendRange, 2.0f);
    }

    // ---- each hand on its own MIDI channel -------------------------------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer flush;
        proc.processBlock (audio, flush);
        setP (proc, ids::zonesOn, 1.0f);
        setP (proc, ids::leftChannel, 1.0f);
        setP (proc, ids::rightChannel, 2.0f);
        using E3 = std::array<int, 3>; // (kind: 1 on, 0 off, 2 CC; channel; note or controller)
        auto run = [&] (juce::MidiBuffer in)
        {
            proc.processBlock (audio, in);
            std::vector<E3> ev;
            for (auto e : in)
            {
                const auto m = e.getMessage();
                if (m.isNoteOnOrOff()) ev.push_back ({ m.isNoteOn() ? 1 : 0, m.getChannel(), 0 });
                if (m.isController()) ev.push_back ({ 2, m.getChannel(), m.getControllerNumber() });
            }
            return ev;
        };
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 90), 0); // left hand
        on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 1); // right hand
        CHECK (run (on) == (std::vector<E3> { { 1, 1, 0 }, { 1, 2, 0 } }));
        juce::MidiBuffer pedal;
        pedal.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
        CHECK (run (pedal) == (std::vector<E3> { { 2, 1, 64 }, { 2, 2, 64 } }));
        setP (proc, ids::rightChannel, 5.0f); // changed while held: the note-off stays on the old channel
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
        off.addEvent (juce::MidiMessage::noteOff (1, 60), 1);
        CHECK (run (off) == (std::vector<E3> { { 0, 1, 0 }, { 0, 2, 0 } }));
        setP (proc, ids::leftChannel, 0.0f);
        setP (proc, ids::rightChannel, 0.0f);
        setP (proc, ids::zonesOn, 0.0f);
    }

    // ---- a key keeps its note name inside the bar, whatever the bracket starts on --------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer flush;
        proc.processBlock (audio, flush);
        setP (proc, ids::zonesOn, 1.0f); setP (proc, ids::rightOn, 0.0f);
        setP (proc, ids::leftIn, 60.0f);  // keys C4..B4
        setP (proc, ids::leftOut, 35.0f); // bar B1..A#2
        auto first = [&] (int key)
        {
            juce::MidiBuffer on;
            on.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) 90), 0);
            proc.processBlock (audio, on);
            int note = -1;
            for (auto e : on) if (e.getMessage().isNoteOn()) note = e.getMessage().getNoteNumber();
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::noteOff (1, key), 0);
            proc.processBlock (audio, off);
            return note;
        };
        CHECK (first (71) == 35); // B plays the low B in the bar, not A
        CHECK (first (60) == 36); // C
        CHECK (first (69) == 45); // A
        CHECK (first (61) == 36); // C# is not enabled: still snaps to C
        setP (proc, ids::leftIn, 65.0f); // bracket F4..E5: names are unchanged
        CHECK (first (71) == 35 && first (72) == 36);
        setP (proc, ids::leftMode, 2.0f);
        CHECK (first (71) == 35); // root only
        setP (proc, ids::leftMode, 0.0f); setP (proc, ids::leftIn, 48.0f); setP (proc, ids::leftOut, 24.0f);
        setP (proc, ids::rightOn, 1.0f); setP (proc, ids::zonesOn, 0.0f);
    }

    // ---- MIDI control of the brackets and bars ----------------------------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer flush;
        proc.processBlock (audio, flush);
        setP (proc, ids::zonesOn, 1.0f);
        auto cc = [&] (int number, int value)
        {
            juce::MidiBuffer b;
            b.addEvent (juce::MidiMessage::controllerEvent (1, number, value), 0);
            proc.processBlock (audio, b);
            int left = 0;
            for (auto e : b) if (e.getMessage().isController()) ++left;
            return left;
        };
        auto value = [&] (const char* id) { return (int) std::lround (*proc.apvts.getRawParameterValue (id)); };
        CHECK (cc (20, 0) == 1); // unmapped controllers pass through
        const char* const params[] = { ids::leftIn, ids::leftOut, ids::rightIn, ids::rightOut };
        for (int slot = 0; slot < 4; ++slot)
        {
            proc.learnCc (slot);
            CHECK (cc (20 + slot, 0) == 0); // learned and swallowed
            CHECK (proc.getCcLearn() == -1 && proc.getCcMapping (slot) == 20 + slot);
            CHECK (value (params[slot]) == 0);
            cc (20 + slot, 127);
            CHECK (value (params[slot]) == 84); // the top of the keyboard
        }
        cc (23, 0);
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 48 + 24, (juce::uint8) 90), 0);
        setP (proc, ids::rightIn, 72.0f);
        setP (proc, ids::leftOn, 0.0f);
        proc.processBlock (audio, on);
        juce::MidiBuffer turn;
        turn.addEvent (juce::MidiMessage::controllerEvent (1, 23, 72), 0); // move the right bar with the knob
        proc.processBlock (audio, turn);
        int ons = 0;
        for (auto e : turn) if (e.getMessage().isNoteOn()) ++ons;
        CHECK (ons == 1); // the held note followed
        juce::MemoryBlock saved;
        proc.getStateInformation (saved);
        for (int slot = 0; slot < 4; ++slot) proc.setCcMapping (slot, -1);
        proc.setStateInformation (saved.getData(), (int) saved.getSize());
        CHECK (proc.getCcMapping (3) == 23);
        proc.learnCc (1);
        cc (23, 5); // re-using a controller moves it
        CHECK (proc.getCcMapping (1) == 23 && proc.getCcMapping (3) == -1);
        for (int slot = 0; slot < 4; ++slot) proc.setCcMapping (slot, -1);
        proc.allNotesOff();
        proc.processBlock (audio, flush);
        setP (proc, ids::leftIn, 48.0f); setP (proc, ids::leftOut, 24.0f);
        setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 60.0f);
        setP (proc, ids::leftOn, 1.0f); setP (proc, ids::zonesOn, 0.0f);
    }

    // ---- keyboard input snapping (thru on, snap on, C major enabled) -------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        proc.processBlock (audio, midi);
       
        auto run = [&] (juce::MidiBuffer in)
        {
            proc.processBlock (audio, in);
            std::vector<std::pair<int, bool>> ev; // (note, on)
            for (auto m : in) if (m.getMessage().isNoteOnOrOff()) ev.push_back ({ m.getMessage().getNoteNumber(), m.getMessage().isNoteOn() });
            return ev;
        };
        juce::MidiBuffer b;
        b.addEvent (juce::MidiMessage::noteOn (1, 61, (juce::uint8) 90), 0);  // C# is not enabled
        b.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), 1);  // E is
        auto ev = run (b);
        CHECK (ev.size() == 2 && ev[0] == std::make_pair (60, true) && ev[1] == std::make_pair (64, true));
        CHECK (proc.getPitchClassCounts()[3] == 1); // C lit on the lattice, not C#
        CHECK (proc.getPitchClassCounts()[4] == 0);
        juce::MidiBuffer b2;
        b2.addEvent (juce::MidiMessage::noteOff (1, 61), 0);
        b2.addEvent (juce::MidiMessage::controllerEvent (1, 1, 50), 0);
        juce::AudioBuffer<float> a2 (2, 512);
        proc.processBlock (a2, b2);
        int offs = 0, ccs = 0, off60 = 0;
        for (auto m : b2) { if (m.getMessage().isNoteOff()) { ++offs; off60 += m.getMessage().getNoteNumber() == 60; } if (m.getMessage().isController()) ++ccs; }
        CHECK (offs == 1 && off60 == 1 && ccs == 1); // off follows the snapped note, CC passes through

        // snapping off: notes pass unchanged
        setP (proc, ids::snapInput, 0.0f);
        juce::MidiBuffer b3;
        b3.addEvent (juce::MidiMessage::noteOn (1, 61, (juce::uint8) 90), 0);
        ev = run (b3);
        CHECK (ev.size() == 1 && ev[0] == std::make_pair (61, true));
        setP (proc, ids::snapInput, 1.0f);
        proc.allNotesOff();
        juce::MidiBuffer idle;
        proc.processBlock (audio, idle);

        // nothing enabled: notes are swallowed
        proc.clearEnabled();
        juce::MidiBuffer b4;
        b4.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 0);
        ev = run (b4);
        CHECK (ev.empty());
        proc.applyScale (0, 0);
        proc.allNotesOff();
        juce::MidiBuffer idle2;
        proc.processBlock (audio, idle2);
    }

    // ---- hand zones + one-finger chords ---------------------------------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        { juce::MidiBuffer idle; proc.processBlock (audio, idle); }
        setP (proc, ids::tonnetz, 9.0f);
        proc.applyScale (0, 0); // C major
        setP (proc, ids::zonesOn, 1.0f);
        setP (proc, ids::leftIn, 48.0f);  setP (proc, ids::leftOut, 24.0f);   // keys C3.. -> C1..
        setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 36.0f);  // keys C4.. -> C2..
        setP (proc, ids::leftMode, 0.0f); setP (proc, ids::rightMode, 0.0f);
        setP (proc, ids::snapInput, 1.0f);
        auto key = [&] (int note, bool on)
        {
            juce::MidiBuffer b;
            b.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), 0);
            proc.processBlock (audio, b);
            std::set<int> notes;
            for (auto m : b) if (m.getMessage().isNoteOnOrOff()) notes.insert (m.getMessage().getNoteNumber());
            return notes;
        };
        using S = std::set<int>;
        // right hand, notes: D4 (62) plays D2 (38)
        CHECK (key (62, true) == S { 38 }); CHECK (key (62, false) == S { 38 });
        // a key outside both brackets is ignored
        CHECK (key (80, true).empty()); key (80, false);
        // C#4 snaps to C in notes mode
        CHECK (key (61, true) == S { 36 }); CHECK (key (61, false) == S { 36 });
        // left hand
        CHECK (key (50, true) == S { 26 }); CHECK (key (50, false) == S { 26 });
        // overlapping brackets: one key, two octaves
        setP (proc, ids::leftIn, 60.0f);
        CHECK (key (62, true) == S ({ 38, 26 })); CHECK (key (62, false) == S ({ 38, 26 }));
        // right hand chord mode: C4 -> C major rooted at C2
        setP (proc, ids::rightMode, 1.0f);
        CHECK (key (60, true) == S ({ 36, 40, 43, 24 }));  // left hand still plays the note (C1)
        CHECK (key (60, false) == S ({ 36, 40, 43, 24 }));
        // C#4 has no chord of its own: snaps to the C chord
        CHECK (key (61, true) == S ({ 36, 40, 43, 24 })); key (61, false);
        // D4 -> D minor (D F A)
        CHECK (key (62, true) == S ({ 38, 41, 45, 26 })); key (62, false);
        // B4 is a diminished chord (B D F): not a triangle, but derived from the enabled notes
        CHECK (key (71, true) == S ({ 38, 41, 47, 35 })); key (71, false); // left plays B (enabled) as a note
        // left hand root-only
        setP (proc, ids::rightOn, 0.0f); setP (proc, ids::leftMode, 2.0f);
        CHECK (key (62, true) == S { 26 }); CHECK (key (62, false) == S { 26 });
        // voice leading: C then F stays close (C F A in 2nd inversion)
        setP (proc, ids::rightOn, 1.0f); setP (proc, ids::leftOn, 0.0f); setP (proc, ids::voiceLead, 1.0f);
        proc.allNotesOff(); { juce::MidiBuffer idle2; proc.processBlock (audio, idle2); } // forget the previous voicing
        key (60, true); key (60, false);
        auto f = key (65, true);
        CHECK (f.count (36) == 1 && f.count (41) == 1 && f.count (45) == 1); // C F A
        key (65, false);
        // zones off: back to plain snapping
        setP (proc, ids::zonesOn, 0.0f); setP (proc, ids::rightMode, 0.0f); setP (proc, ids::leftOn, 1.0f); setP (proc, ids::voiceLead, 0.0f);
        CHECK (key (61, true) == S { 60 }); key (61, false);
        proc.allNotesOff();
        juce::MidiBuffer idle; proc.processBlock (audio, idle);
    }

    // ---- chord colour and richness ---------------------------------------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        { juce::MidiBuffer idle; proc.processBlock (audio, idle); }
        setP (proc, ids::tonnetz, 9.0f);
        proc.applyScale (0, 0); // C major
        setP (proc, ids::zonesOn, 1.0f); setP (proc, ids::leftOn, 0.0f); setP (proc, ids::rightOn, 1.0f);
        setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 36.0f); setP (proc, ids::rightMode, 1.0f);
        setP (proc, ids::voiceLead, 0.0f);
        setP (proc, ids::snapInput, 1.0f); setP (proc, ids::chordType, 0.0f);
        auto key = [&] (int note, bool on)
        {
            juce::MidiBuffer b;
            b.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), 0);
            proc.processBlock (audio, b);
            std::set<int> notes;
            for (auto m : b) if (m.getMessage().isNoteOnOrOff()) notes.insert (m.getMessage().getNoteNumber());
            return notes;
        };
        using S = std::set<int>;
        auto play = [&] (int note) { auto r = key (note, true); key (note, false); return r; };
        CHECK (play (60) == S ({ 36, 40, 43 }));                                  // C major
        setP (proc, ids::richness, 1.0f);
        CHECK (play (60) == S ({ 36, 40, 43, 47 }));                              // Cmaj7
        CHECK (play (67) == S ({ 38, 41, 43, 47 }));                              // G7 (inside the C2-B2 window) (F is in the scale)
        setP (proc, ids::richness, 2.0f);
        CHECK (play (60) == S ({ 36, 38, 40, 43, 47 }));                          // Cmaj9
        setP (proc, ids::richness, 0.0f);
        setP (proc, ids::chordColour, 2.0f);                                       // tense (dim)
        CHECK (play (60) == S ({ 36, 39, 42 }));                                  // C dim
        CHECK (play (71) == S ({ 38, 41, 47 }));                                  // B dim exists even without a triangle
        CHECK (play (61) == S ({ 36, 39, 42 }));                                  // C# is not enabled: snaps to C
        setP (proc, ids::chordColour, 3.0f);                                       // dreamy (aug)
        CHECK (play (64) == S ({ 36, 40, 44 }));                                  // E aug
        setP (proc, ids::chordColour, 1.0f);                                       // floaty (sus)
        CHECK (play (60) == S ({ 36, 41, 43 }));                                  // Csus4
        setP (proc, ids::chordColour, 0.0f);
        setP (proc, ids::zonesOn, 0.0f); setP (proc, ids::leftOn, 1.0f);
        proc.allNotesOff();
        juce::MidiBuffer idle; proc.processBlock (audio, idle);
    }

    // ---- each hand locked to its own scale ------------------------------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        { juce::MidiBuffer idle; proc.processBlock (audio, idle); }
        setP (proc, ids::tonnetz, 9.0f);
        proc.applyScale (0, 0); // lattice: C major
        setP (proc, ids::zonesOn, 1.0f); setP (proc, ids::leftOn, 1.0f); setP (proc, ids::rightOn, 1.0f);
        setP (proc, ids::leftIn, 60.0f); setP (proc, ids::leftOut, 36.0f); setP (proc, ids::leftMode, 0.0f);
        setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 60.0f); setP (proc, ids::rightMode, 0.0f);
        setP (proc, ids::leftKey, 6.0f); setP (proc, ids::leftScale, 1.0f); // left: F# major
        auto key = [&] (int note, bool on)
        {
            juce::MidiBuffer b;
            b.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), 0);
            proc.processBlock (audio, b);
            std::set<int> notes;
            for (auto m : b) if (m.getMessage().isNoteOnOrOff()) notes.insert (m.getMessage().getNoteNumber());
            return notes;
        };
        using S = std::set<int>;
        CHECK (key (62, true) == S ({ 37, 62 }));  CHECK (key (62, false) == S ({ 37, 62 })); // D: C#2 left, D4 right
        setP (proc, ids::rightOn, 0.0f); setP (proc, ids::leftMode, 1.0f);
        CHECK (key (66, true) == S ({ 37, 42, 46 })); key (66, false);                        // F# major chord, in the window
        setP (proc, ids::leftScale, 0.0f); setP (proc, ids::leftMode, 0.0f);
        CHECK (key (62, true) == S { 38 }); key (62, false);                                  // back to the lattice scale
        setP (proc, ids::zonesOn, 0.0f); setP (proc, ids::rightOn, 1.0f);
        proc.allNotesOff();
        juce::MidiBuffer idle; proc.processBlock (audio, idle);
    }

    // ---- arpeggiator, strum and bar-driven retriggering ----------------------------------------
    {
        proc.allNotesOff();
        juce::AudioBuffer<float> audio (2, 512);
        { juce::MidiBuffer idle; proc.processBlock (audio, idle); }
        setP (proc, ids::tonnetz, 9.0f);
        proc.applyScale (0, 0); // C major
        setP (proc, ids::zonesOn, 0.0f); setP (proc, ids::snapInput, 1.0f);
       
        struct Ev { int note; bool on; int block; int pos; };
        int blockNo = 0;
        auto run = [&] (juce::MidiBuffer in, std::vector<Ev>& log)
        {
            proc.processBlock (audio, in);
            for (auto m : in)
                if (m.getMessage().isNoteOnOrOff()) log.push_back ({ m.getMessage().getNoteNumber(), m.getMessage().isNoteOn(), blockNo, m.samplePosition });
            ++blockNo;
        };
        auto keys = [] (std::initializer_list<int> notes, bool on)
        {
            juce::MidiBuffer b;
            for (int n : notes) b.addEvent (on ? juce::MidiMessage::noteOn (1, n, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, n), 0);
            return b;
        };
        auto ons = [] (const std::vector<Ev>& l) { std::vector<int> r; for (auto& e : l) if (e.on) r.push_back (e.note); return r; };
        auto onSet = [&] (const std::vector<Ev>& l) { std::set<int> r; for (auto& e : l) if (e.on) r.insert (e.note); return r; };
        auto offsOf = [] (const std::vector<Ev>& l) { int k = 0; for (auto& e : l) k += e.on ? 0 : 1; return k; };
        auto idle = [&] (int blocks, std::vector<Ev>& log) { for (int i = 0; i < blocks; ++i) run ({}, log); };

        // strum: low to high, one gap apart (speed 1 = 10 ms = 441 samples)
        setP (proc, ids::strumOn, 1.0f); setP (proc, ids::strumSpeed, 0.0f); setP (proc, ids::strumOct, 0.0f);
        {
            std::vector<Ev> log;
            run (keys ({ 67, 60, 64 }, true), log);
            idle (2, log);
            CHECK (ons (log) == std::vector<int> ({ 60, 64, 67 }));
            CHECK (log.size() == 3 && log[0].block == 0 && log[0].pos == 0 && log[1].block == 0 && log[1].pos == 441 && log[2].block == 1 && log[2].pos == 370);
            run (keys ({ 67, 60, 64 }, false), log);
            CHECK (offsOf (log) == 3);
        }
        // slower speed spreads the notes further apart
        setP (proc, ids::strumSpeed, 4.0f);
        {
            std::vector<Ev> log;
            run (keys ({ 60, 64 }, true), log);
            idle (8, log);
            const int gap = (log[1].block - log[0].block) * 512 + log[1].pos - log[0].pos;
            CHECK (ons (log).size() == 2 && std::abs (gap - 3749) <= 1);
            run (keys ({ 60, 64 }, false), log);
        }
        // a key released before its strum note arrives never plays it (and nothing is left hanging)
        setP (proc, ids::strumSpeed, 2.0f);
        {
            std::vector<Ev> log;
            run (keys ({ 60, 64, 67 }, true), log);
            run (keys ({ 60, 64, 67 }, false), log);
            idle (4, log);
            CHECK ((int) ons (log).size() == offsOf (log));
        }
        // two octaves: each note again an octave up
        setP (proc, ids::strumSpeed, 0.0f); setP (proc, ids::strumOct, 1.0f);
        {
            std::vector<Ev> log;
            run (keys ({ 60 }, true), log);
            idle (2, log);
            CHECK (ons (log) == std::vector<int> ({ 60, 72 }));
            run (keys ({ 60 }, false), log);
            CHECK (offsOf (log) == 2);
        }
        setP (proc, ids::strumOn, 0.0f); setP (proc, ids::strumOct, 0.0f);

        // arpeggiator at 1/16 (120 bpm default: 5512 samples a step)
        setP (proc, ids::arpOn, 1.0f); setP (proc, ids::arpRate, 2.0f); setP (proc, ids::arpMode, 0.0f);
        auto arpRun = [&] (int mode, int blocks)
        {
            setP (proc, ids::arpMode, (float) mode);
            std::vector<Ev> log;
            run (keys ({ 64, 60, 67 }, true), log);
            idle (blocks, log);
            run (keys ({ 64, 60, 67 }, false), log);
            idle (12, log);
            CHECK ((int) ons (log).size() == offsOf (log)); // every arp note ends
            return log;
        };
        {
            auto log = arpRun (0, 30);
            auto o = ons (log);
            CHECK (o.size() >= 3 && o[0] == 60 && o[1] == 64 && o[2] == 67);
            CHECK (log[0].pos == 0);
            int steps = 0, gapSamples = 0;
            for (size_t i = 1; i < log.size(); ++i)
                if (log[i].on && ! steps++) gapSamples = (log[i].block - log[0].block) * 512 + log[i].pos - log[0].pos;
            CHECK (gapSamples == 5512 / 1 || std::abs (gapSamples - 5512) <= 1);
        }
        { auto o = ons (arpRun (1, 30)); CHECK (o.size() >= 3 && o[0] == 67 && o[1] == 64 && o[2] == 60); }
        { auto o = ons (arpRun (2, 55)); CHECK (o.size() >= 5 && o[0] == 60 && o[1] == 64 && o[2] == 67 && o[3] == 64 && o[4] == 60); }
        {
            auto o = ons (arpRun (3, 60));
            CHECK (o.size() >= 6);
            for (int n : o) CHECK (n == 60 || n == 64 || n == 67);
            for (size_t i = 1; i < o.size(); ++i) CHECK (o[i] != o[i - 1]);
        }
        // arp only on one hand: the other hand plays straight through
        setP (proc, ids::zonesOn, 1.0f); setP (proc, ids::leftOn, 1.0f); setP (proc, ids::rightOn, 1.0f);
        setP (proc, ids::leftIn, 48.0f); setP (proc, ids::leftOut, 24.0f); setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 60.0f);
        setP (proc, ids::leftMode, 0.0f); setP (proc, ids::rightMode, 0.0f);
        setP (proc, ids::arpTarget, 2.0f); setP (proc, ids::arpMode, 0.0f);
        {
            std::vector<Ev> log;
            run (keys ({ 48, 52, 60, 64 }, true), log);
            CHECK (ons (log) == std::vector<int> ({ 24, 28, 60 })); // left plays at once; right starts its arpeggio
            idle (30, log);
            run (keys ({ 48, 52, 60, 64 }, false), log);
            idle (12, log);
            CHECK ((int) ons (log).size() == offsOf (log));
        }
        setP (proc, ids::arpOn, 0.0f); setP (proc, ids::arpTarget, 0.0f);

        // switching the arpeggiator off while holding plays the held notes normally
        setP (proc, ids::arpOn, 1.0f); setP (proc, ids::zonesOn, 0.0f);
        {
            std::vector<Ev> log;
            run (keys ({ 60, 64, 67 }, true), log);
            setP (proc, ids::arpOn, 0.0f);
            run ({}, log);
            auto s = onSet (log);
            CHECK (s == std::set<int> ({ 60, 64, 67 }));
            run (keys ({ 60, 64, 67 }, false), log);
            idle (12, log);
            CHECK ((int) ons (log).size() == offsOf (log));
        }

        // moving a hand's "plays" bar while a key is held
        setP (proc, ids::zonesOn, 1.0f); setP (proc, ids::leftOn, 0.0f); setP (proc, ids::rightOn, 1.0f);
        setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 36.0f);
        setP (proc, ids::voiceLead, 0.0f); setP (proc, ids::richness, 0.0f); setP (proc, ids::chordColour, 0.0f);
        setP (proc, ids::rightMode, 1.0f); // chord mode: the bar cycles inversions
        {
            std::vector<Ev> log;
            run (keys ({ 60 }, true), log);
            CHECK (onSet (log) == std::set<int> ({ 36, 40, 43 }));
            log.clear();
            setP (proc, ids::rightOut, 37.0f); run ({}, log);                      // the bar's left edge passes C: first inversion
            CHECK (onSet (log) == std::set<int> ({ 40, 43, 48 }) && offsOf (log) == 3);
            log.clear();
            setP (proc, ids::rightOut, 40.0f); run ({}, log);                      // still inside the same window of notes: no change
            CHECK (log.empty());
            setP (proc, ids::rightOut, 41.0f); run ({}, log);                      // passes E: second inversion
            CHECK (onSet (log) == std::set<int> ({ 43, 48, 52 }));
            for (int n : onSet (log)) CHECK (n >= 41 && n < 53);                   // always inside the bar
            log.clear();
            setP (proc, ids::rightOut, 36.0f); run ({}, log);                      // back to root position
            CHECK (onSet (log) == std::set<int> ({ 36, 40, 43 }));
            log.clear();
            setP (proc, ids::rightOut, 36.0f); run ({}, log);                      // not moved: nothing happens
            CHECK (log.empty());
            run (keys ({ 60 }, false), log);
            CHECK (offsOf (log) == 3);
        }
        setP (proc, ids::rightMode, 0.0f); // notes mode: a held note keeps its name and follows the bar by octaves
        {
            std::vector<Ev> log;
            setP (proc, ids::rightOut, 36.0f); run ({}, log);
            log.clear();
            run (keys ({ 60 }, true), log);                                        // C
            CHECK (ons (log) == std::vector<int> ({ 36 }));
            log.clear();
            setP (proc, ids::rightOut, 37.0f); run ({}, log);                      // the bar passes that C: the next C up
            CHECK (ons (log) == std::vector<int> ({ 48 }) && offsOf (log) == 1);
            log.clear();
            setP (proc, ids::rightOut, 38.0f); run ({}, log);                      // still the same C in the bar
            CHECK (log.empty());
            run (keys ({ 60 }, false), log);
            CHECK (offsOf (log) == 1); // releasing the key stops the C it moved to
        }
        setP (proc, ids::rightOut, 60.0f); setP (proc, ids::leftOn, 1.0f); setP (proc, ids::zonesOn, 0.0f);
        proc.allNotesOff();
        { juce::MidiBuffer idleBuf; proc.processBlock (audio, idleBuf); }
    }

    // ---- keyboard dragging (tabs and lines) ----------------------------------------------------
    {
        KeyboardView kv (proc);
        setP (proc, ids::leftIn, 48.0f); setP (proc, ids::leftOut, 24.0f); setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 60.0f);
        kv.setSize (1140, 96);
        kv.update();
        auto get = [&] (const char* id) { return (int) std::lround (*proc.apvts.getRawParameterValue (id)); };
        const float ow = kv.whiteKeyWidth() * 7.0f;
        const float st = ow / 12.0f; // one semitone of mouse travel
        auto move = [&] (juce::Point<float> p, int semis) { return juce::Point<float> (p.x + semis * st, p.y); };
        auto drag = [&] (juce::Point<float> h, int semis) { kv.beginDrag (h); kv.dragTo (move (h, semis)); kv.endDrag(); };
        // defaults: left keys 48, left plays 24, right keys 60, right plays 60
        drag (kv.lineHandle (true), -12);   CHECK (get (ids::rightOut) == 48);
        drag (kv.lineHandle (false), 13);   CHECK (get (ids::leftOut) == 37 && get (ids::rightOut) == 48); // one semitone steps
        drag (kv.tabHandle (true), -1);     CHECK (get (ids::rightIn) == 59);
        drag (kv.tabHandle (false), 7);     CHECK (get (ids::leftIn) == 55 && get (ids::rightIn) == 59);
        { kv.beginDrag (kv.lineHandle (true)); kv.dragTo ({ -500.0f, 90.0f }); CHECK (get (ids::rightOut) == 0); kv.dragTo ({ 5000.0f, 90.0f }); CHECK (get (ids::rightOut) == 84); kv.endDrag(); }
        { const int before = get (ids::leftIn); kv.beginDrag ({ 5.0f, 2.0f }); kv.dragTo ({ 400.0f, 2.0f }); kv.endDrag(); CHECK (get (ids::leftIn) == before); }
        setP (proc, ids::leftIn, 48.0f); setP (proc, ids::leftOut, 24.0f); setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 60.0f);
    }

    // ---- UI snapshots --------------------------------------------------------------------------
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    auto* ed = static_cast<TonnetzEditor*> (editor.get());
    std::printf ("first-open editor size: %dx%d (saved width %d)\n", editor->getWidth(), editor->getHeight(), proc.savedEditorWidth);
    CHECK (editor->getWidth() >= 1000 && proc.savedEditorWidth == 0); // opens large and does not record the default as a user choice
    editor->setSize (TonnetzEditor::baseWidth, TonnetzEditor::baseHeight);
    save (*editor, outDir.getChildFile ("01_default.png"));

    {
        std::function<KeyboardView* (juce::Component&)> find = [&] (juce::Component& c) -> KeyboardView*
        {
            if (auto* k = dynamic_cast<KeyboardView*> (&c)) return k;
            for (auto* child : c.getChildren()) if (auto* k = find (*child)) return k;
            return nullptr;
        };
        auto* kv = find (*editor);
        CHECK (kv != nullptr);
        setP (proc, ids::zonesOn, 1.0f);
        setP (proc, ids::rightOut, 60.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 0);
        proc.processBlock (audio, on);
        const auto h = kv->lineHandle (true);
        const auto inEditor = editor->getLocalPoint (kv, h);
        CHECK (kv->getParentComponent()->getComponentAt (kv->getPosition() + h.toInt()) == kv); // nothing covers the bar
        kv->beginDrag (h);
        kv->dragTo (h.translated (kv->whiteKeyWidth() * 7.0f * 4.0f / 12.0f, 0.0f));
        kv->endDrag();
        juce::MidiBuffer moved;
        proc.processBlock (audio, moved);
        int ons = 0;
        for (auto e : moved) ons += e.getMessage().isNoteOn() ? 1 : 0;
        CHECK (ons == 1); // the held key sounds again at its new pitch
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        proc.processBlock (audio, off);
        setP (proc, ids::zonesOn, 0.0f);
        setP (proc, ids::rightOut, 60.0f);
        proc.processBlock (audio, off);
    }

    // hit-test sanity: node (3,0) is at svg (129.9, 75) -> px at scale 2*k
    {
        auto& view = ed->getTonnetzView();
        const double S = 1.64; // lattice zoom
        auto h = view.hitTest ({ (float) (3 * tn::xstep * 50 * S), (float) (75 * S) });
        CHECK (h.size() == 1 && h[0] == tn::Node ({ 3, 0 }));
        auto tri = view.hitTest ({ (float) ((3 + 0.33) * tn::xstep * 50 * S), (float) ((75 + 8) * S) });
        CHECK (tri.size() >= 1);
    }

    // a lit F major triad (F A C) on the lattice
    {
        proc.pressPitches ({ 60, 65, 69 });
        editor->setSize (TonnetzEditor::baseWidth, TonnetzEditor::baseHeight);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        save (*editor, outDir.getChildFile ("02_chord_active.png"));
        proc.allNotesOff();
    }

    // dual view + (1,4,7)
    setP (proc, ids::dual, 1.0f);
    setP (proc, ids::tonnetz, 3.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    save (*editor, outDir.getChildFile ("03_dual_147.png"));

    // trace mode with a few clicks
    setP (proc, ids::dual, 0.0f);
    setP (proc, ids::tonnetz, 9.0f);
    setP (proc, ids::trace, 1.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    {
        auto& view = ed->getTonnetzView();
        for (auto chord : { std::vector<int>{ 60, 64, 67 }, std::vector<int>{ 60, 65, 69 }, std::vector<int>{ 62, 65, 69 } })
        {
            for (int p : chord) view.externalNote (p, true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
            for (int p : chord) view.externalNote (p, false);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
        }
        for (int p : { 59, 62, 67 }) view.externalNote (p, true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
    }
    save (*editor, outDir.getChildFile ("04_trace_on.png"));

    // non-connected tonnetz shows the warning
    setP (proc, ids::trace, 0.0f);
    setP (proc, ids::tonnetz, 11.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    save (*editor, outDir.getChildFile ("05_444_warning.png"));

    setP (proc, ids::tonnetz, 9.0f);
    // scale snapping: F# major, then a manual extra note, then everything cleared
    setP (proc, ids::scaleRoot, 6.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    CHECK (proc.isEnabled ({ tn::pitchToId (66) }));   // F#
    CHECK (! proc.isEnabled ({ tn::pitchToId (60) })); // C is not in F# major
    save (*editor, outDir.getChildFile ("06_fsharp_major.png"));
    proc.toggleEnabled ({ tn::pitchToId (60), tn::pitchToId (64), tn::pitchToId (67) }); // right-click the C major triangle
    proc.toggleEnabled ({ tn::pitchToId (60) });
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    save (*editor, outDir.getChildFile ("07_fsharp_plus_manual.png"));
    proc.clearEnabled();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    CHECK (! proc.isEnabled ({ tn::pitchToId (66) }));
    save (*editor, outDir.getChildFile ("08_cleared.png"));

    // hand zones on, right hand = chords, left hand = root only
    setP (proc, ids::zonesOn, 1.0f); setP (proc, ids::leftOn, 1.0f); setP (proc, ids::rightOn, 1.0f);
    setP (proc, ids::leftIn, 49.0f);  setP (proc, ids::leftOut, 24.0f);
    setP (proc, ids::rightIn, 60.0f); setP (proc, ids::rightOut, 33.0f);
    setP (proc, ids::leftMode, 2.0f); setP (proc, ids::rightMode, 1.0f); setP (proc, ids::chordColour, 3.0f); setP (proc, ids::richness, 2.0f);
    proc.pressPitches ({ 36, 40, 43, 47, 50 });
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    save (*editor, outDir.getChildFile ("09_zones_chords.png"));
    proc.allNotesOff();

    setP (proc, ids::dark, 0.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    save (*editor, outDir.getChildFile ("10_light.png"));
    setP (proc, ids::dark, 1.0f);

    editor.reset();
    std::printf (failures ? "%d FAILURES\n" : "all processor/ui checks passed\n", failures);
    return failures ? 1 : 0;
}
