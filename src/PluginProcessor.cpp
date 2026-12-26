// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"
#include <algorithm>
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout TonnetzProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    juce::StringArray names;
    for (auto& iv : tn::tonnetze())
        names.add (juce::String (iv[0]) + ", " + juce::String (iv[1]) + ", " + juce::String (iv[2]));

    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::tonnetz, 1 }, "Tonnetz", names, tn::defaultTonnetzIndex));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::dual, 1 }, "Dual (chicken-wire)", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::trace, 1 }, "Trace trajectory", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::snapInput, 1 }, "Snap input to enabled notes", true));
    juce::StringArray keys, scaleNames;
    for (int k = 0; k < 12; ++k) keys.add (tn::keyName (k));
    for (auto& s : tn::scales()) scaleNames.add (s.name);
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::scaleRoot, 1 }, "Scale key", keys, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::scaleType, 1 }, "Scale", scaleNames, 0));
    juce::StringArray handScales { "Lattice scale" };
    for (auto& s : tn::scales()) if (! s.steps.empty()) handScales.add (s.name);
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::leftKey, 1 }, "Left key", keys, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::leftScale, 1 }, "Left scale", handScales, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::rightKey, 1 }, "Right key", keys, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::rightScale, 1 }, "Right scale", handScales, 0));
    auto octName = [] (int v, int) { return juce::MidiMessage::getMidiNoteName (v, true, true, 4); };
    auto octAttr = juce::AudioParameterIntAttributes().withStringFromValueFunction (octName);
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::zonesOn, 1 }, "Hand zones", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::leftOn, 1 }, "Left hand", true));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::rightOn, 1 }, "Right hand", true));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::leftIn, 1 }, "Left keys", 0, 84, 48, octAttr));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::leftOut, 1 }, "Left plays from", 0, 84, 24, octAttr));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::rightIn, 1 }, "Right keys", 0, 84, 60, octAttr));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::rightOut, 1 }, "Right plays from", 0, 84, 60, octAttr));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::dark, 1 }, "Dark mode", true));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::detune, 1 }, "Detune (cents)", -100, 100, 0));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::bendRange, 1 }, "Bend range (semitones)", 1, 48, 2));
    juce::StringArray channels { "Keyboard's channel" };
    for (int i = 1; i <= 16; ++i) channels.add ("Channel " + juce::String (i));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::leftChannel, 1 }, "Left output channel", channels, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::rightChannel, 1 }, "Right output channel", channels, 0));
    const juce::StringArray modes { "Notes", "Chord", "Root only" };
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::leftMode, 1 }, "Left mode", modes, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::rightMode, 1 }, "Right mode", modes, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::chordType, 1 }, "Chord type",
                                                              juce::StringArray { "Major-type first", "Minor-type first" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::chordColour, 1 }, "Chord colour",
                                                              juce::StringArray { "Plain", "Floaty (sus)", "Tense (dim)", "Dreamy (aug)" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::richness, 1 }, "Richness",
                                                              juce::StringArray { "Triad", "+ 7th", "+ 9th", "+ 11th", "+ 13th" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::voiceLead, 1 }, "Smooth voicing", false));
    const juce::StringArray hands { "All notes", "Left hand", "Right hand" };
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::arpOn, 1 }, "Arpeggiator", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::arpTarget, 1 }, "Arp hands", hands, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::arpMode, 1 }, "Arp pattern",
                                                              juce::StringArray { "Up", "Down", "Up/Down", "Random" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::arpRate, 1 }, "Arp rate",
                                                              juce::StringArray { "1/4", "1/8", "1/16" }, 1));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::strumOn, 1 }, "Strum", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::strumTarget, 1 }, "Strum hands", hands, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::strumSpeed, 1 }, "Strum speed",
                                                              juce::StringArray { "1 (fastest)", "2", "3", "4", "5 (slowest)" }, 1));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::strumOct, 1 }, "Strum octaves",
                                                              juce::StringArray { "1 octave", "2 octaves" }, 0));
    return { p.begin(), p.end() };
}

