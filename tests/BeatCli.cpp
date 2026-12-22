// Analyses audio files and prints one JSON line per file (compared with other tools by tests/beat_check.py)
#include <juce_audio_formats/juce_audio_formats.h>
#include "BeatAnalysis.h"

int main (int argc, char** argv)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    for (int i = 1; i < argc; ++i)
    {
        std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (argv[i])));
        if (r == nullptr) { std::cout << "{}" << std::endl; continue; }
        juce::AudioBuffer<float> b (2, (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto a = BeatAnalysis::analyse (b, r->sampleRate);
        std::cout << juce::String::formatted ("{\"tonic\":%d,\"minor\":%d,\"kc\":%.2f,\"alt\":%d,\"altMinor\":%d,\"cents\":%.2f,\"tc\":%.2f,\"bpm\":%.3f,\"bc\":%.2f,\"first\":%.3f,\"lufs\":%.2f,\"peak\":%.2f,\"sec\":%.1f,\"ms\":%.0f}",
                                              a.tonic, a.minor ? 1 : 0, a.keyConfidence, a.altTonic, a.altMinor ? 1 : 0, a.cents, a.tuningConfidence, a.bpm, a.tempoConfidence, a.firstBeat, a.lufs, a.peakDb, a.seconds,
                                              juce::Time::getMillisecondCounterHiRes() - t0) << std::endl;
    }
}
