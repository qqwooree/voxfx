#include "Artwork.h"
#include "LogoData.h"
#include "BinaryData.h"

using namespace AethColours;

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;

    template <size_t n>
    std::vector<juce::Path> parse (const char* const (&d)[n])
    {
        std::vector<juce::Path> v;
        for (auto* s : d) v.push_back (juce::Drawable::parseSVGPath (s));
        return v;
    }

    juce::Image resource (const char* name)
    {
        int size = 0;
        auto* data = BinaryData::getNamedResource (name, size);
        return data != nullptr ? juce::ImageFileFormat::loadFrom (data, (size_t) size) : juce::Image();
    }

    const juce::Image& mistImage (bool b)
    {
        static const auto one = resource ("mist_a_jpg"), two = resource ("mist_b_jpg");
        return b ? two : one;
    }

    // the bursts of the Retake miniature: position in the bar, level
    struct Burst { float at, level; };
    constexpr Burst bursts[] = { { 0.05f, 0.95f }, { 0.28f, 0.90f }, { 0.375f, 0.62f }, { 0.51f, 1.0f },
                                 { 0.655f, 0.42f }, { 0.765f, 0.92f }, { 0.895f, 0.36f } };

    float noise (int i)
    {
        static const auto table = []
        {
            std::array<float, 1024> t {};
            juce::Random r (21);
            for (auto& v : t) v = r.nextFloat();
            return t;
        }();
        return table[(size_t) (i & 1023)];
    }
}

//==============================================================================
bool AethLogos::has (const juce::String& id) { return id == "retake" || id == "inhale"; }

void AethLogos::drawRetake (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float kick, int beat)
{
    static const auto whole = parse (AethLogoData::retakeWhole), shards = parse (AethLogoData::retakeShards);
    const auto place = juce::AffineTransform::scale (r / 100.0f).translated (c);
    g.setColour (colour);
    if (kick < 0.004f)
    {
        for (auto& p : whole) g.fillPath (p, place);
        return;
    }
    for (size_t i = 0; i < shards.size(); ++i)
    {
        const auto m = shards[i].getBounds().getCentre();
        const float len = juce::jmax (1.0f, m.getDistanceFromOrigin());
        const bool leads = ((int) i + beat) % 2 == 0;
        const float push = kick * (leads ? 21.0f : 8.0f);
        g.fillPath (shards[i], juce::AffineTransform::translation (m.x / len * push, m.y / len * push).followedBy (place));
    }
}

void AethLogos::drawInhale (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float pull)
{
    static const auto wave = parse (AethLogoData::inhale);
    const auto place = juce::AffineTransform::scale (r / 100.0f).translated (c);
    g.setColour (colour);
    if (std::abs (pull) < 0.002f)
    {
        for (auto& p : wave) g.fillPath (p, place);
        return;
    }

    // The further from the eye of the curl, the more a point winds in, along the direction of the curl.
    const juce::Point<float> eye (-8.0f, 8.0f);
    auto bend = [&] (float x, float y)
    {
        const auto d = juce::Point<float> (x, y) - eye;
        const float far = juce::jmin (1.4f, d.getDistanceFromOrigin() / 100.0f);
        const float a = pull * 0.40f * far * far, k = 1.0f - 0.09f * pull;
        return eye + juce::Point<float> (d.x * std::cos (a) - d.y * std::sin (a), d.x * std::sin (a) + d.y * std::cos (a)) * k;
    };
    for (auto& p : wave)
    {
        juce::Path out;
        for (juce::Path::Iterator i (p); i.next();)
            switch (i.elementType)
            {
                case juce::Path::Iterator::startNewSubPath: out.startNewSubPath (bend (i.x1, i.y1)); break;
                case juce::Path::Iterator::lineTo:          out.lineTo (bend (i.x1, i.y1)); break;
                case juce::Path::Iterator::quadraticTo:     out.quadraticTo (bend (i.x1, i.y1), bend (i.x2, i.y2)); break;
                case juce::Path::Iterator::cubicTo:         out.cubicTo (bend (i.x1, i.y1), bend (i.x2, i.y2), bend (i.x3, i.y3)); break;
                case juce::Path::Iterator::closePath:       out.closeSubPath(); break;
            }
        g.fillPath (out, place);
    }
}

