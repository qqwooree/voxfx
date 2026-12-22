#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// Reads the sound of a WebM file with an Opus track: the format YouTube serves music in.
// JUCE can't open it, and this is a lot smaller than shipping ffmpeg.
namespace WebmOpus
{
    // Always 48 kHz stereo. progress 0..1, return false to cancel.
    juce::Result decode (juce::InputStream&, juce::AudioBuffer<float>& out, const std::function<bool (float)>& progress = nullptr);
    constexpr double sampleRate = 48000.0;
}
