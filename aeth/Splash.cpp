#include "Splash.h"

namespace
{
    float ramp (double t, double a, double b) { return (float) juce::jlimit (0.0, 1.0, (t - a) / (b - a)); }
    float easeOut (float x)   { return 1.0f - std::pow (1.0f - x, 3.0f); }
    float easeInOut (float x) { return x < 0.5f ? 4.0f * x * x * x : 1.0f - std::pow (-2.0f * x + 2.0f, 3.0f) * 0.5f; }
    float easeBack (float x)  { const float c = 1.6f; return 1.0f + (c + 1.0f) * std::pow (x - 1.0f, 3.0f) + c * std::pow (x - 1.0f, 2.0f); }

    void glow (juce::Graphics& g, juce::Point<float> p, float radius, float alpha)
    {
        if (alpha <= 0.001f) return;
        juce::ColourGradient cg (juce::Colours::white.withAlpha (alpha), p.x, p.y, juce::Colours::white.withAlpha (0.0f), p.x + radius, p.y, true);
        cg.addColour (0.25, juce::Colours::white.withAlpha (alpha * 0.45f));
        g.setGradientFill (cg);
        g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
    }
}

SplashComponent::SplashComponent()
{
    setOpaque (false);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SplashComponent::start()
{
    startedAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { tick(); });
}

void SplashComponent::setTime (double newT)
{
    t = newT;
    const float exit = ramp (t, exitStart, exitEnd);
    setAlpha (1.0f - exit * exit);
    repaint();
}

void SplashComponent::skip()
{
    if (t < exitStart)
        offset += exitStart - t;
}

void SplashComponent::tick()
{
    if (finished) return;
    setTime (offset + juce::Time::getMillisecondCounterHiRes() * 0.001 - startedAt);

    if (! exitSignalled && t >= exitStart)
    {
        exitSignalled = true;
        if (onExitStarted) onExitStarted();
    }
    if (t >= exitEnd)
    {
        finished = true;
        setVisible (false);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SplashComponent> (this)]
        {
            if (safe != nullptr && safe->onFinished) safe->onFinished();
        });
    }
}

void SplashComponent::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float R = juce::jlimit (34.0f, 54.0f, juce::jmin (w, h) * 0.065f);
    const float cx = w * 0.5f, cy = h * 0.45f, hy = cy + R * 0.36f;
    const juce::Colour ink (0xfff2f2f0);

    g.fillAll (juce::Colour (0xff07080a));

    // soft light in the middle of the room
    {
        const float a = 0.075f * ramp (t, 0.0, 0.9);
        const float rr = juce::jmin (w, h) * 0.62f;
        juce::ColourGradient cg (juce::Colours::white.withAlpha (a), cx, cy, juce::Colours::white.withAlpha (0.0f), cx + rr, cy, true);
        g.setGradientFill (cg);
        g.fillEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
    }

    // horizon line opens from a spark
    {
        const float grow = easeOut (ramp (t, 0.15, 1.0));
        const float half = grow * w * 0.47f;
        const float alpha = 0.85f - 0.6f * ramp (t, 1.6, 2.3);
        if (half > 1.0f)
        {
            for (int pass = 0; pass < 2; ++pass)
            {
                const float th = pass == 0 ? 5.0f : 1.2f;
                const float a = pass == 0 ? alpha * 0.10f : alpha;
                juce::ColourGradient lg (ink.withAlpha (0.0f), cx - half, hy, ink.withAlpha (0.0f), cx + half, hy, false);
                lg.addColour (0.5, ink.withAlpha (a));
                lg.addColour (0.3, ink.withAlpha (a * 0.35f));
                lg.addColour (0.7, ink.withAlpha (a * 0.35f));
                g.setGradientFill (lg);
                g.fillRect (cx - half, hy - th * 0.5f, half * 2.0f, th);
            }
        }
        const float spark = ramp (t, 0.08, 0.22) * (1.0f - ramp (t, 0.62, 0.85));
        glow (g, { cx, hy }, 18.0f, 0.9f * spark);
    }

    // a light rises from the horizon to the top of the ring
    const double ringA = 0.88, ringB = 1.6;
    {
        const float rise = easeInOut (ramp (t, 0.55, ringA));
        const float a = ramp (t, 0.55, 0.62) * (1.0f - ramp (t, ringA, ringA + 0.05));
        const juce::Point<float> p (cx, hy + (cy - R - hy) * rise);
        glow (g, p, 14.0f, a);
        if (a > 0.0f)
        {
            g.setColour (ink.withAlpha (a));
            g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
        }
    }

    // the mark, scaling up a touch while the splash leaves
    const float exit = ramp (t, exitStart, exitEnd);
    juce::Graphics::ScopedSaveState ss (g);
    const float s = 1.0f + 0.07f * easeOut (exit);
    g.addTransform (juce::AffineTransform::scale (s, s, cx, cy));

    const float ring = easeInOut (ramp (t, ringA, ringB));
    const float bar = easeOut (ramp (t, 1.35, 1.8));
    const float star = juce::jmax (0.0f, easeBack (ramp (t, 1.5, 1.92)));
    if (ring > 0.0f)
    {
        glow (g, { cx, cy }, R * 2.6f, 0.06f * ring);
        drawAethMark (g, { cx, cy }, R, ink, ring, star, bar);

        // comet head
        const float headA = 1.0f - ramp (t, ringB, ringB + 0.22);
        const float ang = ring * juce::MathConstants<float>::twoPi;
        const juce::Point<float> head (cx + R * std::sin (ang), cy - R * std::cos (ang));
        glow (g, head, 16.0f, headA);
        if (headA > 0.0f)
        {
            juce::Path trail;
            trail.addCentredArc (cx, cy, R, R, 0.0f, juce::jmax (0.0f, ang - 0.9f), ang, true);
            g.setColour (ink.withAlpha (0.35f * headA));
            g.strokePath (trail, juce::PathStrokeType (R * 0.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // flash when the star lights up
    {
        const double d = (t - 1.68) / 0.13;
        glow (g, { cx, cy - R * 0.1f }, R * 1.3f, 0.28f * (float) std::exp (-d * d));
    }

    // A E T H
    {
        const auto font = AethFonts::display (R * 0.58f, 0.0f, 700);
        const juce::String word ("AETH");
        const float spacing = R * 0.42f;
        float widths[4], total = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            widths[i] = juce::GlyphArrangement::getStringWidth (font, word.substring (i, i + 1));
            total += widths[i] + (i < 3 ? spacing : 0.0f);
        }
        float x = cx - total * 0.5f;
        const float top = cy + R * 1.55f;
        g.setFont (font);
        for (int i = 0; i < 4; ++i)
        {
            const float p = easeOut (ramp (t, 1.85 + i * 0.1, 2.3 + i * 0.1));
            if (p > 0.0f)
            {
                g.setColour (ink.withAlpha (p));
                g.drawText (word.substring (i, i + 1), juce::Rectangle<float> (x - 4.0f, top + (1.0f - p) * 12.0f, widths[i] + 8.0f, R * 0.7f),
                            juce::Justification::centred, false);
            }
            x += widths[i] + spacing;
        }

        const float lp = ramp (t, 2.35, 2.8);
        g.setColour (AethColours::text3.withAlpha (lp));
        g.setFont (AethFonts::body (R * 0.21f, 700, 0.6f));
        g.drawText ("LAUNCHER", juce::Rectangle<float> (cx - 150.0f, top + R * 0.86f, 300.0f, R * 0.4f), juce::Justification::centred, false);
    }
}
