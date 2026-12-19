#include "InhaleEditor.h"

InhaleEditor::InhaleEditor (InhaleProcessor& p)
    : VoxEditorBase (p, "INHALE", juce::CharPointer_UTF8 ("REVERSE REVERB RISER  \xc2\xb7  BY AETH")),
      rp (p),
      length (p.apvts, "length", "LENGTH", nullptr, false, 13.0f),
      size (p.apvts, "size", "SIZE", nullptr, false, 13.0f),
      tone (p.apvts, "tone", "TONE", nullptr, false, 13.0f),
      width (p.apvts, "width", "WIDTH", nullptr, false, 13.0f),
      tremOn (p.apvts, "tremOn"), lowCut (p.apvts, "lowCut"),
      tremDepth (p.apvts, "tremolo", "DEPTH", nullptr, false, 11.5f),
      tremRate (p.apvts, "tremRate", "RATE", nullptr, false, 11.5f),
      lowCutFreq (p.apvts, "lowCutFreq", "FREQ", nullptr, false, 11.5f),
      output (p.apvts, "output", "OUTPUT", nullptr, true, 11.5f)
{
    for (auto* b : { &vocalButton, &instrumentButton })
    {
        b->getProperties().set ("tab", true);
        b->getProperties().set ("fontSize", 12.0f);
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    vocalButton.setTooltip ("Airy swell tuned for voices");
    instrumentButton.setTooltip ("Fuller swell for synths, guitars, drums");
    vocalButton.onClick = [this] { setSourceMode (0); };
    instrumentButton.onClick = [this] { setSourceMode (1); };

    length.slider.setTooltip ("How long the swell runs before the word (synced to the tempo)");
    size.slider.setTooltip ("Size / decay of the reversed reverb");
    tone.slider.setTooltip ("Dark to bright");
    width.slider.setTooltip ("Stereo width of the swell");
    tremDepth.slider.setTooltip ("Synced volume pulses inside the swell");
    lowCutFreq.slider.setTooltip ("Removes rumble from the swell");
    output.slider.setTooltip ("Output level");

    for (auto* c : std::initializer_list<juce::Component*> { &length, &size, &tone, &width, &tremOn, &lowCut,
                                                             &tremDepth, &tremRate, &lowCutFreq, &output })
        addAndMakeVisible (c);

    auto dim = [this]
    {
        tremDepth.setAlpha (tremOn.getToggleState() ? 1.0f : 0.45f);
        tremRate.setAlpha (tremOn.getToggleState() ? 1.0f : 0.45f);
        lowCutFreq.setAlpha (lowCut.getToggleState() ? 1.0f : 0.45f);
        repaint (bodyArea);
    };
    tremOn.onStateChange = dim;
    lowCut.onStateChange = dim;
    dim();

    wave.showEnvelope = true;

    setSize (defaultWidth, defaultHeight);
    updateState();
}

void InhaleEditor::setSourceMode (int index)
{
    if (auto* param = rp.apvts.getParameter ("source"))
        param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
    updateState();
}

void InhaleEditor::addExtraMenuItems (juce::PopupMenu& m)
{
    m.addSeparator();
    m.addItem (101, "Export: include the word after the swell", true, rp.getIncludeWordInExport());
}

void InhaleEditor::handleExtraMenuItem (int id)
{
    if (id == 101)
        rp.setIncludeWordInExport (! rp.getIncludeWordInExport());
}

void InhaleEditor::updateExtra()
{
    const bool vocal = juce::roundToInt (rp.apvts.getRawParameterValue ("source")->load()) == 0;
    vocalButton.setToggleState (vocal, juce::dontSendNotification);
    instrumentButton.setToggleState (! vocal, juce::dontSendNotification);
}

void InhaleEditor::paintBody (juce::Graphics& g)
{
    drawSectionLabel (g, sourceCaption, "SOURCE");

    g.setColour (theme.line);
    g.drawHorizontalLine (dividerY, (float) bodyArea.getX() + 24.0f, (float) bodyArea.getRight() - 24.0f);

    auto head = [&] (juce::Rectangle<int> area, const juce::String& text, bool on, bool rule)
    {
        g.setColour (theme.ink.withAlpha (on ? 1.0f : 0.45f));
        g.setFont (VoxLookAndFeel::font (13.0f, true, 0.25f));
        g.drawText (text, area.getX() + 16, area.getY(), 140, 26, juce::Justification::centredLeft);
        if (rule)
            drawVerticalRule (g, area.getX(), area.getY() + 2, area.getBottom() - 4);
    };
    head (tremArea, "TREMOLO", tremOn.getToggleState(), false);
    head (lowCutArea, "LOW CUT", lowCut.getToggleState(), true);
    head (outputArea, "", true, true);
}

void InhaleEditor::layoutBody (juce::Rectangle<int> area)
{
    auto r = area.reduced (24, 0);
    r.removeFromTop (12);

    // ---- swell row ----
    auto top = r.removeFromTop (116);
    auto src = top.removeFromLeft (168);
    sourceCaption = src.removeFromTop (20);
    vocalButton.setBounds (src.removeFromTop (34));
    src.removeFromTop (8);
    instrumentButton.setBounds (src.removeFromTop (34));

    top.removeFromLeft (16);
    const int kw = top.getWidth() / 4;
    length.setBounds (top.removeFromLeft (kw));
    size.setBounds (top.removeFromLeft (kw));
    tone.setBounds (top.removeFromLeft (kw));
    width.setBounds (top);

    r.removeFromTop (14);
    dividerY = r.getY();
    r.removeFromTop (12);

    // ---- tremolo | low cut | output ----
    auto bottom = r.withTrimmedBottom (6);
    tremArea = bottom.removeFromLeft (bottom.getWidth() * 5 / 12);
    lowCutArea = bottom.removeFromLeft (bottom.getWidth() * 4 / 7);
    outputArea = bottom;

    auto t = tremArea;
    auto th = t.removeFromTop (26);
    tremOn.setBounds (th.removeFromRight (56).reduced (6, 2));
    t = t.reduced (8, 0);
    t = t.withSizeKeepingCentre (t.getWidth(), juce::jmin (t.getHeight(), 100));
    tremDepth.setBounds (t.removeFromLeft (t.getWidth() / 2));
    tremRate.setBounds (t);

    auto l = lowCutArea;
    auto lh = l.removeFromTop (26);
    lowCut.setBounds (lh.removeFromRight (56).reduced (6, 2));
    lowCutFreq.setBounds (l.withSizeKeepingCentre (juce::jmin (l.getWidth(), 120), juce::jmin (l.getHeight(), 100)));

    output.setBounds (outputArea.withSizeKeepingCentre (juce::jmin (outputArea.getWidth(), 130), juce::jmin (outputArea.getHeight(), 128)));
}
