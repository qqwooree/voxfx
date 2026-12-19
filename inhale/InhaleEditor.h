#pragma once

#include "VoxEditorBase.h"
#include "InhaleProcessor.h"

class InhaleEditor : public VoxEditorBase
{
public:
    explicit InhaleEditor (InhaleProcessor&);

protected:
    void paintBody (juce::Graphics&) override;
    void layoutBody (juce::Rectangle<int> area) override;
    void updateExtra() override;
    void addExtraMenuItems (juce::PopupMenu&) override;
    void handleExtraMenuItem (int id) override;

private:
    void setSourceMode (int index);

    InhaleProcessor& rp;

    juce::TextButton vocalButton { "VOCAL" }, instrumentButton { "INSTRUMENT" };
    VoxKnob length, size, tone, width;
    VoxSwitch tremOn, lowCut;
    VoxKnob tremDepth, tremRate, lowCutFreq, output;

    juce::Rectangle<int> sourceCaption, tremArea, lowCutArea, outputArea;
    int dividerY = 0;
};
