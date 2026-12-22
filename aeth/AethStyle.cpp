#include "AethStyle.h"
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

juce::Font AethFonts::display (float height, float tracking) { return makeFont ("InterTight-800.ttf", height, tracking); }

juce::Font AethFonts::body (float height, int weight, float tracking)
{
    const char* file = weight >= 700 ? "Inter-700.ttf" : weight >= 600 ? "Inter-600.ttf"
                     : weight >= 500 ? "Inter-500.ttf" : "Inter-400.ttf";
    return makeFont (file, height, tracking);
}

//==============================================================================
bool Animated::instantMode = false;
#if AETH_DEV
double Animated::timeScale = 1.0 / juce::jmax (1.0, juce::SystemStats::getEnvironmentVariable ("AETH_SLOWMO", "1").getDoubleValue());
#else
double Animated::timeScale = 1.0;
#endif

void Animated::kick()
{
    if (instantMode)
    {
        for (int i = 0; i < 100 && animate (0.5); ++i) {}
        comp.repaint();
        return;
    }
    if (vblank == nullptr)
        vblank = std::make_unique<juce::VBlankAttachment> (&comp, [this]
        {
            if (! running) return;
            const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            const double dt = last > 0.0 ? juce::jlimit (0.001, 0.04, (now - last) * timeScale) : timeScale / 60.0;
            last = now;
            if (! animate (dt))
            {
                running = false;
                last = 0.0;
            }
        });
    running = true;
}

//==============================================================================
juce::Component* Layer::moving = nullptr;

void Layer::move (juce::Component& c, float dx, float dy, float alpha)
{
    const bool still = std::abs (dx) < 0.02f && std::abs (dy) < 0.02f;
    if (still && alpha >= 0.999f)
    {
        c.setTransform ({});
        c.setAlpha (1.0f);
        c.setCachedComponentImage (nullptr);
        return;
    }
    if (c.getCachedComponentImage() == nullptr)
        c.setCachedComponentImage (new Layer (c));
    const juce::ScopedValueSetter<juce::Component*> svs (moving, &c);
    c.setAlpha (juce::jlimit (0.0f, 1.0f, alpha));
    c.setTransform (still ? juce::AffineTransform() : juce::AffineTransform::translation (dx, dy));
}

void Layer::paint (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto bounds = owner.getLocalBounds();
    const auto px = bounds * scale;
    if (px.isEmpty()) return;

    if (image.isNull() || image.getBounds() != px)
    {
        image = juce::Image (juce::Image::ARGB, px.getWidth(), px.getHeight(), true);
        valid.clear();
    }
    if (! valid.containsRectangle (bounds))
    {
        juce::Graphics ig (image);
        auto& lg = ig.getInternalContext();
        lg.addTransform (juce::AffineTransform::scale (scale));
        for (auto& r : valid)
            lg.excludeClipRectangle (r);
        lg.setFill (juce::Colours::transparentBlack);
        lg.fillRect (bounds, true);
        lg.setFill (juce::Colours::black);
        owner.paintEntireComponent (ig, true);
        valid = bounds;
    }
    g.setColour (juce::Colours::black.withAlpha (owner.getAlpha()));
    g.drawImageTransformed (image, juce::AffineTransform::scale ((float) bounds.getWidth() / (float) px.getWidth(),
                                                                 (float) bounds.getHeight() / (float) px.getHeight()));
}

//==============================================================================
Mover::Mover (juce::Component& c, float s) : Animated (c), target (c), speed (s)
{
    a.snap (1.0f);
    x.omega = y.omega = a.omega = s;
}

void Mover::enter (juce::Point<float> from, double delay, bool fade)
{
    const bool fresh = ! target.isVisible() || a.value < 0.01f;
    if (fresh)
    {
        x.snap (from.x);
        y.snap (from.y);
        a.snap (fade ? 0.0f : 1.0f);
        wait = delay;
        Layer::move (target, x.value, y.value, a.value);
    }
    leaving = false;
    x.omega = y.omega = a.omega = speed;
    x.target = y.target = 0.0f;
    a.target = 1.0f;
    target.setVisible (true);
    active = true;
    kick();
}

