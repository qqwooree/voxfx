#include "InhaleProcessor.h"
#include "InhaleEditor.h"

const juce::StringArray InhaleProcessor::sourceChoices   { "VOCAL", "INSTRUMENT" };
const juce::StringArray InhaleProcessor::lengthChoices   { "1/2 BEAT", "1 BEAT", "2 BEATS", "1 BAR", "2 BARS", "4 BARS" };
const juce::StringArray InhaleProcessor::tremRateChoices { "1/4", "1/8", "1/16", "1/32" };

juce::AudioProcessorValueTreeState::ParameterLayout InhaleProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto unit = NormalisableRange<float> (0.0f, 1.0f, 0.001f);
    auto percent = [] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; };

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "source", 1 }, "Source", sourceChoices, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length", lengthChoices, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "size", 1 }, "Size", unit, 0.65f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone", unit, 0.5f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width", NormalisableRange<float> (0.0f, 2.0f, 0.001f), 1.4f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "tremOn", 1 }, "Tremolo On", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tremolo", 1 }, "Tremolo Depth", unit, 0.3f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tremRate", 1 }, "Tremolo Rate", tremRateChoices, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "lowCut", 1 }, "Low Cut", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lowCutFreq", 1 }, "Low Cut Freq",
                                                  NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f), 120.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                  {
                                                      return String (roundToInt (v)) + " Hz";
                                                  })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                  {
                                                      return (v > 0.04f ? "+" : "") + String (v, 1) + " dB";
                                                  })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

InhaleProcessor::InhaleProcessor() : VoxProcessorBase (createLayout(), "Inhale")
{
    // choice parameters take the index, switches 0 / 1
    presets = {
        { "Init",           { { "length", 3 }, { "size", 0.65f }, { "tone", 0.5f }, { "width", 1.4f }, { "tremOn", 1 }, { "tremolo", 0.3f },
                              { "tremRate", 1 }, { "lowCut", 1 }, { "lowCutFreq", 120.0f }, { "output", 0.0f } },
          "Базовый", "Вдох на такт с лёгкой пульсацией", "One bar with a light pulse" },
        { "Soft Rise",      { { "length", 3 }, { "size", 0.5f }, { "tone", 0.45f }, { "width", 1.2f }, { "tremOn", 0 },
                              { "lowCut", 1 }, { "lowCutFreq", 150.0f }, { "output", 0.0f } },
          "Мягкий", "Тихий ровный подъём", "A quiet, even rise" },
        { "Huge Swell",     { { "length", 4 }, { "size", 0.95f }, { "tone", 0.6f }, { "width", 1.8f }, { "tremOn", 0 },
                              { "lowCut", 1 }, { "lowCutFreq", 200.0f }, { "output", 0.0f } },
          "Огромный", "Большой вдох на два такта", "A huge two-bar swell" },
        { "Dark Ghost",     { { "length", 3 }, { "size", 0.8f }, { "tone", 0.15f }, { "width", 1.5f }, { "tremOn", 1 }, { "tremolo", 0.25f },
                              { "tremRate", 1 }, { "lowCut", 1 }, { "lowCutFreq", 90.0f }, { "output", 0.0f } },
          "Тёмный", "Глухой и таинственный", "Dark and ghostly" },
        { "Pulse Riser",    { { "length", 3 }, { "size", 0.7f }, { "tone", 0.6f }, { "width", 1.4f }, { "tremOn", 1 }, { "tremolo", 0.7f },
                              { "tremRate", 2 }, { "lowCut", 1 }, { "lowCutFreq", 250.0f }, { "output", 0.0f } },
          "Пульс", "Нарастает толчками в ритм", "Rises in pulses, in time" },
        { "Tight Pre-verb", { { "length", 1 }, { "size", 0.35f }, { "tone", 0.55f }, { "width", 1.0f }, { "tremOn", 0 },
                              { "lowCut", 1 }, { "lowCutFreq", 300.0f }, { "output", 0.0f } },
          "Короткий", "Быстрый вдох на одну долю", "A quick one-beat breath" },
    };
}

juce::AudioProcessorEditor* InhaleProcessor::createEditor() { return new InhaleEditor (*this); }

