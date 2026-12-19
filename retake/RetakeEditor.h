#pragma once

#include "VoxEditorBase.h"
#include "RetakeProcessor.h"

class RetakeEditor : public VoxEditorBase
{
public:
    explicit RetakeEditor (RetakeProcessor&);

protected:
    void paintBody (juce::Graphics&) override;
    void layoutBody (juce::Rectangle<int> area) override;

private:
    RetakeProcessor& sp;

    VoxCombo repeats, rate;
    VoxKnob fadeIn, pan, mix, output;

    struct FxColumn
    {
        juce::String title;
        std::unique_ptr<VoxSwitch> toggle;
        std::unique_ptr<VoxKnob> a, b;
        juce::Rectangle<int> bounds;
    };
    FxColumn fx[3];

    juce::Rectangle<int> repeatsCaption, rateCaption, effectsCaption;
    int dividerY = 0;
};
