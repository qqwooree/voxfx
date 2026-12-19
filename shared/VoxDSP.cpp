#include "VoxDSP.h"
#include <cmath>

namespace VoxDSP
{
//==============================================================================
void Biquad::setup (Type type, double sr, double freq, double q, double gainDb)
{
    freq = juce::jlimit (10.0, sr * 0.49, freq);
    const double w0 = juce::MathConstants<double>::twoPi * freq / sr;
    const double cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * q);
    const double A = std::pow (10.0, gainDb / 40.0);

    double nb0 = 1, nb1 = 0, nb2 = 0, na0 = 1, na1 = 0, na2 = 0;

    switch (type)
    {
        case Type::lowPass:
            nb0 = (1 - cw) / 2; nb1 = 1 - cw; nb2 = (1 - cw) / 2;
            na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha;
            break;
        case Type::highPass:
            nb0 = (1 + cw) / 2; nb1 = -(1 + cw); nb2 = (1 + cw) / 2;
            na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha;
            break;
        case Type::bandPass:
            nb0 = alpha; nb1 = 0; nb2 = -alpha;
            na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha;
            break;
        case Type::peak:
            nb0 = 1 + alpha * A; nb1 = -2 * cw; nb2 = 1 - alpha * A;
            na0 = 1 + alpha / A; na1 = -2 * cw; na2 = 1 - alpha / A;
            break;
        case Type::highShelf:
        {
            const double sq = 2 * std::sqrt (A) * alpha;
            nb0 = A * ((A + 1) + (A - 1) * cw + sq);
            nb1 = -2 * A * ((A - 1) + (A + 1) * cw);
            nb2 = A * ((A + 1) + (A - 1) * cw - sq);
            na0 = (A + 1) - (A - 1) * cw + sq;
            na1 = 2 * ((A - 1) - (A + 1) * cw);
            na2 = (A + 1) - (A - 1) * cw - sq;
            break;
        }
        case Type::lowShelf:
        {
            const double sq = 2 * std::sqrt (A) * alpha;
            nb0 = A * ((A + 1) - (A - 1) * cw + sq);
            nb1 = 2 * A * ((A - 1) - (A + 1) * cw);
            nb2 = A * ((A + 1) - (A - 1) * cw - sq);
            na0 = (A + 1) + (A - 1) * cw + sq;
            na1 = -2 * ((A - 1) + (A + 1) * cw);
            na2 = (A + 1) + (A - 1) * cw - sq;
            break;
        }
    }

    b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
    a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
    reset();
}

void filter (Buffer& buffer, double sr, Biquad::Type type, double freq, double q, double gainDb, int numSections)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int s = 0; s < numSections; ++s)
        {
            Biquad bq;
            bq.setup (type, sr, freq, q, gainDb);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                d[i] = bq.process (d[i]);
        }
    }
}

//==============================================================================
void FDNReverb::prepare (double sr, const ReverbSettings& s)
{
    // Mutually prime-ish delay lengths in ms
    static const float baseMs[numLines] = { 31.7f, 37.3f, 41.9f, 47.1f, 53.3f, 59.1f, 67.3f, 73.9f };
    const float scale = juce::jlimit (0.3f, 2.5f, s.roomScale);
    const float rt60 = juce::jmax (0.05f, s.rt60Seconds);

    for (int i = 0; i < numLines; ++i)
    {
        const int len = juce::jmax (8, (int) std::round (baseMs[i] * scale * 0.001 * sr));
        lines[i].resize (len);
        gains[i] = (float) std::pow (10.0, -3.0 * len / (rt60 * sr));
        lp[i] = 0.0f;
    }

    dampCoef = juce::jlimit (0.0f, 0.95f, s.damping);

    static const float diffMs[numDiffusers] = { 4.7f, 3.6f, 12.7f, 9.3f };
    const float g = juce::jlimit (0.0f, 0.8f, s.diffusion);
    for (int i = 0; i < numDiffusers; ++i)
    {
        diffL[i].d.resize ((int) std::round (diffMs[i] * 0.001 * sr));
        diffR[i].d.resize ((int) std::round (diffMs[i] * 1.13 * 0.001 * sr));
        diffL[i].g = diffR[i].g = g;
    }

    usePreDelay = s.preDelayMs > 0.5f;
    if (usePreDelay)
    {
        preL.resize ((int) std::round (s.preDelayMs * 0.001 * sr));
        preR.resize ((int) std::round (s.preDelayMs * 0.001 * sr));
    }
}

