#pragma once

#include "Music.h"

namespace midifiles
{
    struct Loaded { music::Notes notes; double bpm = 0.0; int beatsPerBar = 4; juce::String error; };
    Loaded read (const juce::File&);                    // picks the track that looks like the melody

    struct Track { const char* name; const music::Notes* notes; int channel = 0; };      // 0: its own; drum kits listen on 10
    bool write (const juce::File&, const std::vector<Track>&, double beats, double bpm, int beatsPerBar);
}
