#include "Splash.h"
#include "BinaryData.h"

using Ease::range;

SplashComponent::SplashComponent()
{
    setOpaque (false);
    setWantsKeyboardFocus (true);
}

void SplashComponent::start()
{
    last = 0.0;
    vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { tick(); });
}

void SplashComponent::setTime (double newT)
{
    t = newT;
    repaint();
}

void SplashComponent::skip()
{
    if (t < exitStart) t = exitStart;
}

void SplashComponent::tick()
{
    if (finished) return;
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (last > 0.0) setTime (t + juce::jlimit (0.0, 0.034, (now - last) * Animated::timeScale));    // a slow frame never skips ahead
    last = now;

    if (t >= holdStart && ! std::exchange (holdSignalled, true) && onHold) onHold();
    if (t >= exitStart && ! std::exchange (exitSignalled, true) && onExitStarted) onExitStarted();
    if (t >= exitEnd)
    {
        finished = true;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SplashComponent> (this)]
        {
            if (safe == nullptr) return;
            auto finished = std::move (safe->onFinished);   // it deletes the splash, so it can't stay inside it
            if (finished) finished();
        });
    }
}

void SplashComponent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float leave = range (t, exitStart, exitStart + 0.45);

    // mist slowly coming up behind the sign
    const float veil = Ease::inOut (range (t, 0.0, 1.5)) * (1.0f - leave) * 0.6f;
    if (veil > 0.003f)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (mist.isNull() || mistScale != scale)
        {
            mistScale = scale;
            int size = 0;
            auto* data = BinaryData::getNamedResource ("mist_b_jpg", size);
            const auto src = juce::ImageFileFormat::loadFrom (data, (size_t) size);
            mist = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (b.getWidth() * scale)),
                                juce::jmax (1, juce::roundToInt (b.getHeight() * scale)), true);
            {
                juce::Graphics mg (mist);
                mg.drawImage (src, mist.getBounds().toFloat(), juce::RectanglePlacement::fillDestination);
            }
            juce::Image::BitmapData px (mist, juce::Image::BitmapData::readWrite);
            for (int y = 0; y < px.height; ++y)      // clear at the top, dense at the bottom
            {
                const float a = Ease::inOut (Ease::clamp01 (((float) y / (float) px.height - 0.25f) / 0.6f));
                for (int x = 0; x < px.width; ++x)
                {
                    auto* p = reinterpret_cast<juce::PixelARGB*> (px.getPixelPointer (x, y));
                    p->multiplyAlpha (a);
                }
            }
        }
        g.setOpacity (veil);
        g.drawImageTransformed (mist, juce::AffineTransform::scale (1.0f / scale));
        g.setOpacity (1.0f);
    }

    AethLockup sign;
    sign.ring = Ease::inOut (range (t, 0.05, 0.95));
    sign.fill = Ease::inOut (range (t, 0.55, 1.30));
    for (int i = 0; i < 4; ++i)
        sign.letters[i] = Ease::out (range (t, 0.82 + 0.075 * i, 1.42 + 0.075 * i));

    // the mark starts in the centre and moves aside for the word
    const float big = juce::jlimit (30.0f, 52.0f, b.getWidth() * 0.036f);
    const float aside = Ease::inOut (range (t, 0.62, 1.42));
    const float cx = b.getCentreX() - aside * (AethLockup::width (big) * 0.5f - big);
    const float fly = Ease::inOut (range (t, exitStart, exitEnd));
    const float r = Ease::mix (big, landingRadius, fly);
    const juce::Point<float> c (Ease::mix (cx, landing.x, fly), Ease::mix (b.getCentreY() - 8.0f, landing.y, fly));
    sign.draw (g, c, r, AethColours::ink);

    // the comet at the tip of the line
    const float tip = range (t, 0.05, 0.12) * (1.0f - range (t, 0.84, 0.95));
    if (tip > 0.0f)
    {
        const auto p = c.getPointOnCircumference (r * 0.935f, juce::MathConstants<float>::twoPi * sign.ring);
        const float d = r * 0.135f * tip;
        g.setColour (AethColours::ink);
        g.fillEllipse (p.x - d, p.y - d, d * 2.0f, d * 2.0f);
    }
}
