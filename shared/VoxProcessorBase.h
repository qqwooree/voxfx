#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "VoxDSP.h"

// Shared engine of both plugins:
//  * CAPTURE – records whatever plays through the track while the DAW is playing
//  * loading audio files (drag & drop / file chooser)
//  * word detection + selection
//  * offline render of the effect (implemented by the subclass)
//  * preview playback through the plugin output
//  * export to WAV + drag & drop into the DAW
class VoxProcessorBase : public juce::AudioProcessor,
                         public juce::ChangeBroadcaster,
                         private juce::Timer,
                         private juce::AudioProcessorValueTreeState::Listener
{
public:
    VoxProcessorBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, const juce::String& productName);
    ~VoxProcessorBase() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    // factory presets are exposed as host programs too
    int getNumPrograms() override { return juce::jmax (1, (int) presets.size()); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override
    {
        return juce::isPositiveAndBelow (index, (int) presets.size()) ? presets[(size_t) index].name : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }
    bool isBypassed() const { auto* p = apvts.getRawParameterValue ("bypass"); return p != nullptr && p->load() > 0.5f; }

    struct Preset
    {
        juce::String name;
        std::vector<std::pair<juce::String, float>> values;   // parameter id -> real value
    };
    const std::vector<Preset>& getPresets() const { return presets; }
    void applyPreset (int index);
    int getCurrentPresetIndex() const { return currentPreset; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;

    // ---- source audio (message thread only) ----
    bool hasSource() const { return source.getNumSamples() > 0; }
    const juce::AudioBuffer<float>& getSource() const { return source; }
    double getSourceRate() const { return sourceRate; }
    void setSource (juce::AudioBuffer<float> buffer, double rate, const juce::String& description);
    bool loadFile (const juce::File& file);
    void clearSource();

    juce::Range<int> getSelection() const { return selection; }
    void setSelection (juce::Range<int> newSelection);
    const std::vector<juce::Range<int>>& getWords() const { return words; }
    int getCurrentWordIndex() const;   // -1 if the selection is not exactly a word
    void selectWord (int index);
    void selectNextWord (int delta);

    // ---- capture ----
    void startCapture();
    void stopCapture();
    bool isCapturing() const { return capturing.load(); }
    double getCapturedSeconds() const;

    // ---- tempo ----
    double getBpm() const;
    int getTimeSigNumerator() const { return timeSigNum.load(); }
    int getTimeSigDenominator() const { return timeSigDen.load(); }
    double getBeatsPerBar() const { return getTimeSigNumerator() * 4.0 / juce::jmax (1, getTimeSigDenominator()); }
    void setManualBpm (double bpm);
    void clearManualBpm();
    bool isBpmManual() const { return manualBpm.load() > 0.0; }
    bool hostProvidesTempo() const { return hostHasTempo.load(); }

    // ---- render ----
    const juce::AudioBuffer<float>& getResult() const { return result; }
    double getResultRate() const { return sourceRate; }
    int getResultPreRoll() const { return resultPreRoll; }   // samples of the result that come BEFORE the word
    void renderNow();

    // ---- playback ----
    enum class PlayKind { none, selection, preview };
    void playSelection();
    void playPreview();
    void stopPlayback();
    PlayKind getPlayKind() const { return playKind.load(); }
    double getPlayPositionSeconds() const { return playPosSeconds.load(); }

    // ---- export ----
    juce::File getRendersFolder() const;
    juce::File exportResult (const juce::File& destination = {});   // returns written file (or {} on failure)

    bool getIncludeWordInExport() const { return includeWordInExport; }
    void setIncludeWordInExport (bool b) { includeWordInExport = b; requestRender(); }

    juce::String getStatus() const { return status; }
    void setStatus (const juce::String& s) { status = s; sendChangeMessage(); }

    void requestRender() { renderPending = true; }

protected:
    std::vector<Preset> presets;
    int currentPreset = 0;

    // Subclass renders its effect from the selected word.
    //   word      – selected audio (stereo)
    //   preRoll   – out: how many samples of the returned buffer come before the word onset
    //   preview   – out: buffer to audition with PREVIEW (may be the same as the returned one)
    virtual juce::AudioBuffer<float> renderEffect (const juce::AudioBuffer<float>& word, double sampleRate,
                                                   int& preRoll, juce::AudioBuffer<float>& previewOut) = 0;

    // Short name used for exported files
    virtual juce::String getExportPrefix() const { return name; }

    float getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    int getChoice (const juce::String& id) const { return (int) std::round (getParam (id)); }
    bool getBool (const juce::String& id) const { return getParam (id) > 0.5f; }

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override { renderPending = true; }

    struct Clip : public juce::ReferenceCountedObject
    {
        using Ptr = juce::ReferenceCountedObjectPtr<Clip>;
        juce::AudioBuffer<float> buffer;
        double rate = 44100.0;
    };
    void startClip (juce::AudioBuffer<float> buffer, PlayKind kind);

    juce::String name;

    // source / result
    juce::AudioBuffer<float> source, result, preview;
    double sourceRate = 44100.0;
    juce::Range<int> selection;
    std::vector<juce::Range<int>> words;
    int resultPreRoll = 0;
    bool includeWordInExport = false;
    juce::String status;
    std::atomic<bool> renderPending { false };

    // capture (written on the audio thread)
    juce::AudioBuffer<float> captureBuffer;
    std::atomic<bool> capturing { false };
    std::atomic<bool> captureShouldFinish { false };
    std::atomic<int> captureWritePos { 0 };
    std::atomic<bool> wasHostPlaying { false };
    static constexpr double maxCaptureSeconds = 90.0;

    // tempo
    std::atomic<double> hostBpm { 120.0 }, manualBpm { 0.0 };
    std::atomic<int> timeSigNum { 4 }, timeSigDen { 4 };
    std::atomic<bool> hostHasTempo { false };
    double currentSampleRate = 44100.0;

    // playback
    juce::SpinLock clipLock;
    Clip::Ptr playingClip;
    double clipPos = 0.0;
    std::atomic<PlayKind> playKind { PlayKind::none };
    std::atomic<double> playPosSeconds { 0.0 };
    std::atomic<bool> clipFinished { false };

    juce::AudioFormatManager formatManager;

    JUCE_DECLARE_WEAK_REFERENCEABLE (VoxProcessorBase)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxProcessorBase)
};