// ---------------------------------------------------------------------------------------------
// enabled (playable) elements
// ---------------------------------------------------------------------------------------------
void TonnetzProcessor::refreshMask()
{
    unsigned m = 0;
    for (int id = 0; id < 12; ++id)
        if (enabled.isEnabled ({ id })) m |= 1u << id;
    enabledMask = m;
    maskTonnetz = (int) std::lround (*apvts.getRawParameterValue (ids::tonnetz));
    const auto chords = tn::enabledChords (getIntervals(), enabled);
    for (size_t r = 0; r < 12; ++r) { chordA[r] = chords[r].a; chordB[r] = chords[r].b; }
}

bool TonnetzProcessor::isEnabled (const std::vector<int>& noteIds) const
{
    const juce::ScopedLock sl (enabledLock);
    return enabled.isEnabled (noteIds);
}

void TonnetzProcessor::toggleEnabled (const std::vector<int>& noteIds)
{
    { const juce::ScopedLock sl (enabledLock); enabled.toggle (noteIds); refreshMask(); }
    ++enabledRevision;
}

void TonnetzProcessor::applyScale (int root, int scale)
{
    {
        const juce::ScopedLock sl (enabledLock);
        enabled.applyScale (root, scale);
        appliedRoot = root;
        appliedScale = scale;
        refreshMask();
    }
    ++enabledRevision;
}

void TonnetzProcessor::enableAll()
{
    { const juce::ScopedLock sl (enabledLock); enabled.enableAll(); refreshMask(); }
    ++enabledRevision;
}

void TonnetzProcessor::clearEnabled()
{
    { const juce::ScopedLock sl (enabledLock); enabled.clear(); refreshMask(); }
    ++enabledRevision;
}

void TonnetzProcessor::getActivePitches (std::array<bool, 128>& out) const
{
    for (size_t p = 0; p < 128; ++p) out[p] = uiCount[p] + hostCount[p].load() > 0;
}

void TonnetzProcessor::getKeysDown (std::array<bool, 128>& out) const
{
    for (size_t p = 0; p < 128; ++p) out[p] = keysDown[p].load();
}

tn::EnabledSet TonnetzProcessor::getEnabledSnapshot() const
{
    const juce::ScopedLock sl (enabledLock);
    return enabled;
}

void TonnetzProcessor::getAppliedScale (int& root, int& scale) const
{
    const juce::ScopedLock sl (enabledLock);
    root = appliedRoot;
    scale = appliedScale;
}

TonnetzProcessor::TonnetzProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TONNETZ", createLayout())
{
    for (auto& c : hostCount) c = 0;
    emitted.fill (false);
    emittedChannel.fill (1);
    enabled.applyScale (0, 0); // default: C major is enabled
    refreshMask();
    startTimerHz (30);
}

TonnetzProcessor::~TonnetzProcessor()
{
    stopTimer();
}

tn::Intervals TonnetzProcessor::getIntervals() const
{
    int i = (int) std::lround (*apvts.getRawParameterValue (ids::tonnetz));
    return tn::tonnetze()[(size_t) juce::jlimit (0, 11, i)];
}

bool TonnetzProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void TonnetzProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    detuned.ensureSize (8192);
    lastBendOffset = 0; // re-send the detune to channels already in use
}

// ---------------------------------------------------------------------------------------------
// chord handling (message thread)
// ---------------------------------------------------------------------------------------------
void TonnetzProcessor::uiNoteOn (int pitch)
{
    if (uiCount[(size_t) pitch]++ == 0)
    {
        int s1, z1, s2, z2;
        toAudioFifo.prepareToWrite (1, s1, z1, s2, z2);
        if (z1 > 0) { toAudioBuf[(size_t) s1] = { pitch, true }; toAudioFifo.finishedWrite (1); }
    }
}

void TonnetzProcessor::uiNoteOff (int pitch)
{
    if (uiCount[(size_t) pitch] > 0 && --uiCount[(size_t) pitch] == 0)
    {
        int s1, z1, s2, z2;
        toAudioFifo.prepareToWrite (1, s1, z1, s2, z2);
        if (z1 > 0) { toAudioBuf[(size_t) s1] = { pitch, false }; toAudioFifo.finishedWrite (1); }
    }
}

int TonnetzProcessor::pressPitches (const std::vector<int>& pitchesIn)
{
    std::vector<int> pitches;
    for (int p : pitchesIn)
        if (p >= 0 && p < 128 && std::find (pitches.begin(), pitches.end(), p) == pitches.end())
            pitches.push_back (p);

    for (int p : pitches) uiNoteOn (p);

    int token = nextToken++;
    pressed[token] = std::move (pitches);
    return token;
}

