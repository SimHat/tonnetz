// SPDX-License-Identifier: GPL-3.0-or-later
#include "InfoPanel.h"
#include "Style.h"

namespace
{
const char* tonnetzText[] = {
    "The Tonnetz, or \xE2\x80\x9Cnetwork of tones\xE2\x80\x9D, is a theoretical model used in transformational music analysis to represent the harmonic relationships between pitches and chords in the equal-tempered system. It displays the interconnections between notes through the choice of two generating intervals, usually corresponding to the minor and major third.",
    "In this specific Tonnetz, also indicated with (3,4,5), notes are arranged in a triangular grid where the diagonal axes represent minor and major thirds and the vertical axis corresponds to the perfect fifth. Triangles correspond to major and minor chords and three main elementary transformations enable to transform a given chord by keeping two notes and changing the third one by an interval of semitone or tone.",
    "These transformations are called the Relative (R), the Parallel (P) and the Leading-Tone exchange (L). They transform for example a C major chord into its relative A minor chord (and vice-versa), a C major chord into its parallel C minor (and vice-versa) and, finally, a C major chord into the E minor chord (and vice-versa). The traditional (3,4,5) Tonnetz naturally extends to generic (a,b,c) Tonnetze where the numbers a and b correspond to the diagonal axes that generate the new harmonic grid.",
    "In the case of the (3,4,5) Tonnetz, the two types of triangles correspond to minor chords \xE2\x80\x93 the left-pointing triangles having intervallic structure equal to (3,4,5) - and major chords \xE2\x80\x93 the right-pointing triangles having intervallic structure equal to (4,3,5).",
    "In the generalized (a,b,c) Tonnetz, the left-pointing triangles will correspond to a chord whose intervallic structure is equal to (a,b,c) and the right-pointing will be their symmetrical, having intervallic structure equal to (b,a,c). For example, the (2,3,7) Tonnetz will have the diagonal axes generated respectively by the whole-tone and the minor third intervals. A left-pointing triangle of the grid will correspond to a chord containing the notes C, D, F.",
    "Plugin: right-click a note, an edge dot or a triangle to enable or disable it (all copies of the same notes change together; the Key and Scale boxes enable a whole scale at once). Left-click an enabled element to send it as MIDI (hold to sustain, drag to glide between chords); disabled elements do nothing." };

const char* chickenText[] = {
    "The Chicken-Wire representation is the dual one of the triangular grid. It correspond to the hexagonal tiling of the harmonic space obtained by replacing each triangle by the type of chord it represents. Two chords are connected by a segment when there is a parsimonious transformation between them such as the relative (R), the parallal (P) and the leading-tone exchange.",
    "In this representation, chords are therefore represented as vertices of the hexagonal grid and the pitches are the faces of the different hexagons. For example, the note C is the face of the hexagon whose vertices are the six following chords: C major, A minor, F major, F min, G# major, C minor.",
    "Major chords are represented in normal font whereas minor chord are represented in italics. This convention also applies to the case of generic three-note chords in (a,b,c) Tonnetze. Every chord in normal font is connected with three chords in italics font representing the three possible ways to transform the initial chord in a new chord via a parsimonious transformation keeping two notes invariant and changing only one note by a semi-tone or a tone.",
    "Plugin: right-click a chord circle, a hexagon (single note) or a small dot (two shared notes) to enable or disable it; left-click an enabled one to send it as MIDI." };
}

InfoPanel::InfoPanel() { setRepaintsOnMouseActivity (false); }

void InfoPanel::setDual (bool d)
{
    if (dual == d) return;
    dual = d;
    scrollY = 0;
    repaint();
}

float InfoPanel::scale() const
{
    auto* p = getParentComponent();
    return p ? (float) p->getWidth() / 1000.0f : 1.0f;
}

juce::Rectangle<float> InfoPanel::buttonRect() const
{
    const float k = scale();
    if (! expanded)
        return getLocalBounds().toFloat();
    const float w = 52 * k, h = 20 * k;
    return { (float) getWidth() - w - 5 * k, 5 * k, w, h };
}

void InfoPanel::layoutInParent()
{
    auto* p = getParentComponent();
    if (! p) return;
    const float k = scale() * 2.0f; // the site's svg is shown at 2x
    (void) k;
    const float s = scale();
    if (expanded)
    {
        const int w = juce::roundToInt (p->getWidth() * 0.8f), h = juce::roundToInt (p->getHeight() * 0.8f);
        setBounds (p->getWidth() - w - juce::roundToInt (5 * s), juce::roundToInt (5 * s), w, h);
    }
    else
    {
        const int w = juce::roundToInt (31 * s), h = juce::roundToInt (20 * s);
        setBounds (p->getWidth() - w - juce::roundToInt (5 * s), juce::roundToInt (5 * s), w, h);
    }
}

void InfoPanel::paint (juce::Graphics& g)
{
    const float k = scale();
    auto all = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (style::bg);
    g.fillRoundedRectangle (all, 5 * k);
    g.setColour (style::ink);
    g.drawRoundedRectangle (all, 5 * k, juce::jmax (1.0f, k));

    if (expanded)
    {
        const char** text = dual ? chickenText : tonnetzText;
        const int n = dual ? (int) std::size (chickenText) : (int) std::size (tonnetzText);
        juce::AttributedString as;
        as.setJustification (juce::Justification::topLeft);
        for (int i = 0; i < n; ++i)
        {
            as.append (juce::String::fromUTF8 (text[i]) + "\n\n", style::font (14 * k), style::ink);
        }
        const float margin = 12 * k;
        auto area = getLocalBounds().toFloat().reduced (margin).withTrimmedTop (4 * k);
        juce::TextLayout layout;
        layout.createLayout (as, area.getWidth());
        const float maxScroll = juce::jmax (0.0f, layout.getHeight() - area.getHeight());
        scrollY = juce::jlimit (0.0f, maxScroll, scrollY);

        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (area.toNearestInt());
            layout.draw (g, area.translated (0, -scrollY));
        }
    }

    auto b = buttonRect();
    g.setColour (style::bg);
    g.fillRoundedRectangle (b.reduced (0.5f), 5 * k);
    g.setColour (style::ink);
    g.drawRoundedRectangle (b.reduced (0.5f), 5 * k, juce::jmax (1.0f, k));
    g.setColour (overButton ? style::ink : style::grey);
    g.setFont (style::font (12 * k, overButton ? juce::Font::bold : juce::Font::plain));
    g.drawText (expanded ? "Close" : "Info", b, juce::Justification::centred, false);
}

void InfoPanel::mouseDown (const juce::MouseEvent& e)
{
    if (buttonRect().contains (e.position))
    {
        expanded = ! expanded;
        scrollY = 0;
        overButton = false;
        layoutInParent();
        repaint();
    }
}

void InfoPanel::mouseMove (const juce::MouseEvent& e)
{
    bool o = buttonRect().contains (e.position);
    if (o != overButton) { overButton = o; repaint(); }
}

void InfoPanel::mouseExit (const juce::MouseEvent&)
{
    if (overButton) { overButton = false; repaint(); }
}

void InfoPanel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (expanded)
    {
        scrollY -= w.deltaY * 120.0f * scale();
        scrollY = juce::jmax (0.0f, scrollY);
        repaint();
    }
}
