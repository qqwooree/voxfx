#pragma once

#include "AethStyle.h"

// The launch animation: a line draws the circle, its dark half pours in, A-E-T-H rises,
// and the whole sign flies to its place in the sidebar while the window assembles around it.
// Click or press any key to skip.
class SplashComponent : public juce::Component
{
public:
    SplashComponent();

    void start();                 // plays in real time
    void setTime (double t);      // for frame snapshots
    void skip();

    // where the sign lands: centre and radius of the mark in the sidebar
    juce::Point<float> landing { 40.0f, 57.0f };
    float landingRadius = 18.0f;

    std::function<void()> onHold, onExitStarted, onFinished;

    static constexpr double holdStart = 1.55, exitStart = 1.80, exitEnd = 2.50;

    void paint (juce::Graphics&) override;
    void resized() override { mist = {}; }
    void mouseDown (const juce::MouseEvent&) override { skip(); }
    bool keyPressed (const juce::KeyPress&) override { skip(); return true; }

private:
    void tick();

    double t = 0.0, last = 0.0;
    bool holdSignalled = false, exitSignalled = false, finished = false;
    juce::Image mist;
    float mistScale = 1.0f;
    std::unique_ptr<juce::VBlankAttachment> vblank;
};
