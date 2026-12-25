#pragma once

#include "RemoteHands.h"
#include "VoxComponents.h"

// A little window above all others: "Your friend asks for control", and later the button that takes it back.
// It is there even while the plug-in's own window is closed, and the friend can neither see nor press it.
class HandsPanel : public juce::Component
{
public:
    explicit HandsPanel (RemoteHands&);
    ~HandsPanel() override;
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { dragger.startDraggingComponent (this, e); }
    void mouseDrag (const juce::MouseEvent& e) override { dragger.dragComponent (this, e, nullptr); }

    VoxButton yes, no;

private:
    RemoteHands& hands;
    VoxLookAndFeel lnf;
    juce::ComponentDragger dragger;
    juce::Rectangle<int> textArea;
};