void FDNReverb::process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    constexpr float householder = 2.0f / (float) numLines;
    constexpr float outScale = 0.35f;

    for (int i = 0; i < n; ++i)
    {
        float xl = inL[i], xr = inR[i];

        if (usePreDelay)
        {
            const float dl = preL.read(); preL.writeAndAdvance (xl); xl = dl;
            const float dr = preR.read(); preR.writeAndAdvance (xr); xr = dr;
        }

        for (int k = 0; k < numDiffusers; ++k)
        {
            xl = diffL[k].process (xl);
            xr = diffR[k].process (xr);
        }

        float d[numLines];
        float sum = 0.0f;
        for (int k = 0; k < numLines; ++k)
        {
            float v = lines[k].read();
            lp[k] = v + dampCoef * (lp[k] - v);   // one-pole damping in the loop
            d[k] = lp[k];
            sum += d[k];
        }

        outL[i] = (d[0] - d[2] + d[4] - d[6] + d[1] * 0.5f - d[5] * 0.5f) * outScale;
        outR[i] = (d[1] - d[3] + d[5] - d[7] + d[2] * 0.5f - d[6] * 0.5f) * outScale;

        const float corr = sum * householder;
        for (int k = 0; k < numLines; ++k)
        {
            const float input = (k & 1) ? xr : xl;
            const float fb = (d[k] - corr) * gains[k];
            lines[k].writeAndAdvance (fb + input * 0.5f);
        }
    }
}

//==============================================================================
void reverse (Buffer& b)
{
    b.reverse (0, b.getNumSamples());
}

float peak (const Buffer& b, int start, int num)
{
    if (num < 0) num = b.getNumSamples() - start;
    num = juce::jmin (num, b.getNumSamples() - start);
    if (num <= 0) return 0.0f;
    float p = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        p = juce::jmax (p, b.getMagnitude (ch, start, num));
    return p;
}

void fadeIn (Buffer& b, int start, int length)
{
    length = juce::jmin (length, b.getNumSamples() - start);
    if (length > 0)
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            b.applyGainRamp (ch, start, length, 0.0f, 1.0f);
}

void fadeOut (Buffer& b, int endExclusive, int length)
{
    endExclusive = juce::jmin (endExclusive, b.getNumSamples());
    const int start = juce::jmax (0, endExclusive - length);
    length = endExclusive - start;
    if (length > 0)
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            b.applyGainRamp (ch, start, length, 1.0f, 0.0f);
}

void normalisePeakTo (Buffer& b, float target)
{
    const float p = peak (b);
    if (p > 1.0e-6f)
        b.applyGain (target / p);
}

Buffer toStereo (const Buffer& in)
{
    Buffer out (2, in.getNumSamples());
    if (in.getNumChannels() == 0) { out.clear(); return out; }
    out.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
    out.copyFrom (1, 0, in, juce::jmin (1, in.getNumChannels() - 1), 0, in.getNumSamples());
    return out;
}

//==============================================================================
Buffer reverseReverb (const Buffer& input, double sr, int preRoll, const ReverbSettings& settings)
{
    const int len = input.getNumSamples();
    const int total = len + juce::jmax (0, preRoll);

    // reversed, zero-padded input so the reverb has room to ring out
    Buffer rev (2, total);
    rev.clear();
    auto st = toStereo (input);
    rev.copyFrom (0, 0, st, 0, 0, len);
    rev.copyFrom (1, 0, st, 1, 0, len);
    rev.reverse (0, len);

    Buffer wet (2, total);
    FDNReverb fdn;
    fdn.prepare (sr, settings);
    fdn.process (rev.getReadPointer (0), rev.getReadPointer (1),
                 wet.getWritePointer (0), wet.getWritePointer (1), total);

    // reverse back: tail (which rang out after the reversed input) now leads into the input
    wet.reverse (0, total);
    return wet;
}

