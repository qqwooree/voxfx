// The robot's words through the real plug-ins: sounds and pictures of both windows.   PromoVoice <take.wav> <outDir>
#include <juce_audio_utils/juce_audio_utils.h>
#include "RetakeProcessor.h"
#include "InhaleProcessor.h"
#include "VoxEditorBase.h"
template <class P> static void go (const juce::File& in, const juce::File& out, int word, std::vector<std::pair<int, const char*>> presets, const char* tag)
{
    P p; p.prepareToPlay (48000.0, 512); p.setManualBpm (141.0); p.loadFile (in);
    std::cout << tag << " words"; for (auto w : p.getWords()) std::cout << " " << w.getStart() << "-" << w.getEnd(); std::cout << "\n";
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto* e = dynamic_cast<VoxEditorBase*> (ed.get()); ed->setVisible (true);
    const auto shot = [&] (juce::String n) { e->refreshNow(); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f); auto f = out.getChildFile (n + ".png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); };
    shot (juce::String (tag) + "_pick");
    p.wordPicked = true; if (word < 3) p.selectWord (word); else p.setSelection ({ 108480, 141120 });
    for (auto& [k, n] : presets)
    {
        p.applyPreset (k); p.renderNow(); shot (juce::String (tag) + "_" + n); p.exportResult (out.getChildFile (juce::String (tag) + "_" + n + ".wav"));
        std::cout << tag << " " << n << " preroll " << p.getResultPreRoll() << " len " << p.getResult().getNumSamples() << "\n";
    }
}
int main (int, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; VoxSettings::setRussian (true);
    go<RetakeProcessor> (juce::File (argv[1]), juce::File (argv[2]), 1, { { 0, "base" }, { 2, "gun" }, { 4, "dream" } }, "r");
    go<InhaleProcessor> (juce::File (argv[1]), juce::File (argv[2]), 3, { { 0, "base" } }, "i");
}
