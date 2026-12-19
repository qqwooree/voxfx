#include "RiserEditor.h"

static juce::String twoDec (float v) { return juce::String (v, 2); }
static juce::String dbText (float v) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }

RiserEditor::RiserEditor (RiserProcessor& p)
    : VoxEditorBase (p, VoxTheme::riser(), "VOXRISER", "REVERSE REVERB. FAST.", "PLAY"),
      rp (p),
      length (p.apvts, "length", "LENGTH"),
      size (p.apvts, "size", "SIZE", twoDec),
      tone (p.apvts, "tone", "TONE", twoDec),
      width (p.apvts, "width", "WIDTH", twoDec),
      tremolo (p.apvts, "tremolo", "TREMOLO", twoDec),
      output (p.apvts, "output", "OUTPUT", dbText, true),
      tremRate (p.apvts, "tremRate", ""),
      tremOn (p.apvts, "tremOn"),
      lowCut (p.apvts, "lowCut")
{
    sourceCaption.setText ("SOURCE", juce::dontSendNotification);
    sourceCaption.setFont (VoxLookAndFeel::font (11.0f, true, 0.15f));
    sourceCaption.setColour (juce::Label::textColourId, theme.text.withAlpha (0.85f));
    addAndMakeVisible (sourceCaption);

    for (auto* b : { &vocalButton, &instrumentButton })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    vocalButton.onClick = [this] { setSourceMode (0); };
    instrumentButton.onClick = [this] { setSourceMode (1); };
    vocalButton.setTooltip ("Tuned for vocals: airy swell, low end removed before the reverb");
    instrumentButton.setTooltip ("Tuned for instruments: fuller, longer swell");

    for (auto* c : std::initializer_list<juce::Component*> { &length, &size, &tone, &width, &tremolo, &output, &tremRate, &tremOn, &lowCut })
        addAndMakeVisible (c);

    length.box.setTooltip ("Length of the swell, synced to the tempo. It ends exactly where the word starts");
    size.slider.setTooltip ("Reverb size / decay time");
    tone.slider.setTooltip ("Dark <-> bright");
    width.slider.setTooltip ("Stereo width of the swell");
    tremolo.slider.setTooltip ("Tremolo depth (switch it on below)");
    tremRate.box.setTooltip ("Tremolo rate, synced to the tempo");
    tremOn.setTooltip ("Tremolo on/off");
    lowCut.setTooltip ("Cut the low end of the swell");
    output.slider.setTooltip ("Output level of the rendered clip");

    wave.emptyText = "Drop a vocal here or press CAPTURE and play your DAW - then pick the word the riser should lead into";

    setSize (560, 604);
    updateState();
}

void RiserEditor::setSourceMode (int index)
{
    if (auto* param = rp.apvts.getParameter ("source"))
        param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
    updateExtra();
}

void RiserEditor::layoutBody (juce::Rectangle<int> r)
{
    auto row = r.removeFromTop (26);
    layoutWordRow (row, false);
    sourceCaption.setBounds (row.removeFromLeft (58));
    vocalButton.setBounds (row.removeFromLeft (78).reduced (0, 2));
    row.removeFromLeft (4);
    instrumentButton.setBounds (row.removeFromLeft (104).reduced (0, 2));

    r.removeFromTop (6);
    wave.setBounds (r.removeFromTop (172));
    r.removeFromTop (12);
    layoutTransport (r.removeFromTop (38));
    r.removeFromTop (14);

    controlsCard = r.removeFromTop (124);
    auto c = controlsCard.reduced (10, 8);

    length.setBounds (c.removeFromLeft (92).withSizeKeepingCentre (92, 52));
    c.removeFromLeft (6);
    for (auto* k : { &size, &tone, &width })
        k->setBounds (c.removeFromLeft (76).withSizeKeepingCentre (76, 92));

    div1 = c.removeFromLeft (12);
    auto trem = c.removeFromLeft (100);
    tremolo.setBounds (trem.removeFromTop (80));
    auto tr = trem.removeFromTop (26);
    tremRate.setBounds (tr.removeFromLeft (58).withTrimmedTop (-20));
    tremOn.setBounds (tr);

    div2 = c.removeFromLeft (12);
    lowCutArea = c;
    lowCut.setBounds (c.withSizeKeepingCentre (c.getWidth(), 26).translated (0, 8));

    r.removeFromTop (6);
    outputDock = r.removeFromTop (100).withSizeKeepingCentre (200, 100);
    output.setBounds (outputDock.withSizeKeepingCentre (96, 92));
}

void RiserEditor::paintBody (juce::Graphics& g)
{
    VoxUI::drawCard (g, theme, controlsCard.toFloat());

    g.setColour (theme.panelEdge.brighter (0.2f));
    for (auto d : { div1, div2 })
        g.fillRect (d.withSizeKeepingCentre (1, d.getHeight() - 24));

    g.setFont (VoxLookAndFeel::font (11.0f, true, 0.12f));
    g.setColour (theme.text.withAlpha (0.85f));
    g.drawText ("LOW CUT", lowCutArea.withHeight (16).translated (0, 22), juce::Justification::centred);

    // curved dock under the output knob
    auto d = outputDock.toFloat();
    juce::Path dock;
    dock.startNewSubPath (d.getX() - 40.0f, d.getBottom());
    dock.cubicTo (d.getX(), d.getBottom(), d.getX() + 10.0f, d.getY() + 6.0f, d.getX() + 40.0f, d.getY() + 4.0f);
    dock.lineTo (d.getRight() - 40.0f, d.getY() + 4.0f);
    dock.cubicTo (d.getRight() - 10.0f, d.getY() + 6.0f, d.getRight(), d.getBottom(), d.getRight() + 40.0f, d.getBottom());
    juce::ColourGradient dg (theme.panel.withAlpha (0.9f), d.getCentreX(), d.getY(), theme.bgBottom.withAlpha (0.0f), d.getCentreX(), d.getBottom(), false);
    g.setGradientFill (dg);
    g.fillPath (dock);
    g.setColour (theme.accent.withAlpha (0.45f));
    g.strokePath (dock, juce::PathStrokeType (1.2f));
}

void RiserEditor::updateExtra()
{
    const int src = rp.apvts.getRawParameterValue ("source")->load() > 0.5f ? 1 : 0;
    vocalButton.setToggleState (src == 0, juce::dontSendNotification);
    instrumentButton.setToggleState (src == 1, juce::dontSendNotification);

    const bool trem = tremOn.getToggleState();
    tremolo.setAlpha (trem ? 1.0f : 0.45f);
    tremRate.setAlpha (trem ? 1.0f : 0.45f);
}

void RiserEditor::addExtraMenuItems (juce::PopupMenu& m)
{
    m.addItem (100, "Include the word in the exported clip", true, rp.getIncludeWordInExport());
}

void RiserEditor::handleExtraMenuItem (int id)
{
    if (id == 100)
        rp.setIncludeWordInExport (! rp.getIncludeWordInExport());
}
