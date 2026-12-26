// SPDX-License-Identifier: GPL-3.0-or-later
#include "TonnetzView.h"
#include "PluginProcessor.h"
#include "Style.h"

using tn::Node;
using tn::Pt;

TonnetzView::TonnetzView (TonnetzProcessor& p) : proc (p)
{
    addAndMakeVisible (info);
    tr.reset (iv);
    startTimerHz (30);
}

TonnetzView::~TonnetzView()
{
    stopTimer();
    releaseCurrent();
}

void TonnetzView::resized()
{
    layout();
    info.layoutInParent();
}

void TonnetzView::layout()
{
    domain = tn::domainFor (iv);
    juce::Rectangle<double> box;
    bool first = true;
    for (auto& n : domain.nodes())
    {
        const auto p = tn::logicalToSvg (n);
        const juce::Rectangle<double> dot (p.x - 0.01, p.y - 0.01, 0.02, 0.02);
        box = first ? dot : box.getUnion (dot);
        first = false;
    }
    box = box.expanded (34.0); // room for the note circles and the dual view's hexagons
    zoom = std::max (0.1, std::min ({ getWidth() / box.getWidth(), getHeight() / box.getHeight(), 3.0 }));
    tx = getWidth() / (2.0 * zoom) - box.getCentreX();
    ty = getHeight() / (2.0 * zoom) - box.getCentreY();
}

juce::Point<float> TonnetzView::nodePosition (Node n) const
{
    const auto p = toPx (tn::logicalToSvg (n));
    return { (float) p.x, (float) p.y };
}

void TonnetzView::setConfig (int idx, bool d, bool t)
{
    idx = juce::jlimit (0, 11, idx);
    const bool idxChanged = idx != tonnetzIndex;
    const bool traceChanged = t != trace;
    if (! idxChanged && d == dual && ! traceChanged) return;

    releaseCurrent();
    tonnetzIndex = idx;
    iv = tn::tonnetze()[(size_t) idx];
    dual = d;
    trace = t;
    if (idxChanged || traceChanged)
    {
        tr.reset (iv);
        extOn.clear();
        extOff.clear();
    }
    layout();
    info.setDual (dual);
    repaint();
}

void TonnetzView::setActiveCounts (const std::array<int, 12>& c)
{
    if (c != counts) { counts = c; repaint(); }
}

void TonnetzView::resetTrace()
{
    tr.reset (iv);
    extOn.clear();
    extOff.clear();
    repaint();
}

// ---------------------------------------------------------------------------------------------
// trace mode helpers
// ---------------------------------------------------------------------------------------------
void TonnetzView::externalNote (int pitch, bool on)
{
    if (! trace) return;
    if (on) { extOn.push_back (pitch); extLast = juce::Time::getMillisecondCounter(); }
    else if (! extOn.empty()) extOff.push_back (pitch); // its note-on may still be buffered
    else { tr.removeActive ({ pitch }); repaint(); }
}

void TonnetzView::processExternalBuffer()
{
    // notes arriving within 50 ms of each other count as one chord (as on the site)
    if (extOn.empty() || juce::Time::getMillisecondCounter() - extLast < 50) return;
    tr.addChord (extOn);
    extOn.clear();
    for (int p : extOff) tr.removeActive ({ p });
    extOff.clear();
    repaint();
}

void TonnetzView::timerCallback() { processExternalBuffer(); }

// ---------------------------------------------------------------------------------------------
// state helpers
// ---------------------------------------------------------------------------------------------
bool TonnetzView::freeActive (const std::vector<Node>& nodes) const
{
    for (auto& n : nodes) if (counts[(size_t) tn::noteId (n, iv)] <= 0) return false;
    return true;
}

int TonnetzView::chordState (const std::vector<Node>& nodes) const
{
    return trace ? tr.chordStatus (nodes) : -1;
}

// ---------------------------------------------------------------------------------------------
// painting
// ---------------------------------------------------------------------------------------------
void TonnetzView::paint (juce::Graphics& g)
{
    const float S = (float) pxPerUnit();
    en = proc.getEnabledSnapshot();

    juce::Path clip;
    clip.addRoundedRectangle (0.0f, 0.0f, (float) getWidth(), (float) getHeight(), 12.0f, 12.0f, true, true, true, true);
    g.setColour (style::bg);
    g.fillPath (clip);

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (clip);
        if (dual) paintChicken (g); else paintTonnetz (g);
    }

    g.setColour (style::line);
    g.strokePath (clip, juce::PathStrokeType (juce::jmax (1.0f, S * 0.5f)));
}

