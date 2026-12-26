// SPDX-License-Identifier: GPL-3.0-or-later
// Colours and small drawing helpers shared by the views (values taken from thetonnetz.com's CSS).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "TonnetzCore.h"

namespace style
{
// Theme colours. They are plain globals so every view picks the current theme up when it repaints;
// call setDark() and then repaint. Dark is the default.
inline juce::Colour bg, ink, grey, hover, enabledStroke, enabledText, enabledFill, disabledStroke, disabledText,
                    visitedNode, visitedChord, keyWhite, keyBlack,
                    panel, line, dim, accent, onAccent; // window chrome
inline bool isDark = true;

inline void setDark (bool dark)
{
    isDark = dark;
    if (dark)
    {
        bg = juce::Colour (0xff17181d);             // window and idle fills
        panel = juce::Colour (0xff21232a);
        line = juce::Colour (0xff353844);
        dim = juce::Colour (0xffa3a7b5);
        accent = juce::Colour (0xff8ea2ff);
        onAccent = juce::Colour (0xff17181d);
        ink = juce::Colour (0xffe8e8f0);            // main text / selected stroke
        grey = juce::Colour (0xff8a8a9c);           // idle lattice strokes
        hover = juce::Colour (0xff4a4a62);          // active chord fill, slider tracks
        enabledStroke = juce::Colour (0xffb4b4cc);
        enabledText = juce::Colour (0xffe4e4f0);
        enabledFill = juce::Colour (0xff2c3556);
        disabledStroke = juce::Colour (0xff35353f);
        disabledText = juce::Colour (0xff4c4c5a);
        visitedNode = juce::Colour (0xff5c5630);
        visitedChord = juce::Colour (0xff2d5c3c);
        keyWhite = juce::Colour (0xff2c2c37);
        keyBlack = juce::Colour (0xff0b0b0f);
    }
    else
    {
        bg = juce::Colours::white;
        panel = juce::Colour (0xfff3f4f8);
        line = juce::Colour (0xffd3d5df);
        dim = juce::Colour (0xff5f6372);
        accent = juce::Colour (0xff4154c4);
        onAccent = juce::Colours::white;
        ink = juce::Colour (0xff323248);            // #323248 main text / selected stroke
        grey = juce::Colour (0xffaaaaaa);           // #aaa lattice strokes and idle text
        hover = juce::Colour (0xffcccccc);          // #ccc
        enabledStroke = juce::Colour (0xff7a7a90);
        enabledText = juce::Colour (0xff3c3c52);
        enabledFill = juce::Colour (0xffe8eefc);
        disabledStroke = juce::Colour (0xffe3e3e3);
        disabledText = juce::Colour (0xffd2d2d2);
        visitedNode = juce::Colour (0xffffffe0);    // lightyellow
        visitedChord = juce::Colour (0xff90ee90);   // lightgreen
        keyWhite = juce::Colours::white;
        keyBlack = juce::Colour (0xff323248);
    }
}
inline const bool themeInitialised = (setDark (true), true);

// Active-note colour per pitch-class id (0 = A ... 11 = G#)
inline juce::Colour noteColour (int id)
{
    static const juce::uint32 c[12] = { 0xffff941f, 0xffe66438, 0xffcc3450, 0xffb30469, 0xff822b9b, 0xff5053cd,
                                        0xff1f7aff, 0xff258dab, 0xff2ba058, 0xff31b304, 0xff76a90d, 0xffe6bd00 };
    return juce::Colour (c[tn::mod (id, 12)]);
}

inline juce::String noteName (int id) { return juce::String::fromUTF8 (tn::noteNameUtf8 (id)); }

// Font whose glyph size roughly matches a CSS font-size of `px`.
inline juce::Font font (float px, int flags = juce::Font::plain) { return juce::Font (px * 1.12f, flags); }

// Draws text that may contain the sharp sign U+266F. The sharp is drawn as a vector shape because
// many default UI fonts lack that glyph (it would render as an empty box).
inline void drawRichLabel (juce::Graphics& g, juce::String text, juce::Rectangle<float> area, const juce::Font& f,
                           juce::Colour colour, juce::Justification just = juce::Justification::centred)
{
    text = text.replace (juce::String::fromUTF8 ("\xE2\x96\xB3"), "maj"); // white up-pointing triangle
    const juce::juce_wchar sharp = 0x266F;
    const float sharpW = f.getHeight() * 0.42f;

    juce::StringArray runs;
    juce::String cur;
    for (auto c : text)
    {
        if (c == sharp) { runs.add (cur); cur = {}; runs.add (juce::String::charToString (sharp)); }
        else cur += juce::String::charToString (c);
    }
    runs.add (cur);

    float total = 0;
    for (auto& r : runs) total += (r.isNotEmpty() && r[0] == sharp) ? sharpW : f.getStringWidthFloat (r);

    float x = area.getX();
    if (just.testFlags (juce::Justification::horizontallyCentred)) x = area.getCentreX() - total / 2;
    const float cy = area.getCentreY();

    g.setColour (colour);
    g.setFont (f);
    for (auto& r : runs)
    {
        if (r.isEmpty()) continue;
        if (r[0] == sharp)
        {
            const float h = f.getHeight() * 0.50f, w = sharpW * 0.62f, cx = x + sharpW * 0.5f, yc = cy - f.getHeight() * 0.10f;
            const float lw = juce::jmax (1.0f, f.getHeight() * 0.055f);
            g.drawLine (cx - w * 0.22f, yc - h * 0.5f, cx - w * 0.22f, yc + h * 0.62f, lw);
            g.drawLine (cx + w * 0.22f, yc - h * 0.62f, cx + w * 0.22f, yc + h * 0.5f, lw);
            g.drawLine (cx - w * 0.5f, yc + h * 0.12f, cx + w * 0.5f, yc - h * 0.12f, lw * 1.9f);
            g.drawLine (cx - w * 0.5f, yc + h * 0.42f, cx + w * 0.5f, yc + h * 0.18f, lw * 1.9f);
            x += sharpW;
        }
        else
        {
            const float rw = f.getStringWidthFloat (r);
            g.drawText (r, juce::Rectangle<float> (x, area.getY(), rw + 2.0f, area.getHeight()), juce::Justification::centredLeft, false);
            x += rw;
        }
    }
}

inline bool pointInPolygon(const std::vector<tn::Pt>& poly, tn::Pt p)
{
    bool inside = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if (((poly[i].y > p.y) != (poly[j].y > p.y))
            && (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x))
            inside = ! inside;
    return inside;
}

inline double distToSegment (tn::Pt p, tn::Pt a, tn::Pt b)
{
    double dx = b.x - a.x, dy = b.y - a.y;
    double len2 = dx * dx + dy * dy;
    double t = len2 > 0 ? std::clamp (((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.0, 1.0) : 0.0;
    double cx = a.x + t * dx, cy = a.y + t * dy;
    return std::hypot (p.x - cx, p.y - cy);
}
}
