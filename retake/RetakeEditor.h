#pragma once

#include "VoxEditorBase.h"
#include "RetakeProcessor.h"

class RetakeEditor : public VoxEditorBase
{
public:
    explicit RetakeEditor (RetakeProcessor&);

protected:
    void drawLogo (juce::Graphics&, juce::Point<float>, float, juce::Colour) override;
    void drawStylePicture (juce::Graphics&, int, juce::Rectangle<float>, juce::Colour) override;

private:
    struct RepeatsPage : public VoxPage
    {
        explicit RepeatsPage (RetakeProcessor&);
        void paint (juce::Graphics&) override;
        juce::Rectangle<int> layoutGroup (int, juce::Rectangle<int>) override;
        VoxSegments repeats, rate;
        VoxKnob fadeIn, pan, level, output;
        juce::Rectangle<int> repeatsCaption, rateCaption;
    };
    struct EffectsPage : public VoxPage
    {
        explicit EffectsPage (RetakeProcessor&);
        VoxSwitch chorusOn, phoneOn, breathOn;
        VoxKnob chorusDepth, chorusMix, phoneTone, phoneMix, breathSize, breathMix;
    };

    RetakeProcessor& sp;
    RepeatsPage repeatsPage;
    EffectsPage effectsPage;
};
