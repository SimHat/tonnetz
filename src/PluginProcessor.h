// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <vector>

#include "TonnetzCore.h"

// Parameter IDs
namespace ids
{
inline constexpr const char* tonnetz = "tonnetz";       // index into tn::tonnetze()
inline constexpr const char* dual = "dual";             // chicken-wire view
inline constexpr const char* trace = "trace";           // trace trajectory
inline constexpr const char* snapInput = "snapInput"; // snap incoming notes to enabled notes
inline constexpr const char* dark = "dark";           // dark colour theme (default)
inline constexpr const char* detune = "detune";       // cents, applied to everything sent (as pitch bend)
inline constexpr const char* bendRange = "bendRange"; // the receiving instrument's pitch bend range, semitones
inline constexpr const char* zonesOn = "zonesOn";       // hand zones (remap physical keys to hand octaves)
inline constexpr const char* leftOn = "leftOn";
inline constexpr const char* rightOn = "rightOn";
inline constexpr const char* leftIn = "leftKeys";         // first physical key (MIDI note); a hand spans 12 keys
inline constexpr const char* leftOut = "leftPlays";       // first sounding note (MIDI note)
inline constexpr const char* rightIn = "rightKeys";
inline constexpr const char* rightOut = "rightPlays";
inline constexpr const char* leftMode = "leftMode";     // 0 notes, 1 chord, 2 root only
inline constexpr const char* rightMode = "rightMode";
inline constexpr const char* chordType = "chordType";   // 0 major-type first, 1 minor-type first
inline constexpr const char* chordColour = "chordColour"; // 0 plain, 1 sus, 2 dim, 3 aug
inline constexpr const char* richness = "richness";       // 0 triad, 1 +7th, 2 +9th, 3 +11th, 4 +13th
inline constexpr const char* voiceLead = "voiceLead";   // smooth voicing between chords
inline constexpr const char* arpOn = "arpOn";           // arpeggiator
inline constexpr const char* arpTarget = "arpTarget";   // 0 all, 1 left hand, 2 right hand
inline constexpr const char* arpMode = "arpMode";       // 0 up, 1 down, 2 up/down, 3 random
inline constexpr const char* arpRate = "arpRate";       // 0 = 1/4, 1 = 1/8, 2 = 1/16
inline constexpr const char* strumOn = "strumOn";
inline constexpr const char* strumTarget = "strumTarget"; // 0 all, 1 left hand, 2 right hand
inline constexpr const char* strumSpeed = "strumSpeed";   // 0..4 = speed 1..5 (5 = slowest)
inline constexpr const char* strumOct = "strumOct";       // 0 = 1 octave, 1 = 2 octaves
inline constexpr const char* scaleRoot = "scaleRoot";   // key for scale snapping (C = 0)
inline constexpr const char* scaleType = "scaleType";   // index into tn::scales()
inline constexpr const char* leftKey = "leftKey";       // per-hand scale lock (hand zones only)
inline constexpr const char* leftScale = "leftScale";   // 0 = use the lattice, else tn::scales()[value - 1]
inline constexpr const char* rightKey = "rightKey";
inline constexpr const char* rightScale = "rightScale";
inline constexpr const char* leftChannel = "leftChannel";   // 0 = the keyboard's channel, else MIDI channel 1..16
inline constexpr const char* rightChannel = "rightChannel";
}

class TonnetzProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    TonnetzProcessor();
    ~TonnetzProcessor() override;

    // ---- AudioProcessor ---------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Tonnetz Chords"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // MIDI control of the hand positions (slot 0 left bracket, 1 left bar, 2 right bracket, 3 right bar).
    // A mapping is channel * 128 + controller number; -1 means none. Mapped controllers are not passed on.
    static constexpr int numCcSlots = 4;
    static const char* ccParam (int slot);
    void learnCc (int slot) { ccLearn = slot; }   // -1 cancels
    int getCcLearn() const { return ccLearn.load(); }
    int getCcMapping (int slot) const { return ccMap[(size_t) slot].load(); }
    void setCcMapping (int slot, int value) { ccMap[(size_t) slot] = value; }

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- chord API (message thread only) ----------------------------------------------------
    // Presses a set of MIDI pitches; returns a token for releasePitches().
    int pressPitches (const std::vector<int>& pitches);
    void releasePitches (int token);
    void allNotesOff();

    // Pitch-class activity (index = tonnetz note id, 0 = A) from our own clicks and the host.
    std::array<int, 12> getPitchClassCounts() const;
    // Called on the message thread for every note the host sends us (for trace mode).
    std::function<void (int pitch, bool on)> onHostNote;

    juce::AudioProcessorValueTreeState apvts;

    int getCentre() const { return 60; }   // lattice chords are centred on C4
    bool getDoubleRoot() const { return false; }
    tn::Intervals getIntervals() const;

    // ---- enabled (playable) elements; thread-safe -------------------------------------------
    bool isEnabled (const std::vector<int>& noteIds) const;
    void toggleEnabled (const std::vector<int>& noteIds);
    void applyScale (int rootPitchClass, int scaleIndex);
    void enableAll();
    void clearEnabled();
    tn::EnabledSet getEnabledSnapshot() const;
    int getEnabledRevision() const { return enabledRevision.load(); }
    // Keyboard display: pitches currently sounding (message thread) and physical keys held.
    void getActivePitches (std::array<bool, 128>& out) const;
    void getKeysDown (std::array<bool, 128>& out) const;
    // The key/scale the current enabled set was last snapped to.
    void getAppliedScale (int& root, int& scale) const;

    // The editor's last size (persisted with the state).
    int savedEditorWidth = 0;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;

    mutable juce::CriticalSection enabledLock;
    tn::EnabledSet enabled;
    int appliedRoot = 0, appliedScale = 0;
    std::atomic<unsigned> enabledMask { 0 }; // enabled single notes as a bitmask (audio thread reads this)
    void refreshMask(); // caller holds enabledLock
    std::atomic<int> enabledRevision { 0 };

    struct UiEvent { int pitch; bool on; };
    static constexpr int fifoSize = 2048;
    juce::AbstractFifo toAudioFifo { fifoSize };
    std::array<UiEvent, fifoSize> toAudioBuf {};
    juce::AbstractFifo toUiFifo { fifoSize };
    std::array<UiEvent, fifoSize> toUiBuf {};

    // message-thread chord bookkeeping
    std::array<int, 128> uiCount {};
    std::map<int, std::vector<int>> pressed;
    int nextToken = 1;
    void uiNoteOn (int pitch);
    void uiNoteOff (int pitch);

    // audio-thread state
    std::array<std::atomic<int>, 128> hostCount {};
    std::array<bool, 128> emitted {};
    std::array<int, 128> emittedChannel {};
    std::atomic<bool> panicRequested { false };
    // host note bookkeeping: what each incoming (channel, note) is currently sounding, per hand slot
    struct Held
    {
        int count = 0;
        std::array<int, 16> notes {};
        bool forwarded = false;
        int out = 0;           // MIDI channel (0..15) its notes were sent on; note-offs must use the same one
        bool arp = false;      // owned by the arpeggiator: the notes are a pool, not sounded directly
        unsigned sounding = 0; // bit i set = notes[i] is currently sounding
        int vel = 100;
        int pressPitch = 0;    // the pitch the key mapped to when pressed (a held chord keeps its root while the bar moves)
        unsigned gen = 0;      // identifies this press (stale strum events are dropped)
    };
    std::array<std::array<std::array<Held, 2>, 128>, 16> held;
    std::array<tn::Voicing, 2> lastVoicing;
    std::array<std::atomic<bool>, 128> keysDown {};
    std::array<std::atomic<unsigned>, 12> chordA {}, chordB {}; // enabled chords per root id (see tn::enabledChords)
    int maskTonnetz = -1;
    std::array<std::array<int, 128>, 16> outRef {};

    // timed events (strummed notes, arpeggiator notes and their gate ends); `time` is samples from the block start
    struct Sched { int time = 0, kind = 0, c = 0, t = 0, vel = 0, keyN = 0, slot = 0, idx = 0; unsigned gen = 0; }; // kind 0 strum on, 1 arp on, 2 arp off
    std::array<Sched, 256> sched;
    int schedCount = 0;
    bool arpRunning = false;
    int arpNext = 0, arpStep = 0, arpLastPitch = -1;
    unsigned genCounter = 0;
    std::array<int, 2> lastOut { -1, -1 }; // "plays from" of each hand as of the previous block
    juce::Random rng;

    double sr = 44100.0;

    // detune: the output is rewritten so each channel carries (pitch wheel + detune offset)
    void applyDetune (juce::MidiBuffer&);
    juce::MidiBuffer detuned;
    std::array<int, 16> wheel { 8192, 8192, 8192, 8192, 8192, 8192, 8192, 8192,
                                8192, 8192, 8192, 8192, 8192, 8192, 8192, 8192 }; // incoming pitch wheel
    std::array<bool, 16> usedCh {};   // channels we have sent notes on
    std::array<bool, 16> bentCh {};   // channels currently carrying a detune offset
    int lastBendOffset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonnetzProcessor)

    std::array<std::atomic<int>, numCcSlots> ccMap { -1, -1, -1, -1 };
    std::atomic<int> ccLearn { -1 };
    void applyControllers (juce::MidiBuffer&);
};