//==============================================================================
void chorus (Buffer& b, double sr, float depth, float mix)
{
    if (mix <= 0.0001f) return;
    const int n = b.getNumSamples();
    const int nch = b.getNumChannels();

    const double baseDelay = 0.014 * sr;
    const double modDepth = (0.0015 + 0.0085 * depth) * sr;
    const double rate = 0.6 + 0.9 * depth;
    const int bufLen = (int) (baseDelay + modDepth + 8);

    Buffer dry (b);
    for (int ch = 0; ch < nch; ++ch)
    {
        std::vector<float> ring ((size_t) bufLen, 0.0f);
        int w = 0;
        const auto* in = dry.getReadPointer (ch);
        auto* out = b.getWritePointer (ch);
        const double chPhase = ch == 0 ? 0.0 : 0.25;

        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) w] = in[i];
            float wet = 0.0f;
            for (int v = 0; v < 2; ++v)
            {
                const double ph = (double) i / sr * rate + chPhase + v * 0.5;
                const double del = baseDelay + v * 0.0037 * sr + modDepth * 0.5 * (1.0 + std::sin (juce::MathConstants<double>::twoPi * ph));
                double rp = w - del;
                while (rp < 0) rp += bufLen;
                const int i0 = (int) rp;
                const int i1 = (i0 + 1) % bufLen;
                const float frac = (float) (rp - i0);
                wet += ring[(size_t) i0] + frac * (ring[(size_t) i1] - ring[(size_t) i0]);
            }
            wet *= 0.5f;
            out[i] = in[i] * (1.0f - 0.4f * mix) + wet * mix * 0.9f;
            if (++w >= bufLen) w = 0;
        }
    }
}

void phone (Buffer& b, double sr, float tone, float mix)
{
    if (mix <= 0.0001f) return;
    Buffer wet (b);
    const double hp = 250.0 + 650.0 * tone;
    const double lp = 2000.0 + 3200.0 * tone;
    filter (wet, sr, Biquad::Type::highPass, hp, 0.9, 0.0, 2);
    filter (wet, sr, Biquad::Type::lowPass, lp, 0.9, 0.0, 2);
    filter (wet, sr, Biquad::Type::peak, 1400.0 + 800.0 * tone, 1.2, 5.0);

    const float drive = 2.5f;
    const float norm = 1.0f / std::tanh (drive);
    for (int ch = 0; ch < wet.getNumChannels(); ++ch)
    {
        auto* d = wet.getWritePointer (ch);
        for (int i = 0; i < wet.getNumSamples(); ++i)
            d[i] = std::tanh (d[i] * drive * 1.6f) * norm * 0.7f;
    }

    // match the loudness of the dry signal
    const float dp = peak (b), wp = peak (wet);
    if (wp > 1.0e-6f) wet.applyGain (dp / wp * 0.9f);

    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        b.applyGain (ch, 0, b.getNumSamples(), 1.0f - mix);
        b.addFrom (ch, 0, wet, ch, 0, b.getNumSamples(), mix);
    }
}

void stereoWidth (Buffer& b, float width)
{
    if (b.getNumChannels() < 2) return;
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float m = 0.5f * (l[i] + r[i]);
        const float s = 0.5f * (l[i] - r[i]) * width;
        l[i] = m + s;
        r[i] = m - s;
    }
}

//==============================================================================
static std::vector<float> rmsEnvelopeDb (const Buffer& b, int frame)
{
    const int n = b.getNumSamples();
    const int frames = n / frame + 1;
    std::vector<float> env ((size_t) frames, -120.0f);
    for (int f = 0; f < frames; ++f)
    {
        const int start = f * frame;
        const int num = juce::jmin (frame, n - start);
        if (num <= 0) break;
        double sum = 0.0;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const auto* d = b.getReadPointer (ch, start);
            for (int i = 0; i < num; ++i) sum += (double) d[i] * d[i];
        }
        const double rms = std::sqrt (sum / (num * juce::jmax (1, b.getNumChannels())));
        env[(size_t) f] = (float) juce::Decibels::gainToDecibels (rms, -120.0);
    }
    return env;
}