//==============================================================================
ArtView::ArtView (const juce::String& pluginId, Kind k)
    : Animated (static_cast<juce::Component&> (*this)), id (pluginId), kind (k)
{
    setInterceptsMouseClicks (false, false);
    intro.snap (1.0f);
    fog = resource ("fog_png");
}

void ArtView::setActive (bool on)
{
    if (on == active) return;
    active = on;
    energy.target = on ? 1.0f : 0.0f;
    if (! on) px.target = py.target = 0.0f;
    if (! instantMode) kick();
}

void ArtView::setPointer (juce::Point<float> p)
{
    px.target = juce::jlimit (-1.0f, 1.0f, p.x);
    py.target = juce::jlimit (-1.0f, 1.0f, p.y);
    if (! instantMode) kick();
}

void ArtView::playIntro (double delay)
{
    if (instantMode) return;
    intro.value = intro.velocity = 0.0f;
    intro.target = 1.0f;
    introDelay = delay;
    kick();
}

bool ArtView::animate (double dt)
{
    bool b = energy.tick (dt);
    b = px.tick (dt) || b;
    b = py.tick (dt) || b;
    if (introDelay > 0.0) { introDelay -= dt; b = true; }
    else b = intro.tick (dt) || b;

    const float e = energy.value;
    phase += dt * 0.42 * e;            // one bar every 2.4 s
    drift += dt * e;
    if (energy.target < 0.5f && e < 0.01f) phase = 0.0;
    repaint();
    return b || e > 0.0005f;
}

// How strongly the last burst still rings, 0..1.
float ArtView::hitEnergy (float& amp, int& index) const
{
    const float p = (float) std::fmod (phase, 1.0);
    float best = 0.0f;
    amp = 0.0f; index = 0;
    for (int i = 0; i < (int) std::size (bursts); ++i)
    {
        const float since = (p - bursts[i].at) * 2.4f;      // seconds
        if (since < 0.0f) break;
        const float v = Ease::clamp01 (since / 0.035f) * std::exp (-since * 8.5f);
        if (v * bursts[i].level >= best || since < 0.035f) { best = v * bursts[i].level; amp = v; index = i; }
    }
    return best;
}

//==============================================================================
void ArtView::prepare (float scale)
{
    const auto b = getLocalBounds().toFloat();
    if (scale == cachedScale && mist.isValid()) return;
    cachedScale = scale;

    // mist, slightly larger than the view so it can shift
    const float over = 14.0f;
    const auto& src = mistImage (id == "inhale" || (! AethLogos::has (id) && (id.hashCode() & 1) != 0));
    const int mw = juce::roundToInt ((b.getWidth() + over * 2.0f) * scale), mh = juce::roundToInt ((b.getHeight() + over * 2.0f) * scale);
    mist = juce::Image (juce::Image::RGB, juce::jmax (1, mw), juce::jmax (1, mh), false);
    {
        juce::Graphics g (mist);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (picture.isValid() ? picture : src, mist.getBounds().toFloat(),
                     juce::RectanglePlacement (juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yBottom));
    }

    panel = {};
    if (kind == Kind::panel && AethLogos::has (id))
    {
        const float left = b.getWidth() * 0.235f;
        const float w = b.getWidth() - left - b.getWidth() * 0.036f;
        const float h = juce::jmin (w * 0.64f, b.getHeight() - 40.0f);
        panelArea = { left, (b.getHeight() - h) * 0.5f, w, h };
        const float m = 30.0f;
        panel = juce::Image (juce::Image::ARGB, juce::roundToInt ((w + m * 2.0f) * scale), juce::roundToInt ((h + m * 2.0f) * scale), true);
        juce::Graphics g (panel);
        g.addTransform (juce::AffineTransform::scale (scale).translated (0.0f, 0.0f));
        g.addTransform (juce::AffineTransform::translation (m, m));
        drawPanelStatic (g);
    }
}

