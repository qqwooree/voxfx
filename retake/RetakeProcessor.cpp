#include "RetakeProcessor.h"
#include "RetakeEditor.h"

const juce::StringArray RetakeProcessor::repeatChoices { "2", "3", "4", "6", "8", "12", "16" };
const juce::StringArray RetakeProcessor::rateChoices   { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };

static double rateToBeats (int index)
{
    static const double beats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return beats[juce::jlimit (0, 5, index)];
}

juce::AudioProcessorValueTreeState::ParameterLayout RetakeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = NormalisableRange<float> (0.0f, 1.0f, 0.001f);
    auto percent = [] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; };
    auto decibels = [] (float v, int) { return (v > 0.04f ? "+" : "") + String (v, 1) + " dB"; };

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "repeats", 1 }, "Repeats", repeatChoices, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Rate", rateChoices, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fadeIn", 1 }, "Fade In", pct, 0.35f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pan", 1 }, "Pan", NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                  {
                                                      const int p = roundToInt (std::abs (v) * 100.0f);
                                                      return p == 0 ? String ("C") : String (p) + (v < 0 ? " L" : " R");
                                                  })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Repeats Level", pct, 0.85f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (decibels)));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "chorusOn", 1 }, "Chorus On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "chorusDepth", 1 }, "Chorus Depth", pct, 0.25f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "chorusMix", 1 }, "Chorus Mix", pct, 0.4f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "phoneOn", 1 }, "Phone On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "phoneTone", 1 }, "Phone Tone", pct, 0.5f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                  {
                                                      return String ((1400.0f + 800.0f * v) / 1000.0f, 1) + " kHz";
                                                  })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "phoneMix", 1 }, "Phone Mix", pct, 1.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "verbOn", 1 }, "Reverse Reverb On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "verbSize", 1 }, "Reverse Reverb Size", pct, 0.65f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "verbMix", 1 }, "Reverse Reverb Mix", pct, 0.3f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

RetakeProcessor::RetakeProcessor() : VoxProcessorBase (createLayout(), "Retake")
{
    // choice parameters take the index, switches 0 / 1
    presets = {
        { "Init",          { { "repeats", 2 }, { "rate", 3 }, { "fadeIn", 0.35f }, { "pan", 0.0f }, { "mix", 0.85f }, { "output", 0.0f },
                             { "chorusOn", 0 }, { "chorusDepth", 0.25f }, { "chorusMix", 0.4f },
                             { "phoneOn", 0 }, { "phoneTone", 0.5f }, { "phoneMix", 1.0f },
                             { "verbOn", 0 }, { "verbSize", 0.65f }, { "verbMix", 0.3f } },
          "Базовый", "4 повтора, каждый чуть громче", "4 repeats, each a bit louder" },
        { "Clean Repeat",  { { "repeats", 2 }, { "rate", 1 }, { "fadeIn", 0.0f }, { "pan", 0.0f }, { "mix", 1.0f }, { "output", 0.0f },
                             { "chorusOn", 0 }, { "phoneOn", 0 }, { "verbOn", 0 } },
          "Чёткий", "4 ровных повтора без эффектов", "4 even repeats, no effects" },
        { "Machine Gun",   { { "repeats", 6 }, { "rate", 5 }, { "fadeIn", 0.6f }, { "pan", 0.2f }, { "mix", 0.8f }, { "output", 0.0f },
                             { "chorusOn", 1 }, { "chorusDepth", 0.2f }, { "chorusMix", 0.3f }, { "phoneOn", 0 }, { "verbOn", 0 } },
          "Пулемёт", "16 быстрых повторов подряд", "16 very fast repeats" },
        { "Phone Stutter", { { "repeats", 3 }, { "rate", 3 }, { "fadeIn", 0.3f }, { "pan", 0.0f }, { "mix", 0.9f }, { "output", 0.0f },
                             { "chorusOn", 0 }, { "phoneOn", 1 }, { "phoneTone", 0.4f }, { "phoneMix", 1.0f }, { "verbOn", 0 } },
          "Телефон", "Повторы звучат как из трубки", "Repeats sound like a phone call" },
        { "Dreamy Echo",   { { "repeats", 2 }, { "rate", 2 }, { "fadeIn", 0.5f }, { "pan", 0.3f }, { "mix", 0.75f }, { "output", 0.0f },
                             { "chorusOn", 1 }, { "chorusDepth", 0.5f }, { "chorusMix", 0.5f }, { "phoneOn", 0 },
                             { "verbOn", 1 }, { "verbSize", 0.75f }, { "verbMix", 0.45f } },
          "Мечтательный", "Мягкие повторы с вдохом перед ними", "Soft repeats with a breath before them" },
        { "Wide Bounce",   { { "repeats", 4 }, { "rate", 4 }, { "fadeIn", 0.2f }, { "pan", 0.8f }, { "mix", 0.85f }, { "output", 0.0f },
                             { "chorusOn", 1 }, { "chorusDepth", 0.3f }, { "chorusMix", 0.35f }, { "phoneOn", 0 },
                             { "verbOn", 1 }, { "verbSize", 0.4f }, { "verbMix", 0.25f } },
          "Широкий", "Повторы прыгают влево и вправо", "Repeats jump left and right" },
    };
}

