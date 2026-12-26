// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginEditor.h"
#include "Style.h"

namespace
{
void styleLabel (juce::Label& l)
{
    l.setColour (juce::Label::textColourId, style::dim);
    l.setJustificationType (juce::Justification::centredLeft);
    l.setBorderSize ({});
    l.setFont (style::font (12.0f));
}

// Panel cards of the three-column layout
const juce::Rectangle<int> chordCard { 16, 58, 250, 316 }, tuningCard { 16, 386, 250, 112 },
                           handsCard { 894, 58, 270, 324 }, motionCard { 894, 394, 270, 194 },
                           chordNameArea { 28, 90, 226, 52 };

void chip (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool over, bool enabled)
{
    auto fill = on ? style::accent : style::panel;
    if (over && enabled) fill = fill.interpolatedWith (style::ink, 0.08f);
    g.setColour (fill.withMultipliedAlpha (enabled ? 1.0f : 0.5f));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour ((on ? style::accent : style::line).withMultipliedAlpha (enabled ? 1.0f : 0.5f));
    g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
}
}

// ---------------------------------------------------------------------------------------------
void ChipLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    chip (g, b.getLocalBounds().toFloat(), b.getToggleState(), over, b.isEnabled());
}

void ChipLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour ((b.getToggleState() ? style::onAccent : style::ink).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.setFont (style::font (12.0f, juce::Font::bold));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (2, 0), juce::Justification::centred, 1);
}

void ChipLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const bool on = b.getToggleState();
    chip (g, b.getLocalBounds().toFloat(), on, over, b.isEnabled());
    const auto colour = (on ? style::onAccent : style::ink).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f);
    const auto f = style::font (12.0f, juce::Font::bold);
    const float tw = f.getStringWidthFloat (b.getButtonText()), dot = 7.0f, gap = 6.0f;
    const float x = ((float) b.getWidth() - (dot + gap + tw)) * 0.5f;
    const juce::Rectangle<float> d (x, ((float) b.getHeight() - dot) * 0.5f, dot, dot);
    g.setColour (colour);
    if (on) g.fillEllipse (d); else g.drawEllipse (d.reduced (0.5f), 1.0f);
    g.setFont (f);
    g.drawText (b.getButtonText(), juce::Rectangle<float> (x + dot + gap, 0.0f, tw + 2.0f, (float) b.getHeight()),
                juce::Justification::centredLeft, false);
}

void ChipLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const float alpha = box.isEnabled() ? 1.0f : 0.45f;
    const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (style::bg);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (style::line.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
    juce::Path chevron;
    const float cx = (float) w - 12.0f, cy = (float) h * 0.5f;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (style::dim.withMultipliedAlpha (alpha));
    g.strokePath (chevron, juce::PathStrokeType (1.5f));
}

void ChipLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (5, 1, box.getWidth() - 25, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

juce::Font ChipLookAndFeel::getComboBoxFont (juce::ComboBox&) { return style::font (12.0f); }

// ---------------------------------------------------------------------------------------------
TonnetzEditor::Content::Content (TonnetzProcessor& p)
    : proc (p), view (p), keyboard (p)
{
    addAndMakeVisible (view);
    addAndMakeVisible (tonnetzBox);
    addAndMakeVisible (dualBox);
    {
        int i = 1;
        for (auto& iv : tn::tonnetze())
            tonnetzBox.addItem (juce::String (iv[0]) + ", " + juce::String (iv[1]) + ", " + juce::String (iv[2]), i++);
    }
    tonnetzBox.setTooltip ("Interval set of the lattice");
    keyBox.setTooltip ("Key");
    scaleBox.setTooltip ("Scale");
    addAndMakeVisible (traceBox);
    addAndMakeVisible (warning);
    addAndMakeVisible (snapIn);
    addAndMakeVisible (darkBox);
    for (auto* c : std::initializer_list<juce::Component*> { &detune, &bendRange, &detuneLabel, &bendLabel })
        addAndMakeVisible (c);
    for (int i = 1; i <= 48; ++i) bendRange.addItem (juce::String::fromUTF8 ("\xC2\xB1") + juce::String (i), i);
    detune.setDoubleClickReturnValue (true, 0.0);
    detune.setTooltip ("Shifts everything the plugin sends, using pitch bend. Double-click to reset");
    bendRange.setTooltip ("Set this to the pitch bend range of the instrument you are playing");
    for (auto* b : { &arpBox, &strumBox }) addAndMakeVisible (*b);
    for (auto* c : { &arpTarget, &strumTarget })
    {
        addAndMakeVisible (*c);
        c->addItem ("All notes", 1);
        c->addItem ("Left hand", 2);
        c->addItem ("Right hand", 3);
    }
    for (auto* c : { &arpMode, &arpRate, &strumSpeed, &strumOct }) addAndMakeVisible (*c);
    arpMode.addItem ("Up", 1);  arpMode.addItem ("Down", 2);  arpMode.addItem ("Up/Down", 3);  arpMode.addItem ("Random", 4);
    arpRate.addItem ("1/4", 1); arpRate.addItem ("1/8", 2);   arpRate.addItem ("1/16", 3);
    strumSpeed.addItem ("Speed 1 (fast)", 1); strumSpeed.addItem ("Speed 2", 2); strumSpeed.addItem ("Speed 3", 3);
    strumSpeed.addItem ("Speed 4", 4);        strumSpeed.addItem ("Speed 5 (slow)", 5);
    strumOct.addItem ("1 octave", 1); strumOct.addItem ("2 octaves", 2);
    arpBox.setTooltip ("Plays the held notes one at a time, in time with the host tempo");
    strumBox.setTooltip ("Spreads the notes of each chord low to high instead of playing them together");
    addAndMakeVisible (keyboard);
    for (auto* b : { &zonesBox, &leftBox, &rightBox, &voiceBox }) addAndMakeVisible (*b);
    addAndMakeVisible (chordTypeBox);
    for (auto* b : { &leftChannelBox, &rightChannelBox })
    {
        b->addItem ("Ch: same", 1);
        for (int i = 1; i <= 16; ++i) b->addItem ("Ch " + juce::String (i), i + 1);
        b->setTooltip ("MIDI channel this hand sends on (needs Hand zones). 'Same' keeps the keyboard's channel");
        addAndMakeVisible (*b);
    }
    addAndMakeVisible (chordTypeLabel);
    {
        auto setParam = [this] (const char* id, int v)
        {
            if (auto* prm = proc.apvts.getParameter (id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
                prm->endChangeGesture();
            }
        };
        const char* colourNames[4] = { "Plain", "Floaty", "Tense", "Dreamy" };
        const char* colourTips[4] = { "The plain triangle chord", "Suspended: open and unresolved (sus4)",
                                      "Diminished: tense and unstable", "Augmented: dreamy and floating" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = colourBtns[(size_t) i];
            b.setButtonText (colourNames[i]);
            b.setTooltip (colourTips[i]);
            b.setRadioGroupId (101);
            b.setClickingTogglesState (true);
            b.onClick = [setParam, i] { setParam (ids::chordColour, i); };
            addAndMakeVisible (b);
        }
        const char* richNames[5] = { "Triad", "7th", "9th", "11th", "13th" };
        const char* richTips[5] = { "Three notes", "Adds a 7th: smoother and jazzier", "Adds a 9th: lush", "Adds an 11th: open",
                                    "Adds a 13th: the fullest" };
        for (int i = 0; i < 5; ++i)
        {
            auto& b = richBtns[(size_t) i];
            b.setButtonText (richNames[i]);
            b.setTooltip (richTips[i]);
            b.setRadioGroupId (102);
            b.setClickingTogglesState (true);
            b.onClick = [setParam, i] { setParam (ids::richness, i); };
            addAndMakeVisible (b);
        }
        const char* modeNames[3] = { "Notes", "Chord", "Root" };
        const char* modeTips[3] = { "Each key plays one note of the scale", "One key plays a whole chord", "One key plays the chord's root" };
        for (int hand = 0; hand < 2; ++hand)
            for (int i = 0; i < 3; ++i)
            {
                auto& b = modeBtns[(size_t) hand][(size_t) i];
                b.setButtonText (modeNames[i]);
                b.setTooltip (modeTips[i]);
                b.setRadioGroupId (103 + hand);
                b.setClickingTogglesState (true);
                b.onClick = [setParam, hand, i] { setParam (hand == 0 ? ids::leftMode : ids::rightMode, i); };
                addAndMakeVisible (b);
            }
    }
    styleLabel (chordTypeLabel);
    for (auto* l : { &detuneLabel, &bendLabel }) styleLabel (*l);
    chordTypeBox.addItem ("Major first", 1);
    chordTypeBox.addItem ("Minor first", 2);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);
    for (auto* b : { &leftKeyBox, &rightKeyBox })
    {
        for (int k = 0; k < 12; ++k) b->addItem (tn::keyName (k), k + 1);
        addAndMakeVisible (*b);
    }
    for (auto* b : { &leftScaleBox, &rightScaleBox })
    {
        int id = 1;
        b->addItem ("Lattice scale", id++);
        for (auto& sc : tn::scales()) if (! sc.steps.empty()) b->addItem (sc.name, id++);
        b->setTooltip ("Lock this hand to its own scale (needs Hand zones)");
        addAndMakeVisible (*b);
    }
    for (auto* b : { &resnap, &enableAll, &clearAll }) addAndMakeVisible (*b);
    for (int k = 0; k < 12; ++k) keyBox.addItem (tn::keyName (k), k + 1);
    {
        int i = 1;
        for (auto& s : tn::scales()) scaleBox.addItem (s.name, i++);
    }

    warning.setText (juce::String::fromUTF8 ("This Tonnetz is non-connected and doesn\xE2\x80\x99t contain every note."), juce::dontSendNotification);
    warning.setJustificationType (juce::Justification::centred);
    warning.setColour (juce::Label::textColourId, style::grey);
    warning.setFont (style::font (15.0f, juce::Font::italic));

    addAndMakeVisible (reset);
}

void TonnetzEditor::Content::applyColours()
{
    for (auto* l : { &chordTypeLabel, &detuneLabel, &bendLabel }) styleLabel (*l);
    warning.setColour (juce::Label::textColourId, style::ink);
    warning.setColour (juce::Label::backgroundColourId, style::panel); // it sits on top of the lattice
}

void TonnetzEditor::Content::syncChips()
{
    const int c = (int) std::lround (*proc.apvts.getRawParameterValue (ids::chordColour));
    const int r = (int) std::lround (*proc.apvts.getRawParameterValue (ids::richness));
    for (int i = 0; i < 4; ++i) colourBtns[(size_t) i].setToggleState (i == c, juce::dontSendNotification);
    for (int i = 0; i < 5; ++i) richBtns[(size_t) i].setToggleState (i == r, juce::dontSendNotification);
    for (int hand = 0; hand < 2; ++hand)
    {
        const int m = (int) std::lround (*proc.apvts.getRawParameterValue (hand == 0 ? ids::leftMode : ids::rightMode));
        for (int i = 0; i < 3; ++i) modeBtns[(size_t) hand][(size_t) i].setToggleState (i == m, juce::dontSendNotification);
    }
}

void TonnetzEditor::Content::resized()
{
    const int h = 30;

    // top bar: scale on the left, lattice view options on the right
    keyBox.setBounds (170, 14, 70, h);
    scaleBox.setBounds (246, 14, 166, h);
    resnap.setBounds (418, 14, 74, h);
    enableAll.setBounds (498, 14, 82, h);
    clearAll.setBounds (586, 14, 76, h);
    tonnetzBox.setBounds (772, 14, 94, h);
    dualBox.setBounds (872, 14, 64, h);
    traceBox.setBounds (942, 14, 68, h);
    reset.setBounds (1016, 14, 80, h);
    darkBox.setBounds (1102, 14, 62, h);

    view.setBounds (278, 58, 604, 530);
    warning.setBounds (290, 554, 580, 26);
    keyboard.setBounds (16, 600, 1148, 110);

    // chord card
    for (int i = 0; i < 4; ++i)
        colourBtns[(size_t) i].setBounds (28 + (i % 2) * 116, 150 + (i / 2) * 38, 110, h);
    for (int i = 0; i < 5; ++i) richBtns[(size_t) i].setBounds (28 + i * 46, 252, 42, h);
    chordTypeLabel.setBounds (28, 294, 50, h);  chordTypeBox.setBounds (84, 294, 170, h);
    voiceBox.setBounds (28, 332, 140, h);

    // tuning card
    detuneLabel.setBounds (28, 418, 50, 26);  detune.setBounds (78, 418, 176, 26);
    bendLabel.setBounds (28, 456, 120, h);    bendRange.setBounds (164, 456, 90, h);

    // hands card
    zonesBox.setBounds (1038, 66, 114, h);
    for (int hand = 0; hand < 2; ++hand)
    {
        const int y = hand == 0 ? 104 : 226;
        (hand == 0 ? leftBox : rightBox).setBounds (1094, y, 58, 26);
        (hand == 0 ? leftChannelBox : rightChannelBox).setBounds (1005, y, 85, 26);
        for (int i = 0; i < 3; ++i) modeBtns[(size_t) hand][(size_t) i].setBounds (906 + i * 83, y + 34, 80, h);
        (hand == 0 ? leftScaleBox : rightScaleBox).setBounds (906, y + 70, 170, h);
        (hand == 0 ? leftKeyBox : rightKeyBox).setBounds (1082, y + 70, 70, h);
    }
    snapIn.setBounds (906, 340, 200, h);

    // motion card
    arpBox.setBounds (906, 428, 118, h);      arpTarget.setBounds (1030, 428, 122, h);
    arpMode.setBounds (906, 464, 120, h);     arpRate.setBounds (1032, 464, 120, h);
    strumBox.setBounds (906, 508, 118, h);    strumTarget.setBounds (1030, 508, 122, h);
    strumSpeed.setBounds (906, 544, 128, h);  strumOct.setBounds (1040, 544, 112, h);
}

void TonnetzEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (style::bg);

    g.setColour (style::ink);
    g.setFont (style::font (16.0f, juce::Font::bold));
    g.drawText ("Tonnetz Chords", juce::Rectangle<int> (16, 14, 150, 30), juce::Justification::centredLeft, false);

    for (auto& card : { chordCard, tuningCard, handsCard, motionCard })
    {
        g.setColour (style::panel);
        g.fillRoundedRectangle (card.toFloat(), 12.0f);
        g.setColour (style::line);
        g.drawRoundedRectangle (card.toFloat().reduced (0.5f), 12.0f, 1.0f);
    }

    auto caption = [&g] (const char* text, int x, int y)
    {
        g.setColour (style::dim);
        g.setFont (style::font (11.0f, juce::Font::bold));
        g.drawText (text, juce::Rectangle<int> (x, y, 120, 16), juce::Justification::centredLeft, false);
    };
    caption ("CHORD", 28, 70);
    caption ("RICHNESS", 28, 230);
    caption ("TUNING", 28, 396);
    caption ("HANDS", 906, 72);
    caption ("MOTION", 906, 406);

    // the hand names, with the same colours as their keyboard brackets
    for (int hand = 0; hand < 2; ++hand)
    {
        const int y = hand == 0 ? 104 : 226;
        g.setColour (juce::Colour (hand == 0 ? 0xffff8a3d : 0xfff2c53d));
        g.fillEllipse (906.0f, (float) y + 8.0f, 10.0f, 10.0f);
        g.setColour (style::ink);
        g.setFont (style::font (13.0f, juce::Font::bold));
        g.drawText (hand == 0 ? "Left hand" : "Right hand", juce::Rectangle<int> (924, y, 80, 26), juce::Justification::centredLeft, false);
    }
    g.setColour (style::line);
    g.fillRect (906, 216, 246, 1);

    if (chord.isEmpty()) // nothing sounding: keep the space from looking broken
    {
        g.setColour (style::line);
        g.fillRoundedRectangle ((float) chordNameArea.getX(), (float) chordNameArea.getCentreY() - 2.0f, 46.0f, 4.0f, 2.0f);
    }
    // long names (Cmaj13(#11)/E) shrink to fit the card
    float px = 40.0f;
    while (px > 18.0f && style::font (px, juce::Font::bold).getStringWidthFloat (chord) > (float) chordNameArea.getWidth())
        px -= 2.0f;
    style::drawRichLabel (g, chord, chordNameArea.toFloat(), style::font (px, juce::Font::bold), style::ink,
                          juce::Justification::centredLeft);
}

