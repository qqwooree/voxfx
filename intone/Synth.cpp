#include "Synth.h"

static float saw (double phase, double step)            // band-limited (polyBLEP), phase 0..1
{
    float v = (float) (2.0 * phase - 1.0);
    if (phase < step)            { const float t = (float) (phase / step);               v -= t + t - t * t - 1.0f; }
    else if (phase > 1.0 - step) { const float t = (float) ((phase - 1.0) / step);       v -= t * t + t + t + 1.0f; }
    return v;
}

void IntoneSynth::prepare (double sampleRate, int blockSize)
{
    rate = sampleRate;
    send.setSize (2, juce::jmax (64, blockSize));
    reverb.setSampleRate (sampleRate);
    reverb.setParameters ({ 0.62f, 0.45f, 1.0f, 0.0f, 1.0f, 0.0f });
    reverb.reset();
    for (auto& v : voices) v = {};
}

void IntoneSynth::noteOn (Sound s, int pitch, float velocity, int offset, int gate)
{
    if (s == bass)                                      // an 808 is alone: the last one makes room
        for (auto& v : voices)
            if (v.on && v.sound == bass && v.fadeOut < 0) v.fadeOut = juce::jmax (0, offset);
    Voice* free = nullptr;
    for (auto& v : voices)
        if (! v.on) { free = &v; break; }
    if (free == nullptr)
    {
        free = &voices[0];
        for (auto& v : voices) if (v.env * v.amp < free->env * free->amp) free = &v;
    }
    auto& v = *free;
    v = {};
    v.on = true;
    v.sound = s;
    v.pitch = pitch;
    v.wait = juce::jmax (0, offset);
    v.held = gate < 0;
    v.gate = gate;
    v.velocity = velocity;
    v.step = 440.0 * std::pow (2.0, (pitch - 69) / 12.0) / rate;
    v.pan = s == chords ? 0.0f : s == second ? 0.22f : s == melody ? -0.08f : 0.0f;
    v.phase[1] = (double) ((++counter * 37) % 100) / 100.0;
    v.phase[2] = (double) ((counter * 61) % 100) / 100.0;
    v.env = 1.0f;
    v.tone = 1.0f;
}

void IntoneSynth::noteOff (Sound s, int pitch, int offset)
{
    for (auto& v : voices)
        if (v.on && v.held && v.sound == s && v.pitch == pitch) { v.held = false; v.gate = juce::jmax (0, offset - v.wait); }
}

void IntoneSynth::releaseAll()
{
    for (auto& v : voices)
    {
        if (v.on && v.wait > 0) v.on = false;
        v.held = false;
        v.gate = 0;
    }
}

