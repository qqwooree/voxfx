#include "Synth.h"

static float saw (double phase, double step)            // band-limited (polyBLEP), phase 0..1
{
    float v = (float) (2.0 * phase - 1.0);
    if (phase < step)            { const float t = (float) (phase / step);               v -= t + t - t * t - 1.0f; }
    else if (phase > 1.0 - step) { const float t = (float) ((phase - 1.0) / step);       v -= t * t + t + t + 1.0f; }
    return v;
}

void InsongSynth::prepare (double sampleRate, int blockSize)
{
    rate = sampleRate;
    send.setSize (2, juce::jmax (64, blockSize));
    reverb.setSampleRate (sampleRate);
    reverb.setParameters ({ 0.62f, 0.45f, 1.0f, 0.0f, 1.0f, 0.0f });
    reverb.reset();
    for (auto& v : voices) v = {};
}

void InsongSynth::noteOn (Sound s, int pitch, float velocity, int offset, int gate)
{
    if (s == bass || s == hat || s == open)             // an 808 is alone: the last one makes room; a closed hat shuts the open one
        for (auto& v : voices)
            if (v.on && v.sound == (s == bass ? bass : open) && v.fadeOut < 0) v.fadeOut = juce::jmax (0, offset);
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
    v.noise = 0x9e3779b9u * (juce::uint32) (counter | 1);
}

void InsongSynth::noteOff (Sound s, int pitch, int offset)
{
    for (auto& v : voices)
        if (v.on && v.held && v.sound == s && v.pitch == pitch) { v.held = false; v.gate = juce::jmax (0, offset - v.wait); }
}

void InsongSynth::releaseAll()
{
    for (auto& v : voices)
    {
        if (v.on && v.wait > 0) v.on = false;
        v.held = false;
        v.gate = 0;
    }
}

