#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

// Plays the sound of a friend's FL inside the plug-in. The same method as site/invite/player.js, which does it in a browser:
// small uncompressed pieces that may come late, twice, in the wrong order or not at all; only as much reserve as the last
// twenty seconds really needed; the speed is corrected by a hair to hold it there.
// push() is called by one network thread, render() by the audio thread. Neither ever waits for the other.
class DirectPlayer
{
public:
    DirectPlayer() : pieces ((size_t) slots), l ((size_t) size), r ((size_t) size), tag ((size_t) size, -1)
    {
        const double pi = juce::MathConstants<double>::pi;
        for (int p = 0; p <= phases; ++p)
        {
            double sum = 0.0, v[taps];
            for (int k = 0; k < taps; ++k)
            {
                const double x = k - 7 - (double) p / phases, w = std::abs (x) >= 8.0 ? 0.0 : 0.42 + 0.5 * std::cos (pi * x / 8.0) + 0.08 * std::cos (2.0 * pi * x / 8.0);
                sum += v[k] = (std::abs (x) < 1e-9 ? 1.0 : std::sin (pi * x) / (pi * x)) * w;
            }
            for (int k = 0; k < taps; ++k) table[(size_t) (p * taps + k)] = (float) (v[k] / sum);
        }
    }

    struct State { float fill = 0.0f; int gaps = 0, lost = 0; bool playing = false; };
    State getState() const { return { fillNow, gaps, lost, isPlaying }; }
    void setVolume (float v) { volume = juce::jlimit (0.0f, 1.0f, v); }
    void clear() { clearing = true; }           // forget what has arrived; the next piece starts afresh

