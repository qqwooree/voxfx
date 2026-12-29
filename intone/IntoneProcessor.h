#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MidiFiles.h"
#include "Music.h"
#include "Synth.h"

// Intone listens to a melody and offers chords, a bass and a second melody for it, as MIDI.
// In FL Studio it lives in the channel rack like any instrument.
class IntoneProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer
{
public:
    IntoneProcessor();
    ~IntoneProcessor() override;

    // ---- the melody (message thread) ----
    enum class Listening { off, waiting, hearing };
    void startListening();
    void finishListening (bool keep);
    Listening getListening() const { return listening; }
    int getNumHeard() const { return heardCount; }
    bool isHearingHost() const { return heardFromHost; }
    music::Notes getHeard() const;                       // what has come in so far, in beats from its first bar

    enum class Issue { none, badFile, noNotes, nothingHeard, disk };
    Issue getIssue() const { return issue; }
    bool loadFile (const juce::File&);
    void loadExample();
    void setMelody (music::Notes, int beatsPerBar, bool snap, const juce::String& name, int patternBars = 0, double projectBeat = -1.0);      // projectBeat: where in the project beat 0 of these notes is
    void clear();
    const music::Melody& getMelody() const { return melody; }
    const juce::String& getMelodyName() const { return melodyName; }

    // ---- what goes with it ----
    const music::Song& getSong() const { return song; }
    const music::Choice& getChoice() const { return choice; }
    const music::KeyGuess& getKeyGuess() const { return guess; }
    bool isKeyChanged() const { return ! (choice.key == guess.best); }
    void setKey (music::Key);
    void setGenre (music::Genre);
    int getNumHarmonies() const { return harmonies; }
    int getNumVariants (music::Part) const;
    void stepHarmony (int by);
    void stepVariant (music::Part, int by);
    void setDensity (music::Part, float);
    bool isOn (music::Part p) const { return on[(size_t) p]; }
    void setOn (music::Part, bool);

    double getBpm() const;                               // of the project, or the one set here
    bool hasHostBpm() const { return hostBpm > 0.0; }
    void setBpm (double);

    // ---- listening ----
    void play();
    void stop();
    bool isPlaying() const { return playing; }
    bool isSounding() const { return playing || (followHost && hostPlaying && ! song.chords.empty()); }
    double getPosition() const { return position; }       // beats in the loop
    void seek (double beat) { seekTo = beat; }
    bool melodyOn = true;                                 // heard while playing here
    std::atomic<bool> followHost { true };
    void setFollowing (bool b) { followHost = b; quietNow = false; sendChangeMessage(); }
    int getBlockCounter() const { return blocks; }
    int getNumStarted() const { return started; }        // notes, for the tests
    bool listened = false, exported = false;

    // ---- the files ----
    static juce::File getFolder();
    juce::File writeFile (int part);                      // a music::Part, or -1 for everything that is on
    juce::String describeFile (int part) const;
    void taken (int part);                                // it was dragged away
    bool isQuietNow() const { return quietNow; }          // the project plays the notes itself now

    // ---- AudioProcessor ----
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Intone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void pollNow() { timerCallback(); }                   // tests

private:
    void timerCallback() override;
    void rebuild();                                       // after any change of melody or choice
    void resetVariants();

    // ---- message thread ----
    music::Melody melody;
    juce::String melodyName;
    music::KeyGuess guess;
    music::Choice choice;
    music::Song song;
    int harmonies = 0;
    std::array<bool, music::numParts> on { true, true, true };
    bool genreChosen = false, quietNow = false;
    double ownBpm = 140.0;
    Issue issue = Issue::none;

    // ---- the loop for the audio thread: never changes once it is handed over ----
    struct Loop
    {
        struct Event { double start, length; int pitch; float velocity; IntoneSynth::Sound sound; };
        std::vector<Event> events;                        // by start
        double beats = 0.0;
    };
    std::shared_ptr<const Loop> loop, retired;
    juce::SpinLock loopLock;
    double playLoop (const Loop&, double from, double beats, double samplesPerBeat, bool withMelody);      // returns where it stopped

    IntoneSynth synth;
    std::atomic<bool> playing { false }, hostPlaying { false }, silence { false }, melodyAudible { true };
    std::array<std::atomic<bool>, music::numParts> partAudible;
    std::atomic<double> position { 0.0 }, seekTo { -1.0 }, hostBpm { 0.0 }, sharedBpm { 140.0 }, phase { 0.0 };      // phase: where in the project the loop begins
    std::atomic<int> started { 0 }, blocks { 0 }, hostMetre { 4 };
    double sampleRate = 44100.0, expectedPpq = -1.0;
    bool wasSounding = false;

    // ---- catching a melody: the audio thread writes, the message thread reads up to heardCount ----
    struct Heard { double start; std::atomic<double> end; int pitch; float velocity; };
    static constexpr int maxHeard = 4096;
    std::unique_ptr<Heard[]> heard { new Heard[maxHeard] };
    std::atomic<int> heardCount { 0 };
    std::atomic<Listening> listening { Listening::off };
    std::atomic<bool> heardFromHost { false }, heardEnough { false };
    std::atomic<double> heardOrigin { 0.0 };              // beat where the first bar starts
    std::atomic<double> patternStart { -1.0 }, patternEnd { -1.0 };      // known once the project has jumped back
    double armedAt = -1.0;                                // the project was here when the listening began
    bool secondRound = false;
    double clock = 0.0, lastHeard = 0.0;                  // beats, when the host stands still
    std::array<int, 128> openKeys;
    void hear (const juce::MidiMessage&, double beat);
    void closeOpenKeys (double beat);
};
