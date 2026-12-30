// Offline test: loads a vocal, renders both effects to WAV, checks capture + state
// save/restore, and writes PNG snapshots of both editors.
//   VoxFXTest <input.wav> <outputDir>
#include <juce_audio_utils/juce_audio_utils.h>
#include "RetakeProcessor.h"
#include "InhaleProcessor.h"
#include "VoxEditorBase.h"

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  [ok]   " : "  [FAIL] ") << what << std::endl;
    if (! ok) ++failures;
}

static void setParam (VoxProcessorBase& p, const juce::String& id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static void snapshot (VoxProcessorBase& p, const juce::File& file)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditorIfNeeded());
    ed->setVisible (true);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << "  snapshot -> " << file.getFullPathName() << std::endl;
}

static void save (juce::Component& c, const juce::File& file)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (img, os);
}

// A DAW that plays at 120 BPM, 4/4, from a given song position
struct FakeDaw : public juce::AudioPlayHead
{
    double ppq = 0.0;
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (120.0);
        i.setTimeSignature (TimeSignature { 4, 4 });
        i.setIsPlaying (playing);
        i.setPpqPosition (ppq);
        return i;
    }
    // feeds `audio` through the plug-in as if the song was played over it
    void run (VoxProcessorBase& p, const juce::AudioBuffer<float>& audio, int maxSamples = 1 << 30)
    {
        juce::MidiBuffer midi;
        for (int pos = 0; pos + 512 <= juce::jmin (maxSamples, audio.getNumSamples()); pos += 512)
        {
            juce::AudioBuffer<float> block (2, 512);
            for (int ch = 0; ch < 2; ++ch) block.copyFrom (ch, 0, audio, juce::jmin (ch, audio.getNumChannels() - 1), pos, 512);
            p.processBlock (block, midi);
            if (playing) ppq += 512 / 48000.0 * 2.0;
        }
    }
};

static void click (juce::Component& c, juce::Point<int> pos)
{
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos.toFloat(), juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0,
                              &c, &c, now, pos.toFloat(), now, 1, false);
    c.mouseDown (e);
    c.mouseUp (e);
}