    // ---- network thread: [u32 stream][u32 rate][u32 index of the first frame] then 16-bit stereo, all little endian ----
    void push (const void* data, size_t bytes)
    {
        if (bytes < 16 || bytes > 12 + (size_t) maxFrames * 4 || (bytes - 12) % 4 != 0) return;
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 + n2 == 0) return;                                  // the audio thread is asleep
        auto& p = pieces[(size_t) (n1 > 0 ? s1 : s2)];
        const auto* d = static_cast<const char*> (data);
        p.stream = juce::ByteOrder::littleEndianInt (d);
        p.rate = juce::ByteOrder::littleEndianInt (d + 4);
        p.at = juce::ByteOrder::littleEndianInt (d + 8);
        p.frames = (int) ((bytes - 12) / 4);
        std::memcpy (p.pcm.data(), d + 12, bytes - 12);
        if (p.rate >= 8000 && p.rate <= 100000) fifo.finishedWrite (1);
    }

    // ---- audio thread: adds the sound to the buffer ----
    void render (float* L, float* R, int n, double outRate)
    {
        if (clearing.exchange (false)) { fifo.finishedRead (fifo.getNumReady()); stream = 0; playing = false; pos = 0.0; end = 0; }
        for (int s1, n1, s2, n2;;)
        {
            fifo.prepareToRead (1, s1, n1, s2, n2);
            if (n1 + n2 == 0) break;
            take (pieces[(size_t) (n1 > 0 ? s1 : s2)]);
            fifo.finishedRead (1);
        }
        const double sr = rate, plain = sr / outRate, step = plain * (1.0 + trim), block = n * plain;
        double fill = (double) end - pos;
        if (! playing && fill > (margin + 0.012) * sr + block) playing = true;
        if (playing && fill > 0.3 * sr + 2.0 * block) { const double to = (double) end - std::round (0.03 * sr + block); shift += to - pos; pos = to; gain = 0.0f; }
        const float loud = volume;
        for (int i = 0; i < n; ++i)
        {
            float a = lastA, b = lastB;
            if (playing)
            {
                const auto p = (juce::int64) std::floor (pos);
                if (p + 9 >= end) { playing = false; ++gaps; margin = juce::jmin (0.06, margin + 0.004); }
                else
                {
                    if (tag[(size_t) ((p + 8) & mask)] != p + 8) mend (p + 8);
                    const float f = (float) ((pos - (double) p) * phases);
                    const int q = juce::jmin (phases - 1, (int) f);
                    const float t = f - (float) q;
                    const float* w = table.data() + q * taps;
                    a = b = 0.0f;
                    for (int k = 0; k < taps; ++k)
                    {
                        const float c = w[k] + t * (w[taps + k] - w[k]);
                        const auto j = (size_t) ((p - 7 + k) & mask);
                        a += c * l[j];
                        b += c * r[j];
                    }
                    pos += step;
                    shift += step - plain;
                    gain = juce::jmin (1.0f, gain + 0.01f);
                    lastA = a;
                    lastB = b;
                }
            }
            if (! playing) { shift -= plain; gain = juce::jmax (0.0f, gain - 0.01f); }
            smooth += 0.004f * (loud - smooth);
            const float g = gain * smooth;
            if (R != nullptr) { L[i] += a * g; R[i] += b * g; } else L[i] += 0.5f * (a + b) * g;
        }
        fill = (double) end - pos;
        fillNow = (float) (fill / sr);
        isPlaying = playing;
        if (! playing) return;
        low = juce::jmin (low, fill + shift);
        high = juce::jmax (high, fill + shift);
        count += n;
        started = juce::jmin (started + n, 1 << 30);
        if (count > outRate / 2.0)
        {
            if (windows == (int) lows.size())
            {
                std::rotate (lows.begin(), lows.begin() + 1, lows.end());
                std::rotate (highs.begin(), highs.begin() + 1, highs.end());
                --windows;
            }
            lows[(size_t) windows] = low;
            highs[(size_t) windows++] = high;
            low = std::numeric_limits<double>::max();
            high = -low;
            // Even the earliest pieces wait longer than before: not the network but this DAW stood still. What was before no longer counts.
            if (windows > 2 && juce::jmin (highs[(size_t) windows - 1], highs[(size_t) windows - 2]) > *std::max_element (highs.begin(), highs.begin() + windows - 2) + 0.012 * sr)
            {
                lows[0] = lows[(size_t) windows - 1];
                highs[0] = highs[(size_t) windows - 1];
                windows = 1;
            }
            count = 0;
            margin = juce::jmax (0.005, margin - (gaps > 0 ? 0.00002 : 0.0002));      // learns fast while nothing went wrong
            double least = lows[0];
            for (int i = 1; i < windows; ++i) least = juce::jmin (least, lows[(size_t) i]);
            const double spare = (least - shift) / sr - margin;
            trim = juce::jlimit (-0.002, started < outRate * 15.0 ? 0.004 : 0.002, spare * 0.15);
            if (spare > 0.012) skip ((int) ((spare - 0.002) * sr));
        }
    }