void TonnetzProcessor::releasePitches (int token)
{
    auto it = pressed.find (token);
    if (it == pressed.end()) return;
    auto pitches = std::move (it->second);
    pressed.erase (it);

    for (int p : pitches) uiNoteOff (p);
}

void TonnetzProcessor::allNotesOff()
{
    pressed.clear();
    uiCount.fill (0);
    for (auto& c : hostCount) c = 0;
    panicRequested = true;
}

void TonnetzProcessor::timerCallback()
{
    if ((int) std::lround (*apvts.getRawParameterValue (ids::tonnetz)) != maskTonnetz)
    {
        { const juce::ScopedLock sl (enabledLock); refreshMask(); }
    }

    // forward host notes to the editor (trace mode)
    int s1, z1, s2, z2;
    toUiFifo.prepareToRead (toUiFifo.getNumReady(), s1, z1, s2, z2);
    for (int i = 0; i < z1; ++i) if (onHostNote) onHostNote (toUiBuf[(size_t) (s1 + i)].pitch, toUiBuf[(size_t) (s1 + i)].on);
    for (int i = 0; i < z2; ++i) if (onHostNote) onHostNote (toUiBuf[(size_t) (s2 + i)].pitch, toUiBuf[(size_t) (s2 + i)].on);
    toUiFifo.finishedRead (z1 + z2);
}

std::array<int, 12> TonnetzProcessor::getPitchClassCounts() const
{
    std::array<int, 12> c {};
    for (int p = 0; p < 128; ++p)
        c[(size_t) tn::pitchToId (p)] += uiCount[(size_t) p] + hostCount[(size_t) p].load();
    return c;
}

// ---------------------------------------------------------------------------------------------
// audio thread
// ---------------------------------------------------------------------------------------------
const char* TonnetzProcessor::ccParam (int slot)
{
    static const char* const names[numCcSlots] = { ids::leftIn, ids::leftOut, ids::rightIn, ids::rightOut };
    return names[slot];
}

// Takes mapped controllers (and the one being learned) out of the incoming MIDI and moves the hand positions.
void TonnetzProcessor::applyControllers (juce::MidiBuffer& midi)
{
    juce::MidiBuffer rest;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        bool used = false;
        if (m.isController() && m.getControllerNumber() < 120) // 120 and up are channel mode messages
        {
            const int key = (m.getChannel() - 1) * 128 + m.getControllerNumber();
            const int learning = ccLearn.exchange (-1);
            if (learning >= 0)
            {
                for (auto& other : ccMap) if (other.load() == key) other = -1; // one controller, one job
                setCcMapping (learning, key);
            }
            for (int slot = 0; slot < numCcSlots; ++slot)
                if (ccMap[(size_t) slot].load() == key)
                {
                    used = true;
                    if (auto* prm = apvts.getParameter (ccParam (slot)))
                    {
                        const float v = (float) m.getControllerValue() / 127.0f;
                        if (std::abs (prm->getValue() - v) > 0.001f) prm->setValueNotifyingHost (v);
                    }
                }
        }
        if (! used) rest.addEvent (m, meta.samplePosition);
    }
    midi.swapWith (rest);
}

void TonnetzProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    audio.clear();
    applyControllers (midi); // before anything reads the hand positions

    constexpr int vel = 100, ch = 1; // lattice clicks: fixed velocity, channel 1
    constexpr bool thru = true; // incoming MIDI is always forwarded

    juce::MidiBuffer out;

    // MIDI from the host (e.g. a keyboard). Depending on the settings a key is
    //  * snapped to the nearest enabled note, or
    //  * (hand zones) moved to the hand's octave and played as a note, a one-finger chord or a root.
    // The matching note-off releases exactly what the note-on started.
    const bool snap = *apvts.getRawParameterValue (ids::snapInput) > 0.5f;
    const unsigned mask = enabledMask.load();
    const bool zones = *apvts.getRawParameterValue (ids::zonesOn) > 0.5f;
    const bool preferB = *apvts.getRawParameterValue (ids::chordType) > 0.5f;
    bool smooth = *apvts.getRawParameterValue (ids::voiceLead) > 0.5f;
    const bool dblRoot = false;
    auto param = [this] (const char* id) { return (int) std::lround (*apvts.getRawParameterValue (id)); };
    struct Hand { bool on; int inStart, outStart, mode; };
    const Hand hands[2] = { { param (ids::leftOn) != 0, param (ids::leftIn), param (ids::leftOut), param (ids::leftMode) },
                            { param (ids::rightOn) != 0, param (ids::rightIn), param (ids::rightOut), param (ids::rightMode) } };
    std::array<tn::ChordSlot, 12> chords;
    for (size_t r = 0; r < 12; ++r) chords[r] = { chordA[r].load(), chordB[r].load() };

    auto showOnLattice = [this] (int pitch, bool on)
    {
        int s1, z1, s2, z2;
        toUiFifo.prepareToWrite (1, s1, z1, s2, z2);
        if (z1 > 0) { toUiBuf[(size_t) s1] = { pitch, on }; toUiFifo.finishedWrite (1); }
    };
    const int colour = param (ids::chordColour);
    const int rich = param (ids::richness);
    // Each hand either follows the lattice (enabled notes and chords) or is locked to its own key and scale.
    std::array<unsigned, 2> handMask { mask, mask };
    std::array<std::array<tn::ChordSlot, 12>, 2> handChords { chords, chords };
    std::array<bool, 2> locked { false, false };
    for (int s = 0; s < 2 && zones; ++s)
    {
        const int scale = param (s == 0 ? ids::leftScale : ids::rightScale) - 1;
        if (scale < 0) continue;
        locked[(size_t) s] = true;
        handMask[(size_t) s] = tn::scaleMask (param (s == 0 ? ids::leftKey : ids::rightKey), scale);
        handChords[(size_t) s] = tn::chordsFromNotes (getIntervals(), handMask[(size_t) s]);
    }
    // With hand zones a key keeps its note name and plays that note where it falls inside the hand's bar (the 12
    // semitones from outStart), whatever note its bracket starts on.
    auto inBar = [zones] (int pitch, int outStart) { return zones ? outStart + tn::mod (pitch - outStart, 12) : pitch; };
    auto resolve = [&] (int mode, int pitch, int slot, int outStart)
    {
        const unsigned notes = handMask[(size_t) slot];
        const auto& own = handChords[(size_t) slot];
        tn::Voicing v;
        if (mode == 0)
        {
            const int t = snap || locked[(size_t) slot] ? tn::snapToEnabled (pitch, notes) : pitch;
            if (t >= 0) v.add (inBar (t, outStart));
            return v;
        }
        // With a colour (sus / dim / aug) any enabled note can be a chord root; plain chords need a triangle.
        const int root = colour != 0 ? tn::snapToEnabled (pitch, notes) : tn::snapToChordRoot (pitch, own, preferB);
        if (root < 0) return v; // nothing enabled: silent
        if (mode == 2) { v.add (inBar (root, outStart)); return v; }
        const unsigned triad = colour != 0 ? 0u : tn::chooseChord (tn::pitchToId (root), own, preferB);
        const auto iv = tn::buildChordIntervals (root, triad, colour, rich, notes);
        // The hand's "plays" bar is a one-octave window: the chord is voiced inside it (so dragging the bar slides
        // through the inversions). Smooth voicing instead keeps each chord close to the previous one.
        if (smooth)
        {
            v = tn::voiceIntervals (root, iv, &lastVoicing[(size_t) slot], outStart - 7, outStart + 36, dblRoot);
            lastVoicing[(size_t) slot] = v;
        }
        else
            v = tn::voiceInWindow (root, iv, outStart, dblRoot);
        return v;
    };

    // ---- arpeggiator / strum settings ----
    const bool arpOn = *apvts.getRawParameterValue (ids::arpOn) > 0.5f;
    const int arpTarget = param (ids::arpTarget), arpMode = param (ids::arpMode), arpRate = param (ids::arpRate);
    const bool strumOn = *apvts.getRawParameterValue (ids::strumOn) > 0.5f;
    const int strumTarget = param (ids::strumTarget), strumSpeed = param (ids::strumSpeed), strumOct = param (ids::strumOct);
    const int nSamples = audio.getNumSamples();
    // each hand can send on its own MIDI channel (only with hand zones on)
    const int handChannel[2] = { zones ? param (ids::leftChannel) - 1 : -1, zones ? param (ids::rightChannel) - 1 : -1 };
    auto affects = [zones] (int target, int slot) { return ! zones || target == 0 || target == slot + 1; };
    auto schedule = [this] (const Sched& e) { if (schedCount < (int) sched.size()) sched[(size_t) schedCount++] = e; };
    // a note starts / stops sounding: lattice + MIDI out notes can be shared between keys (ref-counted)
    auto sound = [&] (int c, int t, int velocity, int pos, bool fwd)
    {
        hostCount[(size_t) t].fetch_add (1);
        showOnLattice (t, true);
        if (fwd && outRef[(size_t) c][(size_t) t]++ == 0)
        {
            out.addEvent (juce::MidiMessage::noteOn (c + 1, t, (juce::uint8) velocity), pos);
        }
    };
    auto unsound = [&] (int c, int t, int pos, bool fwd)
    {
        if (hostCount[(size_t) t].load() > 0) hostCount[(size_t) t].fetch_sub (1);
        showOnLattice (t, false);
        if (fwd && --outRef[(size_t) c][(size_t) t] <= 0)
        {
            outRef[(size_t) c][(size_t) t] = 0;
            out.addEvent (juce::MidiMessage::noteOff (c + 1, t), pos);
        }
    };

    const unsigned genStart = genCounter; // presses newer than this happened in this block
    struct StrumItem { int c, t, vel, keyN, slot, idx, pos; unsigned gen; };
    std::array<StrumItem, 64> strumBuf;
    int strumN = 0;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = meta.samplePosition;
        if (m.isNoteOn())
        {
            const int c = m.getChannel() - 1, n = m.getNoteNumber();
            keysDown[(size_t) n] = true;
            for (int slot = 0; slot < 2; ++slot)
            {
                auto& h = held[(size_t) c][(size_t) n][(size_t) slot];
                if (h.count > 0) continue; // key already down
                tn::Voicing v;
                if (! zones)
                {
                    if (slot == 1) continue;
                    v = resolve (0, n, 0, 0);
                }
                else
                {
                    const auto& hand = hands[slot];
                    if (! hand.on || n < hand.inStart || n >= hand.inStart + 12) continue;
                    v = resolve (hand.mode, inBar (n, hand.outStart), slot, hand.outStart);
                }
                if (v.count == 0) continue;
                const bool arpAff = arpOn && thru && affects (arpTarget, slot);
                const bool strumAff = ! arpAff && strumOn && thru && affects (strumTarget, slot);
                h.count = 0;
                for (int i = 0; i < v.count; ++i) h.notes[(size_t) h.count++] = v.n[(size_t) i];
                if (strumAff && strumOct == 1) // strum two octaves: the notes again, an octave higher
                    for (int i = 0; i < v.count; ++i)
                    {
                        const int up = v.n[(size_t) i] + 12;
                        const auto end = h.notes.begin() + h.count;
                        if (up <= 127 && h.count < 16 && std::find (h.notes.begin(), end, up) == end) h.notes[(size_t) h.count++] = up;
                    }
                h.forwarded = thru;
                h.out = handChannel[slot] >= 0 ? handChannel[slot] : c;
                h.arp = arpAff;
                h.vel = m.getVelocity();
                h.pressPitch = zones ? inBar (n, hands[slot].outStart) : n;
                h.gen = ++genCounter;
                h.sounding = 0;
                if (arpAff)
                {
                    if (! arpRunning) { arpRunning = true; arpStep = 0; arpLastPitch = -1; arpNext = pos; }
                    continue;
                }
                for (int i = 0; i < h.count; ++i)
                {
                    const int t = h.notes[(size_t) i];
                    if (strumAff)
                    {
                        if (strumN < (int) strumBuf.size()) strumBuf[(size_t) strumN++] = { c, t, h.vel, n, slot, i, pos, h.gen };
                    }
                    else
                    {
                        sound (h.out, t, h.vel, pos, thru);
                        h.sounding |= 1u << i;
                    }
                }
            }
        }
        else if (m.isNoteOff())
        {
            const int c = m.getChannel() - 1, n = m.getNoteNumber();
            keysDown[(size_t) n] = false;
            for (int slot = 0; slot < 2; ++slot)
            {
                auto& h = held[(size_t) c][(size_t) n][(size_t) slot];
                for (int i = 0; i < h.count; ++i)
                    if (h.sounding & (1u << i)) unsound (h.out, h.notes[(size_t) i], pos, h.forwarded);
                h.count = 0;
                h.sounding = 0;
                h.arp = false;
            }
        }
        else if (thru)
        {
            // CC, pitch bend, aftertouch ... pass through; with hand channels set they follow the hands, so the
            // sustain pedal and wheels reach both instruments
            const int c = m.getChannel() - 1;
            if (c < 0 || (handChannel[0] < 0 && handChannel[1] < 0)) { out.addEvent (m, pos); continue; }
            unsigned targets = 0;
            for (int slot = 0; slot < 2; ++slot)
                if (hands[slot].on) targets |= 1u << (handChannel[slot] >= 0 ? handChannel[slot] : c);
            if (targets == 0) targets = 1u << c;
            for (int ch2 = 0; ch2 < 16; ++ch2)
                if (targets & (1u << ch2)) { auto copy = m; copy.setChannel (ch2 + 1); out.addEvent (copy, pos); }
        }
    }

    // Moving a hand's "plays" bar while keys are held re-triggers what they sound at the new position:
    // a chord is voiced inside the bar's octave (so it steps through its inversions as the bar slides over it),
    // a single note keeps its name and jumps an octave as the bar passes it. Nothing retriggers if the sounding notes
    // don't change.
    // Dragging a bar is a request to move the chord, so held chords follow the bar even with smooth voicing on
    // (which would otherwise keep them where they were).
    const bool smoothSetting = smooth;
    smooth = false;
    for (int s = 0; s < 2; ++s)
    {
        const int now = hands[s].outStart;
        const int before = lastOut[(size_t) s];
        const bool moved = zones && before >= 0 && before != now && hands[s].on;
        lastOut[(size_t) s] = now;
        if (! moved) continue;
        const auto& hand = hands[s];
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
            {
                auto& h = held[(size_t) c][(size_t) n][(size_t) s];
                if (h.count == 0 || h.gen > genStart) continue;
                std::array<int, 16> nn {};
                int nc = 0;
                lastVoicing[(size_t) s] = tn::Voicing {};
                const auto v = resolve (hand.mode, hand.mode == 1 ? h.pressPitch : inBar (n, hand.outStart), s, hand.outStart);
                for (int i = 0; i < v.count; ++i) nn[(size_t) i] = v.n[(size_t) i];
                nc = v.count;
                if (nc == 0) continue;
                if (smoothSetting && hand.mode == 1) lastVoicing[(size_t) s] = v; // the next chord voice-leads from here
                if (nc == h.count && std::equal (nn.begin(), nn.begin() + nc, h.notes.begin())) continue; // nothing changed
                for (int i = 0; i < h.count; ++i)
                    if (h.sounding & (1u << i)) unsound (h.out, h.notes[(size_t) i], 0, h.forwarded);
                h.count = nc;
                h.notes = nn;
                h.sounding = 0;
                if (h.arp) continue; // the arpeggiator picks up the new notes on its next step
                for (int i = 0; i < h.count; ++i)
                {
                    sound (h.out, h.notes[(size_t) i], h.vel, 0, h.forwarded);
                    h.sounding |= 1u << i;
                }
            }
    }

    // Notes that arrived together are strummed low to high.
    if (strumN > 0)
    {
        std::stable_sort (strumBuf.begin(), strumBuf.begin() + strumN, [] (const StrumItem& x, const StrumItem& y) { return x.t < y.t; });
        int base = strumBuf[0].pos;
        for (int i = 1; i < strumN; ++i) base = std::min (base, strumBuf[(size_t) i].pos);
        const int gap = std::max (1, (int) std::lround (tn::strumGapMs (strumSpeed) * 0.001 * sr));
        for (int i = 0; i < strumN; ++i)
        {
            const auto& it = strumBuf[(size_t) i];
            schedule ({ base + i * gap, 0, it.c, it.t, it.vel, it.keyN, it.slot, it.idx, it.gen });
        }
    }

    if (panicRequested.exchange (false))
    {
        for (int n = 0; n < 128; ++n)
            if (emitted[(size_t) n])
            {
                out.addEvent (juce::MidiMessage::noteOff (emittedChannel[(size_t) n], n), 0);
                emitted[(size_t) n] = false;
            }
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
            {
                if (outRef[(size_t) c][(size_t) n] > 0) out.addEvent (juce::MidiMessage::noteOff (c + 1, n), 0);
                outRef[(size_t) c][(size_t) n] = 0;
                for (auto& slotHeld : held[(size_t) c][(size_t) n]) slotHeld = Held {};
            }
        for (int c = 1; c <= 16; ++c) out.addEvent (juce::MidiMessage::allNotesOff (c), 0);
        for (auto& v : lastVoicing) v = tn::Voicing {};
            schedCount = 0;
        arpRunning = false;
        int s1, z1, s2, z2; // drop pending UI events
        toAudioFifo.prepareToRead (toAudioFifo.getNumReady(), s1, z1, s2, z2);
        toAudioFifo.finishedRead (z1 + z2);
    }

    // ---- arpeggiator: one step at a time, at the host tempo (120 bpm when the host gives none) ----
    if (arpRunning && ! arpOn) // switched off while keys are held: they play as plain notes again
    {
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
                for (auto& h : held[(size_t) c][(size_t) n])
                    if (h.count > 0 && h.arp)
                    {
                        h.arp = false;
                        for (int i = 0; i < h.count; ++i) { sound (h.out, h.notes[(size_t) i], h.vel, 0, h.forwarded); h.sounding |= 1u << i; }
                    }
        arpRunning = false;
    }
    if (arpRunning)
    {
        double bpm = 120.0;
        if (auto* ph = getPlayHead())
            if (auto info = ph->getPosition())
                if (auto b = info->getBpm())
                    if (*b > 20.0) bpm = *b;
        const int stepLen = std::max (2, (int) std::lround (sr * 60.0 / bpm * tn::arpStepBeats (arpRate)));
        const int gate = std::max (1, std::min (stepLen - 1, (int) (stepLen * 0.8)));
        struct PoolE { int t, c, vel; };
        while (arpRunning && arpNext < nSamples)
        {
            std::array<PoolE, 256> pool;
            std::array<std::array<bool, 128>, 16> seen {};
            int np = 0;
            for (int c = 0; c < 16; ++c)
                for (int n = 0; n < 128; ++n)
                    for (auto& h : held[(size_t) c][(size_t) n])
                        if (h.count > 0 && h.arp)
                            for (int i = 0; i < h.count; ++i)
                            {
                                const int t = h.notes[(size_t) i];
                                if (! seen[(size_t) h.out][(size_t) t] && np < (int) pool.size()) { seen[(size_t) h.out][(size_t) t] = true; pool[(size_t) np++] = { t, h.out, h.vel }; }
                            }
            if (np == 0) { arpRunning = false; break; }
            std::sort (pool.begin(), pool.begin() + np, [] (const PoolE& x, const PoolE& y) { return x.t < y.t; });
            int idx = tn::arpIndex (arpMode, arpStep, np, rng.nextInt (np));
            if (arpMode == tn::arpRandom && np > 1 && pool[(size_t) idx].t == arpLastPitch)
                idx = (idx + 1 + rng.nextInt (np - 1)) % np; // never the same note twice in a row
            ++arpStep;
            const auto& e = pool[(size_t) idx];
            arpLastPitch = e.t;
            schedule ({ arpNext, 1, e.c, e.t, e.vel, 0, 0, 0, 0 });
            schedule ({ arpNext + gate, 2, e.c, e.t, 0, 0, 0, 0, 0 });
            arpNext += stepLen;
        }
        if (arpRunning) arpNext -= nSamples;
    }

    // ---- timed events due in this block (strummed notes, arpeggiator notes and their gate ends) ----
    {
        int w = 0;
        for (int i = 0; i < schedCount; ++i)
        {
            const Sched e = sched[(size_t) i];
            if (e.time >= nSamples) { sched[(size_t) w] = e; sched[(size_t) w++].time -= nSamples; continue; }
            if (e.kind == 0)
            {
                auto& h = held[(size_t) e.c][(size_t) e.keyN][(size_t) e.slot];
                if (h.count > 0 && h.gen == e.gen && ! (h.sounding & (1u << e.idx)))
                {
                    sound (h.out, e.t, e.vel, std::max (0, e.time), h.forwarded);
                    h.sounding |= 1u << e.idx;
                }
            }
            else if (e.kind == 1) sound (e.c, e.t, e.vel, std::max (0, e.time), true);
            else unsound (e.c, e.t, std::max (0, e.time), true);
        }
        schedCount = w;
    }

    // events generated by the editor
    int s1, z1, s2, z2;
    toAudioFifo.prepareToRead (toAudioFifo.getNumReady(), s1, z1, s2, z2);
    auto handle = [&] (const UiEvent& e)
    {
        if (e.on)
        {
            out.addEvent (juce::MidiMessage::noteOn (ch, e.pitch, (juce::uint8) vel), 0);
            emitted[(size_t) e.pitch] = true;
            emittedChannel[(size_t) e.pitch] = ch;
        }
        else
        {
            out.addEvent (juce::MidiMessage::noteOff (emittedChannel[(size_t) e.pitch], e.pitch), 0);
            emitted[(size_t) e.pitch] = false;
        }
    };
    for (int i = 0; i < z1; ++i) handle (toAudioBuf[(size_t) (s1 + i)]);
    for (int i = 0; i < z2; ++i) handle (toAudioBuf[(size_t) (s2 + i)]);
    toAudioFifo.finishedRead (z1 + z2);

    applyDetune (out);
    midi.swapWith (out);
}

