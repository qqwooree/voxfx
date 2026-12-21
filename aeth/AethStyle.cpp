#include "AethStyle.h"
#include "VoxLookAndFeel.h"
#include "BinaryData.h"

using namespace AethColours;

//==============================================================================
static juce::Typeface::Ptr loadTypeface (const char* originalName)
{
    static std::map<juce::String, juce::Typeface::Ptr> cache;
    if (auto it = cache.find (originalName); it != cache.end())
        return it->second;

    juce::Typeface::Ptr tf;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (juce::String (BinaryData::originalFilenames[i]) == originalName)
        {
            int size = 0;
            if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                tf = juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            break;
        }
    cache[originalName] = tf;
    return tf;
}

static juce::Font makeFont (const char* file, float height, float tracking)
{
    if (auto tf = loadTypeface (file))
        return juce::Font (juce::FontOptions (tf).withHeight (height).withKerningFactor (tracking));
    return juce::Font (juce::FontOptions (height)).withExtraKerningFactor (tracking);
}

juce::Font AethFonts::display (float height, float tracking, int weight)
{
    return makeFont (weight >= 600 ? "Unbounded-700.ttf" : "Unbounded-500.ttf", height, tracking);
}

juce::Font AethFonts::body (float height, int weight, float tracking)
{
    const char* file = weight >= 800 ? "Manrope-800.ttf"
                     : weight >= 700 ? "Manrope-700.ttf"
                     : weight >= 600 ? "Manrope-600.ttf"
                     : weight >= 500 ? "Manrope-500.ttf" : "Manrope-400.ttf";
    return makeFont (file, height, tracking);
}

//==============================================================================
juce::Path aethStarPath (juce::Point<float> c, float rx, float ry)
{
    const juce::Point<float> tips[] = { { c.x, c.y - ry }, { c.x + rx, c.y }, { c.x, c.y + ry }, { c.x - rx, c.y } };
    const float inner = 0.16f;
    juce::Path p;
    p.startNewSubPath (tips[0]);
    for (int i = 0; i < 4; ++i)
    {
        const auto a = tips[i], b = tips[(i + 1) % 4];
        const juce::Point<float> ctrl (c.x + (a.x + b.x - 2.0f * c.x) * inner, c.y + (a.y + b.y - 2.0f * c.y) * inner);
        p.quadraticTo (ctrl, b);
    }
    p.closeSubPath();
    return p;
}

void drawAethMark (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float ring, float star, float bar)
{
    const float w = juce::jmax (1.2f, r * 0.085f);

    if (ring > 0.0f)
    {
        g.setColour (colour);
        if (ring >= 0.999f)
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, w);
        else
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.0f, ring * juce::MathConstants<float>::twoPi, true);
            g.strokePath (arc, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    if (star > 0.0f)
    {
        const float s = 0.55f + 0.45f * star;
        g.setColour (colour.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, star * 1.4f)));
        g.fillPath (aethStarPath ({ c.x, c.y - r * 0.10f }, r * 0.25f * s, r * 0.40f * s));
    }

    if (bar > 0.0f)
    {
        const float half = r * 0.70f * bar, y = c.y + r * 0.36f, th = juce::jmax (1.0f, r * 0.06f);
        juce::ColourGradient grad (colour.withAlpha (0.0f), c.x - half, y, colour.withAlpha (0.0f), c.x + half, y, false);
        grad.addColour (0.5, colour);
        grad.addColour (0.2, colour.withMultipliedAlpha (0.6f));
        grad.addColour (0.8, colour.withMultipliedAlpha (0.6f));
        g.setGradientFill (grad);
        g.fillRoundedRectangle (c.x - half, y - th * 0.5f, half * 2.0f, th, th * 0.5f);
    }
}

