// SPDX-License-Identifier: GPL-3.0-or-later
// The "Info" button at the top right of the lattice that expands into an explanation panel.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class InfoPanel : public juce::Component
{
public:
    InfoPanel();

    void setDual (bool isDual);
    // Sets bounds according to collapsed/expanded state, relative to the parent's size.
    void layoutInParent();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Rectangle<float> buttonRect() const;
    float scale() const;

    bool expanded = false, dual = false, overButton = false;
    float scrollY = 0;
};