void TonnetzProcessor::applyDetune (juce::MidiBuffer& out)
{
    const float cents = *apvts.getRawParameterValue (ids::detune);
    const float range = *apvts.getRawParameterValue (ids::bendRange);
    const int offset = juce::roundToInt (cents / (range * 100.0f) * 8192.0f);
    const bool changed = offset != lastBendOffset;
    lastBendOffset = offset;

    detuned.clear();
    auto bend = [this, offset] (int c, int pos)
    {
        detuned.addEvent (juce::MidiMessage::pitchWheel (c + 1, juce::jlimit (0, 16383, wheel[(size_t) c] + offset)), pos);
        bentCh[(size_t) c] = offset != 0;
    };
    // a new amount reaches held notes straight away; going back to zero restores the wheel
    for (int c = 0; changed && c < 16; ++c)
        if (bentCh[(size_t) c] || (offset != 0 && usedCh[(size_t) c]))
            bend (c, 0);

    for (const auto meta : out)
    {
        const auto m = meta.getMessage();
        const int c = m.getChannel() - 1; // -1 for system messages
        if (c >= 0 && m.isPitchWheel())
        {
            wheel[(size_t) c] = m.getPitchWheelValue();
            bend (c, meta.samplePosition);
            continue;
        }
        if (c >= 0 && m.isNoteOn())
        {
            usedCh[(size_t) c] = true;
            // sent before every note so an instrument loaded later still gets it
            if (offset != 0) bend (c, meta.samplePosition);
        }
        detuned.addEvent (m, meta.samplePosition);
    }
    out.swapWith (detuned);
}