void TonnetzView::drawNote (juce::Graphics& g, Node n, bool withText)
{
    const float S = (float) pxPerUnit();
    const int id = tn::noteId (n, iv);
    const Pt c = toPx (tn::logicalToSvg (n));
    const int st = trace ? tr.nodeStatus (n) : -1;
    const bool active = st == -1 ? counts[(size_t) id] > 0 : st == 2;
    const bool visited = st == 1;
    const bool on = isOn ({ n });
    const auto edge = active ? style::noteColour (id) : (on ? style::enabledStroke : style::disabledStroke);
    const auto txt = active ? juce::Colours::white : (on ? style::enabledText : style::disabledText);

    if (withText)
    {
        const float r = 12 * S;
        juce::Rectangle<float> rc ((float) c.x - r, (float) c.y - r, 2 * r, 2 * r);
        g.setColour (active ? style::noteColour (id) : (visited ? style::visitedNode : style::bg));
        g.fillEllipse (rc);
        g.setColour (edge);
        g.drawEllipse (rc, on ? 1.5f * S : S);
        style::drawRichLabel (g, style::noteName (id), rc, style::font (14 * S), txt);
    }
    else
    {
        auto hex = hexagon (n);
        juce::Path p;
        for (size_t i = 0; i < hex.size(); ++i)
        {
            auto q = toPx (hex[i]);
            if (i == 0) p.startNewSubPath ((float) q.x, (float) q.y); else p.lineTo ((float) q.x, (float) q.y);
        }
        p.closeSubPath();
        g.setColour (active ? style::noteColour (id) : (visited ? style::visitedNode : style::bg));
        g.fillPath (p);
        g.setColour (edge);
        g.strokePath (p, juce::PathStrokeType (on ? 1.5f * S : S));
    }
}

void TonnetzView::drawTrichord (juce::Graphics& g, const std::vector<Node>& nodes)
{
    const float S = (float) pxPerUnit();
    const int st = chordState (nodes);
    const bool active = st == -1 ? freeActive (nodes) : st == 2;
    const bool visited = st == 1;
    const bool on = isOn (nodes);
    const auto idleFill = on ? style::enabledFill : style::bg;

    if (! dual)
    {
        juce::Path p;
        for (size_t i = 0; i < 3; ++i)
        {
            auto q = toPx (tn::logicalToSvg (nodes[i]));
            if (i == 0) p.startNewSubPath ((float) q.x, (float) q.y); else p.lineTo ((float) q.x, (float) q.y);
        }
        p.closeSubPath();
        g.setColour (active ? style::hover : (visited ? style::visitedChord : idleFill));
        g.fillPath (p);
        g.setColour (active ? style::ink : (on ? style::grey : style::disabledStroke));
        g.strokePath (p, juce::PathStrokeType (active ? 2 * S : S));
    }
    else
    {
        auto c = toPx (chickenCentre (nodes));
        const float r = 10 * S;
        juce::Rectangle<float> rc ((float) c.x - r, (float) c.y - r, 2 * r, 2 * r);
        g.setColour (active ? style::hover : (visited ? style::visitedChord : idleFill));
        g.fillEllipse (rc);
        g.setColour (active ? style::ink : (on ? style::enabledStroke : style::disabledStroke));
        g.drawEllipse (rc, active ? 2 * S : S);
        const bool minorish = nodes[0].x != nodes[1].x; // the downward triangles
        style::drawRichLabel (g, style::noteName (tn::noteId (nodes[2], iv)), rc,
                              style::font (14 * 0.7f * S, minorish ? juce::Font::italic : juce::Font::plain), active ? style::ink : (on ? style::enabledText : style::disabledText));
    }
}

void TonnetzView::drawDichord (juce::Graphics& g, const std::vector<Node>& nodes)
{
    const float S = (float) pxPerUnit();
    const int st = chordState (nodes);
    const bool active = st == -1 ? freeActive (nodes) : st == 2;
    const bool visited = st == 1;
    const bool on = isOn (nodes);

    Pt a, b, mid;
    if (! dual)
    {
        a = toPx (tn::logicalToSvg (nodes[0]));
        b = toPx (tn::logicalToSvg (nodes[1]));
        mid = { (a.x + b.x) / 2, (a.y + b.y) / 2 };
    }
    else
    {
        auto seg = chickenDichordSegment (nodes);
        a = toPx (seg[0]);
        b = toPx (seg[1]);
        auto m0 = tn::logicalToSvg (nodes[0]), m1 = tn::logicalToSvg (nodes[1]);
        mid = toPx ({ (m0.x + m1.x) / 2, (m0.y + m1.y) / 2 });
    }

    g.setColour (active ? style::ink : (on ? style::enabledStroke : style::disabledStroke));
    g.drawLine ((float) a.x, (float) a.y, (float) b.x, (float) b.y, (active || visited) ? 2 * S : S);

    const float r = 2 * S;
    juce::Rectangle<float> rc ((float) mid.x - r, (float) mid.y - r, 2 * r, 2 * r);
    g.setColour (active ? style::hover : (on ? style::enabledStroke : style::bg));
    g.fillEllipse (rc);
    g.setColour (active ? style::ink : (on ? style::enabledStroke : style::disabledStroke));
    g.drawEllipse (rc, active ? 2 * S : S);
}

