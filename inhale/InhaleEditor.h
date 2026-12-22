#pragma once

#include "VoxEditorBase.h"
#include "InhaleProcessor.h"

class InhaleEditor : public VoxEditorBase
{
public:
    explicit InhaleEditor (InhaleProcessor&);

protected:
    void drawLogo (juce::Graphics&, juce::Point<float>, float, juce::Colour) override;
    void drawStylePicture (juce::Graphics&, int, juce::Rectangle<float>, juce::Colour) override;

private:
    struct BreathPage : public VoxPage
    {
        explicit BreathPage (InhaleProcessor&);
        void paint (juce::Graphics&) override;
        juce::Rectangle<int> layoutGroup (int, juce::Rectangle<int>) override;
        VoxSegments length, source;
        VoxKnob size, tone, width, output;
        juce::Rectangle<int> lengthCaption, sourceCaption;
    };
    struct ExtrasPage : public VoxPage
    {
        explicit ExtrasPage (InhaleProcessor&);
        void visibilityChanged() override { withWord.setToggleState (proc.getIncludeWordInExport(), juce::dontSendNotification); }
        void paint (juce::Graphics&) override;
        InhaleProcessor& proc;
        VoxSwitch pulseOn, cutOn, withWord;
        VoxKnob pulseDepth, pulseRate, cutFreq;
    };

    InhaleProcessor& rp;
    BreathPage breathPage;
    ExtrasPage extrasPage;
};