void InsongSynth::renderVoice (Voice& v, float* l, float* r, float* sendL, float* sendR, int count)
{
    int i = 0;
    if (v.wait > 0)
    {
        i = juce::jmin (count, v.wait);
        v.wait -= i;
        if (v.fadeOut >= 0) v.fadeOut = juce::jmax (0, v.fadeOut - i);
    }
    if (v.sound >= kick) { renderDrum (v, l, r, sendL, sendR, i, count); return; }
    const float sr = (float) rate;
    const auto perSecond = [sr] (float seconds) { return std::exp (-1.0f / (seconds * sr)); };
    struct Shape { float attack, decay, sustain, release, tone, level, room; };
    static const Shape shapes[kick] = { { 0.002f, 0.55f, 0.28f, 0.22f, 0.16f, 0.24f, 0.30f },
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

// Short sounds that ring out by themselves
void InsongSynth::renderDrum (Voice& v, float* l, float* r, float* sendL, float* sendR, int i, int count)
{
    const float sr = (float) rate;
    const auto perSecond = [sr] (float seconds) { return std::exp (-1.0f / (seconds * sr)); };
    const auto pole = [sr] (float hz) { return 1.0f - std::exp (-6.2832f * juce::jmin (hz, sr * 0.45f) / sr); };
    constexpr float turn = juce::MathConstants<float>::twoPi;
    enum Kind { bassDrum, snareDrum, clap, closedHat, openHat, rim, bell, shaker, claves } kind =
        v.sound == kick ? bassDrum : v.sound == snare ? (v.pitch == 39 ? clap : snareDrum) : v.sound == hat ? closedHat : v.sound == open ? openHat
        : v.pitch == 56 ? bell : v.pitch == 70 ? shaker : v.pitch == 75 ? claves : rim;
    struct Shape { float decay, tone, level, room; };
    static const Shape shapes[] = { { 0.17f, 0.022f, 0.62f, 0.0f }, { 0.095f, 0.045f, 0.36f, 0.16f }, { 0.085f, 0.0f, 0.52f, 0.22f }, { 0.026f, 0.0f, 0.60f, 0.04f }, { 0.16f, 0.0f, 0.46f, 0.10f },
                                    { 0.022f, 0.006f, 0.30f, 0.20f }, { 0.12f, 0.02f, 0.16f, 0.18f }, { 0.040f, 0.0f, 0.62f, 0.06f }, { 0.030f, 0.0f, 0.24f, 0.22f } };
    const auto& s = shapes[kind];
    const float fall = perSecond (s.decay), toneFall = s.tone > 0.0f ? perSecond (s.tone) : 0.0f, cut = 1.0f / (0.004f * sr), stop = perSecond (0.02f);
    const float gain = s.level * v.velocity * (0.55f + 0.45f * v.velocity), pan = kind == closedHat ? 0.10f : kind == openHat ? 0.14f : kind >= rim ? -0.24f : 0.0f;
    const float high = pole (kind == closedHat || kind == openHat ? 7200.0f : kind == shaker ? 5200.0f : kind == clap ? 900.0f : 1500.0f), low = pole (kind == clap ? 3200.0f : 9000.0f);
    const auto advance = [&v] (int which, double hz, double rateNow) { auto& p = v.phase[which]; p += hz / rateNow; p -= std::floor (p); return (float) p; };
    if (v.age == 0) v.phase[0] = v.phase[1] = v.phase[2] = 0.0;
    for (; i < count; ++i)
    {
        const float seconds = (float) v.age++ / sr;
        if (v.released) v.env *= stop;
        else if (! v.held && v.gate == 0) v.released = true;      // everything was stopped
        v.env *= fall;
        v.tone *= toneFall;
        if (v.fadeOut >= 0 && --v.fadeOut < 0) { v.fadeOut = 0; v.amp += cut; if (v.amp >= 1.0f) { v.on = false; return; } }
        v.noise ^= v.noise << 13; v.noise ^= v.noise >> 17; v.noise ^= v.noise << 5;
        const float white = (float) (juce::int32) v.noise / 2147483648.0f;
        // what is left after two low cuts, then a softer top
        v.low[0] += high * (white - v.low[0]);
        const float once = white - v.low[0];
        v.low[1] += high * (once - v.low[1]);
        v.low[2] += low * (once - v.low[1] - v.low[2]);
        const float hiss = v.low[2];
        float x = 0.0f;
        switch (kind)
        {
            case bassDrum:  x = std::tanh (std::sin (advance (0, 47.0 + 190.0 * v.tone, rate) * turn) * 1.7f) * 0.95f * v.env + 0.25f * hiss * v.tone; break;
            case snareDrum: x = 0.65f * std::sin (advance (0, 178.0 + 60.0 * v.tone, rate) * turn) * std::exp (-seconds / 0.055f) + 1.9f * hiss * v.env; break;
            case clap:
            {
                // four hands, not quite together
                const float hand = std::fmod (seconds, 0.0105f), many = seconds < 0.0315f ? std::exp (-hand / 0.0035f) : std::exp (-(seconds - 0.0315f) / s.decay);
                x = 1.7f * hiss * many;
                break;
            }
            case closedHat:
            case openHat:
            {
                float metal = 0.0f;
                static const double partials[] = { 5170.0, 7430.0 };
                for (int k = 0; k < 2; ++k) metal += advance (k, partials[k], rate) < 0.5f ? 0.5f : -0.5f;
                x = (1.5f * hiss + 0.07f * metal * juce::jmin (1.0f, seconds * 4000.0f)) * v.env;
                break;
            }
            case rim:       x = (std::sin (advance (0, 1720.0, rate) * turn) * 0.7f + std::sin (advance (1, 505.0, rate) * turn) * 0.8f) * v.env + 0.5f * hiss * v.tone; break;
            case bell:
            {
                const float a = std::sin (advance (0, 562.0, rate) * turn), b = std::sin (advance (1, 845.0, rate) * turn);
                x = (std::tanh (a * 2.2f) + std::tanh (b * 2.2f)) * 0.6f * v.env * (0.7f + 0.6f * v.tone);
                break;
            }
            case shaker:    x = 1.5f * hiss * juce::jmin (1.0f, seconds / 0.012f) * v.env; break;
            case claves:    x = std::sin (advance (0, 2480.0, rate) * turn) * v.env; break;
        }
        x *= gain * (v.released ? v.env : 1.0f) * (v.fadeOut >= 0 ? 1.0f - v.amp : 1.0f);
        const float left = x * (1.0f - pan), right = x * (1.0f + pan);
        l[i] += left; r[i] += right;
        sendL[i] += left * s.room; sendR[i] += right * s.room;
        if (v.env < 1.0e-4f || seconds > 1.5f) { v.on = false; return; }
    }
}

void InsongSynth::render (juce::AudioBuffer<float>& out, int start, int count)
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
