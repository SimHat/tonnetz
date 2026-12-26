// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

#include "KeyboardView.h"
#include "PluginProcessor.h"
#include "TonnetzView.h"

// Rounded "chip" buttons, toggles and drop-downs.
class ChipLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

class TonnetzEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TonnetzEditor (TonnetzProcessor&);
    ~TonnetzEditor() override;

    void resized() override;

    // logical (unscaled) design size
    static constexpr int baseWidth = 1180, baseHeight = 856;

    // test hooks
    TonnetzView& getTonnetzView() { return content.view; }

private:
    bool sizeRemembered = false;
    struct Content : public juce::Component
    {
        explicit Content (TonnetzProcessor& p);
        void paint (juce::Graphics&) override;
        void resized() override;
        void applyColours();

        TonnetzProcessor& proc;
        TonnetzView view;
        KeyboardView keyboard;
        juce::ComboBox tonnetzBox;
        juce::ToggleButton dualBox { "Dual" }, traceBox { "Trace" };
        juce::Label warning;

        // plugin-specific controls
        juce::ToggleButton darkBox { "Dark" };
        juce::Slider detune { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        juce::ComboBox bendRange;
        juce::Label detuneLabel { {}, "Detune" }, bendLabel { {}, "Synth bend range" };
        juce::ToggleButton snapIn { "Snap keyboard to scale" };
        juce::TextButton reset { "Reset trace" };

        // scale snapping
        juce::ComboBox keyBox, scaleBox;
        juce::ComboBox leftKeyBox, leftScaleBox, rightKeyBox, rightScaleBox;
        // hand zones / one-finger chords
        juce::ToggleButton zonesBox { "Hand zones" }, leftBox { "On" }, rightBox { "On" }, voiceBox { "Smooth voicing" };
        juce::ComboBox chordTypeBox, leftChannelBox, rightChannelBox;
        std::array<std::array<juce::TextButton, 3>, 2> modeBtns; // [hand][notes, chord, root]
        // chord colour / richness: always-visible one-click choices
        std::array<juce::TextButton, 4> colourBtns;
        std::array<juce::TextButton, 5> richBtns;
        void syncChips();
        juce::TooltipWindow tooltips { this, 500 };
        juce::Label chordTypeLabel { {}, "Prefer" };
        // arpeggiator / strum
        juce::ToggleButton arpBox { "Arpeggiator" }, strumBox { "Strum" };
        juce::ComboBox arpTarget, arpMode, arpRate, strumTarget, strumSpeed, strumOct;
        juce::TextButton resnap { "Re-snap" }, enableAll { "Enable all" }, clearAll { "Clear all" };

        std::array<int, 12> counts {};
        juce::String chord;
        bool connected = true;
    };

    void timerCallback() override;
    void applyTheme (bool dark);

    TonnetzProcessor& proc;
    ChipLookAndFeel laf;
    Content content;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAtt> detuneAtt;
    std::unique_ptr<ComboAtt> bendRangeAtt;
    std::unique_ptr<ButtonAtt> darkAtt, zonesAtt, leftAtt, rightAtt, voiceAtt;
    std::unique_ptr<ComboAtt> chordTypeAtt, tonnetzAtt, leftChannelAtt, rightChannelAtt;
    std::unique_ptr<ButtonAtt> dualAtt;
    std::unique_ptr<ButtonAtt> snapAtt, traceAtt;
    std::unique_ptr<ComboAtt> keyAtt, scaleAtt;
    std::unique_ptr<ComboAtt> leftKeyAtt, leftScaleAtt, rightKeyAtt, rightScaleAtt;
    std::unique_ptr<ButtonAtt> arpAtt, strumAtt;
    std::unique_ptr<ComboAtt> arpTargetAtt, arpModeAtt, arpRateAtt, strumTargetAtt, strumSpeedAtt, strumOctAtt;
    int lastRevision = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonnetzEditor)
};