void drawAethIcon (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour c)
{
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    const auto cx = r.getCentreX(), cy = r.getCentreY();
    const juce::PathStrokeType stroke (s * 0.085f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (c);

    if (name == "folder")
    {
        juce::Path p;
        p.startNewSubPath (cx - s * 0.42f, cy - s * 0.26f);
        p.lineTo (cx - s * 0.12f, cy - s * 0.26f);
        p.lineTo (cx - s * 0.02f, cy - s * 0.14f);
        p.lineTo (cx + s * 0.42f, cy - s * 0.14f);
        p.lineTo (cx + s * 0.42f, cy + s * 0.32f);
        p.lineTo (cx - s * 0.42f, cy + s * 0.32f);
        p.closeSubPath();
        g.strokePath (p, stroke);
    }
    else if (name == "plus" || name == "close")
    {
        juce::Path p;
        p.startNewSubPath (cx - s * 0.3f, cy); p.lineTo (cx + s * 0.3f, cy);
        p.startNewSubPath (cx, cy - s * 0.3f); p.lineTo (cx, cy + s * 0.3f);
        if (name == "close")
            p.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi / 4.0f, cx, cy));
        g.strokePath (p, stroke);
    }
    else if (name == "refresh")
    {
        juce::Path p;
        p.addCentredArc (cx, cy, s * 0.32f, s * 0.32f, 0.0f, 0.5f, 5.4f, true);
        g.strokePath (p, stroke);
        const auto tip = juce::Point<float> (cx, cy).getPointOnCircumference (s * 0.32f, 0.5f);
        juce::Path head;
        head.addTriangle (tip.x - s * 0.02f, tip.y - s * 0.16f, tip.x + s * 0.16f, tip.y + s * 0.02f, tip.x - s * 0.1f, tip.y + s * 0.1f);
        g.fillPath (head);
    }
    else if (name == "shield")
    {
        juce::Path p;
        p.startNewSubPath (cx, cy - s * 0.42f);
        p.lineTo (cx + s * 0.34f, cy - s * 0.28f);
        p.quadraticTo (cx + s * 0.34f, cy + s * 0.22f, cx, cy + s * 0.42f);
        p.quadraticTo (cx - s * 0.34f, cy + s * 0.22f, cx - s * 0.34f, cy - s * 0.28f);
        p.closeSubPath();
        g.strokePath (p, stroke);
        juce::Path tick;
        tick.startNewSubPath (cx - s * 0.13f, cy);
        tick.lineTo (cx - s * 0.02f, cy + s * 0.11f);
        tick.lineTo (cx + s * 0.15f, cy - s * 0.1f);
        g.strokePath (tick, stroke);
    }
    else if (name == "spark")
        g.fillPath (aethStarPath ({ cx, cy }, s * 0.3f, s * 0.46f));
    else if (name == "plugins")
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = cx + (i % 2 == 0 ? -1.0f : 1.0f) * s * 0.2f, y = cy + (i < 2 ? -1.0f : 1.0f) * s * 0.2f;
            g.drawRoundedRectangle (x - s * 0.15f, y - s * 0.15f, s * 0.3f, s * 0.3f, s * 0.07f, s * 0.08f);
        }
    }
    else
        VoxLookAndFeel::drawIcon (g, name, r, c);
}

//==============================================================================
bool Animated::instantMode = false;

void Animated::kick()
{
    if (instantMode)
    {
        for (int i = 0; i < 200 && animate (1.0); ++i) {}
        comp.repaint();
        return;
    }
    if (vblank == nullptr)
        vblank = std::make_unique<juce::VBlankAttachment> (&comp, [this]
        {
            const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            const double dt = last > 0.0 ? juce::jlimit (0.001, 0.05, now - last) : 1.0 / 60.0;
            last = now;
            if (running && ! animate (dt))
                running = false;
            if (! running)
                last = 0.0;
        });
    running = true;
}

//==============================================================================
AethButton::AethButton (const juce::String& label, Style s, const juce::String& icon)
    : juce::Button (label), Animated (static_cast<juce::Component&> (*this)), style (s), iconName (icon)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int AethButton::idealWidth() const
{
    const auto f = AethFonts::body (fontSize, 600);
    int w = juce::GlyphArrangement::getStringWidthInt (f, getButtonText());
    if (iconName.isNotEmpty()) w += (int) (fontSize * 1.2f) + (getButtonText().isNotEmpty() ? 8 : 0);
    if (badge > 0) w += 28;
    return w + (style == Style::chip ? 32 : 40);
}

