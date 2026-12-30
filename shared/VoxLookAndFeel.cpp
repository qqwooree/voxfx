#include "VoxLookAndFeel.h"
#include "VoxBinary.h"

VoxLookAndFeel::VoxLookAndFeel (const VoxTheme& t) : theme (t)
{
    setColour (juce::ResizableWindow::backgroundColourId, t.bg);
    setColour (juce::Label::textColourId, t.ink);
    setColour (juce::TextButton::textColourOffId, t.ink);
    setColour (juce::TextButton::textColourOnId, t.panel);
    setColour (juce::ComboBox::textColourId, t.ink);
    setColour (juce::ComboBox::backgroundColourId, t.panel);
    setColour (juce::ComboBox::outlineColourId, t.line);
    setColour (juce::ComboBox::arrowColourId, t.ink);
    setColour (juce::PopupMenu::backgroundColourId, t.panel);
    setColour (juce::PopupMenu::textColourId, t.ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.ink);
    setColour (juce::PopupMenu::highlightedTextColourId, t.panel);
    setColour (juce::PopupMenu::headerTextColourId, t.inkSoft);
    setColour (juce::TooltipWindow::backgroundColourId, t.ink);
    setColour (juce::TooltipWindow::textColourId, t.panel);
    setColour (juce::TooltipWindow::outlineColourId, t.ink);
    setColour (juce::TextEditor::backgroundColourId, t.panel);
    setColour (juce::TextEditor::textColourId, t.ink);
    setColour (juce::TextEditor::highlightColourId, t.ink.withAlpha (0.2f));
    setColour (juce::TextEditor::outlineColourId, t.line);
    setColour (juce::TextEditor::focusedOutlineColourId, t.ink);
    setColour (juce::CaretComponent::caretColourId, t.ink);
    setColour (juce::Label::textWhenEditingColourId, t.ink);
    setColour (juce::AlertWindow::backgroundColourId, t.panel);
    setColour (juce::AlertWindow::textColourId, t.ink);
    setColour (juce::AlertWindow::outlineColourId, t.line);
    setColour (juce::ScrollBar::thumbColourId, t.inkSoft.withAlpha (0.4f));
}

static juce::Typeface::Ptr typeface (int which)   // 0 Inter 500, 1 Inter 600, 2 Inter Tight 800
{
    static const juce::Typeface::Ptr faces[] =
    {
        juce::Typeface::createSystemTypefaceFor (VoxBinary::Inter500_ttf, (size_t) VoxBinary::Inter500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (VoxBinary::Inter600_ttf, (size_t) VoxBinary::Inter600_ttfSize),
        juce::Typeface::createSystemTypefaceFor (VoxBinary::InterTight800_ttf, (size_t) VoxBinary::InterTight800_ttfSize)
    };
    return faces[which];
}

static juce::Font makeFont (int which, float height, float kerning)
{
    if (auto tf = typeface (which))
        return juce::Font (juce::FontOptions (tf).withHeight (height).withKerningFactor (kerning));
    return juce::Font (juce::FontOptions (height, which > 0 ? juce::Font::bold : juce::Font::plain));
}

juce::Font VoxLookAndFeel::font (float height, bool bold, float kerning) { return makeFont (bold ? 1 : 0, height, kerning); }
juce::Font VoxLookAndFeel::display (float height) { return makeFont (2, height, -0.004f); }

juce::Typeface::Ptr VoxLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        if (auto tf = typeface (f.isBold() ? 1 : 0))
            return tf;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

juce::Font VoxLookAndFeel::mono (float height)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
}

