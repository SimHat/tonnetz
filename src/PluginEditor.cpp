// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginEditor.h"
#include "Style.h"

namespace
{
void setParam (juce::AudioProcessorValueTreeState& apvts, const char* id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void styleSlider (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::LinearBar);
    s.setTextBoxStyle (juce::Slider::TextBoxLeft, true, 100, 20); // bar sliders draw their value over the bar
    s.setColour (juce::Slider::trackColourId, style::hover);
    s.setColour (juce::Slider::backgroundColourId, style::bg);
    s.setColour (juce::Slider::textBoxTextColourId, style::ink);
    s.setColour (juce::Slider::textBoxOutlineColourId, style::ink);
}

void styleLabel (juce::Label& l)
{
    l.setColour (juce::Label::textColourId, style::ink);
    l.setJustificationType (juce::Justification::centredRight);
    l.setFont (style::font (14.0f));
}
}

// ---------------------------------------------------------------------------------------------
TonnetzEditor::Content::Content (TonnetzProcessor& p)
    : proc (p), view (p), keyboard (p)
{
    addAndMakeVisible (view);
    addAndMakeVisible (selector);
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
    for (auto* b : { &arpBox, &strumBox })
    {
        addAndMakeVisible (*b);
        b->setColour (juce::ToggleButton::textColourId, style::ink);
        b->setColour (juce::ToggleButton::tickColourId, style::ink);
    }
    for (auto* c : { &arpTarget, &strumTarget })
    {
        addAndMakeVisible (*c);
        c->addItem ("All notes", 1);
        c->addItem ("Left hand", 2);
        c->addItem ("Right hand", 3);
    }
    for (auto* c : { &arpMode, &arpRate, &strumSpeed, &strumOct }) addAndMakeVisible (*c);
    for (auto* l : { &arpRateLabel, &strumSpeedLabel }) { addAndMakeVisible (*l); styleLabel (*l); }
    arpMode.addItem ("Up", 1);  arpMode.addItem ("Down", 2);  arpMode.addItem ("Up/Down", 3);  arpMode.addItem ("Random", 4);
    arpRate.addItem ("1/4", 1); arpRate.addItem ("1/8", 2);   arpRate.addItem ("1/16", 3);
    strumSpeed.addItem ("1 (fastest)", 1); strumSpeed.addItem ("2", 2); strumSpeed.addItem ("3", 3);
    strumSpeed.addItem ("4", 4);           strumSpeed.addItem ("5 (slowest)", 5);
    strumOct.addItem ("1 octave", 1); strumOct.addItem ("2 octaves", 2);
    arpBox.setTooltip ("Plays the held notes one at a time, in time with the host tempo");
    strumBox.setTooltip ("Spreads the notes of each chord low to high instead of playing them together");
    addAndMakeVisible (keyboard);
    for (auto* b : { &zonesBox, &leftBox, &rightBox, &voiceBox })
    {
        addAndMakeVisible (*b);
        b->setColour (juce::ToggleButton::textColourId, style::ink);
        b->setColour (juce::ToggleButton::tickColourId, style::ink);
    }
    addAndMakeVisible (leftMode);
    addAndMakeVisible (rightMode);
    addAndMakeVisible (chordTypeBox);
    addAndMakeVisible (chordTypeLabel);
    addAndMakeVisible (colourLabel);
    addAndMakeVisible (richLabel);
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
        const char* richNames[5] = { "Triad", "+ 7th", "+ 9th", "+ 11th", "+ 13th" };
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
    }
    styleLabel (chordTypeLabel);
    for (auto* c : { &leftMode, &rightMode })
    {
        c->addItem ("Notes", 1);
        c->addItem ("Chord", 2);
        c->addItem ("Root only", 3);
    }
    chordTypeBox.addItem ("Major-type first", 1);
    chordTypeBox.addItem ("Minor-type first", 2);
    for (auto* l : { &keyLabel, &scaleLabel }) { addAndMakeVisible (*l); styleLabel (*l); }
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);
    for (auto* l : { &leftScaleLabel, &rightScaleLabel }) { addAndMakeVisible (*l); styleLabel (*l); }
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
    for (auto* b : { &traceBox, &snapIn })
        b->setColour (juce::ToggleButton::textColourId, style::ink), b->setColour (juce::ToggleButton::tickColourId, style::ink);

}