void AethButton::buttonStateChanged()
{
    hover.target = isEnabled() && isOver() ? 1.0f : 0.0f;
    press.target = isEnabled() && isDown() ? 1.0f : 0.0f;
    on.target = getToggleState() ? 1.0f : 0.0f;
    kick();
}

bool AethButton::animate (double dt)
{
    on.target = getToggleState() ? 1.0f : 0.0f;
    const bool a = hover.tick (dt, 16.0f), b = press.tick (dt, 26.0f), c = on.tick (dt, 14.0f);
    repaint();
    return a || b || c;
}

void AethButton::paintButton (juce::Graphics& g, bool, bool)
{
    if (std::abs (on.target - (getToggleState() ? 1.0f : 0.0f)) > 0.0f)
    {
        on.target = getToggleState() ? 1.0f : 0.0f;
        kick();
    }
    if (Animated::instantMode) { on.snap (on.target); hover.snap (hover.target); press.snap (press.target); }

    auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float h = hover.value, p = press.value, t = on.value;
    const float alpha = isEnabled() ? 1.0f : 0.38f;

    // press: shrink a little around the centre
    const float scale = 1.0f - 0.03f * p;
    g.addTransform (juce::AffineTransform::scale (scale, scale, b.getCentreX(), b.getCentreY()));

    juce::Colour fg = AethColours::text;
    const float radius = style == Style::chip ? b.getHeight() * 0.5f : 10.0f;

    switch (style)
    {
        case Style::primary:
        {
            auto fill = juce::Colour (0xffe9e9e6).interpolatedWith (juce::Colours::white, h);
            if (h > 0.01f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.12f * h * alpha));
                g.fillRoundedRectangle (b.expanded (3.0f * h), radius + 3.0f * h);
            }
            g.setColour (fill.withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (b, radius);
            fg = juce::Colour (0xff0b0b0d);
            break;
        }
        case Style::secondary:
            g.setColour (juce::Colours::white.withAlpha ((0.025f + 0.05f * h) * alpha));
            g.fillRoundedRectangle (b, radius);
            g.setColour (line.interpolatedWith (lineHi, 0.4f + 0.6f * h).withMultipliedAlpha (alpha));
            g.drawRoundedRectangle (b, radius, 1.0f);
            break;
        case Style::ghost:
        case Style::icon:
            g.setColour (juce::Colours::white.withAlpha (0.06f * h * alpha));
            g.fillRoundedRectangle (b, style == Style::icon ? b.getHeight() * 0.5f : radius);
            fg = text2.interpolatedWith (AethColours::text, h);
            break;
        case Style::nav:
            g.setColour (juce::Colours::white.withAlpha ((0.035f * h + 0.07f * t) * alpha));
            g.fillRoundedRectangle (b, radius);
            if (t > 0.01f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.06f * t));
                g.drawRoundedRectangle (b, radius, 1.0f);
            }
            fg = text2.interpolatedWith (AethColours::text, juce::jmax (h * 0.7f, t));
            break;
        case Style::chip:
            g.setColour (juce::Colour (0xffe9e9e6).withAlpha (t * alpha));
            g.fillRoundedRectangle (b, radius);
            g.setColour (line.interpolatedWith (lineHi, h).withAlpha ((1.0f - t) * 0.9f * alpha));
            g.drawRoundedRectangle (b, radius, 1.0f);
            fg = text2.interpolatedWith (AethColours::text, h).interpolatedWith (juce::Colour (0xff0b0b0d), t);
            break;
    }
    fg = fg.withMultipliedAlpha (alpha);

    // content: [icon] text [badge]
    const auto font = AethFonts::body (fontSize, style == Style::primary ? 700 : 600);
    const auto label = getButtonText();
    const float iconSize = style == Style::icon ? juce::jmin (b.getWidth(), b.getHeight()) * 0.42f : fontSize * 1.15f;
    const float textW = (float) juce::GlyphArrangement::getStringWidthInt (font, label);
    const float gapW = iconName.isNotEmpty() && label.isNotEmpty() ? 10.0f : 0.0f;
    float contentW = (iconName.isNotEmpty() ? iconSize : 0.0f) + gapW + textW;

    float x = style == Style::nav ? b.getX() + 14.0f : b.getCentreX() - contentW * 0.5f;
    if (iconName.isNotEmpty())
    {
        drawAethIcon (g, iconName, { x, b.getCentreY() - iconSize * 0.5f, iconSize, iconSize }, fg);
        x += iconSize + gapW;
    }
    if (label.isNotEmpty())
    {
        g.setColour (fg);
        g.setFont (font);
        g.drawText (label, juce::Rectangle<float> (x, b.getY(), textW + 4.0f, b.getHeight()), juce::Justification::centredLeft, false);
    }
    if (badge > 0)
    {
        const auto bf = AethFonts::body (11.5f, 700);
        const juce::String n (badge);
        const float bw = juce::jmax (20.0f, (float) juce::GlyphArrangement::getStringWidthInt (bf, n) + 12.0f);
        auto pill = juce::Rectangle<float> (style == Style::nav ? b.getRight() - bw - 10.0f : x + textW + 8.0f,
                                            b.getCentreY() - 10.0f, bw, 20.0f);
        g.setColour (style == Style::chip && t > 0.5f ? juce::Colour (0xff0b0b0d) : AethColours::text);
        g.fillRoundedRectangle (pill, 10.0f);
        g.setColour (style == Style::chip && t > 0.5f ? AethColours::text : juce::Colour (0xff0b0b0d));
        g.setFont (bf);
        g.drawText (n, pill, juce::Justification::centred);
    }
}