void Mover::leave (juce::Point<float> to)
{
    if (! target.isVisible()) return;
    leaving = active = true;
    wait = 0.0;
    x.omega = y.omega = a.omega = speed * 1.7f;
    x.target = to.x;
    y.target = to.y;
    a.target = 0.0f;
    kick();
}

void Mover::place (juce::Rectangle<int> r, bool glide)
{
    const auto old = target.getPosition();
    if (target.getBounds() == r) return;
    target.setBounds (r);
    if (glide && target.isVisible() && ! leaving && ! instantMode)
    {
        x.value += (float) (old.x - r.getX());
        y.value += (float) (old.y - r.getY());
        active = true;
        Layer::move (target, x.value, y.value, a.value);
        kick();
    }
}

void Mover::settle()
{
    wait = 0.0;
    for (auto* s : { &x, &y, &a }) s->snap (s->target);
    kick();
}

bool Mover::animate (double dt)
{
    if (! active) return false;
    if (wait > 0.0) { wait -= dt; return true; }
    bool busy = x.tick (dt);
    busy = y.tick (dt) || busy;
    busy = a.tick (dt) || busy;
    if (leaving && a.value < 0.004f) busy = false;
    if (! busy)
    {
        active = false;
        if (leaving)
        {
            leaving = false;
            target.setVisible (false);
            x.snap (0.0f); y.snap (0.0f); a.snap (1.0f);
        }
    }
    Layer::move (target, x.value, y.value, a.value);
    return busy;
}

//==============================================================================
// The word as outlines for a mark of radius 1, so it scales without a wobble.
static const std::array<juce::Path, 4>& wordPaths()
{
    static const auto paths = []
    {
        std::array<juce::Path, 4> out;
        const auto f = AethFonts::display (100.0f, -0.005f);
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, "AETH", 0.0f, 0.0f);
        juce::Path cap;
        ga.createPath (cap);
        const auto b = cap.getBounds();
        const float k = 1.94f / b.getHeight();                 // cap height against the radius
        for (int i = 0; i < juce::jmin (4, ga.getNumGlyphs()); ++i)
        {
            ga.getGlyph (i).createPath (out[(size_t) i]);
            out[(size_t) i].applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getCentreY()).scaled (k));
        }
        return out;
    }();
    return paths;
}

float AethLockup::width (float r) { return r * (1.0f + 1.92f + wordPaths()[3].getBounds().getRight()); }

void AethLockup::draw (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour) const
{
    g.setColour (colour);
    const float w = r * 0.13f, mid = r - w * 0.5f;
    if (ring > 0.0f)
    {
        juce::Path p;
        if (ring >= 0.9995f) p.addEllipse (c.x - mid, c.y - mid, mid * 2.0f, mid * 2.0f);
        else                 p.addCentredArc (c.x, c.y, mid, mid, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * ring, true);
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (fill > 0.0f)
    {
        // the left half fills from the bottom up
        const float in = r - w * 0.4f, top = c.y + in - 2.0f * in * fill;
        juce::Path half;
        const float a0 = std::acos (juce::jlimit (-1.0f, 1.0f, (c.y - top) / in));   // angle from 12 o'clock
        half.addCentredArc (c.x, c.y, in, in, 0.0f, juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi - a0, true);
        half.lineTo (c.x, top);
        half.closeSubPath();
        g.fillPath (half);
    }
    for (int i = 0; i < 4; ++i)
    {
        const float v = letters[i];
        if (v <= 0.001f) continue;
        const auto t = juce::AffineTransform::scale (r).translated (c.x + wordStart (r), c.y + (1.0f - v) * r * 2.2f);
        if (v < 0.999f)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (juce::Rectangle<float> (c.x + r, c.y - r * 1.3f, r * 12.0f, r * 2.35f).getSmallestIntegerContainer());
            g.fillPath (wordPaths()[(size_t) i], t);
        }
        else
            g.fillPath (wordPaths()[(size_t) i], t);
    }
}

