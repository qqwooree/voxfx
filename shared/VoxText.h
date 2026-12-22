#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// A text in both interface languages (UTF-8 literals). Read at paint time, so switching
// the language only needs a repaint.
struct VoxText
{
    const char* en = "";
    const char* ru = "";

    juce::String get() const;
    juce::String host() const;   // same, with %HOST replaced by "FL Studio" / "your DAW"
};

// Settings shared by all Aeth plug-ins on this computer
namespace VoxSettings
{
    bool russian();
    void setRussian (bool);
    bool autoPlay();             // play the result right after a change
    void setAutoPlay (bool);
}