std::vector<juce::Range<int>> detectWords (const Buffer& b, double sr)
{
    std::vector<juce::Range<int>> words;
    const int n = b.getNumSamples();
    if (n == 0) return words;

    const int frame = juce::jmax (1, (int) (sr * 0.010));
    auto env = rmsEnvelopeDb (b, frame);

    float maxDb = -120.0f;
    for (auto v : env) maxDb = juce::jmax (maxDb, v);
    if (maxDb < -70.0f) return words;

    // adaptive threshold: ~28 dB under the loudest part, but never below -55 dBFS
    const float thr = juce::jmax (-55.0f, maxDb - 28.0f);
    const int minGap = 5;     // frames (50 ms) – shorter gaps are merged
    const int minLen = 6;     // frames (60 ms) – shorter blips are discarded

    int start = -1, lastActive = -1;
    std::vector<std::pair<int, int>> segs;
    for (int f = 0; f < (int) env.size(); ++f)
    {
        if (env[(size_t) f] > thr)
        {
            if (start < 0) start = f;
            else if (f - lastActive > minGap) { segs.push_back ({ start, lastActive }); start = f; }
            lastActive = f;
        }
    }
    if (start >= 0) segs.push_back ({ start, lastActive });

    // split long phrases at clear dips in the envelope (legato vocals, words without silence)
    {
        std::vector<float> sm (env.size());
        for (size_t f = 0; f < env.size(); ++f)
        {
            const size_t lo = f > 0 ? f - 1 : f, hi = juce::jmin (env.size() - 1, f + 1);
            sm[f] = (env[lo] + env[f] + env[hi]) / 3.0f;
        }

        std::vector<std::pair<int, int>> split;
        for (auto& s : segs)
        {
            if (s.second - s.first < 40) { split.push_back (s); continue; }

            int lastCut = s.first;
            bool falling = false;
            float pk = sm[(size_t) s.first], dip = 0.0f;
            int dipIdx = -1;
            for (int f = s.first; f <= s.second; ++f)
            {
                const float v = sm[(size_t) f];
                if (! falling)
                {
                    pk = juce::jmax (pk, v);
                    if (v < pk - 8.0f) { falling = true; dip = v; dipIdx = f; }
                }
                else
                {
                    if (v < dip) { dip = v; dipIdx = f; }
                    if (v > dip + 6.0f)
                    {
                        if (dipIdx - lastCut >= 12 && s.second - dipIdx >= 12)
                        {
                            split.push_back ({ lastCut, dipIdx });
                            lastCut = dipIdx + 1;
                        }
                        falling = false;
                        pk = v;
                    }
                }
            }
            split.push_back ({ lastCut, s.second });
        }
        segs = std::move (split);
    }

    for (auto& s : segs)
    {
        if (s.second - s.first + 1 < minLen) continue;
        const int a = juce::jmax (0, (s.first - 1) * frame);              // 10 ms pre-roll for attack
        const int e = juce::jmin (n, (s.second + 4) * frame);              // 30 ms release tail
        words.push_back ({ a, e });
    }

    // make sure ranges don't overlap
    for (size_t i = 1; i < words.size(); ++i)
        if (words[i].getStart() < words[i - 1].getEnd())
            words[i - 1].setEnd (words[i].getStart());

    return words;
}

juce::Range<int> findNonSilentRange (const Buffer& b, double sr, float thrDb)
{
    const int n = b.getNumSamples();
    const float thr = juce::Decibels::decibelsToGain (thrDb);
    int first = -1, last = -1;
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch) m = juce::jmax (m, std::abs (b.getSample (ch, i)));
        if (m > thr) { if (first < 0) first = i; last = i; }
    }
    if (first < 0) return {};
    const int margin = (int) (0.05 * sr);
    return { juce::jmax (0, first - margin), juce::jmin (n, last + margin) };
}
}