int RetakeProcessor::getRepeats() const { return repeatChoices[getChoice ("repeats")].getIntValue(); }
int RetakeProcessor::getStepSamples() const { return VoxDSP::beatsToSamples (rateToBeats (getChoice ("rate")), getBpm(), getSourceRate()); }

juce::AudioProcessorEditor* RetakeProcessor::createEditor() { return new RetakeEditor (*this); }

//==============================================================================
juce::AudioBuffer<float> RetakeProcessor::renderEffect (const juce::AudioBuffer<float>& word, double sr,
                                                         int& preRoll, juce::AudioBuffer<float>&)
{
    const int repeats = getRepeats();
    const int step = VoxDSP::beatsToSamples (rateToBeats (getChoice ("rate")), getBpm(), sr);
    const int wordLen = word.getNumSamples();
    const int sliceLen = juce::jmin (step, wordLen);
    const float fadeInAmt = getParam ("fadeIn");
    const float pan = getParam ("pan");
    const float level = getParam ("mix");

    const int fadeInSamples = juce::jmax (1, (int) (0.0015 * sr));
    const int fadeOutSamples = juce::jmax (1, juce::jmin (sliceLen / 4, (int) (0.006 * sr)));

    // a single stutter slice: the start of the word, de-clicked
    juce::AudioBuffer<float> slice (2, sliceLen);
    slice.copyFrom (0, 0, word, 0, 0, sliceLen);
    slice.copyFrom (1, 0, word, 1, 0, sliceLen);
    VoxDSP::fadeIn (slice, 0, fadeInSamples);
    if (sliceLen < wordLen)
        VoxDSP::fadeOut (slice, sliceLen, fadeOutSamples);

    const int total = repeats * step + wordLen;
    juce::AudioBuffer<float> out (2, total);
    out.clear();

    auto panGains = [] (float p, float& gl, float& gr)
    {
        // balance law: centre = 0 dB on both sides
        gl = p > 0.0f ? 1.0f - p : 1.0f;
        gr = p < 0.0f ? 1.0f + p : 1.0f;
    };

    for (int i = 0; i < repeats; ++i)
    {
        // Fade In: repeats rise in volume towards the full word
        const float t = repeats > 1 ? (float) i / (float) (repeats - 1) : 1.0f;
        const float gain = juce::jmap (t * t, 1.0f - fadeInAmt, 1.0f) * level;

        // Pan: stutters ping-pong between the sides (amount & starting side from the knob)
        const float p = (i % 2 == 0) ? pan : -pan;
        float gl, gr;
        panGains (p, gl, gr);

        out.addFrom (0, i * step, slice, 0, 0, sliceLen, gain * gl);
        out.addFrom (1, i * step, slice, 1, 0, sliceLen, gain * gr);
    }

    // the complete word at the end
    out.copyFrom (0, repeats * step, word, 0, 0, wordLen);
    out.copyFrom (1, repeats * step, word, 1, 0, wordLen);
    VoxDSP::fadeIn (out, repeats * step, fadeInSamples);

    // ---- effects ----
    if (getBool ("chorusOn"))
        VoxDSP::chorus (out, sr, getParam ("chorusDepth"), getParam ("chorusMix"));

    if (getBool ("phoneOn"))
        VoxDSP::phone (out, sr, getParam ("phoneTone"), getParam ("phoneMix"));

    preRoll = 0;
    if (getBool ("verbOn") && getParam ("verbMix") > 0.0001f)
    {
        const float size = getParam ("verbSize");
        const double beats = size < 0.34f ? 0.5 : (size < 0.67f ? 1.0 : 2.0);
        preRoll = VoxDSP::beatsToSamples (beats, getBpm(), sr);

        VoxDSP::ReverbSettings rs;
        rs.rt60Seconds = 0.6f + std::pow (size, 1.5f) * 6.0f;
        rs.roomScale = 0.7f + size * 0.9f;
        rs.damping = 0.35f;
        rs.diffusion = 0.7f;

        auto wet = VoxDSP::reverseReverb (out, sr, preRoll, rs);
        VoxDSP::filter (wet, sr, VoxDSP::Biquad::Type::highPass, 180.0, 0.7071);
        VoxDSP::normalisePeakTo (wet, juce::jmax (0.05f, VoxDSP::peak (out)) * 0.85f);
        VoxDSP::fadeIn (wet, 0, preRoll / 3);

        juce::AudioBuffer<float> withVerb (2, wet.getNumSamples());
        withVerb.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            withVerb.copyFrom (ch, preRoll, out, ch, 0, out.getNumSamples());
            withVerb.addFrom (ch, 0, wet, ch, 0, wet.getNumSamples(), getParam ("verbMix"));
        }
        out = std::move (withVerb);
    }

    renderedWordOffset = preRoll + repeats * step;

    // ---- output ----
    out.applyGain (juce::Decibels::decibelsToGain (getParam ("output")));
    const float pk = VoxDSP::peak (out);
    if (pk > 0.98f)
        out.applyGain (0.98f / pk);
    return out;
}

//==============================================================================
#ifndef VOXFX_TESTS
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RetakeProcessor();
}
#endif