private:
    static constexpr int taps = 16, phases = 256, size = 1 << 16, slots = 256, maxFrames = 256;
    static constexpr juce::int64 mask = size - 1;
    struct Piece { juce::uint32 stream = 0, rate = 0, at = 0; int frames = 0; std::array<char, (size_t) maxFrames * 4> pcm {}; };

    void take (const Piece& p)
    {
        const auto at = (juce::int64) p.at;
        if (p.stream != stream)
        {
            if (p.stream < stream) return;
            stream = p.stream;
            rate = p.rate;
            end = at;
            pos = (double) at;
            playing = false;
            shift = trim = 0.0;
            low = std::numeric_limits<double>::max();
            high = -low;
            windows = count = started = 0;
        }
        if ((double) (at + p.frames) < pos - 16.0 || tag[(size_t) (at & mask)] == at) return;      // too late, or the second copy
        if ((double) (at + p.frames) - pos > size - 4096) { pos = (double) at; playing = false; }
        for (int i = 0; i < p.frames; ++i)
        {
            const auto j = (size_t) ((at + i) & mask);
            l[j] = (float) (juce::int16) juce::ByteOrder::littleEndianShort (p.pcm.data() + 4 * i) / 32768.0f;
            r[j] = (float) (juce::int16) juce::ByteOrder::littleEndianShort (p.pcm.data() + 4 * i + 2) / 32768.0f;
            tag[j] = at + i;
        }
        end = juce::jmax (end, at + p.frames);
    }

    // Too much in reserve after a hiccup: step forward to a place where the wave looks the same, and blend over
    void skip (int most)
    {
        const auto p = (juce::int64) std::floor (pos);
        if (p + most + 400 >= end) return;
        int best = 0;
        float score = -std::numeric_limits<float>::max();
        for (int lag = juce::jmax (96, most - 2400); lag <= most; lag += 2)
        {
            float c = 0.0f, e = 1.0e-6f;
            for (int i = 0; i < 240; i += 3)
            {
                const auto x = (size_t) ((p + i) & mask), y = (size_t) ((p + lag + i) & mask);
                const float a = l[x] + r[x], b = l[y] + r[y];
                c += a * b;
                e += b * b;
            }
            const float v = c / std::sqrt (e);
            if (v > score) { score = v; best = lag; }
        }
        if (best == 0) return;
        for (auto i = p + best; i < p + best + 264; ++i) if (tag[(size_t) (i & mask)] != i) return;      // a piece is still missing there
        for (int i = -8; i < 256; ++i)
        {
            const float w = i < 0 ? 0.0f : (float) (i + 1) / 257.0f;
            const auto to = (size_t) ((p + best + i) & mask), from = (size_t) ((p + i) & mask);
            for (auto* x : { &l, &r }) (*x)[to] = w * (*x)[to] + (1.0f - w) * (*x)[from];
        }
        pos += best;
        shift += best;
    }

    // A piece never came although later ones did: continue the wave from what was just heard
    void mend (juce::int64 at)
    {
        auto to = at;
        while (to < end && tag[(size_t) (to & mask)] != to) ++to;
        int best = 480;
        float score = -std::numeric_limits<float>::max();
        for (int lag = 96; lag < 1200; lag += 2)
        {
            float c = 0.0f, e = 1.0e-6f;
            for (int i = 1; i <= 160; i += 2)
            {
                const auto x = (size_t) ((at - i) & mask), y = (size_t) ((at - i - lag) & mask);
                const float a = l[x] + r[x], b = l[y] + r[y];
                c += a * b;
                e += b * b;
            }
            const float v = c / std::sqrt (e);
            if (v > score) { score = v; best = lag; }
        }
        const auto blend = juce::jmin ((juce::int64) 64, end - to);
        for (auto i = at; i < to + blend; ++i)
        {
            const float w = i < to ? 1.0f : 1.0f - (float) (i - to + 1) / (float) (blend + 1);
            const auto from = (size_t) ((i - best * (1 + (i - at) / best)) & mask), j = (size_t) (i & mask);
            for (auto* x : { &l, &r }) (*x)[j] = w * (*x)[from] + (i < to ? 0.0f : (1.0f - w) * (*x)[j]);
            if (i < to) tag[j] = i;
        }
        ++lost;
    }

    juce::AbstractFifo fifo { slots };
    std::vector<Piece> pieces;
    std::array<float, (size_t) ((phases + 1) * taps)> table {};
    std::vector<float> l, r;
    std::vector<juce::int64> tag;
    juce::uint32 stream = 0;
    juce::int64 end = 0;
    double rate = 48000.0, pos = 0.0, trim = 0.0, shift = 0.0, margin = 0.008, low = std::numeric_limits<double>::max(), high = -std::numeric_limits<double>::max();
    std::array<double, 40> lows {}, highs {};
    int windows = 0, count = 0, started = 0;
    bool playing = false;
    float gain = 0.0f, smooth = 1.0f, lastA = 0.0f, lastB = 0.0f;
    std::atomic<float> volume { 1.0f }, fillNow { 0.0f };
    std::atomic<int> gaps { 0 }, lost { 0 };
    std::atomic<bool> isPlaying { false }, clearing { false };
};