double InhaleProcessor::lengthInBeats (int index) const
{
    const double bar = getBeatsPerBar();
    switch (index)
    {
        case 0: return 0.5;
        case 1: return 1.0;
        case 2: return 2.0;
        case 3: return bar;
        case 4: return bar * 2.0;
        case 5: return bar * 4.0;
        default: return bar;
    }
}

//==============================================================================
juce::AudioBuffer<float> InhaleProcessor::renderEffect (const juce::AudioBuffer<float>& word, double sr,
                                                       int& preRoll, juce::AudioBuffer<float>& previewOut)
{
    const bool vocal = getChoice ("source") == 0;
    const float size = getParam ("size");
    const float tone = getParam ("tone");
    const double bpm = getBpm();
    const int L = VoxDSP::beatsToSamples (lengthInBeats (getChoice ("length")), bpm, sr);
    const float outGain = juce::Decibels::decibelsToGain (getParam ("output"));

    // ---- reverb input ----
    juce::AudioBuffer<float> input (word);
    if (vocal)
        VoxDSP::filter (input, sr, VoxDSP::Biquad::Type::highPass, 140.0, 0.7071);   // keep the swell airy
    VoxDSP::fadeOut (input, input.getNumSamples(), (int) (0.004 * sr));

    VoxDSP::ReverbSettings rs;
    rs.rt60Seconds = (0.5f + std::pow (size, 1.4f) * 11.5f) * (vocal ? 1.0f : 1.15f);
    rs.roomScale = 0.6f + size * 1.2f;
    rs.damping = 0.1f + (1.0f - tone) * 0.6f;
    rs.diffusion = vocal ? 0.75f : 0.6f;
    rs.preDelayMs = vocal ? 8.0f : 0.0f;

    auto wet = VoxDSP::reverseReverb (input, sr, L, rs);

    // keep only the swell that leads INTO the word
    juce::AudioBuffer<float> swell (2, L);
    swell.copyFrom (0, 0, wet, 0, 0, L);
    swell.copyFrom (1, 0, wet, 1, 0, L);

    // ---- tone / low cut / width ----
    VoxDSP::filter (swell, sr, VoxDSP::Biquad::Type::lowPass, 1200.0 * std::pow (15.0, (double) tone), 0.7071);
    VoxDSP::filter (swell, sr, VoxDSP::Biquad::Type::highPass, 40.0 + 220.0 * tone, 0.7071);
    if (getBool ("lowCut"))
        VoxDSP::filter (swell, sr, VoxDSP::Biquad::Type::highPass, (double) getParam ("lowCutFreq"), 0.7071, 0.0, 2);
    VoxDSP::stereoWidth (swell, getParam ("width"));

    // ---- tremolo (synced, phase-locked so the last cycle peaks on the word) ----
    if (getBool ("tremOn") && getParam ("tremolo") > 0.0001f)
    {
        static const double divs[] = { 1.0, 0.5, 0.25, 0.125 };
        const double period = divs[juce::jlimit (0, 3, getChoice ("tremRate"))] * 60.0 / bpm * sr;
        const float depth = getParam ("tremolo");
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = swell.getWritePointer (ch);
            for (int i = 0; i < L; ++i)
            {
                const double t = (double) (L - i) / period;
                const float m = 0.5f * (1.0f - (float) std::cos (juce::MathConstants<double>::twoPi * t));
                d[i] *= 1.0f - depth * m;
            }
        }
    }

    // ---- level & envelope ----
    const float wordPeak = juce::jmax (0.05f, VoxDSP::peak (word));
    VoxDSP::normalisePeakTo (swell, wordPeak * 0.9f);
    VoxDSP::fadeIn (swell, 0, juce::jmax ((int) (0.01 * sr), L / 20));
    VoxDSP::fadeOut (swell, L, (int) (0.002 * sr));
    swell.applyGain (outGain);

    preRoll = L;

    // swell followed by the dry word
    auto withWord = [&]
    {
        juce::AudioBuffer<float> b (2, L + word.getNumSamples());
        b.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            b.copyFrom (ch, 0, swell, ch, 0, L);
            b.addFrom (ch, L, word, ch, 0, word.getNumSamples(), outGain);
        }
        return b;
    };

    previewOut = withWord();
    return getIncludeWordInExport() ? withWord() : swell;
}

//==============================================================================
#ifndef VOXFX_TESTS
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new InhaleProcessor();
}
#endif
