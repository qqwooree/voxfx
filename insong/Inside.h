#pragma once

#include "Music.h"

// Shared by the files of the musical part, nobody else needs it
namespace music::inside
{
    int wrap (int);                                      // 0..11
    juce::uint32 mix (juce::uint32, juce::uint32);
    float chance (juce::uint32 seed);                    // 0..1, the same on every computer
    double accentAt (double start, int beatsPerBar);
    Chord chordOf (const char* degree, const Key&);      // "bVII"
    std::vector<const char*> words (const char* literal);
    double noteOnChord (int pitch, const Chord&);
    const char* knownDegree (const juce::String&);       // nullptr if there is no such chord in here
    void letGo (Notes&);

    // Numbers drawn one after the other
    struct Dice
    {
        juce::uint32 seed, drawn = 0;
        float next() { return chance (mix (seed, ++drawn)); }
        int below (int n) { return juce::jmin (n - 1, (int) (next() * (float) n)); }
        bool lucky (float p) { return next() < p; }
        template <typename T> const T& from (const std::vector<T>& v) { return v[(size_t) below ((int) v.size())]; }
    };
}
