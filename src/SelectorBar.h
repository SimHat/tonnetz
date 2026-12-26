// SPDX-License-Identifier: GPL-3.0-or-later
// The row of interval-set buttons (1,1,10 ... 4,4,4) plus the "Dual" toggle.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class SelectorBar : public juce::Component
{
public:
    void setState (int tonnetzIndex, bool dual);

    std::function<void (int)> onSelect;
    std::function<void (bool)> onDual;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cell (int i) const; // i = 0..11 options, 12 = dual
    int cellAt (juce::Point<float>) const;

    int index = 9, hovered = -1;
    bool isDual = false;
};
