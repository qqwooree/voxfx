#pragma once

#include "VoxProcessorBase.h"

// Reverse-reverb riser: reverses the selected word, runs it through a long reverb,
// reverses the result back and trims it to a tempo-synced length so the swell
// ends exactly where the word starts.
class RiserProcessor : public VoxProcessorBase
{
public:
    RiserProcessor();

    juce::AudioProcessorEditor* createEditor() override;

    static const juce::StringArray sourceChoices, lengthChoices, tremRateChoices;

protected:
    juce::AudioBuffer<float> renderEffect (const juce::AudioBuffer<float>& word, double sampleRate,
                                           int& preRoll, juce::AudioBuffer<float>& previewOut) override;
    juce::String getExportPrefix() const override { return "VoxRiser"; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    double lengthInBeats (int index) const;
};
