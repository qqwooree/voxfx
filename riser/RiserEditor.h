#pragma once

#include "VoxEditorBase.h"
#include "RiserProcessor.h"

class RiserEditor : public VoxEditorBase
{
public:
    explicit RiserEditor (RiserProcessor&);

protected:
    void paintBody (juce::Graphics&) override;
    void layoutBody (juce::Rectangle<int> area) override;
    void updateExtra() override;
    void addExtraMenuItems (juce::PopupMenu&) override;
    void handleExtraMenuItem (int id) override;

private:
    void setSourceMode (int index);

    RiserProcessor& rp;

    juce::TextButton vocalButton { "VOCAL" }, instrumentButton { "INSTRUMENT" };
    juce::Label sourceCaption;

    VoxCombo length;
    VoxKnob size, tone, width, tremolo, output;
    VoxCombo tremRate;
    VoxSwitch tremOn, lowCut;

    juce::Rectangle<int> controlsCard, lowCutArea, outputDock, div1, div2;
};
