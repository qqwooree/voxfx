#include <juce_audio_utils/juce_audio_utils.h>
#include "RetakeProcessor.h"
#include "InhaleProcessor.h"
#include "VoxComponents.h"
static WaveformView* findWave (juce::Component& c)
{
    for (auto* k : c.getChildren()) { if (auto* w = dynamic_cast<WaveformView*> (k)) return w; if (auto* w = findWave (*k)) return w; }
    return nullptr;
}
static void shot (VoxProcessorBase& p, juce::File f, bool out)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    if (auto* w = findWave (*ed)) { w->setMode (out ? WaveformView::Mode::result : WaveformView::Mode::source);
        auto r = ed->getLocalArea (w, w->getLocalBounds()); std::cout << f.getFileName() << " wave " << r.toString() << " of " << ed->getLocalBounds().toString() << "\n"; }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
}
template <class P> static void prep (P& p, const juce::File& in)
{ p.prepareToPlay (48000.0, 512); p.setManualBpm (141.0); p.loadFile (in); p.selectWord (0); }
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File in (argv[1]), out (argv[2]); juce::ignoreUnused (argc);
    { RetakeProcessor p; prep (p, in);
      int k[] = { 0, 2, 3, 4 }; const char* n[] = { "init", "gun", "phone", "dreamy" };
      for (int i = 0; i < 4; ++i) { p.applyPreset (k[i]); p.renderNow(); shot (p, out.getChildFile ("r_" + juce::String (n[i]) + "_src.png"), false);
        shot (p, out.getChildFile ("r_" + juce::String (n[i]) + "_out.png"), true); p.exportResult (out.getChildFile ("r_" + juce::String (n[i]) + ".wav"));
        std::cout << n[i] << " preroll " << p.getResultPreRoll() << " len " << p.getResult().getNumSamples() << "\n"; } }
    { RetakeProcessor p; prep (p, in); p.selectWord (4); p.renderNow(); shot (p, out.getChildFile ("r_none.png"), false); }
    { InhaleProcessor p; prep (p, in); p.selectWord (4); p.renderNow(); shot (p, out.getChildFile ("i_none.png"), false); }
    { InhaleProcessor p; prep (p, in); p.renderNow(); shot (p, out.getChildFile ("i_src.png"), false);
      p.exportResult (out.getChildFile ("i_swell.wav")); shot (p, out.getChildFile ("i_out.png"), true); }
    return 0;
}