//==============================================================================
static juce::Path svg (const char* d) { return juce::Drawable::parseSVGPath (d); }

void drawAethIcon (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour colour, float m, float stroke)
{
    const float s = juce::jmin (r.getWidth(), r.getHeight()) / 24.0f;
    const auto place = juce::AffineTransform::translation (-12.0f, -12.0f).scaled (s).translated (r.getCentre());
    const juce::PathStrokeType pen (stroke * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (colour);
    auto line = [&] (const juce::Path& p, juce::AffineTransform t = {}) { g.strokePath (p, pen, t.followedBy (place)); };
    auto solid = [&] (const juce::Path& p, juce::AffineTransform t = {}) { g.fillPath (p, t.followedBy (place)); };
    const float bump = std::sin (Ease::clamp01 (m) * juce::MathConstants<float>::pi);   // there and back

    if (name == "library")
    {
        static const auto top = svg ("M12 3L21 7.6L12 12.2L3 7.6Z"), low = svg ("M3 12L12 16.6L21 12");
        line (top, juce::AffineTransform::translation (0.0f, -1.6f * m));
        line (low);
        line (low, juce::AffineTransform::translation (0.0f, 4.4f + 1.6f * m));
    }
    else if (name == "discover")
    {
        static const auto needle = svg ("M15.8 8.2L13.6 13.6L8.2 15.8L10.4 10.4Z");
        juce::Path ring; ring.addEllipse (3.0f, 3.0f, 18.0f, 18.0f);
        line (ring);
        line (needle, juce::AffineTransform::rotation (0.38f * bump, 12.0f, 12.0f));
    }
    else if (name == "search")
    {
        juce::Path p; p.addEllipse (4.0f, 4.0f, 13.0f, 13.0f);
        p.startNewSubPath (15.4f, 15.4f); p.lineTo (20.5f, 20.5f);
        line (p, juce::AffineTransform::scale (1.0f + 0.08f * m, 1.0f + 0.08f * m, 12.0f, 12.0f));
    }
    else if (name == "download")
    {
        static const auto arrow = svg ("M12 3.5V15M7.4 10.6L12 15.2L16.6 10.6"), tray = svg ("M3.8 14.5V20H20.2V14.5");
        line (arrow, juce::AffineTransform::translation (0.0f, 2.4f * bump));
        line (tray);
    }
    else if (name == "gear")
    {
        static const auto gear = []
        {
            juce::Path p;
            for (int i = 0; i < 240; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 240.0f;
                const float rad = 7.9f + 1.25f * std::tanh (3.2f * std::cos (8.0f * a));
                const juce::Point<float> q (12.0f + rad * std::sin (a), 12.0f - rad * std::cos (a));
                if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
            }
            p.closeSubPath();
            p.addEllipse (9.0f, 9.0f, 6.0f, 6.0f);
            return p;
        }();
        line (gear, juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f * m, 12.0f, 12.0f));   // exactly one tooth
    }
    else if (name == "refresh")
    {
        static const auto arc = []
        {
            juce::Path p;
            p.addCentredArc (12.0f, 12.0f, 7.8f, 7.8f, 0.0f, 0.95f, 5.9f + 0.6f, true);
            const juce::Point<float> tip = juce::Point<float> (12.0f, 12.0f).getPointOnCircumference (7.8f, 6.5f);
            p.startNewSubPath (tip.x - 3.6f, tip.y - 3.4f); p.lineTo (tip); p.lineTo (tip.x - 4.0f, tip.y + 2.9f);
            return p;
        }();
        line (arc, juce::AffineTransform::rotation (juce::MathConstants<float>::twoPi * m, 12.0f, 12.0f));
    }
    else if (name == "more")
    {
        for (int i = -1; i <= 1; ++i)
        {
            juce::Path p;
            const float y = 12.0f - 2.0f * std::sin (Ease::clamp01 (m * 1.6f - 0.3f * (float) (i + 1)) * juce::MathConstants<float>::pi);
            p.addEllipse (12.0f + (float) i * 6.2f - 1.75f, y - 1.75f, 3.5f, 3.5f);
            solid (p);
        }
    }
    else if (name == "play")
    {
        static const auto p = svg ("M8 5.4C8 4.5 9 4 9.7 4.5L19 11.1C19.7 11.6 19.7 12.4 19 12.9L9.7 19.5C9 20 8 19.5 8 18.6Z");
        solid (p, juce::AffineTransform::translation (1.4f * bump, 0.0f));
    }
    else if (name == "check" || name == "ok")
    {
        juce::Path tick, part;
        tick.startNewSubPath (7.6f, 12.4f); tick.lineTo (10.8f, 15.5f); tick.lineTo (16.6f, 9.0f);
        if (name == "ok") { juce::Path c; c.addEllipse (2.8f, 2.8f, 18.4f, 18.4f); line (c); }
        line (tick);
    }
    else if (name == "folder")
    {
        static const auto p = svg ("M3 7C3 5.9 3.9 5 5 5H9.2L11.4 7.4H19C20.1 7.4 21 8.3 21 9.4V17C21 18.1 20.1 19 19 19H5C3.9 19 3 18.1 3 17Z");
        line (p, juce::AffineTransform::translation (0.0f, -1.2f * bump));
    }
    else if (name == "trash")
    {
        static const auto lid = svg ("M4 6.5H20M9 6.5V4H15V6.5"), can = svg ("M6 6.5L7 20H17L18 6.5M10 10.5V16M14 10.5V16");
        line (lid, juce::AffineTransform::rotation (-0.2f * m, 5.0f, 7.0f));
        line (can);
    }
    else if (name == "plus")
    {
        static const auto p = svg ("M12 5V19M5 12H19");
        line (p);
    }
    else if (name == "close")
    {
        static const auto p = svg ("M6 6L18 18M18 6L6 18");
        line (p);
    }
    else if (name == "alert")
    {
        static const auto p = svg ("M12 7V13");
        juce::Path c; c.addEllipse (2.8f, 2.8f, 18.4f, 18.4f); line (c);
        line (p);
        juce::Path d; d.addEllipse (11.0f, 15.8f, 2.0f, 2.0f); solid (d);
    }
    else if (name == "shield")
    {
        static const auto p = svg ("M12 3L19.5 6V11.5C19.5 16.2 16.4 19.8 12 21C7.6 19.8 4.5 16.2 4.5 11.5V6ZM8.6 12L11 14.4L15.4 9.6");
        line (p);
    }
    else if (name == "telegram")
    {
        static const auto p = svg ("M20.8 4.2L2.9 11.1C2.3 11.35 2.3 12.15 2.95 12.35L7.6 13.8L9.4 19.3C9.6 19.9 10.3 20.05 10.75 19.6L13.3 17.1L17.9 20.4C18.4 20.75 19.05 20.5 19.2 19.9L21.9 5.1C22 4.45 21.4 3.95 20.8 4.2ZM7.6 13.8L17.4 7.6L10.2 14.9L9.6 19.5");
        line (p, juce::AffineTransform::translation (0.9f * bump, -0.9f * bump));
    }
    else if (name == "news")
    {
        static const auto p = svg ("M12 3C12.6 8.6 15.4 11.4 21 12C15.4 12.6 12.6 15.4 12 21C11.4 15.4 8.6 12.6 3 12C8.6 11.4 11.4 8.6 12 3Z");
        line (p);
    }
}

