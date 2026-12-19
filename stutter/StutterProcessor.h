#pragma once

#include "VoxProcessorBase.h"

// Vocal stutter: repeats the start of the selected word N times at a tempo-synced
// rate ("I-I-I-I'm"), then plays the whole word. Optional chorus, phone and
// reverse-reverb effects on the rendered clip.
class StutterProcessor : public VoxProcessorBase
{
public:
    StutterProcessor();

    juce::AudioProcessorEditor* createEditor() override;

    static const juce::StringArray repeatChoices;
    static const juce::StringArray rateChoices;

protected:
    juce::AudioBuffer<float> renderEffect (const juce::AudioBuffer<float>& word, double sampleRate,
                                           int& preRoll, juce::AudioBuffer<float>& previewOut) override;
    juce::String getExportPrefix() const override { return "VoxStutter"; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
};