void TonnetzEditor::applyTheme (bool dark)
{
    style::setDark (dark);
    laf.setColour (juce::ComboBox::textColourId, style::ink);
    laf.setColour (juce::PopupMenu::backgroundColourId, style::panel);
    laf.setColour (juce::PopupMenu::textColourId, style::ink);
    laf.setColour (juce::PopupMenu::highlightedBackgroundColourId, style::accent);
    laf.setColour (juce::PopupMenu::highlightedTextColourId, style::onAccent);
    laf.setColour (juce::TooltipWindow::backgroundColourId, style::panel);
    laf.setColour (juce::TooltipWindow::textColourId, style::ink);
    laf.setColour (juce::TooltipWindow::outlineColourId, style::line);
    laf.setColour (juce::Slider::textBoxTextColourId, style::ink);
    laf.setColour (juce::Slider::textBoxOutlineColourId, style::line);
    laf.setColour (juce::Slider::thumbColourId, style::ink);
    laf.setColour (juce::Slider::trackColourId, style::accent);
    laf.setColour (juce::Slider::backgroundColourId, style::line);
    content.applyColours();
    content.sendLookAndFeelChange();
    content.repaint();
}

// ---------------------------------------------------------------------------------------------
TonnetzEditor::TonnetzEditor (TonnetzProcessor& p)
    : AudioProcessorEditor (&p), proc (p), content (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (content);
    applyTheme (*proc.apvts.getRawParameterValue (ids::dark) > 0.5f);

    auto& a = proc.apvts;
    snapAtt = std::make_unique<ButtonAtt> (a, ids::snapInput, content.snapIn);
    zonesAtt = std::make_unique<ButtonAtt> (a, ids::zonesOn, content.zonesBox);
    leftAtt = std::make_unique<ButtonAtt> (a, ids::leftOn, content.leftBox);
    rightAtt = std::make_unique<ButtonAtt> (a, ids::rightOn, content.rightBox);
    voiceAtt = std::make_unique<ButtonAtt> (a, ids::voiceLead, content.voiceBox);
    leftChannelAtt = std::make_unique<ComboAtt> (a, ids::leftChannel, content.leftChannelBox);
    rightChannelAtt = std::make_unique<ComboAtt> (a, ids::rightChannel, content.rightChannelBox);
    tonnetzAtt = std::make_unique<ComboAtt> (a, ids::tonnetz, content.tonnetzBox);
    dualAtt = std::make_unique<ButtonAtt> (a, ids::dual, content.dualBox);
    chordTypeAtt = std::make_unique<ComboAtt> (a, ids::chordType, content.chordTypeBox);
    darkAtt = std::make_unique<ButtonAtt> (a, ids::dark, content.darkBox);
    detuneAtt = std::make_unique<SliderAtt> (a, ids::detune, content.detune);
    bendRangeAtt = std::make_unique<ComboAtt> (a, ids::bendRange, content.bendRange);
    traceAtt = std::make_unique<ButtonAtt> (a, ids::trace, content.traceBox);
    keyAtt = std::make_unique<ComboAtt> (a, ids::scaleRoot, content.keyBox);
    arpAtt = std::make_unique<ButtonAtt> (a, ids::arpOn, content.arpBox);
    strumAtt = std::make_unique<ButtonAtt> (a, ids::strumOn, content.strumBox);
    arpTargetAtt = std::make_unique<ComboAtt> (a, ids::arpTarget, content.arpTarget);
    arpModeAtt = std::make_unique<ComboAtt> (a, ids::arpMode, content.arpMode);
    arpRateAtt = std::make_unique<ComboAtt> (a, ids::arpRate, content.arpRate);
    strumTargetAtt = std::make_unique<ComboAtt> (a, ids::strumTarget, content.strumTarget);
    strumSpeedAtt = std::make_unique<ComboAtt> (a, ids::strumSpeed, content.strumSpeed);
    strumOctAtt = std::make_unique<ComboAtt> (a, ids::strumOct, content.strumOct);
    scaleAtt = std::make_unique<ComboAtt> (a, ids::scaleType, content.scaleBox);
    leftKeyAtt = std::make_unique<ComboAtt> (a, ids::leftKey, content.leftKeyBox);
    leftScaleAtt = std::make_unique<ComboAtt> (a, ids::leftScale, content.leftScaleBox);
    rightKeyAtt = std::make_unique<ComboAtt> (a, ids::rightKey, content.rightKeyBox);
    rightScaleAtt = std::make_unique<ComboAtt> (a, ids::rightScale, content.rightScaleBox);

    content.reset.onClick = [this] { content.view.resetTrace(); };
    auto currentScale = [this] (int& r, int& s)
    {
        r = (int) std::lround (*proc.apvts.getRawParameterValue (ids::scaleRoot));
        s = (int) std::lround (*proc.apvts.getRawParameterValue (ids::scaleType));
    };
    content.resnap.onClick = [this, currentScale] { int r, s; currentScale (r, s); proc.applyScale (r, s); };
    content.enableAll.onClick = [this] { proc.enableAll(); };
    content.clearAll.onClick = [this] { proc.clearEnabled(); };

    proc.onHostNote = [this] (int pitch, bool on) { content.view.externalNote (pitch, on); };

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setResizeLimits (baseWidth / 2, baseHeight / 2, baseWidth * 2, baseHeight * 2);
    // First open: big enough to read without resizing (1.3x), but never taller than ~87% of the screen.
    int w = proc.savedEditorWidth;
    if (w < baseWidth / 2)
    {
        double scale = 1.425;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jmin (scale, d->userArea.getHeight() * 0.874 / 856.0, /* sized as before the window got shorter, so the width is unchanged */ d->userArea.getWidth() * 0.9 / baseWidth);
        w = (int) std::lround (baseWidth * juce::jmax (0.6, scale));
    }
    setSize (w, (int) std::lround (w * (double) baseHeight / baseWidth));
    sizeRemembered = true; // from now on a resize is the user's choice and is saved

    timerCallback();
    startTimerHz (30);
}