void TonnetzEditor::Content::applyColours()
{
    for (auto* l : { &keyLabel, &scaleLabel, &leftScaleLabel, &rightScaleLabel, &chordTypeLabel, &arpRateLabel, &strumSpeedLabel, &detuneLabel, &bendLabel }) styleLabel (*l);
    detune.setColour (juce::Slider::textBoxTextColourId, style::ink);
    detune.setColour (juce::Slider::textBoxOutlineColourId, style::grey);
    detune.setColour (juce::Slider::thumbColourId, style::ink);
    detune.setColour (juce::Slider::trackColourId, style::grey);
    detune.setColour (juce::Slider::backgroundColourId, style::hover);
    for (auto* b : { &traceBox, &snapIn, &zonesBox, &leftBox, &rightBox, &voiceBox, &darkBox, &arpBox, &strumBox })
    {
        b->setColour (juce::ToggleButton::textColourId, style::ink);
        b->setColour (juce::ToggleButton::tickColourId, style::ink);
        b->setColour (juce::ToggleButton::tickDisabledColourId, style::ink);
    }
    warning.setColour (juce::Label::textColourId, style::grey);
    styleLabel (colourLabel);
    styleLabel (richLabel);
    for (auto* b : { &colourBtns[0], &colourBtns[1], &colourBtns[2], &colourBtns[3],
                     &richBtns[0], &richBtns[1], &richBtns[2], &richBtns[3], &richBtns[4] })
    {
        b->setColour (juce::TextButton::buttonColourId, style::bg);
        b->setColour (juce::TextButton::buttonOnColourId, style::hover);
        b->setColour (juce::TextButton::textColourOffId, style::ink);
        b->setColour (juce::TextButton::textColourOnId, style::ink);
    }
}

void TonnetzEditor::Content::syncChips()
{
    const int c = (int) std::lround (*proc.apvts.getRawParameterValue (ids::chordColour));
    const int r = (int) std::lround (*proc.apvts.getRawParameterValue (ids::richness));
    for (int i = 0; i < 4; ++i) colourBtns[(size_t) i].setToggleState (i == c, juce::dontSendNotification);
    for (int i = 0; i < 5; ++i) richBtns[(size_t) i].setToggleState (i == r, juce::dontSendNotification);
}

void TonnetzEditor::Content::resized()
{
    view.setBounds (20, 30, 820, 492);
    selector.setBounds (20, 522, 820, 56);
    traceBox.setBounds (20, 582, 330, 24);
    snapIn.setBounds (360, 582, 330, 24);
    reset.setBounds (740, 584, 100, 22);
    warning.setBounds (20, 608, 820, 24);


    const int ys = 634;
    keyLabel.setBounds (14, ys, 44, 26);      keyBox.setBounds (62, ys, 110, 26);
    scaleLabel.setBounds (180, ys, 56, 26);   scaleBox.setBounds (240, ys, 190, 26);
    const int yl = 674;
    leftScaleLabel.setBounds (14, yl, 76, 26);    leftKeyBox.setBounds (94, yl, 90, 26);    leftScaleBox.setBounds (188, yl, 172, 26);
    rightScaleLabel.setBounds (380, yl, 84, 26);  rightKeyBox.setBounds (468, yl, 90, 26);  rightScaleBox.setBounds (562, yl, 172, 26);
    resnap.setBounds (446, ys, 90, 26);       enableAll.setBounds (542, ys, 100, 26);
    clearAll.setBounds (648, ys, 90, 26);

    const int y1 = 674, y2 = 708, h = 26;

    // hand zones row and keyboard strip
    const int yh = 746;
    zonesBox.setBounds (20, yh, 110, h);
    leftBox.setBounds (140, yh, 66, h);   leftMode.setBounds (208, yh, 110, h);
    rightBox.setBounds (330, yh, 74, h);  rightMode.setBounds (406, yh, 110, h);
    chordTypeLabel.setBounds (524, yh, 66, h);  chordTypeBox.setBounds (594, yh, 150, h);
    voiceBox.setBounds (760, yh, 160, h);
    const int yc = 782, hc = 28;
    colourLabel.setBounds (14, yc, 104, hc);
    for (int i = 0; i < 4; ++i) colourBtns[(size_t) i].setBounds (122 + i * 106, yc, 104, hc);
    richLabel.setBounds (560, yc, 80, hc);
    for (int i = 0; i < 5; ++i) richBtns[(size_t) i].setBounds (646 + i * 102, yc, 100, hc);
    const int ya = 820;
    arpBox.setBounds (20, ya, 112, h);        arpTarget.setBounds (136, ya, 108, h);
    arpMode.setBounds (252, ya, 100, h);      arpRateLabel.setBounds (356, ya, 44, h);
    arpRate.setBounds (404, ya, 74, h);
    strumBox.setBounds (570, ya, 76, h);      strumTarget.setBounds (650, ya, 108, h);
    strumSpeedLabel.setBounds (762, ya, 52, h);  strumSpeed.setBounds (818, ya, 120, h);
    strumOct.setBounds (946, ya, 110, h);
    keyboard.setBounds (20, 860, 1140, 96);
    darkBox.setBounds (1040, 674, 120, 26);
    detuneLabel.setBounds (880, 130, 260, 22);  detune.setBounds (880, 154, 260, 26);
    bendLabel.setBounds (880, 190, 140, 26);    bendRange.setBounds (1030, 190, 90, 26);
}

void TonnetzEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (style::bg);

    // the rainbow strip from the site's header
    static const juce::uint32 stripe[12] = { 0xffb30469, 0xff822b9b, 0xff5053cd, 0xff1f7aff, 0xff258dab, 0xff2ba058,
                                             0xff31b304, 0xff76a90d, 0xffe6bd00, 0xffff941f, 0xffe66438, 0xffcc3450 };
    const float w = (float) getWidth() / 12.0f;
    for (int i = 0; i < 12; ++i)
    {
        g.setColour (juce::Colour (stripe[i]));
        g.fillRect (juce::Rectangle<float> (i * w, 0, w + 1.0f, 14.0f));
    }

    style::drawRichLabel (g, chord, juce::Rectangle<float> (860, 40, 300, 56), style::font (38.0f, juce::Font::bold), style::ink);
}

void TonnetzEditor::applyTheme (bool dark)
{
    style::setDark (dark);
    laf.setColour (juce::ComboBox::backgroundColourId, style::bg);
    laf.setColour (juce::ComboBox::textColourId, style::ink);
    laf.setColour (juce::ComboBox::outlineColourId, style::ink);
    laf.setColour (juce::ComboBox::arrowColourId, style::ink);
    laf.setColour (juce::TextButton::buttonColourId, style::bg);
    laf.setColour (juce::TextButton::textColourOffId, style::ink);
    laf.setColour (juce::PopupMenu::backgroundColourId, style::bg);
    laf.setColour (juce::PopupMenu::textColourId, style::ink);
    laf.setColour (juce::PopupMenu::highlightedBackgroundColourId, style::hover);
    laf.setColour (juce::PopupMenu::highlightedTextColourId, style::ink);
    laf.setColour (juce::ToggleButton::tickDisabledColourId, style::ink);
    laf.setColour (juce::ToggleButton::tickColourId, style::ink);
    laf.setColour (juce::ToggleButton::textColourId, style::ink);
    laf.setColour (juce::TextButton::buttonOnColourId, style::hover);
    content.applyColours();
    content.repaint();
}

// ---------------------------------------------------------------------------------------------
TonnetzEditor::TonnetzEditor (TonnetzProcessor& p)
    : AudioProcessorEditor (&p), proc (p), content (p)
{
    applyTheme (*proc.apvts.getRawParameterValue (ids::dark) > 0.5f);
    setLookAndFeel (&laf);

    addAndMakeVisible (content);

    auto& a = proc.apvts;
    snapAtt = std::make_unique<ButtonAtt> (a, ids::snapInput, content.snapIn);
    zonesAtt = std::make_unique<ButtonAtt> (a, ids::zonesOn, content.zonesBox);
    leftAtt = std::make_unique<ButtonAtt> (a, ids::leftOn, content.leftBox);
    rightAtt = std::make_unique<ButtonAtt> (a, ids::rightOn, content.rightBox);
    voiceAtt = std::make_unique<ButtonAtt> (a, ids::voiceLead, content.voiceBox);
    leftModeAtt = std::make_unique<ComboAtt> (a, ids::leftMode, content.leftMode);
    rightModeAtt = std::make_unique<ComboAtt> (a, ids::rightMode, content.rightMode);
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

    content.selector.onSelect = [this] (int i) { setParam (proc.apvts, ids::tonnetz, (float) i); };
    content.selector.onDual = [this] (bool d) { setParam (proc.apvts, ids::dual, d ? 1.0f : 0.0f); };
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
            scale = juce::jmin (scale, d->userArea.getHeight() * 0.874 / baseHeight, d->userArea.getWidth() * 0.9 / baseWidth);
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

    content.selector.setState (idx, dual);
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
    if (name != content.chord) { content.chord = name; content.repaint (juce::Rectangle<int> (860, 40, 300, 56)); }
}