// Everything on the miniature that never moves. Origin: the panel's top-left corner.
void ArtView::drawPanelStatic (juce::Graphics& g) const
{
    const float w = panelArea.getWidth(), h = panelArea.getHeight(), k = w / 370.0f;
    const juce::Rectangle<float> r (0.0f, 0.0f, w, h);
    juce::Path body;
    body.addRoundedRectangle (r, 6.0f * k);
    juce::DropShadow (juce::Colours::black.withAlpha (0.20f), juce::roundToInt (18.0f * k), { 0, juce::roundToInt (7.0f * k) }).drawForPath (g, body);
    juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 3, { 0, 1 }).drawForPath (g, body);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff1f2f2), 0.0f, 0.0f, juce::Colour (0xffe3e4e4), 0.0f, h, false));
    g.fillPath (body);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.strokePath (body, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0.0f, 0.3f));

    // title row: the name and the four steps, like the real window
    g.setColour (ink);
    g.setFont (AethFonts::display (22.0f * k));
    g.drawText (id.substring (0, 1).toUpperCase() + id.substring (1), juce::Rectangle<float> (15.0f * k, 7.0f * k, 170.0f * k, 30.0f * k), juce::Justification::centredLeft, false);
    for (int i = 0; i < 4; ++i)
    {
        const juce::Point<float> c ((250.0f + 34.0f * (float) i) * k, 22.0f * k);
        const float r0 = 6.6f * k;
        if (i < 3) { g.setColour (i < 2 ? ink : line); g.fillRect (c.x + r0 + 4.0f * k, c.y - 0.5f * k, 34.0f * k - 2.0f * r0 - 8.0f * k, 1.0f * k); }
        const auto dot = juce::Rectangle<float> (r0 * 2.0f, r0 * 2.0f).withCentre (c);
        g.setColour (i < 3 ? ink : line);
        if (i == 2) g.fillEllipse (dot); else g.drawEllipse (dot.reduced (0.6f * k), 1.2f * k);
        if (i < 2)
        {
            juce::Path tick;
            tick.startNewSubPath (c.x - 2.7f * k, c.y + 0.1f * k); tick.lineTo (c.x - 0.7f * k, c.y + 2.1f * k); tick.lineTo (c.x + 2.9f * k, c.y - 2.1f * k);
            g.strokePath (tick, juce::PathStrokeType (1.3f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // display
    const auto wave = juce::Rectangle<float> (12.0f * k, 44.0f * k, w - 24.0f * k, h * 0.385f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff353735), 0.0f, wave.getY(), juce::Colour (0xff3f413f), 0.0f, wave.getBottom(), false));
    g.fillRoundedRectangle (wave, 5.0f * k);

    // ready-made styles; the first one is chosen and lives in drawPanelLive()
    static const char* const namesR[] = { "Базовый", "Чёткий", "Пулемёт" };
    static const char* const namesI[] = { "Базовый", "Мягкий", "Огромный" };
    for (int i = 0; i < 3; ++i)
    {
        const auto t = styleTile (i);
        g.setColour (i == 0 ? juce::Colour (0xff1e1f1e) : juce::Colour (0xfff4f5f5));
        g.fillRoundedRectangle (t, 6.0f * k);
        if (i > 0) { g.setColour (line); g.drawRoundedRectangle (t.reduced (0.4f * k), 6.0f * k, 0.8f * k); drawStyle (g, t, i, 0.0f, 0); }
        g.setColour (i == 0 ? paper : ink);
        g.setFont (AethFonts::body (12.0f * k, 600));
        g.drawText (juce::String::fromUTF8 (id == "retake" ? namesR[i] : namesI[i]), t.withTrimmedLeft (11.0f * k).withTrimmedTop (t.getHeight() * 0.56f), juce::Justification::centredLeft, false);
    }
}

juce::Rectangle<float> ArtView::styleTile (int i) const
{
    const float w = panelArea.getWidth(), h = panelArea.getHeight(), k = w / 370.0f;
    const float top = 44.0f * k + h * 0.385f + 10.0f * k;
    return { (12.0f + 118.0f * (float) i) * k, top, 110.0f * k, h - 12.0f * k - top };
}

// The little drawing on a style button: repeats before a word, or a swell that ends on it.
void ArtView::drawStyle (juce::Graphics& g, juce::Rectangle<float> tile, int style, float amp, int hit) const
{
    const float k = panelArea.getWidth() / 370.0f, x0 = tile.getX() + 11.0f * k, mid = tile.getY() + tile.getHeight() * 0.36f, full = 19.0f * k;
    const auto small = style == 0 ? juce::Colour (0xffd2d5d4) : juce::Colour (0xff868988), word = style == 0 ? juce::Colours::white : juce::Colour (0xff7b7e7d);
    auto bar = [&] (float x, float bw, float bh, juce::Colour c)
    {
        g.setColour (c);
        g.fillRoundedRectangle (x0 + x * k, mid - bh * 0.5f, bw * k, bh, juce::jmin (bw * k * 0.5f, 1.8f * k));
    };
    if (id == "retake")
    {
        const int n = style == 2 ? 10 : 4;
        const float step = style == 2 ? 5.4f : 13.0f, bw = style == 2 ? 3.2f : 6.0f;
        for (int i = 0; i < n; ++i)
        {
            const float grow = style == 0 ? 0.62f + 0.1f * (float) i : style == 2 ? 0.5f + 0.035f * (float) i : 0.92f;
            bar ((float) i * step, bw, full * grow * (1.0f + (i == hit % n ? 0.35f * amp : 0.0f)), small);
        }
        bar (style == 2 ? 56.0f : 53.0f, 30.0f, full, word);
    }
    else
    {
        const int n = style == 0 ? 17 : style == 1 ? 17 : 23;
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) (i + 1) / (float) n;
            const float wave = style == 0 ? 0.82f + 0.18f * std::sin (u * 15.0f - amp * 6.28f) : 1.0f;
            bar ((float) i * 2.9f, 1.7f, juce::jmax (1.4f * k, full * std::pow (u, 1.35f) * wave), small);
        }
        bar ((float) n * 2.9f + 2.5f, 17.0f, full, word);
    }
}