//==============================================================================
AethButton::AethButton (const juce::String& label, Style s, const juce::String& icon)
    : juce::Button (label), Animated (static_cast<juce::Component&> (*this)), style (s), iconName (icon)
{
    setButtonText (label);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);
    rollIn.snap (1.0f);
    enabledness.snap (1.0f);
}

void AethButton::setStyle (Style s) { if (style != s) { style = s; repaint(); } }

void AethButton::setLabel (const juce::String& t, const juce::String& icon, bool roll)
{
    if (t == getButtonText() && icon == iconName) return;
    if (roll && isShowing() && getButtonText().isNotEmpty())
    {
        oldText = getButtonText();
        oldIcon = iconName;
        rollIn.value = 0.0f;
        rollIn.velocity = 0.0f;
        rollIn.target = 1.0f;
        kick();
    }
    iconName = icon;
    setButtonText (t);
    repaint();
}

void AethButton::setProgress (float p)
{
    const bool on = p >= 0.0f;
    if (on && busy.target < 0.5f) progress.snap (0.0f);
    if (on) progress.target = juce::jlimit (0.0f, 1.0f, p);
    const float b = on ? 1.0f : 0.0f;
    if (busy.target != b || on) { busy.target = b; kick(); }
}

int AethButton::idealWidth() const
{
    int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (AethFonts::body (fontSize, 600), getButtonText()));
    if (iconName.isNotEmpty()) w += (int) (fontSize * 1.2f) + (getButtonText().isNotEmpty() ? 8 : 0);
    return w + (style == Style::link ? 6 : 40);
}

