#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Offline DSP used to render the stutter / reverse-reverb clips.
// Everything here works on whole buffers on the message thread (never in processBlock).
namespace VoxDSP
{
    using Buffer = juce::AudioBuffer<float>;

    //==============================================================================
    // Simple RBJ biquad (one per channel)
    struct Biquad
    {
        enum class Type { lowPass, highPass, bandPass, peak, highShelf, lowShelf };

        void setup (Type type, double sampleRate, double freq, double q, double gainDb = 0.0);
        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1 = z2 = 0.0f; }

        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    };

    // Applies a filter of the given type to every channel of a buffer (in place).
    void filter (Buffer& buffer, double sampleRate, Biquad::Type type, double freq,
                 double q = 0.7071, double gainDb = 0.0, int numSections = 1);

    //==============================================================================
    // 8-line feedback delay network reverb with RT60 control.
    struct ReverbSettings
    {
        float rt60Seconds = 2.5f;   // decay time
        float roomScale   = 1.0f;   // scales delay lengths (0.5 .. 2)
        float damping     = 0.35f;  // 0 = bright, 1 = very dark tail
        float diffusion   = 0.7f;   // input diffusion amount (0..0.8)
        float preDelayMs  = 0.0f;
    };

    class FDNReverb
    {
    public:
        void prepare (double sampleRate, const ReverbSettings& settings);
        // Wet-only processing. in/out may not alias.
        void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept;

    private:
        static constexpr int numLines = 8;
        static constexpr int numDiffusers = 4;

        struct Delay
        {
            std::vector<float> data;
            int pos = 0;
            void resize (int len) { data.assign ((size_t) juce::jmax (1, len), 0.0f); pos = 0; }
            float read() const noexcept { return data[(size_t) pos]; }
            void writeAndAdvance (float v) noexcept
            {
                data[(size_t) pos] = v;
                if (++pos >= (int) data.size()) pos = 0;
            }
        };

        struct Allpass
        {
            Delay d;
            float g = 0.7f;
            float process (float x) noexcept
            {
                const float z = d.read();
                const float v = x - g * z;
                d.writeAndAdvance (v);
                return z + g * v;
            }
        };

        Delay lines[numLines];
        float gains[numLines] {};
        float lp[numLines] {};
        float dampCoef = 0.3f;
        Allpass diffL[numDiffusers], diffR[numDiffusers];
        Delay preL, preR;
        bool usePreDelay = false;
    };

    //==============================================================================
    // Classic reverse reverb.
    // Reverses `input`, runs it through the reverb (wet only), and reverses the result back.
    // Returned buffer has length preRollSamples + input length:
    //   [0, preRoll)          -> the swell that leads INTO the first sample of the input
    //   [preRoll, end)        -> reverse reverb overlapping the input itself
    Buffer reverseReverb (const Buffer& input, double sampleRate, int preRollSamples, const ReverbSettings& settings);

    //==============================================================================
    void reverse (Buffer& buffer);
    float peak (const Buffer& buffer, int start = 0, int num = -1);
    void fadeIn (Buffer& buffer, int start, int length);
    void fadeOut (Buffer& buffer, int endExclusive, int length);
    void normalisePeakTo (Buffer& buffer, float targetPeak);

    // Ensure a buffer is stereo (mono gets duplicated).
    Buffer toStereo (const Buffer& in);

    // Stereo chorus (two modulated voices per channel). depth/mix 0..1, in place.
    void chorus (Buffer& buffer, double sampleRate, float depth, float mix);

    // Telephone / lo-fi band-pass with drive. tone/mix 0..1, in place.
    void phone (Buffer& buffer, double sampleRate, float tone, float mix);

    // Mid/side width. width 0 = mono, 1 = unchanged, up to 2 = extra wide.
    void stereoWidth (Buffer& buffer, float width);

    //==============================================================================
    // Detects words / phrases in a vocal by its RMS envelope.
    std::vector<juce::Range<int>> detectWords (const Buffer& buffer, double sampleRate);

    // Removes leading / trailing silence (keeps a small margin). Returns the kept range.
    juce::Range<int> findNonSilentRange (const Buffer& buffer, double sampleRate, float thresholdDb = -60.0f);

    // Convert beats to samples.
    inline int beatsToSamples (double beats, double bpm, double sampleRate)
    {
        return juce::jmax (1, juce::roundToInt (beats * 60.0 / juce::jmax (20.0, bpm) * sampleRate));
    }
}