// Waveform, playhead, the chosen style: drawn every frame, all plain rectangles and lines.
void ArtView::drawPanelLive (juce::Graphics& g, juce::Point<float> offset) const
{
    const float w = panelArea.getWidth(), h = panelArea.getHeight(), k = w / 370.0f;
    const auto o = panelArea.getPosition() + offset;
    const auto wave = juce::Rectangle<float> (o.x + 12.0f * k, o.y + 44.0f * k, w - 24.0f * k, h * 0.385f).reduced (6.0f * k, 5.0f * k);
    const bool retake = id == "retake";
    const float e = Ease::clamp01 (energy.value), head = (float) std::fmod (phase, 1.0);
    const float show = Ease::clamp01 (intro.value);
    const float mid = wave.getCentreY(), half = wave.getHeight() * 0.5f;

    float amp = 0.0f; int hit = 0;
    if (retake) hitEnergy (amp, hit);

    const float step = 1.0f * k;
    const int n = (int) (wave.getWidth() / step);
    juce::RectangleList<float> lit, dim;
    lit.ensureStorageAllocated (n);
    dim.ensureStorageAllocated (n);
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) i / (float) n;
        float a = 0.0f;
        if (retake)
        {
            for (int j = 0; j < (int) std::size (bursts); ++j)
            {
                const float d = x - bursts[j].at;
                if (d < 0.0f) break;
                const float ring = std::exp (-d * 23.0f) * bursts[j].level * (d < 0.006f ? 0.6f : 1.0f);
                a = juce::jmax (a, ring * (0.92f + (j == hit ? 0.36f * amp * e : 0.0f)));
            }
        }
        else
        {
            const float rise = 0.02f + std::pow (x, 1.7f) * 0.9f;
            const float breath = 1.0f + 0.16f * e * std::sin ((x * 9.0f - head * 2.0f) * pi * 2.0f) * x;
            a = rise * breath;
        }
        a *= 0.42f + 0.58f * noise (i * 7 + (retake ? 0 : 311));
        a = juce::jlimit (0.012f, 1.0f, a * show);
        const juce::Rectangle<float> bar (wave.getX() + (float) i * step, mid - a * half, juce::jmax (0.7f, step * 0.78f), a * half * 2.0f);
        (x <= head || e < 0.02f ? lit : dim).addWithoutMerging (bar);
    }
    const auto light = juce::Colour (0xffc9cccb);
    g.setColour (light);
    g.fillRectList (lit);
    g.setColour (light.withAlpha (1.0f - 0.5f * e));
    g.fillRectList (dim);

    if (e > 0.01f)
    {
        const float edge = Ease::clamp01 (head * 14.0f) * Ease::clamp01 ((1.0f - head) * 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.95f * e * edge));
        g.fillRoundedRectangle (wave.getX() + wave.getWidth() * head - 0.75f * k, wave.getY() - 1.0f, 1.5f * k, wave.getHeight() + 2.0f, 0.7f);
    }

    drawStyle (g, styleTile (0) + offset + panelArea.getPosition(), 0, retake ? amp * e : (e > 0.01f ? head * e : 0.0f), hit);
}

