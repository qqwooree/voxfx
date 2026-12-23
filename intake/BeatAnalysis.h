#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

// What a producer needs to know about a beat before recording over it.
struct BeatInfo
{
    // key
    int tonic = 0;                    // 0 = C ... 11 = B, already in the beat's own tuning
    bool minor = true;
    float keyConfidence = 0.0f;       // 0..1, how likely the notes are right (the relative key has the same ones)
    int altTonic = 0;                 // the best guess with other notes
    bool altMinor = false;

    // tuning
    double cents = 0.0;               // -50..50 against A = 440 Hz
    float tuningConfidence = 0.0f;    // 0..1, how sharply the notes agree
    double referenceHz() const { return 440.0 * std::pow (2.0, cents / 1200.0); }

    // tempo
    double bpm = 0.0;                 // 0 = no steady beat found
    float tempoConfidence = 0.0f;
    double firstBeat = 0.0;           // seconds

    double seconds = 0.0, lufs = -100.0, peakDb = -100.0;

    juce::String keyName (bool flats = false) const;       // "F# minor"
    static juce::String noteName (int pitchClass, bool flats = false);
    static juce::String camelot (int tonic, bool minor);   // "11A"
    bool isInScale (int pitchClass) const;                 // natural minor / major
    bool unsureOfKey() const { return keyConfidence < 0.85f; }
};

namespace BeatAnalysis
{
    // progress 0..1; return false to cancel. Thread-safe, takes about a second per minute of audio or less.
    BeatInfo analyse (const juce::AudioBuffer<float>&, double sampleRate, const std::function<bool (float)>& progress = nullptr);

    double integratedLoudness (const juce::AudioBuffer<float>&, double sampleRate);   // ITU-R BS.1770, LUFS
}
