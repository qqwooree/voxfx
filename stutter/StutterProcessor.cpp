#include "StutterProcessor.h"
#include "StutterEditor.h"

const juce::StringArray StutterProcessor::repeatChoices { "2", "3", "4", "6", "8", "12", "16" };
const juce::StringArray StutterProcessor::rateChoices   { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };

static double rateToBeats (int index)
{
    static const double beats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return beats[juce::jlimit (0, 5, index)];
}

juce::AudioProcessorValueTreeState::ParameterLayout StutterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = NormalisableRange<float> (0.0f, 1.0f, 0.001f);

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "repeats", 1 }, "Repeats", repeatChoices, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Rate", rateChoices, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fadeIn", 1 }, "Fade In", pct, 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pan", 1 }, "Pan", NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "chorusOn", 1 }, "Chorus On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "chorusDepth", 1 }, "Chorus Depth", pct, 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "chorusMix", 1 }, "Chorus Mix", pct, 0.5f));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "phoneOn", 1 }, "Phone On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "phoneTone", 1 }, "Phone Tone", pct, 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "phoneMix", 1 }, "Phone Mix", pct, 1.0f));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "verbOn", 1 }, "Backverb On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "verbSize", 1 }, "Backverb Size", pct, 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "verbMix", 1 }, "Backverb Mix", pct, 0.5f));
    return l;
}

StutterProcessor::StutterProcessor() : VoxProcessorBase (createLayout(), "VoxStutter") {}

juce::AudioProcessorEditor* StutterProcessor::createEditor() { return new StutterEditor (*this); }

//==============================================================================
juce::AudioBuffer<float> StutterProcessor::renderEffect (const juce::AudioBuffer<float>& word, double sr,
                                                         int& preRoll, juce::AudioBuffer<float>&)
{
    const int repeats = repeatChoices[getChoice ("repeats")].getIntValue();
    const int step = VoxDSP::beatsToSamples (rateToBeats (getChoice ("rate")), getBpm(), sr);
    const int wordLen = word.getNumSamples();
    const int sliceLen = juce::jmin (step, wordLen);
    const float fadeInAmt = getParam ("fadeIn");
    const float pan = getParam ("pan");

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
        const float gain = juce::jmap (t * t, 1.0f - fadeInAmt, 1.0f);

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
    return new StutterProcessor();
}
#endif
