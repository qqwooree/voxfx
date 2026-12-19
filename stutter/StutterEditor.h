#pragma once

#include "VoxEditorBase.h"
#include "StutterProcessor.h"

class StutterEditor : public VoxEditorBase
{
public:
    explicit StutterEditor (StutterProcessor&);

protected:
    void paintBody (juce::Graphics&) override;
    void layoutBody (juce::Rectangle<int> area) override;
    void updateExtra() override;

private:
    StutterProcessor& sp;

    VoxCombo repeats, rate;
    VoxKnob fadeIn, pan, output;

    struct FxCard
    {
        juce::String title;
        std::unique_ptr<VoxSwitch> toggle;
        std::unique_ptr<VoxKnob> a, b;
        juce::Rectangle<int> bounds;
    };
    FxCard cards[3];

    juce::Rectangle<int> stutterTitle, effectsTitle, dividerArea;
};
