#pragma once

#include "Music.h"

// Melodies from nothing. Every one is put together from small rhythms and steps on the scale; there is no
// collection of ready melodies behind it.
namespace music
{
    struct Idea
    {
        Melody melody;
        juce::StringArray chords;                        // one degree per bar, what it was written over
    };
    // The same numbers give the same melody, in another key of the same mode the same one transposed.
    Idea makeIdea (const Key&, Genre, int bars, juce::uint32 seed, const juce::StringArray& overChords = {});
    Key keyFor (Genre, juce::uint32 seed);               // one that is common in the genre
}
