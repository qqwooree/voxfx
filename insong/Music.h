#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

// Everything Insong knows about music. No sound and no window in here, and the same input always gives the
// same notes, so a project opens with exactly what was chosen.
namespace music
{
    struct Note
    {
        double start = 0.0, length = 0.25;    // in beats (quarter notes)
        int pitch = 60;
        float velocity = 0.8f;
        double end() const { return start + length; }
        bool operator== (const Note& o) const { return start == o.start && length == o.length && pitch == o.pitch && velocity == o.velocity; }
    };
    using Notes = std::vector<Note>;

    struct Key
    {
        int tonic = 9;
        bool minor = true;
        bool operator== (const Key& o) const { return tonic == o.tonic && minor == o.minor; }
        juce::String name() const;                               // "F# minor"
        bool has (int pitch) const;                              // natural minor / major
    };
    juce::String noteName (int pitch);

    // The melody as it is worked with: starts at a bar line, is a whole number of bars long and repeats.
    struct Melody
    {
        Notes notes;
        int bars = 0;                         // 0 = nothing yet
        int beatsPerBar = 4;
        double beats() const { return bars * beatsPerBar; }
        bool isEmpty() const { return notes.empty(); }
    };
    // Moves it to the bar line and finds the length. A pattern is known already: it starts at 0 and has that many bars.
    Melody tidy (Notes, int beatsPerBar, bool snapToGrid, int patternBars = 0);
    Notes repeated (const Melody&, double beats);

    struct KeyGuess { Key best, second; float confidence = 0.0f; };    // the second one has other notes; confidence: how likely the notes of the best are right, 0..1
    KeyGuess findKey (const Melody&);

    struct Chord
    {
        int root = 0;                         // 0..11
        enum Kind { minor, major, dim } kind = minor;
        int colour = 0;                       // bits above the triad: 1 = seventh, 2 = ninth
        const char* degree = "";              // "VI"
        double start = 0.0, length = 4.0;
        juce::String name (const Key&) const;
        std::vector<int> pitchClasses (const Key&) const;   // the root first
    };
    using Chords = std::vector<Chord>;

    enum class Genre { trap, drill, plugg, phonk, rnb, lofi, pop, house };
    constexpr int numGenres = 8;
    Genre guessGenre (double bpm);

    enum Part { chordPart, bassPart, secondPart, kickPart, snarePart, hatPart, openPart, percPart, numParts };
    constexpr int numTuned = 3;                        // the parts before the drums
    inline bool isDrum (int part) { return part >= numTuned; }

    // What the user chose. Every number counts variants from the best one on.
    struct Choice
    {
        Key key;
        Genre genre = Genre::trap;
        int harmony = 0;                               // which chords
        std::array<int, numParts> variant {};          // how a part plays
        std::array<float, numParts> density { 0.35f, 0.45f, 0.4f, 0.4f, 0.3f, 0.45f, 0.3f, 0.3f };   // 0 calm .. 1 busy
        juce::StringArray own;                         // chords the melody was written over, one degree per bar: they are offered first
        int bars = 4;                                  // how long drums without a melody are
        bool operator== (const Choice& o) const { return key == o.key && genre == o.genre && harmony == o.harmony && variant == o.variant && density == o.density && own == o.own && bars == o.bars; }
    };

    struct Song
    {
        Notes melody;                         // repeated to the full length
        double beats = 16.0;
        int beatsPerBar = 4;
        Chords chords;
        std::array<Notes, numParts> parts;
        std::array<const char*, numParts> manner { "", "", "", "", "", "", "", "" };   // id of the way a part plays: "hold", "answer"...
    };

    int numHarmonies (const Melody&, const Choice&);
    Song accompany (const Melody&, const Choice&);
    Song drumsAlone (const Choice&);                   // nothing but a beat
    int numVariants (Genre, Part);

    // how well the chords carry the melody, about -1.5..1 (tests)
    double fitOf (const Notes& melody, const Chords&, int beatsPerBar);
}