// ---------------------------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------------------------
void TonnetzProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (savedEditorWidth > 0) state.setProperty ("editorWidth2", savedEditorWidth, nullptr);
    for (int i = 0; i < numCcSlots; ++i) state.setProperty ("cc" + juce::String (i), ccMap[(size_t) i].load(), nullptr);
    {
        const juce::ScopedLock sl (enabledLock);
        state.setProperty ("enabledSet", juce::String (enabled.serialize()), nullptr);
        state.setProperty ("appliedRoot", appliedRoot, nullptr);
        state.setProperty ("appliedScale", appliedScale, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void TonnetzProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            savedEditorWidth = (int) vt.getProperty ("editorWidth2", 0); // older "editorWidth" values are ignored on purpose
            apvts.replaceState (vt);
            for (int i = 0; i < numCcSlots; ++i) setCcMapping (i, (int) vt.getProperty ("cc" + juce::String (i), -1));
            if (vt.hasProperty ("enabledSet"))
            {
                {
                    const juce::ScopedLock sl (enabledLock);
                    enabled.deserialize (vt.getProperty ("enabledSet").toString().toStdString());
                    appliedRoot = (int) vt.getProperty ("appliedRoot", 0);
                    appliedScale = (int) vt.getProperty ("appliedScale", 0);
                    refreshMask();
                }
                ++enabledRevision;
            }
            else
                applyScale ((int) std::lround (*apvts.getRawParameterValue (ids::scaleRoot)),
                            (int) std::lround (*apvts.getRawParameterValue (ids::scaleType)));
        }
}

juce::AudioProcessorEditor* TonnetzProcessor::createEditor() { return new TonnetzEditor (*this); }

#ifdef JucePlugin_Name
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TonnetzProcessor(); }
#endif
