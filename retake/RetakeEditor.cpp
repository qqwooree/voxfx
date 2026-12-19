#include "RetakeEditor.h"

RetakeEditor::RetakeEditor (RetakeProcessor& p)
    : VoxEditorBase (p, "RETAKE", juce::CharPointer_UTF8 ("VOCAL STUTTER  \xc2\xb7  BY AETH")),
      sp (p),
      repeats (p.apvts, "repeats"), rate (p.apvts, "rate"),
      fadeIn (p.apvts, "fadeIn", "FADE IN", nullptr, false, 13.0f),
      pan (p.apvts, "pan", "PAN", nullptr, false, 13.0f),
      mix (p.apvts, "mix", "LEVEL", nullptr, true, 13.0f),
      output (p.apvts, "output", "OUTPUT", nullptr, false, 13.0f)
{
    repeats.setTooltip ("How many times the start of the word repeats");
    rate.setTooltip ("Distance between repeats, synced to the tempo");
    fadeIn.slider.setTooltip ("Repeats get louder towards the full word");
    pan.slider.setTooltip ("Repeats bounce between left and right");
    mix.slider.setTooltip ("Level of the repeats against the full word");
    output.slider.setTooltip ("Output level of the rendered clip");

    for (auto* c : { &repeats, &rate })
        addAndMakeVisible (c);
    for (auto* k : { &fadeIn, &pan, &mix, &output })
        addAndMakeVisible (k);

    const char* titles[] = { "CHORUS", "PHONE", "BACKVERB" };
    const char* onIds[] = { "chorusOn", "phoneOn", "verbOn" };
    const char* aIds[] = { "chorusDepth", "phoneTone", "verbSize" };
    const char* bIds[] = { "chorusMix", "phoneMix", "verbMix" };
    const char* aNames[] = { "DEPTH", "TONE", "SIZE" };
    const char* tips[] = { "Thickens the clip with a short modulated double",
                           "Old telephone / radio band-pass with a bit of drive",
                           "Reverse reverb that swells INTO the stutter" };

    for (int i = 0; i < 3; ++i)
    {
        fx[i].title = titles[i];
        fx[i].toggle = std::make_unique<VoxSwitch> (p.apvts, onIds[i]);
        fx[i].toggle->setTooltip (tips[i]);
        fx[i].a = std::make_unique<VoxKnob> (p.apvts, aIds[i], aNames[i], nullptr, false, 11.5f);
        fx[i].b = std::make_unique<VoxKnob> (p.apvts, bIds[i], "MIX", nullptr, false, 11.5f);
        addAndMakeVisible (*fx[i].toggle);
        addAndMakeVisible (*fx[i].a);
        addAndMakeVisible (*fx[i].b);

        auto refreshColumn = [this, i]
        {
            const float alpha = fx[i].toggle->getToggleState() ? 1.0f : 0.45f;
            fx[i].a->setAlpha (alpha);
            fx[i].b->setAlpha (alpha);
            repaint (fx[i].bounds);
        };
        fx[i].toggle->onStateChange = refreshColumn;
        refreshColumn();
    }

    wave.getStepCount = [this]
    {
        return RetakeProcessor::repeatChoices[juce::roundToInt (sp.apvts.getRawParameterValue ("repeats")->load())].getIntValue();
    };

    setSize (defaultWidth, defaultHeight);
    updateState();
}

void RetakeEditor::paintBody (juce::Graphics& g)
{
    drawSectionLabel (g, repeatsCaption, "REPEATS");
    drawSectionLabel (g, rateCaption, "RATE");

    g.setColour (theme.line);
    g.drawHorizontalLine (dividerY, (float) bodyArea.getX() + 24.0f, (float) bodyArea.getRight() - 24.0f);
    drawSectionLabel (g, effectsCaption, "EFFECTS");

    for (int i = 0; i < 3; ++i)
    {
        auto& c = fx[i];
        const bool on = c.toggle->getToggleState();
        g.setColour (theme.ink.withAlpha (on ? 1.0f : 0.45f));
        g.setFont (VoxLookAndFeel::font (13.0f, true, 0.25f));
        g.drawText (c.title, c.bounds.getX() + 16, c.bounds.getY(), 120, 26, juce::Justification::centredLeft);
        if (i > 0)
            drawVerticalRule (g, c.bounds.getX(), c.bounds.getY() + 2, c.bounds.getBottom() - 4);
    }
}

void RetakeEditor::layoutBody (juce::Rectangle<int> area)
{
    auto r = area.reduced (24, 0);
    r.removeFromTop (12);

    // ---- stutter row ----
    auto top = r.removeFromTop (116);
    auto combos = top.removeFromLeft (168);
    repeatsCaption = combos.removeFromTop (20);
    repeats.setBounds (combos.removeFromTop (32));
    combos.removeFromTop (10);
    rateCaption = combos.removeFromTop (20);
    rate.setBounds (combos.removeFromTop (32));

    top.removeFromLeft (16);
    const int kw = top.getWidth() / 4;
    fadeIn.setBounds (top.removeFromLeft (kw));
    pan.setBounds (top.removeFromLeft (kw));
    mix.setBounds (top.removeFromLeft (kw).expanded (0, 2));
    output.setBounds (top);

    r.removeFromTop (8);
    dividerY = r.getY();
    r.removeFromTop (6);
    effectsCaption = r.removeFromTop (22);

    // ---- effects ----
    const int cw = r.getWidth() / 3;
    for (int i = 0; i < 3; ++i)
    {
        auto col = (i < 2 ? r.removeFromLeft (cw) : r).withTrimmedBottom (6);
        fx[i].bounds = col;
        auto head = col.removeFromTop (26);
        fx[i].toggle->setBounds (head.removeFromRight (56).reduced (6, 2));
        auto knobs = col.reduced (8, 0);
        knobs = knobs.withSizeKeepingCentre (knobs.getWidth(), juce::jmin (knobs.getHeight(), 100));
        fx[i].a->setBounds (knobs.removeFromLeft (knobs.getWidth() / 2));
        fx[i].b->setBounds (knobs);
    }
}