TonnetzEditor::~TonnetzEditor()
{
    stopTimer();
    proc.onHostNote = nullptr;
    setLookAndFeel (nullptr);
}

void TonnetzEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, baseWidth, baseHeight);
    if (sizeRemembered) proc.savedEditorWidth = getWidth();
}

void TonnetzEditor::timerCallback()
{
    auto& a = proc.apvts;
    if ((*a.getRawParameterValue (ids::dark) > 0.5f) != style::isDark) applyTheme (! style::isDark);
    {
        const int root = (int) std::lround (*a.getRawParameterValue (ids::scaleRoot));
        const int scale = (int) std::lround (*a.getRawParameterValue (ids::scaleType));
        int ar, as;
        proc.getAppliedScale (ar, as);
        if (root != ar || scale != as) proc.applyScale (root, scale); // key or scale changed: snap
        const int rev = proc.getEnabledRevision();
        if (rev != lastRevision)
        {
            lastRevision = rev;
            content.view.repaint();
        }
    }
    const int idx = (int) std::lround (*a.getRawParameterValue (ids::tonnetz));
    const bool dual = *a.getRawParameterValue (ids::dual) > 0.5f;
    const bool trace = *a.getRawParameterValue (ids::trace) > 0.5f;

    content.view.setConfig (idx, dual, trace);
    content.reset.setVisible (trace);

    auto& iv = tn::tonnetze()[(size_t) juce::jlimit (0, 11, idx)];
    const bool connected = std::gcd (std::gcd (12, iv[0]), std::gcd (iv[1], iv[2])) == 1;
    content.warning.setVisible (! connected);

    auto counts = proc.getPitchClassCounts();
    content.view.setActiveCounts (counts);
    content.keyboard.update();
    content.syncChips();
    {
        const bool zones = *a.getRawParameterValue (ids::zonesOn) > 0.5f;
        content.leftChannelBox.setEnabled (zones);
        content.rightChannelBox.setEnabled (zones);
        content.leftScaleBox.setEnabled (zones);
        content.rightScaleBox.setEnabled (zones);
        content.leftKeyBox.setEnabled (zones && content.leftScaleBox.getSelectedId() > 1);
        content.rightKeyBox.setEnabled (zones && content.rightScaleBox.getSelectedId() > 1);
    }

    // chord name from the notes actually sounding (knows 7ths, 9ths, sus, dim, aug and the bass note)
    std::array<bool, 128> sounding {};
    proc.getActivePitches (sounding);
    std::vector<int> pitches;
    for (int p = 0; p < 128; ++p) if (sounding[(size_t) p]) pitches.push_back (p);
    auto name = juce::String::fromUTF8 (tn::describeChord (pitches).c_str());
    if (name != content.chord) { content.chord = name; content.repaint (chordNameArea); }
}