//==============================================================================
AethSwitch::AethSwitch() : juce::Button ({}), Animated (static_cast<juce::Component&> (*this))
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    pos.snap (0.0f);
}

void AethSwitch::buttonStateChanged()
{
    pos.target = getToggleState() ? 1.0f : 0.0f;
    hover.target = isOver() ? 1.0f : 0.0f;
    kick();
}

bool AethSwitch::animate (double dt)
{
    pos.target = getToggleState() ? 1.0f : 0.0f;
    const bool a = pos.tick (dt, 18.0f), b = hover.tick (dt, 16.0f);
    repaint();
    return a || b;
}

void AethSwitch::paintButton (juce::Graphics& g, bool, bool)
{
    if (pos.target != (getToggleState() ? 1.0f : 0.0f)) buttonStateChanged();
    if (Animated::instantMode) { pos.snap (pos.target); hover.snap (hover.target); }
    auto track = getLocalBounds().toFloat().withSizeKeepingCentre (42.0f, 24.0f);
    const float p = pos.value;
    g.setColour (juce::Colours::white.withAlpha (0.10f + 0.05f * hover.value).interpolatedWith (juce::Colour (0xffe9e9e6), p));
    g.fillRoundedRectangle (track, 12.0f);
    const float kx = track.getX() + 3.0f + p * (track.getWidth() - 24.0f);
    g.setColour (text2.interpolatedWith (juce::Colour (0xff0b0b0d), p));
    g.fillEllipse (kx, track.getY() + 3.0f, 18.0f, 18.0f);
}