void AethButton::mouseEnter (const juce::MouseEvent& e) { origin = e.position; juce::Button::mouseEnter (e); }
void AethButton::mouseExit (const juce::MouseEvent& e)  { origin = e.position; juce::Button::mouseExit (e); }
void AethButton::mouseMove (const juce::MouseEvent& e)  { juce::Button::mouseMove (e); }

void AethButton::buttonStateChanged()
{
    hover.target = isEnabled() && (isOver() || isDown()) ? 1.0f : 0.0f;
    press.target = isEnabled() && isDown() ? 1.0f : 0.0f;
    enabledness.target = isEnabled() ? 1.0f : 0.0f;
    kick();
}

bool AethButton::animate (double dt)
{
    bool b = false;
    for (auto* s : { &hover, &press, &rollIn, &progress, &busy, &enabledness })
        b = s->tick (dt) || b;
    repaint();
    return b;
}

void AethButton::drawLabel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, const juce::String& t, const juce::String& icon) const
{
    const auto f = AethFonts::body (fontSize, 600);
    const float is = t.isEmpty() ? 20.0f : fontSize * 1.2f;
    const float tw = t.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, t);
    const float total = tw + (icon.isNotEmpty() ? is + (t.isNotEmpty() ? 8.0f : 0.0f) : 0.0f);
    float x = style == Style::link ? r.getX() + 3.0f : r.getCentreX() - total * 0.5f;
    if (icon.isNotEmpty())
    {
        drawAethIcon (g, icon, { x, r.getCentreY() - is * 0.5f, is, is }, c, hover.value);
        x += is + 8.0f;
    }
    if (t.isNotEmpty())
    {
        g.setColour (c);
        g.setFont (f);
        g.drawText (t, juce::Rectangle<float> (x, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
        if (style == Style::link)
        {
            // the underline slips out to the right and comes back from the left
            const float h = Ease::clamp01 (hover.value), y = r.getCentreY() + fontSize * 0.62f;
            const float a = juce::jmin (1.0f, h * 2.0f), b = juce::jmax (0.0f, h * 2.0f - 1.0f);
            if (a < 1.0f) g.fillRect (x + tw * a, y, tw * (1.0f - a), 1.0f);
            if (b > 0.0f) g.fillRect (x, y, tw * b, 1.0f);
        }
    }
}

void AethButton::drawContent (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) const
{
    const float v = Ease::clamp01 (rollIn.value);
    if (v >= 0.999f) { drawLabel (g, r, c, getButtonText(), iconName); return; }
    const float d = r.getHeight() * 0.45f;
    drawLabel (g, r.translated (0.0f, -d * v), c.withMultipliedAlpha (Ease::clamp01 (1.0f - v * 1.8f)), oldText, oldIcon);
    drawLabel (g, r.translated (0.0f, d * (1.0f - v)), c.withMultipliedAlpha (Ease::clamp01 (v * 1.8f - 0.8f)), getButtonText(), iconName);
}

void AethButton::paintButton (juce::Graphics& g, bool, bool)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const float corner = juce::jmin (8.0f, r.getHeight() * 0.5f);
    const float shrink = 1.0f - 0.045f * press.value;
    g.addTransform (juce::AffineTransform::scale (shrink, shrink, r.getCentreX(), r.getCentreY()));
    const float on = Ease::mix (0.42f, 1.0f, Ease::clamp01 (enabledness.value));

    if (style == Style::link)
    {
        drawContent (g, r, text2.interpolatedWith (ink, hover.value).withMultipliedAlpha (on));
        return;
    }

    juce::Path shape;
    shape.addRoundedRectangle (r, corner);

    juce::Colour fillCol, textCol, hoverCol, hoverText;
    switch (style)
    {
        case Style::primary: fillCol = dark; textCol = paper; hoverCol = darkHi; hoverText = juce::Colours::white; break;
        case Style::outline: fillCol = card.brighter (0.25f); textCol = ink; hoverCol = dark; hoverText = paper; break;
        default:             fillCol = juce::Colours::white.withAlpha (0.18f); textCol = ink; hoverCol = juce::Colour (0xffcfd2d1); hoverText = ink; break;
    }

    // as a progress bar: pale track, dark liquid
    const float bz = Ease::clamp01 (busy.value);
    const auto base = fillCol.interpolatedWith (juce::Colour (0xffcfd2d1), bz).withMultipliedAlpha (on);
    g.setColour (base);
    g.fillPath (shape);
    drawContent (g, r, textCol.interpolatedWith (ink, bz).withMultipliedAlpha (on));

    if (bz > 0.001f)
    {
        juce::Graphics::ScopedSaveState ss (g);
        const float w = r.getWidth() * Ease::clamp01 (progress.value);
        g.reduceClipRegion (shape);
        juce::Path part;
        part.addRectangle (r.withWidth (w));
        g.reduceClipRegion (part);
        g.setColour (dark.withMultipliedAlpha (bz));
        g.fillPath (shape);
        drawContent (g, r, paper.withMultipliedAlpha (bz));
    }

    // hover colour grows from the pointer
    const float h = Ease::clamp01 (hover.value) * (1.0f - bz);
    if (h > 0.002f)
    {
        const auto o = r.getConstrainedPoint (origin);
        const float reach = juce::jmax (o.getDistanceFrom (r.getTopLeft()), o.getDistanceFrom (r.getTopRight()),
                                        o.getDistanceFrom (r.getBottomLeft()), o.getDistanceFrom (r.getBottomRight())) + 2.0f;
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (shape);
        juce::Path blob;
        blob.addEllipse (juce::Rectangle<float> (reach * 2.0f * h, reach * 2.0f * h).withCentre (o));
        g.reduceClipRegion (blob);
        const float veil = on * juce::jmin (1.0f, h * 2.5f);
        g.setColour (hoverCol.withMultipliedAlpha (veil));
        g.fillPath (shape);
        drawContent (g, r, hoverText.withMultipliedAlpha (veil));
    }

    if (style != Style::primary)
    {
        g.setColour ((style == Style::outline ? dark : line).withMultipliedAlpha (on * (style == Style::outline ? 1.0f - 0.7f * bz : 1.0f)));
        g.strokePath (shape, juce::PathStrokeType (style == Style::outline ? 1.6f : 1.0f));
    }
    if (hasKeyboardFocus (false) && style != Style::soft)
    {
        g.setColour (darkHi.withAlpha (0.35f));
        g.drawRoundedRectangle (r.expanded (1.0f), corner + 1.0f, 1.0f);
    }
}

