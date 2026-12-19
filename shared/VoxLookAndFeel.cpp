#include "VoxLookAndFeel.h"

VoxLookAndFeel::VoxLookAndFeel (const VoxTheme& t) : theme (t)
{
    setColour (juce::ResizableWindow::backgroundColourId, t.bgBottom);
    setColour (juce::Label::textColourId, t.text);
    setColour (juce::TextButton::textColourOffId, t.text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ComboBox::textColourId, t.text);
    setColour (juce::ComboBox::backgroundColourId, t.panel);
    setColour (juce::ComboBox::outlineColourId, t.panelEdge);
    setColour (juce::ComboBox::arrowColourId, t.accent);
    setColour (juce::PopupMenu::backgroundColourId, t.panel.darker (0.3f));
    setColour (juce::PopupMenu::textColourId, t.text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent2.withAlpha (0.6f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, t.panel.darker (0.4f));
    setColour (juce::TooltipWindow::textColourId, t.text);
    setColour (juce::TooltipWindow::outlineColourId, t.accent.withAlpha (0.5f));
    setColour (juce::TextEditor::backgroundColourId, t.panel);
    setColour (juce::TextEditor::textColourId, t.text);
    setColour (juce::TextEditor::highlightColourId, t.accent2.withAlpha (0.5f));
    setColour (juce::TextEditor::outlineColourId, t.accent);
    setColour (juce::TextEditor::focusedOutlineColourId, t.accent);
    setColour (juce::Label::textWhenEditingColourId, t.text);
    setColour (juce::CaretComponent::caretColourId, t.accent);
}

juce::Font VoxLookAndFeel::font (float height, bool bold, float kerning)
{
    juce::Font f (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    if (std::abs (kerning) > 1.0e-6f)
        f.setExtraKerningFactor (kerning);
    return f;
}

//==============================================================================
void VoxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float trackW = juce::jmax (2.5f, radius * 0.13f);
    const float arcR = radius - trackW;
    const bool bipolar = slider.getProperties().getWithDefault ("bipolar", false);
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool enabled = slider.isEnabled();
    const auto accent = enabled ? theme.accent : theme.textDim.withAlpha (0.5f);

    // background track
    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (theme.bgBottom.brighter (0.15f));
    g.strokePath (track, juce::PathStrokeType (trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc with glow
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (accent.withAlpha (0.18f));
        g.strokePath (arc, juce::PathStrokeType (trackW * 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.withAlpha (0.35f));
        g.strokePath (arc, juce::PathStrokeType (trackW * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::ColourGradient grad (theme.accent2, c.x - radius, c.y + radius, accent, c.x + radius, c.y - radius, false);
        g.setGradientFill (grad);
        g.strokePath (arc, juce::PathStrokeType (trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // knob body
    const float bodyR = arcR - trackW * 1.4f;
    juce::ColourGradient body (theme.panel.brighter (0.35f), c.x, c.y - bodyR,
                               theme.bgBottom, c.x, c.y + bodyR, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2);
    g.setColour (theme.panelEdge.withAlpha (0.9f));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2, 1.0f);

    // pointer
    juce::Path p;
    const float pw = juce::jmax (2.0f, bodyR * 0.12f);
    p.addRoundedRectangle (-pw * 0.5f, -bodyR + 3.0f, pw, bodyR * 0.45f, pw * 0.5f);
    g.setColour (enabled ? juce::Colours::white : theme.textDim);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

//==============================================================================
void VoxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                           bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const float corner = juce::jmin (10.0f, r.getHeight() * 0.35f);
    const bool primary = b.getProperties().getWithDefault ("primary", false);
    const bool on = b.getToggleState();
    const bool recording = b.getProperties().getWithDefault ("recording", false);

    if (primary || on)
    {
        auto c1 = recording ? juce::Colour (0xffff4d6d) : theme.accent;
        auto c2 = recording ? juce::Colour (0xffb3123a) : theme.accent2;
        if (highlighted) { c1 = c1.brighter (0.15f); c2 = c2.brighter (0.15f); }
        if (down) { c1 = c1.darker (0.2f); c2 = c2.darker (0.2f); }

        g.setColour (c1.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (1.0f), corner + 1.0f);
        juce::ColourGradient grad (c1, r.getX(), r.getY(), c2, r.getRight(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, corner);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
    }
    else
    {
        auto fill = theme.panel.darker (0.2f);
        if (highlighted) fill = fill.brighter (0.15f);
        if (down) fill = fill.darker (0.2f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        g.setColour ((highlighted ? theme.accent : theme.panelEdge.brighter (0.2f)).withAlpha (b.isEnabled() ? 0.9f : 0.35f));
        g.drawRoundedRectangle (r, corner, 1.2f);
    }
}

juce::Font VoxLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font (juce::jmin (13.0f, h * 0.42f), true, 0.08f);
}

void VoxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool filled = (bool) b.getProperties().getWithDefault ("primary", false) || b.getToggleState();
    g.setFont (getTextButtonFont (b, b.getHeight()));
    auto col = filled ? juce::Colour (0xff0b0614) : theme.text;
    if (! b.isEnabled()) col = col.withAlpha (0.4f);
    g.setColour (col);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 1);
}

//==============================================================================
void VoxLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    // pill switch
    auto r = b.getLocalBounds().toFloat();
    const float h = juce::jmin (r.getHeight(), 18.0f);
    const float w = h * 1.9f;
    auto pill = juce::Rectangle<float> (w, h).withCentre (r.getCentre());
    const bool on = b.getToggleState();

    if (on)
    {
        g.setColour (theme.accent.withAlpha (0.25f));
        g.fillRoundedRectangle (pill.expanded (2.0f), h * 0.5f + 2.0f);
        juce::ColourGradient grad (theme.accent2, pill.getX(), pill.getY(), theme.accent, pill.getRight(), pill.getBottom(), false);
        g.setGradientFill (grad);
    }
    else
    {
        g.setColour (theme.bgBottom.brighter (0.12f));
    }
    g.fillRoundedRectangle (pill, h * 0.5f);
    g.setColour ((highlighted ? theme.accent : theme.panelEdge).withAlpha (0.9f));
    g.drawRoundedRectangle (pill, h * 0.5f, 1.0f);

    const float d = h - 5.0f;
    const float tx = on ? pill.getRight() - d - 2.5f : pill.getX() + 2.5f;
    g.setColour (on ? juce::Colours::white : theme.textDim);
    g.fillEllipse (tx, pill.getY() + 2.5f, d, d);
}

//==============================================================================
void VoxLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (theme.bgBottom.brighter (0.07f));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour ((box.isMouseOver (true) ? theme.accent : theme.panelEdge.brighter (0.2f)).withAlpha (0.9f));
    g.drawRoundedRectangle (r, 7.0f, 1.2f);

    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (theme.accent);
    g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font VoxLookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (12.5f, true, 0.05f); }

void VoxLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}

juce::Font VoxLookAndFeel::getPopupMenuFont() { return font (14.0f); }

void VoxLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (theme.panel.darker (0.4f));
    g.setColour (theme.accent.withAlpha (0.4f));
    g.drawRect (0, 0, w, h, 1);
}

juce::Font VoxLookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}