void TonnetzView::paintTonnetz (juce::Graphics& g)
{
    for (auto& t : domain.triangles()) drawTrichord (g, t);
    for (auto& d : domain.edges()) drawDichord (g, d);
    for (auto& n : domain.nodes()) drawNote (g, n, true);
}

void TonnetzView::paintChicken (juce::Graphics& g)
{
    for (auto& n : domain.nodes()) drawNote (g, n, false);
    for (auto& d : domain.edges()) drawDichord (g, d);
    for (auto& t : domain.triangles()) drawTrichord (g, t);
}

// ---------------------------------------------------------------------------------------------
// chicken-wire geometry
// ---------------------------------------------------------------------------------------------
Pt TonnetzView::chickenCentre (const std::vector<Node>& nodes) const
{
    Pt c;
    for (auto& n : nodes) { auto p = tn::logicalToSvg (n); c.x += p.x; c.y += p.y; }
    return { c.x / (double) nodes.size(), c.y / (double) nodes.size() };
}

std::array<Pt, 2> TonnetzView::chickenDichordSegment (const std::vector<Node>& nodes) const
{
    auto a = tn::logicalToSvg (nodes[0]), b = tn::logicalToSvg (nodes[1]);
    const double dx = b.x - a.x, dy = b.y - a.y;
    auto rot = [&] (double px, double py) { return Pt { a.x + dx * px - dy * py, a.y + dy * px + dx * py }; };
    return { rot (0.5, tn::xstep / 3), rot (0.5, -tn::xstep / 3) };
}

std::vector<Pt> TonnetzView::hexagon (Node n) const
{
    const double w = tn::baseSize * tn::xstep / 3.0, h = tn::baseSize / 2.0;
    auto c = tn::logicalToSvg (n);
    return { { c.x - h, c.y + w }, { c.x - h, c.y - w }, { c.x, c.y - 2 * w }, { c.x + h, c.y - w }, { c.x + h, c.y + w }, { c.x, c.y + 2 * w } };
}

// ---------------------------------------------------------------------------------------------
// interaction
// ---------------------------------------------------------------------------------------------
std::vector<Node> TonnetzView::hitTest (juce::Point<float> px) const
{
    const Pt p = toSvg (px);
    auto dist = [] (Pt a, Pt c) { return std::hypot (a.x - c.x, a.y - c.y); };

    if (! dual)
    {
        for (auto& n : domain.nodes())
            if (dist (p, tn::logicalToSvg (n)) <= 12.0) return { n };

        double best = 3.0;
        std::vector<Node> bestChord;
        for (auto& d : domain.edges())
        {
            double e = style::distToSegment (p, tn::logicalToSvg (d[0]), tn::logicalToSvg (d[1]));
            if (e <= best) { best = e; bestChord = d; }
        }
        if (! bestChord.empty()) return bestChord;

        for (auto& t : domain.triangles())
            if (style::pointInPolygon ({ tn::logicalToSvg (t[0]), tn::logicalToSvg (t[1]), tn::logicalToSvg (t[2]) }, p))
                return t;
        return {};
    }

    // chicken-wire: chord circles on top, then the shared-note links, then the note hexagons
    {
        double best = 10.0;
        std::vector<Node> bestChord;
        for (auto& t : domain.triangles())
        {
            double e = dist (p, chickenCentre (t));
            if (e <= best) { best = e; bestChord = t; }
        }
        if (! bestChord.empty()) return bestChord;
    }
    {
        double best = 3.0;
        std::vector<Node> bestChord;
        for (auto& d : domain.edges())
        {
            auto seg = chickenDichordSegment (d);
            double e = style::distToSegment (p, seg[0], seg[1]);
            if (e <= best) { best = e; bestChord = d; }
        }
        if (! bestChord.empty()) return bestChord;
    }
    for (auto& n : domain.nodes())
        if (style::pointInPolygon (hexagon (n), p)) return { n };
    return {};
}

void TonnetzView::press (const std::vector<Node>& nodes)
{
    if (nodes.empty() || ! proc.isEnabled (idsOf (nodes))) return; // only enabled elements sound
    heldNodes = nodes;
    heldPitches = tn::pitchesForNodes (nodes, iv, proc.getCentre(), proc.getDoubleRoot());
    heldToken = proc.pressPitches (heldPitches);
    holding = true;
    if (trace)
        for (int p : heldPitches) tr.addWithOrigin (p, nodes);
    repaint();
}

void TonnetzView::releaseCurrent()
{
    if (! holding) return;
    holding = false;
    proc.releasePitches (heldToken);
    if (trace) tr.removeActive (heldPitches);
    repaint();
}

void TonnetzView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) // right click: enable / disable the element under the cursor
    {
        auto nodes = hitTest (e.position);
        if (! nodes.empty()) { proc.toggleEnabled (idsOf (nodes)); repaint(); }
        return;
    }
    releaseCurrent();
    press (hitTest (e.position));
}

void TonnetzView::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown()) return;
    auto nodes = hitTest (e.position);
    if (holding && nodes == heldNodes) return;
    releaseCurrent();
    press (nodes);
}
