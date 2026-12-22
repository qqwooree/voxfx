#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BeatAnalysis.h"
#include "BeatDownloader.h"

// A loaded beat. Never changes once it exists, so the audio thread can read it freely.
struct Beat
{
    juce::AudioBuffer<float> audio;
    double rate = 48000.0;
    juce::File file;
    juce::String title, author, url;
    BeatInfo info;
    std::vector<float> peaks;              // 800 columns, 0..1
    using Ptr = std::shared_ptr<const Beat>;
};

// Intake: fetches a beat, finds its key, detune and tempo, plays it and hands it to the DAW.
// The sound of the track passes through untouched.
class IntakeProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster,
                        private juce::Thread, private juce::AsyncUpdater
{
public:
    IntakeProcessor();
    ~IntakeProcessor() override;

    // ---- getting a beat ----
    void loadLink (const YouTubeLink&);
    void loadFile (const juce::File&);
    void retry();                              // the last link or file once more
    void cancel();

    enum class Phase { idle, tools, looking, downloading, opening, analysing, saving };
    enum class Issue { none, badLink, offline, tools, unavailable, restricted, live, tooLong, refused, noSound, disk, other, badFile, fileGone };
    struct Status { Phase phase = Phase::idle; float progress = 0.0f; Issue issue = Issue::none; juce::String details; };
    Status getStatus() const;
    void setIssue (Issue);
    bool isBusy() const { return getStatus().phase != Phase::idle; }

    Beat::Ptr getBeat() const { return beat; }
    void unload();

    // ---- what is known about it, with the user's corrections (message thread) ----
    BeatInfo getInfo() const;                  // key / tempo as the user sees them, before "remove detune"
    void setKey (int tonic, bool minor);
    void changeTempo (double factor);          // 0.5 or 2
    bool isKeyChanged() const { return keyChanged; }

    bool removeDetune = false, fromFirstBeat = false;
    void optionsChanged();                     // after changing one of the two: prepares the clip again
    double getSpeed() const;                   // 1 or what "remove detune" does to the speed
    double getBpm() const { return getInfo().bpm * getSpeed(); }
    double getHostBpm() const { return hostBpm; }
    bool listened = false, exported = false;

    // ---- the file for the playlist ----
    bool isClipReady() const { return clipFile.existsAsFile() && ! clipBusy; }
    juce::File getClip() const { return clipFile; }

    // ---- playing ----
    void play (double fromSeconds);
    void stop();
    bool isPlaying() const { return playing; }
    double getPlayPosition() const;            // seconds in the beat
    void playNote (int midiNote);              // in the tuning of the beat
    std::atomic<bool> click { false };
    int getBlockCounter() const { return blocks; }

    static juce::File getBeatsFolder();
    struct Recent { juce::File file; juce::String title, key; double bpm = 0.0; juce::String author, url; };
    static std::vector<Recent> getRecents();

    // ---- AudioProcessor ----
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Intake"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // tests
    void waitUntilIdle();
    void loadUrlForTest (const juce::String& url);

private:
    struct Task
    {
        enum class Kind { none, link, file, restore, clip } kind = Kind::none;
        juce::String url, title, author;       // title, author: a file that was opened before
        juce::File file;
        std::shared_ptr<Beat> saved;           // restore: everything but the sound
        double speed = 1.0, start = 0.0;       // clip
        juce::String suffix;
    };

    void run() override;
    void handleAsyncUpdate() override;
    void startTask (const Task&);
    void finish (std::shared_ptr<Beat>, Issue, const juce::String& details = {});
    void report (Phase, float);
    void doLoad (const Task&);
    void doClip (const Task&, Beat::Ptr);
    void setBeat (Beat::Ptr);
    static void remember (const Beat&, const juce::String& key, double bpm);

    juce::CriticalSection lock;                // status, queue, results
    Task queued, last;
    Status status;
    std::shared_ptr<Beat> loaded;
    bool hasLoaded = false, hasClip = false, isRestored = false;
    juce::File newClip;
    std::atomic<bool> cancelled { false };
    juce::WaitableEvent wake;

    Beat::Ptr beat;                            // message thread
    juce::SpinLock audioLock;
    Beat::Ptr audible;                         // audio thread
    juce::File clipFile;
    std::atomic<bool> clipBusy { false };

    int userTonic = 0;
    bool userMinor = true, keyChanged = false;
    double tempoFactor = 1.0;

    // audio thread
    double sampleRate = 44100.0;
    std::atomic<double> position { 0.0 }, seekTo { -1.0 }, speed { 1.0 }, clickBpm { 0.0 }, clickStart { 0.0 }, hostBpm { 0.0 };
    std::atomic<bool> playing { false };
    std::atomic<int> blocks { 0 }, noteRequest { -1 };
    std::atomic<double> noteTuning { 1.0 };
    float gain = 0.0f;
    struct Voice { double phase = 0.0, step = 0.0; float level = 0.0f, attack = 0.0f; };
    std::array<Voice, 6> voices;
    int nextVoice = 0;
    double clickPhase = 0.0;
    float clickLevel = 0.0f, clickHz = 1000.0f;
};
