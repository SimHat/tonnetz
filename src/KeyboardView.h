// SPDX-License-Identifier: GPL-3.0-or-later
// Keyboard strip with the two "hand" zones. For each hand:
//   * the bracket on the keys = the physical keys (12 keys, starting on any note) that belong to that hand
//   * the line under the keys = the 12 keys that hand actually plays, starting on any note
// Drag a hand's tab (L / R) to move its bracket, or drag its line to move what it plays.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

class TonnetzProcessor;

class KeyboardView : public juce::Component
{
public:
    explicit KeyboardView (TonnetzProcessor& p) : proc (p) {}

    // Polls the processor and repaints when something changed.
    void update();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    // Which hand position is under the point, as a processor controller slot (-1 none).
    int controlSlotAt (juce::Point<float>) const;

    // The drag logic behind the mouse handlers (also used by the tests).
    void beginDrag (juce::Point<float>);
    void dragTo (juce::Point<float>);
    void endDrag();
    float whiteKeyWidth() const { return whiteWidth(); }
    juce::Point<float> lineHandle (bool right) const;
    juce::Point<float> tabHandle (bool right) const;

    static constexpr int numOctaves = 8; // MIDI 0..95 (C-1 .. B6)
    static constexpr int maxStart = numOctaves * 12 - 12; // a hand covers 12 keys

private:
    enum class Target { none, leftBracket, rightBracket, leftLine, rightLine };

    float whiteWidth() const { return (float) getWidth() / (7.0f * numOctaves); }
    float keyLeft (int pitch) const;
    float keyRight (int pitch) const;
    float octaveWidth() const { return 7.0f * whiteWidth(); }
    float keyboardTop() const { return 16.0f; }
    float keyboardHeight() const { return (float) getHeight() - 16.0f - 22.0f; }
    juce::Rectangle<float> tabRect (bool right, int start) const;
    juce::Rectangle<float> lineRect (bool right, int start) const;
    Target hitTarget (juce::Point<float>) const;
    const char* paramFor (Target) const;
    void setFromX (float x);

    TonnetzProcessor& proc;

    // cached display state
    std::array<bool, 128> active {}, down {};
    int params[8] {};
    bool zones = false, leftOn = true, rightOn = true;
    int learning = -1;
    void showControlMenu (int slot);

    Target dragging = Target::none;
    float dragStartX = 0;
    int dragStartValue = 0;
};