//==============================================================================
void VoxLookAndFeel::drawIcon (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    const auto cx = r.getCentreX(), cy = r.getCentreY();
    const float s = juce::jmin (r.getWidth(), r.getHeight());

    if (name == "power")
    {
        juce::Path p;
        const float R = s * 0.36f;
        p.addCentredArc (cx, cy + s * 0.04f, R, R, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        g.strokePath (p, juce::PathStrokeType (s * 0.09f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (cx, cy - s * 0.42f, cx, cy - s * 0.02f, s * 0.09f);
    }
    else if (name == "gear")
    {
        juce::Path gear;
        const float R = s * 0.42f;
        for (int i = 0; i < 16; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 16.0f;
            const float rad = (i % 2 == 0) ? R : R * 0.76f;
            const auto p1 = juce::Point<float> (cx, cy).getPointOnCircumference (rad, a - 0.17f);
            const auto p2 = juce::Point<float> (cx, cy).getPointOnCircumference (rad, a + 0.17f);
            if (i == 0) gear.startNewSubPath (p1); else gear.lineTo (p1);
            gear.lineTo (p2);
        }
        gear.closeSubPath();
        g.strokePath (gear, juce::PathStrokeType (s * 0.07f, juce::PathStrokeType::mitered));
        g.drawEllipse (cx - R * 0.33f, cy - R * 0.33f, R * 0.66f, R * 0.66f, s * 0.07f);
    }
    else if (name == "play")
    {
        juce::Path p;
        p.addTriangle (cx - s * 0.26f, cy - s * 0.32f, cx - s * 0.26f, cy + s * 0.32f, cx + s * 0.32f, cy);
        g.fillPath (p);
    }
    else if (name == "stop")
    {
        g.fillRect (juce::Rectangle<float> (s * 0.5f, s * 0.5f).withCentre ({ cx, cy }));
    }
    else if (name == "more")
    {
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (cx + i * s * 0.3f - s * 0.08f, cy - s * 0.08f, s * 0.16f, s * 0.16f);
    }
    else if (name == "search")
    {
        g.drawEllipse (cx - s * 0.36f, cy - s * 0.36f, s * 0.56f, s * 0.56f, s * 0.09f);
        g.drawLine (cx + s * 0.12f, cy + s * 0.12f, cx + s * 0.38f, cy + s * 0.38f, s * 0.1f);
    }
    else if (name == "library")
    {
        for (int i = 0; i < 3; ++i)
        {
            juce::Path p;
            const float y = cy - s * 0.22f + i * s * 0.2f;
            p.startNewSubPath (cx - s * 0.38f, y);
            p.lineTo (cx, y - s * 0.16f);
            p.lineTo (cx + s * 0.38f, y);
            p.lineTo (cx, y + s * 0.16f);
            p.closeSubPath();
            g.strokePath (p, juce::PathStrokeType (s * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    else if (name == "discover")
    {
        drawIcon (g, "search", r, c);
    }
    else if (name == "download")
    {
        g.drawLine (cx, cy - s * 0.4f, cx, cy + s * 0.12f, s * 0.08f);
        juce::Path a;
        a.startNewSubPath (cx - s * 0.2f, cy - s * 0.08f);
        a.lineTo (cx, cy + s * 0.14f);
        a.lineTo (cx + s * 0.2f, cy - s * 0.08f);
        g.strokePath (a, juce::PathStrokeType (s * 0.08f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path tray;
        tray.startNewSubPath (cx - s * 0.4f, cy + s * 0.08f);
        tray.lineTo (cx - s * 0.4f, cy + s * 0.36f);
        tray.lineTo (cx + s * 0.4f, cy + s * 0.36f);
        tray.lineTo (cx + s * 0.4f, cy + s * 0.08f);
        g.strokePath (tray, juce::PathStrokeType (s * 0.08f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (name == "check")
    {
        g.drawEllipse (cx - s * 0.42f, cy - s * 0.42f, s * 0.84f, s * 0.84f, s * 0.07f);
        juce::Path p;
        p.startNewSubPath (cx - s * 0.2f, cy);
        p.lineTo (cx - s * 0.05f, cy + s * 0.15f);
        p.lineTo (cx + s * 0.22f, cy - s * 0.14f);
        g.strokePath (p, juce::PathStrokeType (s * 0.08f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (name == "chevronLeft" || name == "chevronRight")
    {
        const float d = name == "chevronLeft" ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath (cx - d * s * 0.12f, cy - s * 0.24f);
        p.lineTo (cx + d * s * 0.12f, cy);
        p.lineTo (cx - d * s * 0.12f, cy + s * 0.24f);
        g.strokePath (p, juce::PathStrokeType (s * 0.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (name == "lock" || name == "lockOpen")
    {
        const auto body = juce::Rectangle<float> (s * 0.62f, s * 0.46f).withCentre ({ cx, cy + s * 0.18f });
        juce::Path arch;
        const float w = s * 0.19f, top = cy - s * 0.18f, lift = name == "lockOpen" ? s * 0.08f : 0.0f;
        arch.startNewSubPath (cx - w, body.getY());
        arch.lineTo (cx - w, top - lift);
        arch.addCentredArc (cx, top - lift, w, w, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi);
        if (name == "lock") arch.lineTo (cx + w, body.getY());
        g.strokePath (arch, juce::PathStrokeType (s * 0.09f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (name == "lock") g.fillRoundedRectangle (body, s * 0.10f);
        else g.drawRoundedRectangle (body.reduced (s * 0.045f), s * 0.08f, s * 0.09f);
    }
    else if (name == "shuffle" || name == "back")
    {
        juce::Path p;
        const auto arrow = [&p, s] (float x, float y, float way) { p.startNewSubPath (x - way * s * 0.15f, y - s * 0.15f); p.lineTo (x, y); p.lineTo (x - way * s * 0.15f, y + s * 0.15f); };
        if (name == "back")
        {
            p.startNewSubPath (cx - s * 0.36f, cy - s * 0.14f);
            p.lineTo (cx + s * 0.12f, cy - s * 0.14f);
            p.addCentredArc (cx + s * 0.12f, cy + s * 0.09f, s * 0.23f, s * 0.23f, 0.0f, 0.0f, juce::MathConstants<float>::pi);
            p.lineTo (cx - s * 0.16f, cy + s * 0.32f);
            arrow (cx - s * 0.38f, cy - s * 0.14f, -1.0f);
        }
        else
            for (float d : { -1.0f, 1.0f })
            {
                p.startNewSubPath (cx - s * 0.42f, cy + d * s * 0.22f);
                p.lineTo (cx - s * 0.22f, cy + d * s * 0.22f);
                p.lineTo (cx + s * 0.12f, cy - d * s * 0.22f);
                p.lineTo (cx + s * 0.40f, cy - d * s * 0.22f);
                arrow (cx + s * 0.42f, cy - d * s * 0.22f, 1.0f);
            }
        g.strokePath (p, juce::PathStrokeType (s * 0.09f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
void VoxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float tickR = size * 0.5f - 1.0f;
    const float R = size * 0.5f - juce::jmax (6.0f, size * 0.11f);
    const bool dark = slider.getProperties().getWithDefault ("dark", false);
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float alpha = slider.isEnabled() ? 1.0f : 0.45f;

    // tick marks
    const int ticks = 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (ticks - 1);
        const auto p1 = c.getPointOnCircumference (tickR, a);
        const auto p2 = c.getPointOnCircumference (tickR - size * 0.05f, a);
        g.setColour (theme.inkSoft.withAlpha (0.45f * alpha));
        g.drawLine ({ p1, p2 }, 1.0f);
    }

    // soft shadow
    juce::Path body;
    body.addEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (dark ? 0.35f : 0.22f), (int) (R * 0.35f), { 0, (int) (R * 0.18f) }).drawForPath (g, body);

    // body
    if (dark)
    {
        juce::ColourGradient grad (juce::Colour (0xff3a3a38), c.x, c.y - R, juce::Colour (0xff121211), c.x, c.y + R, false);
        g.setGradientFill (grad);
    }
    else
    {
        juce::ColourGradient grad (juce::Colour (0xffffffff), c.x - R * 0.3f, c.y - R, juce::Colour (0xffdadddc), c.x + R * 0.3f, c.y + R, false);
        g.setGradientFill (grad);
    }
    g.fillPath (body);
    g.setColour ((dark ? juce::Colours::black : theme.line).withAlpha (0.9f * alpha));
    g.strokePath (body, juce::PathStrokeType (1.0f));

    // pointer
    const auto p1 = c.getPointOnCircumference (R * 0.25f, angle);
    const auto p2 = c.getPointOnCircumference (R * 0.9f, angle);
    g.setColour ((dark ? juce::Colour (0xfff5f1eb) : theme.ink).withAlpha (alpha));
    g.drawLine ({ p1, p2 }, juce::jmax (2.0f, size * 0.035f));
}

//==============================================================================
void VoxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                           bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto& props = b.getProperties();
    const bool primary = props.getWithDefault ("primary", false);
    const bool link = props.getWithDefault ("link", false);
    const bool tab = props.getWithDefault ("tab", false);
    const bool recording = props.getWithDefault ("recording", false);
    const float corner = props.getWithDefault ("corner", 6.0f);
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;

    if (link)
    {
        if (highlighted)
        {
            g.setColour (theme.ink.withAlpha (0.06f));
            g.fillRoundedRectangle (r, corner);
        }
        return;
    }

    if (tab)
    {
        if (b.getToggleState())
        {
            g.setColour (theme.ink.withAlpha (alpha));
            g.fillRoundedRectangle (r, corner);
        }
        else if (highlighted)
        {
            g.setColour (theme.ink.withAlpha (0.07f));
            g.fillRoundedRectangle (r, corner);
        }
        return;
    }

    if (primary || b.getToggleState())
    {
        auto col = recording ? juce::Colour (0xffb3261e) : theme.ink;
        if (highlighted) col = col.brighter (0.25f);
        if (down) col = col.brighter (0.4f);
        g.setColour (col.withAlpha (alpha));
        g.fillRoundedRectangle (r, corner);
        return;
    }

    g.setColour ((down ? theme.band : (highlighted ? theme.panel.brighter (0.3f) : theme.panel)).withAlpha (alpha));
    g.fillRoundedRectangle (r, corner);
    g.setColour ((highlighted ? theme.ink.withAlpha (0.6f) : theme.line).withAlpha (alpha));
    g.drawRoundedRectangle (r, corner, 1.0f);
}

juce::Font VoxLookAndFeel::getTextButtonFont (juce::TextButton& b, int h)
{
    const float size = b.getProperties().getWithDefault ("fontSize", juce::jmin (14.0f, h * 0.38f));
    const bool plain = b.getProperties().getWithDefault ("plain", false);
    return font (size, ! plain, plain ? 0.0f : 0.1f);
}

void VoxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool highlighted, bool)
{
    const auto& props = b.getProperties();
    const bool filled = (bool) props.getWithDefault ("primary", false)
                        || (b.getToggleState() && ! (bool) props.getWithDefault ("link", false));
    auto col = filled ? theme.panel : theme.ink;
    if ((bool) props.getWithDefault ("link", false) && ! highlighted)
        col = theme.ink.withAlpha (0.9f);
    if ((bool) props.getWithDefault ("off", false)) col = col.withAlpha (0.3f);
    if (! b.isEnabled()) col = col.withAlpha (0.4f);

    auto r = b.getLocalBounds().reduced (10, 2);
    const juce::String icon = props.getWithDefault ("icon", juce::String());
    const bool left = props.getWithDefault ("align", juce::String()) == "left";
    const auto text = b.getButtonText();
    g.setFont (getTextButtonFont (b, b.getHeight()));

    if (icon.isNotEmpty())
    {
        const float is = props.getWithDefault ("iconSize", juce::jmin (18.0f, b.getHeight() * 0.42f));
        if (text.isEmpty())
        {
            drawIcon (g, icon, b.getLocalBounds().toFloat().withSizeKeepingCentre (is, is), col);
            return;
        }
        const int tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text);
        const int total = (int) is + 10 + tw;
        int x0 = left ? r.getX() + 4 : r.getCentreX() - total / 2;
        drawIcon (g, icon, juce::Rectangle<float> ((float) x0, r.getCentreY() - is * 0.5f, is, is), col);
        g.setColour (col);
        g.drawText (text, x0 + (int) is + (left ? 16 : 10), r.getY(), tw + 4, r.getHeight(), juce::Justification::centredLeft);
        return;
    }

    g.setColour (col);
    g.drawFittedText (text, r, left ? juce::Justification::centredLeft : juce::Justification::centred, 1);
}

//==============================================================================
void VoxLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const float h = juce::jmin (r.getHeight(), 22.0f);
    const float w = h * 1.9f;
    auto pill = juce::Rectangle<float> (w, h).withCentre (r.getCentre());
    const bool on = b.getToggleState();

    g.setColour (on ? theme.ink : juce::Colour (0xffc6cac8));
    g.fillRoundedRectangle (pill, h * 0.5f);
    if (highlighted && ! on)
    {
        g.setColour (theme.ink.withAlpha (0.25f));
        g.drawRoundedRectangle (pill, h * 0.5f, 1.0f);
    }
    const float d = h - 6.0f;
    const float tx = on ? pill.getRight() - d - 3.0f : pill.getX() + 3.0f;
    g.setColour (juce::Colours::white);
    g.fillEllipse (tx, pill.getY() + 3.0f, d, d);
}

//==============================================================================
void VoxLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (theme.panel.brighter (0.4f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.isMouseOver (true) ? theme.ink.withAlpha (0.6f) : theme.line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 18.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 5.0f, ay - 2.5f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 5.0f, ay - 2.5f);
    g.setColour (theme.ink);
    g.strokePath (arrow, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font VoxLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return font (juce::jmin (15.0f, box.getHeight() * 0.48f), true);
}

void VoxLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font VoxLookAndFeel::getPopupMenuFont() { return font (15.0f); }

void VoxLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (theme.panel);
    g.setColour (theme.line);
    g.drawRect (0, 0, w, h, 1);
}

void VoxLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (te.findColour (juce::TextEditor::backgroundColourId).isTransparent()) return;      // the owner draws the box
    g.setColour (theme.panel.brighter (0.4f));
    g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, 8.0f);
}

void VoxLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (te.findColour (juce::TextEditor::backgroundColourId).isTransparent()) return;
    g.setColour (te.hasKeyboardFocus (true) ? theme.ink.withAlpha (0.7f) : theme.line);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, 8.0f, 1.0f);
}

void VoxLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                    int thumbStart, int thumbSize, bool over, bool)
{
    auto thumb = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize) : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
    g.setColour (theme.inkSoft.withAlpha (over ? 0.5f : 0.25f));
    g.fillRoundedRectangle (thumb.toFloat().reduced (2.0f), 3.0f);
}
