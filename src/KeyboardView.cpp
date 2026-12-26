// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeyboardView.h"
#include "PluginProcessor.h"
#include "Style.h"

namespace
{
const juce::Colour rightColour { 0xffd9a521 }; // gold
const juce::Colour leftColour { 0xffc8642d };  // orange

bool isBlack (int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
int whiteIndexInOctave (int pc) // index of a white key (0..6), or of the white key to the left of a black key
{
    static const int idx[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    return idx[pc];
}
}

// indices into params[]: 0 leftIn, 1 leftOut, 2 rightIn, 3 rightOut
void KeyboardView::update()
{
    std::array<bool, 128> a {}, d {};
    proc.getActivePitches (a);
    proc.getKeysDown (d);
    auto& v = proc.apvts;
    int p[8] = { (int) std::lround (*v.getRawParameterValue (ids::leftIn)),
                 (int) std::lround (*v.getRawParameterValue (ids::leftOut)),
                 (int) std::lround (*v.getRawParameterValue (ids::rightIn)),
                 (int) std::lround (*v.getRawParameterValue (ids::rightOut)), 0, 0, 0, 0 };
    const bool z = *v.getRawParameterValue (ids::zonesOn) > 0.5f;
    const bool l = *v.getRawParameterValue (ids::leftOn) > 0.5f;
    const bool r = *v.getRawParameterValue (ids::rightOn) > 0.5f;

    const int learn = proc.getCcLearn();
    bool changed = a != active || d != down || z != zones || l != leftOn || r != rightOn || learn != learning;
    learning = learn;
    for (int i = 0; i < 4; ++i) changed = changed || p[i] != params[i];
    if (changed)
    {
        active = a; down = d; zones = z; leftOn = l; rightOn = r;
        for (int i = 0; i < 4; ++i) params[i] = p[i];
        repaint();
    }
}

// pixel edges of a key (black keys are centred on the boundary between their neighbours)
float KeyboardView::keyLeft (int p) const
{
    p = juce::jlimit (0, numOctaves * 12 - 1, p);
    const int pc = p % 12, oct = p / 12;
    const float ww = whiteWidth();
    if (isBlack (pc)) return (oct * 7 + whiteIndexInOctave (pc) + 1) * ww - ww * 0.31f;
    return (oct * 7 + whiteIndexInOctave (pc)) * ww;
}

float KeyboardView::keyRight (int p) const
{
    p = juce::jlimit (0, numOctaves * 12 - 1, p);
    const int pc = p % 12, oct = p / 12;
    const float ww = whiteWidth();
    if (isBlack (pc)) return (oct * 7 + whiteIndexInOctave (pc) + 1) * ww + ww * 0.31f;
    return (oct * 7 + whiteIndexInOctave (pc) + 1) * ww;
}

// A hand covers 12 consecutive keys starting at `start` (any note, not just a C).
juce::Rectangle<float> KeyboardView::tabRect (bool right, int start) const
{
    const float w = 26.0f;
    const float x = right ? keyRight (start + 11) - w - 2.0f : keyLeft (start) + 2.0f;
    return { x, 0.0f, w, keyboardTop() };
}

juce::Rectangle<float> KeyboardView::lineRect (bool right, int start) const
{
    const float y = keyboardTop() + keyboardHeight() + (right ? 4.0f : 11.0f);
    const float x0 = juce::jmax (0.0f, keyLeft (start)) + 1.0f;
    const float x1 = juce::jmin ((float) getWidth(), keyRight (start + 11)) - 1.0f;
    return { x0, y, juce::jmax (4.0f, x1 - x0), 6.0f };
}

void KeyboardView::paint (juce::Graphics& g)
{
    const float ww = whiteWidth(), top = keyboardTop(), kh = keyboardHeight();
    const float bw = ww * 0.62f, bh = kh * 0.62f;

    // white keys
    for (int p = 0; p < numOctaves * 12; ++p)
    {
        const int pc = p % 12, oct = p / 12;
        if (isBlack (pc)) continue;
        const float x = (oct * 7 + whiteIndexInOctave (pc)) * ww;
        juce::Rectangle<float> r (x, top, ww, kh);
        g.setColour (active[(size_t) p] ? style::noteColour (tn::pitchToId (p)).withAlpha (0.85f) : style::keyWhite);
        g.fillRect (r);
        g.setColour (style::grey);
        g.drawRect (r, 1.0f);
        if (pc == 0)
        {
            g.setColour (style::grey);
            g.setFont (style::font (10.0f));
            g.drawText ("C" + juce::String (oct - 1), r.withTrimmedLeft (2).removeFromBottom (14), juce::Justification::centredLeft, false);
        }
        if (down[(size_t) p])
        {
            g.setColour (style::ink);
            g.fillEllipse (r.getCentreX() - 3.0f, r.getBottom() - 30.0f, 6.0f, 6.0f);
        }
    }
    // black keys
    for (int p = 0; p < numOctaves * 12; ++p)
    {
        const int pc = p % 12, oct = p / 12;
        if (! isBlack (pc)) continue;
        const float x = (oct * 7 + whiteIndexInOctave (pc) + 1) * ww - bw / 2;
        juce::Rectangle<float> r (x, top, bw, bh);
        g.setColour (active[(size_t) p] ? style::noteColour (tn::pitchToId (p)) : style::keyBlack);
        g.fillRect (r);
        if (down[(size_t) p])
        {
            g.setColour (juce::Colours::white);
            g.fillEllipse (r.getCentreX() - 3.0f, r.getBottom() - 12.0f, 6.0f, 6.0f);
        }
    }

    // hands: brackets on the keys, tabs above, lines below
    for (int hand = 0; hand < 2; ++hand)
    {
        const bool right = hand == 1;
        const int in = right ? params[2] : params[0], out = right ? params[3] : params[1];
        const bool on = zones && (right ? rightOn : leftOn);
        const auto colour = (right ? rightColour : leftColour).withAlpha (on ? 1.0f : 0.3f);

        const float inset = right ? 0.0f : 3.0f;
        auto br = juce::Rectangle<float> (keyLeft (in), top, keyRight (in + 11) - keyLeft (in), kh).reduced (inset + 1.0f, inset);
        const float cl = 9.0f; // corner length
        juce::Path p;
        p.startNewSubPath (br.getX(), br.getY() + cl);     p.lineTo (br.getX(), br.getY());           p.lineTo (br.getX() + cl, br.getY());
        p.startNewSubPath (br.getRight() - cl, br.getY()); p.lineTo (br.getRight(), br.getY());       p.lineTo (br.getRight(), br.getY() + cl);
        p.startNewSubPath (br.getX(), br.getBottom() - cl); p.lineTo (br.getX(), br.getBottom());     p.lineTo (br.getX() + cl, br.getBottom());
        p.startNewSubPath (br.getRight() - cl, br.getBottom()); p.lineTo (br.getRight(), br.getBottom()); p.lineTo (br.getRight(), br.getBottom() - cl);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (2.0f));

        auto tab = tabRect (right, in);
        g.setColour (colour);
        g.fillRoundedRectangle (tab, 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (style::font (10.0f, juce::Font::bold));
        g.drawText (right ? "R" : "L", tab, juce::Justification::centred, false);

        g.setColour (colour);
        g.fillRect (lineRect (right, out));
    }

    if (learning >= 0)
    {
        static const char* const names[] = { "left bracket", "left bar", "right bracket", "right bar" };
        const auto box = juce::Rectangle<float> (360.0f, 24.0f).withCentre ({ (float) getWidth() * 0.5f, top + kh * 0.5f });
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (juce::Colours::white);
        g.setFont (style::font (13.0f, juce::Font::bold));
        g.drawText ("Move a knob or fader for the " + juce::String (names[learning]), box, juce::Justification::centred, false);
    }
}

// Grab zones are generous on purpose:
//   * the line rows under the keys (right hand = upper row, left hand = lower row), anywhere along the row
//   * the L / R tabs above the keys
//   * the bracket itself on the keys (the right hand wins where the two overlap; use its tab for the left)
KeyboardView::Target KeyboardView::hitTarget (juce::Point<float> p) const
{
    const float keysBottom = keyboardTop() + keyboardHeight();
    if (p.y >= keysBottom)
        return p.y < keysBottom + 11.0f ? Target::rightLine : Target::leftLine;

    for (int hand = 1; hand >= 0; --hand)
        if (tabRect (hand == 1, hand == 1 ? params[2] : params[0]).expanded (4).contains (p))
            return hand == 1 ? Target::rightBracket : Target::leftBracket;

    if (p.y >= keyboardTop())
        for (int hand = 1; hand >= 0; --hand)
        {
            const int in = hand == 1 ? params[2] : params[0];
            if (p.x >= keyLeft (in) && p.x < keyRight (in + 11))
                return hand == 1 ? Target::rightBracket : Target::leftBracket;
        }
    return Target::none;
}

const char* KeyboardView::paramFor (Target t) const
{
    switch (t)
    {
        case Target::leftBracket:  return ids::leftIn;
        case Target::rightBracket: return ids::rightIn;
        case Target::leftLine:     return ids::leftOut;
        case Target::rightLine:    return ids::rightOut;
        default:                   return nullptr;
    }
}

// Relative drag in single-semitone steps: the item keeps the offset where you grabbed it and follows the cursor.
void KeyboardView::setFromX (float x)
{
    auto* id = paramFor (dragging);
    if (id == nullptr) return;
    const float semitone = octaveWidth() / 12.0f;
    const int v = juce::jlimit (0, maxStart, dragStartValue + (int) std::lround ((x - dragStartX) / semitone));
    if (auto* prm = proc.apvts.getParameter (id))
        if ((int) std::lround (*proc.apvts.getRawParameterValue (id)) != v)
        {
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
            update();
        }
}

void KeyboardView::beginDrag (juce::Point<float> p)
{
    dragging = hitTarget (p);
    if (auto* id = paramFor (dragging))
        if (auto* prm = proc.apvts.getParameter (id))
        {
            dragStartX = p.x;
            dragStartValue = (int) std::lround (*proc.apvts.getRawParameterValue (id));
            prm->beginChangeGesture();
        }
}

void KeyboardView::dragTo (juce::Point<float> p) { setFromX (p.x); }

void KeyboardView::endDrag()
{
    if (auto* id = paramFor (dragging))
        if (auto* prm = proc.apvts.getParameter (id)) prm->endChangeGesture();
    dragging = Target::none;
}

int KeyboardView::controlSlotAt (juce::Point<float> p) const
{
    switch (hitTarget (p))
    {
        case Target::leftBracket:  return 0;
        case Target::leftLine:     return 1;
        case Target::rightBracket: return 2;
        case Target::rightLine:    return 3;
        default:                   return -1;
    }
}

void KeyboardView::showControlMenu (int slot)
{
    static const char* const names[] = { "Left bracket", "Left bar", "Right bracket", "Right bar" };
    const int mapping = proc.getCcMapping (slot);
    juce::PopupMenu menu;
    menu.addSectionHeader (names[slot]);
    if (proc.getCcLearn() == slot)
        menu.addItem (3, "Cancel learning");
    else
        menu.addItem (1, "Learn MIDI controller (then move a knob)");
    menu.addItem (2, mapping >= 0 ? "Remove CC " + juce::String (mapping % 128) + " (channel " + juce::String (mapping / 128 + 1) + ")"
                                  : juce::String ("No controller assigned"), mapping >= 0);
    juce::Component::SafePointer<KeyboardView> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, slot] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1) safe->proc.learnCc (slot);
        if (result == 2) safe->proc.setCcMapping (slot, -1);
        if (result == 3) safe->proc.learnCc (-1);
    });
}

void KeyboardView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        const int slot = controlSlotAt (e.position);
        if (slot >= 0) showControlMenu (slot);
    }
    else if (e.mods.isLeftButtonDown())
        beginDrag (e.position);
}

void KeyboardView::mouseDrag (const juce::MouseEvent& e) { dragTo (e.position); }
void KeyboardView::mouseUp (const juce::MouseEvent&) { endDrag(); }

void KeyboardView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (hitTarget (e.position) == Target::none ? juce::MouseCursor::NormalCursor
                                                          : juce::MouseCursor::LeftRightResizeCursor);
}

juce::Point<float> KeyboardView::lineHandle (bool right) const
{
    return lineRect (right, right ? params[3] : params[1]).getCentre();
}

juce::Point<float> KeyboardView::tabHandle (bool right) const
{
    return tabRect (right, right ? params[2] : params[0]).getCentre();
}
