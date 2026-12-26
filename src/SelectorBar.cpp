// SPDX-License-Identifier: GPL-3.0-or-later
#include "SelectorBar.h"
#include "Style.h"

void SelectorBar::setState (int i, bool d)
{
    if (i != index || d != isDual) { index = i; isDual = d; repaint(); }
}

juce::Rectangle<float> SelectorBar::cell (int i) const
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float dualW = std::round (w * 0.14f);
    const float optW = (w - dualW) / 6.0f;
    if (i == 12) return { w - dualW, 0, dualW, h };
    const int row = i / 6, col = i % 6;
    return { col * optW, row * h / 2.0f, optW, h / 2.0f };
}

int SelectorBar::cellAt (juce::Point<float> p) const
{
    for (int i = 0; i <= 12; ++i) if (cell (i).contains (p)) return i;
    return -1;
}

void SelectorBar::paint (juce::Graphics& g)
{
    const float k = juce::jmax (1.0f, (float) getHeight() / 56.0f);
    const float rad = 6.0f * k;
    for (int i = 0; i <= 12; ++i)
    {
        auto r = cell (i);
        const bool active = (i == 12) ? isDual : (i == index);
        const bool over = (i == hovered);

        juce::Path p;
        const bool bl = (i == 6), br = (i == 12);
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), rad, rad, false, false, bl, br);
        g.setColour (active ? style::ink : (over ? style::hover : style::bg));
        g.fillPath (p);
        g.setColour (style::ink);
        g.strokePath (p, juce::PathStrokeType (1.0f));

        juce::String label = "Dual";
        if (i < 12)
        {
            auto& iv = tn::tonnetze()[(size_t) i];
            label = juce::String (iv[0]) + ", " + juce::String (iv[1]) + ", " + juce::String (iv[2]);
        }
        g.setColour (active ? style::bg : style::ink);
        g.setFont (style::font (16.0f * k));
        g.drawText (label, r, juce::Justification::centred, false);
    }
}

void SelectorBar::mouseDown (const juce::MouseEvent& e)
{
    int c = cellAt (e.position);
    if (c < 0) return;
    if (c == 12) { if (onDual) onDual (! isDual); }
    else if (onSelect) onSelect (c);
}

void SelectorBar::mouseMove (const juce::MouseEvent& e)
{
    int c = cellAt (e.position);
    if (c != hovered) { hovered = c; repaint(); }
}

void SelectorBar::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}