void ArtView::drawMark (juce::Graphics& g, juce::Point<float> c, float r) const
{
    const float in = intro.value, e = Ease::clamp01 (energy.value);
    const auto colour = logoInk.withAlpha (Ease::clamp01 (in * 1.6f));
    if (id == "retake")
    {
        float amp = 0.0f; int hit = 0;
        const float ring = hitEnergy (amp, hit) * e;
        const float kick = in < 1.0f || intro.target != intro.value ? juce::jmax (ring, std::abs (1.0f - in) * 1.3f) : ring;
        AethLogos::drawRetake (g, c, r, colour, kick, hit);
    }
    else if (id == "inhale")
    {
        // one breath per bar: a long inhale, a quicker release
        const float p = (float) std::fmod (phase, 1.0);
        const float breath = Ease::inOut (Ease::range (p, 0.0, 0.66)) * (1.0f - Ease::inOut (Ease::range (p, 0.66, 1.0)));
        AethLogos::drawInhale (g, c, r * Ease::mix (0.8f, 1.0f, in), colour, breath * e + (1.0f - in));
    }
}

void ArtView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    if (b.isEmpty()) return;
    prepare (g.getInternalContext().getPhysicalPixelScaleFactor());

    const float dx = px.value, dy = py.value;
    auto put = [&] (const juce::Image& img, float x, float y)
    {
        g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / cachedScale).translated (x, y));
    };
    g.setColour (juce::Colours::black);
    auto back = [&] { put (mist, -14.0f - dx * 6.0f, -14.0f - dy * 4.0f); };

    // Only the thin strips with the rounded corners need a shaped clip, everything else is a plain rectangle.
    const int strip = 9;
    if (shape != nullptr)
    {
        juce::Path clip;
        shape (clip, b);
        for (auto edge : { getLocalBounds().removeFromTop (strip), getLocalBounds().removeFromBottom (strip) })
            if (g.clipRegionIntersects (edge))
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (edge);
                g.reduceClipRegion (clip);
                back();
            }
        g.reduceClipRegion (getLocalBounds().reduced (0, strip));
    }
    back();

    if (! picture.isValid() && fog.isValid())
    {
        const float sway = std::sin ((float) drift * 0.32f) * 46.0f;
        const auto t = juce::AffineTransform::scale (b.getWidth() * 1.35f / (float) fog.getWidth(), b.getHeight() * 0.52f / (float) fog.getHeight())
                           .translated (-b.getWidth() * 0.17f + sway + dx * 12.0f, b.getHeight() * 0.41f + dy * 6.0f);
        g.setOpacity (0.75f);
        g.drawImageTransformed (fog, t);
        g.setOpacity (1.0f);
    }

    if (kind == Kind::panel && panel.isValid())
    {
        const juce::Point<float> off (dx * 5.0f, dy * 3.5f);
        g.setColour (juce::Colours::black);
        put (panel, panelArea.getX() - 30.0f + off.x, panelArea.getY() - 30.0f + off.y);
        drawPanelLive (g, off);
        const float r = juce::jmin (panelArea.getX() * 0.345f, 66.0f);
        drawMark (g, { panelArea.getX() * 0.5f + dx * 9.0f, b.getHeight() * 0.40f + dy * 6.0f }, r);
    }
    else if (AethLogos::has (id))
        drawMark (g, { b.getCentreX() + dx * 12.0f, b.getCentreY() + dy * 8.0f }, juce::jmin (b.getWidth(), b.getHeight()) * 0.30f);
}
