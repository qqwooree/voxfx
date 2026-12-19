#include "StutterEditor.h"

static juce::String pctText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
static juce::String dbText (float v) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }
static juce::String panText (float v)
{
    const int p = juce::roundToInt (v * 100.0f);
    if (p == 0) return "C";
    return (p < 0 ? "L" : "R") + juce::String (std::abs (p));
}

StutterEditor::StutterEditor (StutterProcessor& p)
    : VoxEditorBase (p, VoxTheme::stutter(), "VOXSTUTTER", "VOCAL STUTTERS. FAST.", "PLAY WORD"),
      sp (p),
      repeats (p.apvts, "repeats", "REPEATS"),
      rate (p.apvts, "rate", "RATE"),
      fadeIn (p.apvts, "fadeIn", "FADE IN", pctText),
      pan (p.apvts, "pan", "PAN", panText, true),
      output (p.apvts, "output", "OUTPUT", dbText, true)
{
    for (auto* c : std::initializer_list<juce::Component*> { &repeats, &rate, &fadeIn, &pan, &output })
        addAndMakeVisible (c);

    repeats.box.setTooltip ("How many times the start of the word is repeated before the full word");
    rate.box.setTooltip ("Length of each stutter, synced to the tempo");
    fadeIn.slider.setTooltip ("Stutters start quieter and rise up to the full word");
    pan.slider.setTooltip ("Stutters bounce left/right. Turn left or right to choose the starting side");
    output.slider.setTooltip ("Output level of the rendered clip");

    const char* ids[3][3] = { { "chorusOn", "chorusDepth", "chorusMix" },
                              { "phoneOn", "phoneTone", "phoneMix" },
                              { "verbOn", "verbSize", "verbMix" } };
    const char* names[3][3] = { { "CHORUS", "DEPTH", "MIX" }, { "PHONE", "TONE", "MIX" }, { "BACKVERB", "SIZE", "MIX" } };

    for (int i = 0; i < 3; ++i)
    {
        auto& c = cards[i];
        c.title = names[i][0];
        c.toggle = std::make_unique<VoxSwitch> (p.apvts, ids[i][0]);
        c.a = std::make_unique<VoxKnob> (p.apvts, ids[i][1], names[i][1], pctText);
        c.b = std::make_unique<VoxKnob> (p.apvts, ids[i][2], names[i][2], pctText);
        addAndMakeVisible (*c.toggle);
        addAndMakeVisible (*c.a);
        addAndMakeVisible (*c.b);
        c.toggle->onStateChange = [this] { updateExtra(); repaint(); };
    }
    cards[2].toggle->setTooltip ("Reverse reverb swell leading into the stutter (adds a pre-roll before the clip)");
    cards[1].toggle->setTooltip ("Telephone / lo-fi band-pass filter");
    cards[0].toggle->setTooltip ("Stereo chorus");

    setSize (560, 628);
    updateState();
}

void StutterEditor::layoutBody (juce::Rectangle<int> r)
{
    layoutWordRow (r.removeFromTop (26), true);
    r.removeFromTop (6);
    wave.setBounds (r.removeFromTop (150));
    r.removeFromTop (12);
    layoutTransport (r.removeFromTop (38));
    r.removeFromTop (14);

    stutterTitle = r.removeFromTop (18);
    r.removeFromTop (6);
    auto ctl = r.removeFromTop (96);
    auto left = ctl.removeFromLeft (220);
    repeats.setBounds (left.removeFromLeft (104).withSizeKeepingCentre (104, 52));
    left.removeFromLeft (12);
    rate.setBounds (left.removeFromLeft (104).withSizeKeepingCentre (104, 52));
    dividerArea = ctl.removeFromLeft (20);
    const int kw = ctl.getWidth() / 3;
    for (auto* k : { &fadeIn, &pan, &output })
        k->setBounds (ctl.removeFromLeft (kw).withSizeKeepingCentre (juce::jmin (kw, 96), 96));

    r.removeFromTop (10);
    effectsTitle = r.removeFromTop (18);
    r.removeFromTop (8);
    auto fx = r.removeFromTop (128);
    const int gap = 10;
    const int cw = (fx.getWidth() - gap * 2) / 3;
    for (auto& c : cards)
    {
        c.bounds = fx.removeFromLeft (cw);
        fx.removeFromLeft (gap);
        auto inner = c.bounds.reduced (10, 8);
        auto top = inner.removeFromTop (22);
        c.toggle->setBounds (top.removeFromRight (44));
        const int hw = inner.getWidth() / 2;
        c.a->setBounds (inner.removeFromLeft (hw));
        c.b->setBounds (inner);
    }
}

void StutterEditor::paintBody (juce::Graphics& g)
{
    VoxUI::drawSectionTitle (g, theme, stutterTitle, "STUTTER");
    VoxUI::drawSectionTitle (g, theme, effectsTitle, "EFFECTS");

    g.setColour (theme.panelEdge.brighter (0.2f));
    g.fillRect (dividerArea.withSizeKeepingCentre (1, dividerArea.getHeight() - 20));

    for (auto& c : cards)
    {
        const bool on = c.toggle->getToggleState();
        VoxUI::drawCard (g, theme, c.bounds.toFloat(), on);
        g.setFont (VoxLookAndFeel::font (11.5f, true, 0.15f));
        g.setColour (on ? theme.text : theme.textDim);
        g.drawText (c.title, c.bounds.reduced (12, 8).removeFromTop (22), juce::Justification::centredLeft);
    }
}

void StutterEditor::updateExtra()
{
    for (auto& c : cards)
    {
        const bool on = c.toggle->getToggleState();
        c.a->setAlpha (on ? 1.0f : 0.45f);
        c.b->setAlpha (on ? 1.0f : 0.45f);
    }
}
