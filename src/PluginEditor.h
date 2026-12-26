// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

#include "KeyboardView.h"
#include "PluginProcessor.h"
#include "SelectorBar.h"
#include "TonnetzView.h"

class TonnetzEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TonnetzEditor (TonnetzProcessor&);
    ~TonnetzEditor() override;

    void resized() override;

    // logical (unscaled) design size
    static constexpr int baseWidth = 1180, baseHeight = 960;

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
        SelectorBar selector;
        KeyboardView keyboard;
        juce::ToggleButton traceBox { "Trace trajectory (experimental)" };
        juce::Label warning;

        // plugin-specific controls
        juce::ToggleButton darkBox { "Dark mode" };
        juce::Slider detune { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        juce::ComboBox bendRange;
        juce::Label detuneLabel { {}, "Detune (cents)" }, bendLabel { {}, "Synth bend range" };
        juce::ToggleButton snapIn { "Snap MIDI input to enabled notes" };
        juce::TextButton reset { "Reset trace" };

        // scale snapping
        juce::Label keyLabel { {}, "Key" }, scaleLabel { {}, "Scale" };
        juce::ComboBox keyBox, scaleBox;
        juce::Label leftScaleLabel { {}, "Left hand" }, rightScaleLabel { {}, "Right hand" };
        juce::ComboBox leftKeyBox, leftScaleBox, rightKeyBox, rightScaleBox;
        // hand zones / one-finger chords
        juce::ToggleButton zonesBox { "Hand zones" }, leftBox { "Left" }, rightBox { "Right" }, voiceBox { "Smooth voicing" };
        juce::ComboBox leftMode, rightMode, chordTypeBox;
        // chord colour / richness: always-visible one-click choices
        std::array<juce::TextButton, 4> colourBtns;
        std::array<juce::TextButton, 5> richBtns;
        juce::Label colourLabel { {}, "Chord colour" }, richLabel { {}, "Richness" };
        void syncChips();
        juce::TooltipWindow tooltips { this, 500 };
        juce::Label chordTypeLabel { {}, "Chords" };
        // arpeggiator / strum
        juce::ToggleButton arpBox { "Arpeggiator" }, strumBox { "Strum" };
        juce::ComboBox arpTarget, arpMode, arpRate, strumTarget, strumSpeed, strumOct;
        juce::Label arpRateLabel { {}, "Rate" }, strumSpeedLabel { {}, "Speed" };
        juce::TextButton resnap { "Re-snap" }, enableAll { "Enable all" }, clearAll { "Clear all" };

        std::array<int, 12> counts {};
        juce::String chord;
        bool connected = true;
    };

    void timerCallback() override;
    void applyTheme (bool dark);

    TonnetzProcessor& proc;
    juce::LookAndFeel_V4 laf;
    Content content;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAtt> detuneAtt;
    std::unique_ptr<ComboAtt> bendRangeAtt;
    std::unique_ptr<ButtonAtt> darkAtt, zonesAtt, leftAtt, rightAtt, voiceAtt;
    std::unique_ptr<ComboAtt> leftModeAtt, rightModeAtt, chordTypeAtt;
    std::unique_ptr<ButtonAtt> snapAtt, traceAtt;
    std::unique_ptr<ComboAtt> keyAtt, scaleAtt;
    std::unique_ptr<ComboAtt> leftKeyAtt, leftScaleAtt, rightKeyAtt, rightScaleAtt;
    std::unique_ptr<ButtonAtt> arpAtt, strumAtt;
    std::unique_ptr<ComboAtt> arpTargetAtt, arpModeAtt, arpRateAtt, strumTargetAtt, strumSpeedAtt, strumOctAtt;
    int lastRevision = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonnetzEditor)
};