//==============================================================================
AethSwitch::AethSwitch() : juce::Button ({}), Animated (static_cast<juce::Component&> (*this))
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void AethSwitch::buttonStateChanged()
{
    pos.target = getToggleState() ? 1.0f : 0.0f;
    squash.target = isDown() ? 1.0f : 0.0f;
    if (! isShowing()) pos.snap (pos.target);
    kick();
}

bool AethSwitch::animate (double dt)
{
    const bool a = pos.tick (dt), b = squash.tick (dt);
    repaint();
    return a || b;
}

void AethSwitch::paintButton (juce::Graphics& g, bool, bool)
{
    if (instantMode) pos.snap (getToggleState() ? 1.0f : 0.0f);
    auto r = getLocalBounds().toFloat().withSizeKeepingCentre (46.0f, 26.0f);
    const float p = pos.value;
    g.setColour (juce::Colour (0xffb4b8b6).interpolatedWith (dark, Ease::clamp01 (p)));
    g.fillRoundedRectangle (r, 13.0f);
    const float d = 20.0f, w = d + 6.0f * squash.value;
    const float x = Ease::mix (r.getX() + 3.0f, r.getRight() - 3.0f - w, p);
    g.setColour (juce::Colours::black.withAlpha (0.14f));
    g.fillRoundedRectangle (x, r.getY() + 4.0f, w, d, d * 0.5f);
    g.setColour (juce::Colour (0xfffafbfb));
    g.fillRoundedRectangle (x, r.getY() + 3.0f, w, d, d * 0.5f);
}

