#pragma once

#include "VoxProcessorBase.h"

// Vocal stutter: repeats the start of the selected word N times at a tempo-synced
// rate ("I-I-I-I'm"), then plays the whole word. Optional chorus, phone and
// reverse-reverb effects on the rendered clip.
class RetakeProcessor : public VoxProcessorBase
{
public:
    RetakeProcessor();

    juce::AudioProcessorEditor* createEditor() override;

    static const juce::StringArray repeatChoices;
    static const juce::StringArray rateChoices;
    int getRepeats() const;
    int getStepSamples() const;   // distance between two repeats

protected:
    juce::AudioBuffer<float> renderEffect (const juce::AudioBuffer<float>& word, double sampleRate,
                                           int& preRoll, juce::AudioBuffer<float>& previewOut) override;
    juce::String getExportPrefix() const override { return "Retake"; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
};