void IntoneSynth::renderVoice (Voice& v, float* l, float* r, float* sendL, float* sendR, int count)
{
    int i = 0;
    if (v.wait > 0)
    {
        i = juce::jmin (count, v.wait);
        v.wait -= i;
        if (v.fadeOut >= 0) v.fadeOut = juce::jmax (0, v.fadeOut - i);
    }
    const float sr = (float) rate;
    const auto perSecond = [sr] (float seconds) { return std::exp (-1.0f / (seconds * sr)); };
    struct Shape { float attack, decay, sustain, release, tone, level, room; };
    static const Shape shapes[numSounds] = { { 0.002f, 0.55f, 0.28f, 0.22f, 0.16f, 0.24f, 0.30f },
                                             { 0.012f, 1.60f, 0.62f, 0.30f, 0.45f, 0.105f, 0.26f },
                                             { 0.002f, 1.30f, 0.45f, 0.05f, 0.028f, 0.50f, 0.0f },
                                             { 0.018f, 1.10f, 0.55f, 0.28f, 0.30f, 0.17f, 0.42f } };
    const auto& s = shapes[v.sound];
    const float rise = 1.0f / (s.attack * sr), fall = perSecond (s.decay), end = perSecond (s.release), toneFall = perSecond (s.tone), cut = 1.0f / (0.006f * sr);
    const float gain = 0.5f * s.level * (0.35f + 0.65f * v.velocity) * std::sqrt (0.5f) * 1.2f;
    const float gl = gain * (1.0f - v.pan), gr = gain * (1.0f + v.pan);
    constexpr double turn = juce::MathConstants<double>::twoPi;
    for (; i < count; ++i)
    {
        if (! v.held && v.gate-- <= 0) v.released = true;
        if (v.released) v.env *= end;
        else v.env = s.sustain + (v.env - s.sustain) * fall;
        v.amp = juce::jmin (1.0f, v.amp + rise);
        v.tone *= toneFall;
        ++v.age;
        float a = v.env * v.amp, left = 0.0f, right = 0.0f;
        if (v.fadeOut >= 0 && --v.fadeOut < 0) { v.fadeOut = 0; v.velocity -= cut; if (v.velocity <= 0.0f) { v.on = false; return; } a *= v.velocity; }
        switch (v.sound)
        {
            case melody:                                // a struck bell with a woody body
            {
                const double p = v.phase[0] * turn;
                const float m = std::sin ((float) (p * 3.0)) * (0.25f + 1.5f * v.tone);
                left = right = std::sin ((float) p + m * 0.55f) + 0.22f * std::sin ((float) (p * 2.0));
                break;
            }
            case chords:                                // two saws behind a soft filter
            {
                const double d = v.step * 0.0032;
                v.phase[1] += v.step + d; v.phase[1] -= std::floor (v.phase[1]);
                v.phase[2] += v.step - d; v.phase[2] -= std::floor (v.phase[2]);
                const float x = saw (v.phase[1], v.step + d), y = saw (v.phase[2], v.step - d), body = std::sin ((float) (v.phase[0] * turn)) * 0.7f;
                const float hz = 420.0f + 1500.0f * v.tone * (0.4f + 0.6f * v.velocity) + 1.2f * (float) (v.step * rate);
                const float k = 1.0f - std::exp (-6.2832f * hz / sr);
                v.low[0] += k * (x - v.low[0]); v.low[1] += k * (v.low[0] - v.low[1]);
                v.low[2] += k * (y - v.low[2]); v.low[3] += k * (v.low[2] - v.low[3]);
                left = v.low[1] * 1.25f + v.low[3] * 0.55f + body;
                right = v.low[3] * 1.25f + v.low[1] * 0.55f + body;
                break;
            }
            case bass:                                  // a sine that drops into its note, driven a little
            {
                v.phase[1] += v.step * (1.0 + 2.4 * v.tone * v.tone);
                v.phase[1] -= std::floor (v.phase[1]);
                const float x = std::sin ((float) (v.phase[1] * turn));
                left = right = std::tanh (x * 2.1f + 0.12f) * 0.86f;
                break;
            }
            default:                                    // a breathy lead with a slow vibrato
            {
                const float t = (float) v.age / sr, vib = juce::jmin (1.0f, juce::jmax (0.0f, t - 0.25f) * 2.0f) * 0.0045f * std::sin (t * 32.0f);
                v.phase[1] += v.step * (1.0 + vib); v.phase[1] -= std::floor (v.phase[1]);
                const double p = v.phase[1] * turn;
                left = right = std::sin ((float) p) + (0.10f + 0.35f * v.tone) * std::sin ((float) (p * 2.0)) + (0.06f + 0.2f * v.tone) * std::sin ((float) (p * 3.0));
                break;
            }
        }
        v.phase[0] += v.step; v.phase[0] -= std::floor (v.phase[0]);
        left *= a * gl; right *= a * gr;
        l[i] += left; r[i] += right;
        sendL[i] += left * s.room; sendR[i] += right * s.room;
        if (v.released && v.env < 1.0e-4f) { v.on = false; return; }
    }
}

void IntoneSynth::render (juce::AudioBuffer<float>& out, int start, int count)
{
    while (count > 0)
    {
        const int n = juce::jmin (count, send.getNumSamples());
        send.clear();
        float* l = out.getWritePointer (0, start);
        float* r = out.getNumChannels() > 1 ? out.getWritePointer (1, start) : nullptr;
        // dry into a scratch of its own, so that every part can fade when it is switched on or off
        for (int s = 0; s < numSounds; ++s)
        {
            float dryL[64], dryR[64], wetL[64], wetR[64];
            bool any = false;
            for (auto& v : voices) any = any || (v.on && v.sound == s);
            const float target = levels[(size_t) s], k = 1.0f - std::exp (-1.0f / (0.015f * (float) rate));
            if (! any) { smooth[(size_t) s] = target; continue; }
            for (int at = 0; at < n; at += 64)
            {
                const int m = juce::jmin (64, n - at);
                for (auto* b : { dryL, dryR, wetL, wetR }) juce::FloatVectorOperations::clear (b, 64);
                for (auto& v : voices) if (v.on && v.sound == s) renderVoice (v, dryL, dryR, wetL, wetR, m);
                for (int i = 0; i < m; ++i)
                {
                    const float g = smooth[(size_t) s] += k * (target - smooth[(size_t) s]);
                    if (r != nullptr) { l[at + i] += dryL[i] * g; r[at + i] += dryR[i] * g; }
                    else l[at + i] += (dryL[i] + dryR[i]) * 0.5f * g;
                    send.addSample (0, at + i, wetL[i] * g);
                    send.addSample (1, at + i, wetR[i] * g);
                }
            }
        }
        reverb.processStereo (send.getWritePointer (0), send.getWritePointer (1), n);
        if (r != nullptr)
        {
            juce::FloatVectorOperations::add (l, send.getReadPointer (0), n);
            juce::FloatVectorOperations::add (r, send.getReadPointer (1), n);
        }
        else
            for (int i = 0; i < n; ++i) l[i] += 0.5f * (send.getSample (0, i) + send.getSample (1, i));
        start += n;
        count -= n;
    }
}