//==============================================================================
AethLookAndFeel::AethLookAndFeel()
    : juce::LookAndFeel_V4 (juce::LookAndFeel_V4::ColourScheme (bg, card, card, line, ink, dark, paper, dark, ink))
{
    setColour (juce::TextEditor::textColourId, ink);
    setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::highlightColourId, dark.withAlpha (0.18f));
    setColour (juce::TextEditor::highlightedTextColourId, ink);
    setColour (juce::CaretComponent::caretColourId, ink);
    setColour (juce::ScrollBar::thumbColourId, dark);
    setColour (juce::PopupMenu::backgroundColourId, card);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, dark);
    setColour (juce::PopupMenu::highlightedTextColourId, paper);
}

juce::Typeface::Ptr AethLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        if (auto tf = loadTypeface (f.isBold() ? "Inter-700.ttf" : "Inter-500.ttf"))
            return tf;
    return juce::LookAndFeel_V4::getTypefaceForFont (f);
}

void AethLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (card);
    g.setColour (line);
    g.drawRect (0, 0, w, h, 1);
}

void AethLookAndFeel::getIdealPopupMenuItemSize (const juce::String& t, bool sep, int, int& w, int& h)
{
    h = sep ? 11 : 36;
    w = sep ? 60 : (int) juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), t) + 44;
}

void AethLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool sep, bool active, bool hot,
                                         bool, bool, const juce::String& t, const juce::String&, const juce::Drawable*, const juce::Colour*)
{
    if (sep)
    {
        g.setColour (lineSoft);
        g.fillRect (area.reduced (12, 0).withSizeKeepingCentre (area.getWidth() - 24, 1));
        return;
    }
    const auto r = area.toFloat().reduced (6.0f, 1.0f);
    if (hot && active)
    {
        g.setColour (dark);
        g.fillRoundedRectangle (r, 6.0f);
    }
    g.setColour (! active ? text3.withAlpha (0.55f) : hot ? paper : ink);
    g.setFont (getPopupMenuFont());
    g.drawText (t, r.reduced (12.0f, 0.0f), juce::Justification::centredLeft, true);
}

void AethLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                     int thumbStart, int thumbSize, bool over, bool down)
{
    auto t = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize) : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
    g.setColour (dark.withAlpha (down ? 0.55f : over ? 0.4f : 0.2f));
    auto f = t.toFloat().reduced (2.5f, 2.0f);
    g.fillRoundedRectangle (f, juce::jmin (f.getWidth(), f.getHeight()) * 0.5f);
}

void AethLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    g.fillAll (dark);
    g.setColour (paper);
    g.setFont (AethFonts::body (13.0f, 500));
    g.drawFittedText (t, juce::Rectangle<int> (w, h).reduced (10, 4), juce::Justification::centredLeft, 4);
}

juce::Rectangle<int> AethLookAndFeel::getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> parent)
{
    const auto f = AethFonts::body (13.0f, 500);
    const float full = juce::GlyphArrangement::getStringWidth (f, t);
    const int w = juce::jmin (320, (int) full + 24);
    const int lines = (int) std::ceil (full / (float) (w - 20));
    return juce::Rectangle<int> (p.x + 12, p.y + 18, w, 12 + 18 * juce::jmax (1, lines)).constrainedWithin (parent);
}
