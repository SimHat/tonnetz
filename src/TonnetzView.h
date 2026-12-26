// SPDX-License-Identifier: GPL-3.0-or-later
// The main lattice: Tonnetz (triangular grid) or its dual, the "chicken-wire" hexagonal tiling.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>

#include "InfoPanel.h"
#include "TonnetzCore.h"

class TonnetzProcessor;

// A magnifying glass with a plus or a minus in it.
class ZoomButton : public juce::Button
{
public:
    explicit ZoomButton (bool zoomsIn) : juce::Button (zoomsIn ? "Zoom in" : "Zoom out"), in (zoomsIn) { setTooltip (getName()); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    bool in;
};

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
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr double minZoom = 0.5, maxZoom = 2.0;
    void setZoomLevel (double level); // 1 = default
    double getZoomLevel() const;
    ZoomButton zoomOut { false }, zoomIn { true };

    // Exposed for tests: which lattice element lies under a point (component coordinates).
    std::vector<tn::Node> hitTest (juce::Point<float> p) const;
    juce::Point<float> nodePosition (tn::Node) const;

private:
    void timerCallback() override;

    // coordinate helpers: at the default zoom the patch holding every chord just fits the component; the lattice
    // repeats around it
    std::vector<tn::Node> visibleNodes() const;
    void panTo (tn::Pt svg);
    void layout();
    double pxPerUnit() const { return zoom; }
    tn::Pt toPx (tn::Pt svg) const { return { (svg.x + tx) * zoom, (svg.y + ty) * zoom }; }
    tn::Pt toSvg (juce::Point<float> px) const { return { px.x / zoom - tx, px.y / zoom - ty }; }

    void paintTonnetz (juce::Graphics&);
    void paintChicken (juce::Graphics&);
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

    // the lattice patch on screen
    tn::Domain domain = tn::domainFor (tn::tonnetze()[(size_t) tn::defaultTonnetzIndex]);
    double zoom = 1.0, tx = 0, ty = 0;

    // trace mode pans the lattice to follow the path
    double panX = 0, panY = 0, panFromX = 0, panFromY = 0, panToX = 0, panToY = 0;
    juce::uint32 panStart = 0;
    bool panning = false;
};
