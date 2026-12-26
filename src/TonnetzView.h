// SPDX-License-Identifier: GPL-3.0-or-later
// The main lattice: Tonnetz (triangular grid) or its dual, the "chicken-wire" hexagonal tiling.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>

#include "InfoPanel.h"
#include "TonnetzCore.h"

class TonnetzProcessor;

class TonnetzView : public juce::Component, private juce::Timer
{
public:
    explicit TonnetzView (TonnetzProcessor&);
    ~TonnetzView() override;

    void setConfig (int tonnetzIndex, bool dual, bool trace);
    void setActiveCounts (const std::array<int, 12>& c);

    // Notes that did not originate on the lattice (host MIDI, clock clicks): used by trace mode.
    void externalNote (int pitch, bool on);

    void resetTrace();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { releaseCurrent(); }
    void mouseExit (const juce::MouseEvent&) override {}

    // Exposed for tests: which lattice element lies under a point (component coordinates).
    std::vector<tn::Node> hitTest (juce::Point<float> p) const;

private:
    void timerCallback() override;

    // coordinate helpers: the site shows its svg at 2x with a translation (tx, ty)
    static double pxPerUnit() { return 1.64; }
    tn::Pt toPx (tn::Pt svg) const { return { (svg.x + tx) * pxPerUnit(), (svg.y + ty) * pxPerUnit() }; }
    tn::Pt toSvg (juce::Point<float> px) const { return { px.x / pxPerUnit() - tx, px.y / pxPerUnit() - ty }; }
    juce::Rectangle<double> boundsSvg() const { return { -tx, -ty, getWidth() / pxPerUnit(), getHeight() / pxPerUnit() }; }

    void paintTonnetz (juce::Graphics&, const std::vector<tn::Node>&);
    void paintChicken (juce::Graphics&, const std::vector<tn::Node>&);
    void drawNote (juce::Graphics&, tn::Node, bool withText);
    void drawTrichord (juce::Graphics&, const std::vector<tn::Node>&);
    void drawDichord (juce::Graphics&, const std::vector<tn::Node>&);

    // enabled-element helpers (elements are identified by the pitch classes they contain)
    std::vector<int> idsOf (const std::vector<tn::Node>& nodes) const
    {
        std::vector<int> v;
        for (auto& n : nodes) v.push_back (tn::noteId (n, iv));
        return v;
    }
    bool isOn (const std::vector<tn::Node>& nodes) const { return en.isEnabled (idsOf (nodes)); }
    tn::EnabledSet en; // snapshot taken at the start of each paint

    int chordState (const std::vector<tn::Node>&) const; // -1 free, 0 off, 1 visited, 2 active
    bool freeActive (const std::vector<tn::Node>&) const;

    // chicken-wire geometry (svg units, absolute)
    tn::Pt chickenCentre (const std::vector<tn::Node>&) const;
    std::array<tn::Pt, 2> chickenDichordSegment (const std::vector<tn::Node>&) const;
    std::vector<tn::Pt> hexagon (tn::Node) const;

    void press (const std::vector<tn::Node>& nodes);
    void releaseCurrent();
    void panTo (tn::Pt svg);
    void processExternalBuffer();

    TonnetzProcessor& proc;
    InfoPanel info;

    int tonnetzIndex = tn::defaultTonnetzIndex;
    tn::Intervals iv = tn::tonnetze()[(size_t) tn::defaultTonnetzIndex];
    bool dual = false, trace = false;
    std::array<int, 12> counts {};

    // current click state
    std::vector<tn::Node> heldNodes;
    std::vector<int> heldPitches;
    int heldToken = 0;
    bool holding = false;

    // trace mode
    tn::Trace tr;
    std::vector<int> extOn, extOff;
    juce::uint32 extLast = 0;

    // pan animation
    double tx = 0, ty = 0;
    double panFromX = 0, panFromY = 0, panToX = 0, panToY = 0;
    juce::uint32 panStart = 0;
    bool panning = false;
};