//==============================================================================
AethLookAndFeel::AethLookAndFeel()
{
    auto scheme = getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, card);
    scheme.setUIColour (ColourScheme::widgetBackground, field);
    scheme.setUIColour (ColourScheme::menuBackground, cardHi);
    scheme.setUIColour (ColourScheme::outline, lineHi);
    scheme.setUIColour (ColourScheme::defaultText, AethColours::text);
    scheme.setUIColour (ColourScheme::defaultFill, juce::Colour (0xffe9e9e6));
    scheme.setUIColour (ColourScheme::highlightedText, AethColours::text);
    scheme.setUIColour (ColourScheme::highlightedFill, juce::Colour (0x22ffffff));
    scheme.setUIColour (ColourScheme::menuText, AethColours::text);
    setColourScheme (scheme);

    setColour (juce::TextEditor::textColourId, AethColours::text);
    setColour (juce::TextEditor::highlightColourId, juce::Colour (0x44ffffff));
    setColour (juce::TextEditor::highlightedTextColourId, AethColours::text);
    setColour (juce::CaretComponent::caretColourId, AethColours::text);
    setColour (juce::AlertWindow::backgroundColourId, cardHi);
    setColour (juce::AlertWindow::textColourId, AethColours::text);
    setColour (juce::AlertWindow::outlineColourId, lineHi);
    setColour (juce::PopupMenu::backgroundColourId, cardHi);
    setColour (juce::PopupMenu::textColourId, AethColours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0x14ffffff));
    setColour (juce::PopupMenu::highlightedTextColourId, AethColours::text);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0x0affffff));
    setColour (juce::TextButton::textColourOffId, AethColours::text);
    setColour (juce::TextButton::textColourOnId, AethColours::text);
    setColour (juce::ScrollBar::thumbColourId, juce::Colour (0x33ffffff));
    setColour (juce::TooltipWindow::backgroundColourId, cardHi);
    setColour (juce::TooltipWindow::textColourId, AethColours::text);
}

juce::Typeface::Ptr AethLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        if (auto tf = AethFonts::body (14.0f, f.isBold() ? 700 : 500).getTypefacePtr())
            return tf;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void AethLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.12f : over ? 0.08f : 0.04f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (over ? lineHi : line.withAlpha (0.2f));
    g.drawRoundedRectangle (r, 9.0f, 1.0f);
}

void AethLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (AethColours::text.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (AethFonts::body (14.0f, 600));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void AethLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? cardHi : field);
    g.fillRoundedRectangle (juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f), 11.0f);
}

void AethLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? juce::Colour (0x44ffffff) : line.withAlpha (0.12f));
    g.drawRoundedRectangle (juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f), 11.0f, 1.0f);
}

void AethLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (cardHi);
    g.setColour (lineHi);
    g.drawRect (0, 0, w, h);
}

void AethLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool, bool, const juce::String& txt, const juce::String&,
                                         const juce::Drawable*, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (line.withAlpha (0.12f));
        g.fillRect (area.reduced (10, 0).withSizeKeepingCentre (area.getWidth() - 20, 1));
        return;
    }
    auto r = area.reduced (4, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (r.toFloat(), 7.0f);
    }
    g.setColour (textColour != nullptr ? *textColour : (isActive ? AethColours::text : text3));
    g.setFont (getPopupMenuFont());
    g.drawText (txt, r.reduced (12, 0), juce::Justification::centredLeft);
}

void AethLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                     int thumbStart, int thumbSize, bool over, bool down)
{
    juce::Rectangle<float> thumb = vertical ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - 2.0f, (float) thumbStart, 4.0f, (float) thumbSize)
                                            : juce::Rectangle<float> ((float) thumbStart, (float) y + (float) h * 0.5f - 2.0f, (float) thumbSize, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.35f : over ? 0.25f : 0.12f));
    g.fillRoundedRectangle (thumb, 2.0f);
}

void AethLookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& w, const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    g.fillAll (cardHi);
    g.setColour (lineHi);
    g.drawRect (w.getLocalBounds());
    layout.draw (g, textArea.toFloat());
}

void AethLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& txt, int w, int h)
{
    g.fillAll (cardHi);
    g.setColour (lineHi);
    g.drawRect (0, 0, w, h);
    g.setColour (AethColours::text);
    g.setFont (AethFonts::body (13.0f, 500));
    g.drawFittedText (txt, juce::Rectangle<int> (w, h).reduced (10, 4), juce::Justification::centredLeft, 3);
}

juce::Rectangle<int> AethLookAndFeel::getTooltipBounds (const juce::String& txt, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    const int w = juce::jmin (320, juce::GlyphArrangement::getStringWidthInt (AethFonts::body (13.0f, 500), txt) + 24);
    const int h = w >= 320 ? 46 : 30;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 18, w, h).constrainedWithin (parent);
}