// Walks through the plug-in like a new user: every step must say what to do, and lead to the next one.
template <typename Processor>
static void guidedTour (const juce::String& name, const juce::File& input, const juce::File& out)
{
    std::cout << "== " << name << ": guided tour ==" << std::endl;
    auto shot = [&] (juce::Component& c, const juce::String& id) { save (c, out.getChildFile ("ui_" + name.toLowerCase() + "_" + id + ".png")); };

    Processor p;
    FakeDaw daw;
    p.setPlayHead (&daw);
    p.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> owned (p.createEditor());
    auto& ed = dynamic_cast<VoxEditorBase&> (*owned);
    ed.setVisible (true);
    auto step = [&] { ed.refreshNow(); std::cout << "         " << ed.getStep() + 1 << ": " << ed.getGuideText() << std::endl; return ed.getStep(); };

    check (step() == 0, "opens at step 1");
    shot (ed, "1_empty");
    ed.showHelp();
    shot (ed, "help");
    ed.setVisible (false);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (input));
    juce::AudioBuffer<float> file (2, (int) reader->lengthInSamples);
    reader->read (&file, 0, file.getNumSamples(), 0, true, true);
    juce::AudioBuffer<float> song (2, (int) (file.getNumSamples() * 48000.0 / reader->sampleRate));
    for (int ch = 0; ch < 2; ++ch)
        juce::LinearInterpolator().process (reader->sampleRate / 48000.0, file.getReadPointer (ch), song.getWritePointer (ch), song.getNumSamples());

    owned.reset (p.createEditor());
    auto& ed2 = dynamic_cast<VoxEditorBase&> (*owned);
    auto step2 = [&] { ed2.refreshNow(); std::cout << "         " << ed2.getStep() + 1 << ": " << ed2.getGuideText() << std::endl; return ed2.getStep(); };

    // press Record and stop at once
    p.startCapture();
    p.stopCapture();
    check (step2() == 0 && p.getIssue() == VoxProcessorBase::Issue::nothingCaptured, "empty recording is explained");
    p.startCapture();
    daw.playing = true;
    juce::AudioBuffer<float> silence (2, 48000);
    silence.clear();
    daw.run (p, silence);
    p.stopCapture();
    check (step2() == 0 && p.getIssue() == VoxProcessorBase::Issue::silence, "silent recording is explained");

    // press Record, wait, then Play from bar 5
    p.startCapture();
    daw.playing = false;
    daw.run (p, song, 48000);
    check (step2() == 0 && p.getCapturedSeconds() <= 0.0, "waits for Play");
    shot (ed2, "2_waiting");
    daw.playing = true;
    daw.ppq = 16.0;
    daw.run (p, song);
    step2();
    check (p.getCapturedSeconds() > 1.0, "records while the song plays");
    p.stopCapture();
    daw.playing = false;
    daw.run (p, song, 1024);
    check (step2() == 1, "recording leads to step 2");
    shot (ed2, "3_word");

    const int word = juce::jmin (4, (int) p.getWords().size() - 1);
    click (ed2.getVocalView(), ed2.getVocalView().getWordCentre (word));
    check (p.getCurrentWordIndex() == word, "click selects the word");
    check (p.getPlayKind() == VoxProcessorBase::PlayKind::preview, "and plays the result");
    check (step2() == 2, "word leads to step 3");
    shot (ed2, "4_sound");
    p.stopPlayback();

    p.applyPreset (1);
    p.soundPicked = true;
    check (step2() == 3, "style leads to step 4");
    p.stopPlayback();
    shot (ed2, "5_drag");
    ed2.showPage (1);
    shot (ed2, "6_page2");
    ed2.showPage (2);
    shot (ed2, "7_page3");
    ed2.showPage (0);

    // the clip must put its word exactly where the original word is in the song
    p.renderNow();   // the style above is rendered by a timer in real life
    const auto place = p.getClipPlace();
    check (place.known && place.bar >= 4, "bar is known: " + juce::String (place.bar));
    const auto clip = p.exportResult (out.getChildFile (name.toLowerCase() + "_on_bar.wav"));
    std::unique_ptr<juce::AudioFormatReader> r2 (formats.createReaderFor (clip));
    check (r2 != nullptr && r2->lengthInSamples == place.padSamples + p.getResult().getNumSamples(), "clip starts on the bar line (+" + juce::String (place.padSamples / 48.0, 1) + " ms of silence)");
    const double wordInSong = (16.0 / 2.0 + VoxDSP::findNonSilentRange (song, 48000.0).getStart() / 48000.0 + p.getSelection().getStart() / 48000.0);
    const double wordInClip = (place.bar - 1) * 2.0 + (place.padSamples + p.getWordOffset()) / 48000.0;
    check (std::abs (wordInSong - wordInClip) < 0.002, "word lands on the original: " + juce::String (wordInSong, 4) + " s / " + juce::String (wordInClip, 4) + " s");
    check (step2() == 4, "export finishes the guide");
    shot (ed2, "8_done");

    // state keeps the song position
    juce::MemoryBlock state;
    p.getStateInformation (state);
    Processor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    q.prepareToPlay (48000.0, 512);
    q.setPlayHead (&daw);
    daw.run (q, song, 1024);
    q.renderNow();
    check (q.getClipPlace().known && q.getClipPlace().bar == place.bar, "saved project remembers the bar");

    // recording again: neither Cancel nor a failed take may lose the vocal
    const int kept = p.getSource().getNumSamples();
    p.startCapture();
    check (step2() == 0, "recording again asks for Play");
    p.cancelCapture();
    check (step2() > 0 && p.getSource().getNumSamples() == kept, "Cancel keeps the old vocal");
    p.loadFile (juce::File::getSpecialLocation (juce::File::currentExecutableFile));
    const auto complaint = (step2(), ed2.getGuideText());
    p.playPreview();
    step2();
    check (p.getSource().getNumSamples() == kept && complaint != ed2.getGuideText(), "a bad file is explained and changes nothing");
    p.stopPlayback();

    // the song loops while recording: the position is not trustworthy any more
    p.startCapture();
    daw.playing = true;
    daw.ppq = 16.0;
    daw.run (p, song, 96000);
    daw.ppq = 16.0;
    daw.run (p, song, 96000);
    p.stopCapture();
    check (! p.getClipPlace().known, "looped recording: no bar is promised");

    p.loadDemo();
    check (p.getWords().size() > 2, "example has " + juce::String ((int) p.getWords().size()) + " words");
    p.getBypassParameter()->setValueNotifyingHost (1.0f);
    step2();
    p.getBypassParameter()->setValueNotifyingHost (0.0f);

    // a long recording scrolls
    juce::AudioBuffer<float> longer (2, song.getNumSamples() * 6);
    for (int i = 0; i < 6; ++i)
        for (int ch = 0; ch < 2; ++ch) longer.copyFrom (ch, i * song.getNumSamples(), song, ch, 0, song.getNumSamples());
    p.setSource (longer, 48000.0, "long");
    p.wordPicked = true;
    p.selectWord ((int) p.getWords().size() / 2);
    step2();
    shot (ed2, "9_long");

    VoxSettings::setRussian (false);
    step2();
    shot (ed2, "10_english");
    ed2.showPage (1);
    shot (ed2, "11_english2");
    VoxSettings::setRussian (true);
}

