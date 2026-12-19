// Offline test: loads a vocal, renders both effects to WAV, checks capture + state
// save/restore, and writes PNG snapshots of both editors.
//   VoxFXTest <input.wav> <outputDir>
#include <juce_audio_utils/juce_audio_utils.h>
#include "RetakeProcessor.h"
#include "InhaleProcessor.h"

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
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << "  snapshot -> " << file.getFullPathName() << std::endl;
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
        check (p.getResultPreRoll() > 0, "backverb adds pre-roll");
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
