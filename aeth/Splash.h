#pragma once

#include "AethStyle.h"

// The launch animation: a spark opens a horizon line, a comet draws the ring,
// the star lights up, A-E-T-H appears letter by letter, then everything fades
// into the launcher. Click or press any key to skip.
class SplashComponent : public juce::Component
{
public:
    SplashComponent();

    void start();                 // plays in real time
    void setTime (double t);      // for frame snapshots
    void skip();

    std::function<void()> onExitStarted, onFinished;

    static constexpr double exitStart = 3.05, exitEnd = 3.65;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { skip(); }
    bool keyPressed (const juce::KeyPress&) override { skip(); return true; }

private:
    void tick();

    double t = 0.0, startedAt = 0.0, offset = 0.0;
    bool exitSignalled = false, finished = false;
    std::unique_ptr<juce::VBlankAttachment> vblank;
};