static void pickWord (VoxProcessorBase& p)
{
    // choose the longest word in the first half (a nice clear word)
    const auto& ws = p.getWords();
    int best = 0;
    for (int i = 0; i < (int) ws.size() / 2 + 1 && i < (int) ws.size(); ++i)
        if (ws[(size_t) i].getLength() > ws[(size_t) best].getLength() && ws[(size_t) i].getLength() < p.getSourceRate() * 0.8)
            best = i;
    p.selectWord (best);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::cout << "usage: VoxFXTest <input.wav> <outDir>\n"; return 1; }

    const juce::File input (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    out.createDirectory();
    VoxFade::instant = true;
    guidedTour<RetakeProcessor> ("Retake", input, out);
    guidedTour<InhaleProcessor> ("Inhale", input, out);

    //==============================================================================
    std::cout << "== Retake ==" << std::endl;
    {
        RetakeProcessor p;
        p.prepareToPlay (48000.0, 512);
        p.setManualBpm (141.0);
        check (p.loadFile (input), "load file");
        std::cout << "  status: " << p.getStatus() << std::endl;
        check (p.getWords().size() > 2, "words detected: " + juce::String ((int) p.getWords().size()));
        pickWord (p);
        const auto sel = p.getSelection();
        std::cout << "  word: " << sel.getStart() / p.getSourceRate() << "s - " << sel.getEnd() / p.getSourceRate() << "s" << std::endl;

        p.renderNow();
        const int step = VoxDSP::beatsToSamples (0.25, 141.0, p.getSourceRate());
        check (p.getResult().getNumSamples() == 4 * step + sel.getLength(), "default render length = 4 x 1/16 + word");
        check (p.exportResult (out.getChildFile ("retake_default.wav")).existsAsFile(), "export default");

        setParam (p, "repeats", 4);   // 8
        setParam (p, "rate", 5);      // 1/32
        setParam (p, "fadeIn", 0.8f);
        setParam (p, "pan", 0.7f);
        p.renderNow();
        check (p.exportResult (out.getChildFile ("retake_8x32_fade_pan.wav")).existsAsFile(), "export 8 x 1/32 + fade + pan");

        setParam (p, "repeats", 2);   // 4
        setParam (p, "rate", 3);      // 1/16
        setParam (p, "chorusOn", 1);
        setParam (p, "phoneOn", 1);
        setParam (p, "verbOn", 1);
        p.renderNow();
        check (p.getResultPreRoll() > 0, "the reverse reverb adds pre-roll");
        const float pk = VoxDSP::peak (p.getResult());
        check (pk > 0.05f && pk <= 0.99f, "level sane: peak " + juce::String (pk, 3));
        check (p.exportResult (out.getChildFile ("retake_all_fx.wav")).existsAsFile(), "export with all effects");

        // capture through processBlock (no playhead = standalone behaviour)
        const auto srcCopy = p.getSource();
        p.startCapture();
        juce::MidiBuffer midi;
        for (int pos = 0; pos + 512 <= srcCopy.getNumSamples(); pos += 512)
        {
            juce::AudioBuffer<float> block (2, 512);
            block.copyFrom (0, 0, srcCopy, 0, pos, 512);
            block.copyFrom (1, 0, srcCopy, 1, pos, 512);
            p.processBlock (block, midi);
        }
        p.stopCapture();
        check (p.hasSource() && std::abs (p.getSource().getNumSamples() - srcCopy.getNumSamples()) < 48000,
               "capture recorded " + juce::String (p.getSource().getNumSamples() / 48000.0, 2) + " s");

        // state round trip
        juce::MemoryBlock state;
        p.getStateInformation (state);
        RetakeProcessor p2;
        p2.setStateInformation (state.getData(), (int) state.getSize());
        check (p2.hasSource() && p2.getSource().getNumSamples() == p.getSource().getNumSamples(), "state restore keeps audio ("
               + juce::String ((int) state.getSize() / 1024) + " KB)");
        check (p2.getSelection() == p.getSelection(), "state restore keeps selection");
        check (p2.apvts.getRawParameterValue ("verbOn")->load() > 0.5f, "state restore keeps parameters");

        // factory preset: "Machine Gun" = 16 x 1/32
        p.applyPreset (2);
        p.renderNow();
        const int step32 = VoxDSP::beatsToSamples (0.125, 141.0, p.getSourceRate());
        check (p.getNumPrograms() == 6 && p.getProgramName (2) == "Machine Gun", "presets exposed as programs");
        check (p.getResult().getNumSamples() == 16 * step32 + p.getSelection().getLength(), "preset Machine Gun = 16 x 1/32 + word");

        // bypass: capture is ignored while bypassed
        check (p.getBypassParameter() != nullptr, "host bypass parameter");
        p.getBypassParameter()->setValueNotifyingHost (1.0f);
        const int before = p.getSource().getNumSamples();
        p.startCapture();
        for (int i = 0; i < 20; ++i)
        {
            juce::AudioBuffer<float> block (2, 512);
            block.copyFrom (0, 0, srcCopy, 0, i * 512, 512);
            block.copyFrom (1, 0, srcCopy, 1, i * 512, 512);
            p.processBlock (block, midi);
        }
        p.stopCapture();
        check (p.getSource().getNumSamples() == before, "bypassed plug-in does not capture");
        p.getBypassParameter()->setValueNotifyingHost (0.0f);

        p.applyPreset (4);   // Dreamy Echo for the screenshot
        p.selectWord (0);
        pickWord (p);
        p.renderNow();
        snapshot (p, out.getChildFile ("ui_retake.png"));
    }

    //==============================================================================
    std::cout << "== Inhale ==" << std::endl;
    {
        InhaleProcessor p;
        p.prepareToPlay (48000.0, 512);
        p.setManualBpm (141.0);
        check (p.loadFile (input), "load file");
        pickWord (p);
        p.renderNow();
        const int bar = VoxDSP::beatsToSamples (4.0, 141.0, p.getSourceRate());
        check (p.getResult().getNumSamples() == bar, "riser = exactly 1 bar");
        const auto& r = p.getResult();
        const float first = VoxDSP::peak (r, 0, bar / 4);
        const float last = VoxDSP::peak (r, bar * 3 / 4, bar / 4);
        check (last > first * 2.0f, "swells up towards the word (first quarter " + juce::String (first, 3) + ", last quarter " + juce::String (last, 3) + ")");
        check (p.exportResult (out.getChildFile ("inhale_1bar.wav")).existsAsFile(), "export 1 bar");

        setParam (p, "length", 4);  // 2 bars
        setParam (p, "size", 0.9f);
        setParam (p, "tremOn", 1);
        setParam (p, "tremolo", 0.8f);
        setParam (p, "lowCut", 1);
        p.renderNow();
        check (p.getResult().getNumSamples() == bar * 2, "2 bars length");
        check (p.exportResult (out.getChildFile ("inhale_2bar_trem.wav")).existsAsFile(), "export 2 bars + tremolo + low cut");

        setParam (p, "source", 1);
        setParam (p, "tremOn", 0);
        setParam (p, "lowCut", 0);
        setParam (p, "length", 3);
        p.setIncludeWordInExport (true);
        p.renderNow();
        check (p.getResult().getNumSamples() == bar + p.getSelection().getLength(), "include-word export = swell + word");
        check (p.exportResult (out.getChildFile ("inhale_instrument_with_word.wav")).existsAsFile(), "export instrument + word");
        p.setIncludeWordInExport (false);
        setParam (p, "source", 0);
        setParam (p, "length", 3);
        p.renderNow();
        snapshot (p, out.getChildFile ("ui_inhale.png"));
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "FAILURES: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
