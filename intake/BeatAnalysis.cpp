#include "BeatAnalysis.h"

juce::String BeatInfo::noteName (int pc, bool flats)
{
    static const char* sharp[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* flat[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    return (flats ? flat : sharp)[((pc % 12) + 12) % 12];
}

juce::String BeatInfo::keyName (bool flats) const { return noteName (tonic, flats) + (minor ? " minor" : " major"); }

juce::String BeatInfo::camelot (int t, bool isMinor)
{
    const int major = isMinor ? (t + 3) % 12 : t;           // relative major
    const int n = (major * 7 + 7) % 12 + 1;                 // C major = 8B, one step per fifth
    return juce::String (n) + (isMinor ? "A" : "B");
}

bool BeatInfo::isInScale (int pc) const
{
    static const int maj[] = { 0, 2, 4, 5, 7, 9, 11 }, min[] = { 0, 2, 3, 5, 7, 8, 10 };
    const int d = (((pc - tonic) % 12) + 12) % 12;
    for (int s : minor ? min : maj)
        if (s == d) return true;
    return false;
}

namespace
{
using Vec = std::vector<float>;

// Mono, low-passed and decimated by an integer factor
Vec decimate (const juce::AudioBuffer<float>& b, int factor)
{
    const int n = b.getNumSamples(), half = 12 * factor, taps = 2 * half + 1;
    Vec h ((size_t) taps);
    float sum = 0.0f;
    for (int i = 0; i < taps; ++i)
    {
        const double x = (i - half) * 0.92 / factor;
        const double sinc = std::abs (x) < 1.0e-9 ? 1.0 : std::sin (juce::MathConstants<double>::pi * x) / (juce::MathConstants<double>::pi * x);
        h[(size_t) i] = (float) (sinc * (0.42 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / (taps - 1)) + 0.08 * std::cos (2.0 * juce::MathConstants<double>::twoPi * i / (taps - 1))));
        sum += h[(size_t) i];
    }
    for (auto& v : h) v /= sum;

    Vec mono ((size_t) (n + taps), 0.0f);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        juce::FloatVectorOperations::addWithMultiply (mono.data() + half, b.getReadPointer (ch), 1.0f / (float) b.getNumChannels(), n);
    Vec out ((size_t) (n / factor));
    for (size_t i = 0; i < out.size(); ++i)
    {
        const float* x = mono.data() + i * (size_t) factor;
        float s = 0.0f;
        for (int k = 0; k < taps; ++k) s += x[k] * h[(size_t) k];
        out[i] = s;
    }
    return out;
}

struct Peak { float hz, amp; };

//==============================================================================
// Steady spectral peaks of every frame: the notes, without most of the drums
struct Harmony
{
    std::vector<std::vector<Peak>> frames;

    bool run (const Vec& x, double sr, const std::function<bool (float)>& progress)
    {
        const int order = 12, size = 1 << order, hop = size / 4;
        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);
        Vec buf ((size_t) size * 2), mag ((size_t) size / 2);
        std::vector<Peak> last;
        const int total = (int) x.size();
        const float binHz = (float) (sr / size);
        const int lo = juce::jmax (3, (int) (45.0f / binHz)), hi = juce::jmin (size / 2 - 3, (int) (2600.0f / binHz));

        for (int pos = 0; pos + size <= total; pos += hop)
        {
            if (progress != nullptr && ! progress ((float) pos / (float) total)) return false;
            std::copy (x.begin() + pos, x.begin() + pos + size, buf.begin());
            std::fill (buf.begin() + size, buf.end(), 0.0f);
            window.multiplyWithWindowingTable (buf.data(), (size_t) size);
            fft.performFrequencyOnlyForwardTransform (buf.data(), true);
            std::copy (buf.begin(), buf.begin() + size / 2, mag.begin());

            float top = 0.0f;
            for (int i = lo; i < hi; ++i) top = juce::jmax (top, mag[(size_t) i]);
            std::vector<Peak> now;
            if (top > 1.0e-3f)
                for (int i = lo; i < hi; ++i)
                {
                    const float m = mag[(size_t) i];
                    if (m < top * 0.006f || m <= mag[(size_t) i - 1] || m < mag[(size_t) i + 1]) continue;
                    // stands clear of its surroundings: a note, not noise
                    float around = 0.0f;
                    for (int k = 6; k <= 12; ++k)
                        around += (i - k > 0 ? mag[(size_t) (i - k)] : 0.0f) + (i + k < size / 2 ? mag[(size_t) (i + k)] : 0.0f);
                    if (m < around / 14.0f * 3.0f) continue;
                    const float a = std::log (mag[(size_t) i - 1] + 1.0e-12f), c = std::log (m + 1.0e-12f), d = std::log (mag[(size_t) i + 1] + 1.0e-12f);
                    const float p = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - d) / juce::jmin (-1.0e-6f, a - 2.0f * c + d));
                    now.push_back ({ ((float) i + p) * binHz, m });
                }

            // keep what was already there one frame earlier
            std::vector<Peak> steady;
            size_t j = 0;
            for (auto& pk : now)
            {
                while (j < last.size() && last[j].hz < pk.hz * 0.991f) ++j;
                for (size_t k = j; k < last.size() && last[k].hz < pk.hz * 1.009f; ++k)
                    if (juce::jmin (last[k].amp, pk.amp) > 0.15f * juce::jmax (last[k].amp, pk.amp))
                    {
                        steady.push_back (pk);
                        break;
                    }
            }
            last = std::move (now);
            frames.push_back (std::move (steady));
        }
        return true;
    }
};

double semitones (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }

//==============================================================================
void findTuning (const Harmony& h, BeatInfo& info)
{
    std::array<double, 100> hist {};
    for (auto& f : h.frames)
        for (auto& p : f)
        {
            if (p.hz < 105.0f || p.hz > 1700.0f) continue;   // basses slide, highs are mostly overtones
            const double s = semitones (p.hz), dev = (s - std::floor (s)) * 100.0;
            hist[(size_t) ((int) dev % 100)] += std::sqrt (p.amp);
        }
    std::array<double, 100> smooth {};
    double sum = 0.0, best = 0.0;
    int at = 0;
    for (int i = 0; i < 100; ++i)
    {
        for (int k = -15; k <= 15; ++k)
            smooth[(size_t) i] += hist[(size_t) ((i + k + 100) % 100)] * std::exp (-0.5 * k * k / 25.0);
        sum += hist[(size_t) i];
        if (smooth[(size_t) i] > best) { best = smooth[(size_t) i]; at = i; }
    }
    if (sum <= 0.0) return;
    double w = 0.0, m = 0.0;
    for (int pass = 0; pass < 3; ++pass)
    {
        const double centre = at + (w > 0.0 ? m / w : 0.0);
        double w2 = 0.0, m2 = 0.0;
        for (int k = -14; k <= 14; ++k)
        {
            const int bin = (int) std::floor (centre) + k;
            const double d = bin + 0.5 - centre, g = hist[(size_t) (((bin % 100) + 100) % 100)] * std::exp (-0.5 * d * d / 36.0);
            w2 += g;
            m2 += g * (bin + 0.5 - at);
        }
        w = w2; m = m2;
    }
    double cents = at + (w > 0.0 ? m / w : 0.0);
    while (cents >= 50.0) cents -= 100.0;
    while (cents < -50.0) cents += 100.0;
    info.cents = cents;
    // share of all note energy within 10 cents of the result; 20 % would be pure chance
    double in = 0.0;
    for (int k = -10; k < 10; ++k)
        in += hist[(size_t) (((int) std::lround (cents) + k + 200) % 100)];
    info.tuningConfidence = (float) juce::jlimit (0.0, 1.0, (in / sum - 0.2) / 0.5);
}

//==============================================================================
void findKey (const Harmony& h, BeatInfo& info)
{
    std::array<double, 12> chroma {}, bass {};
    for (auto& f : h.frames)
    {
        std::array<double, 12> c {}, b {};
        for (auto& p : f)
        {
            // what a lower note already explains as its overtone does not count twice
            double overtone = 0.0;
            for (auto& q : f)
                for (int n = 2; n <= 8 && q.hz < p.hz; ++n)
                    if (std::abs (p.hz / (float) n / q.hz - 1.0f) < 0.012f)
                        overtone = juce::jmax (overtone, (double) q.amp / n);
            const double s = semitones (p.hz) - info.cents / 100.0, r = std::round (s), d = std::abs (s - r);
            if (overtone >= p.amp || r < 24.0 || d > 0.4) continue;
            const double g = std::sqrt (p.amp) * (1.0 - overtone / p.amp) * std::pow (std::cos (d / 0.4 * juce::MathConstants<double>::halfPi), 2.0);
            const auto pc = (size_t) ((int) r % 12);
            c[pc] += g;
            if (p.hz < 190.0f) b[pc] += g;
        }
        const auto add = [] (std::array<double, 12>& to, const std::array<double, 12>& from)
        {
            const double top = *std::max_element (from.begin(), from.end());
            if (top > 0.0) for (size_t i = 0; i < 12; ++i) to[i] += from[i] / top;
        };
        add (chroma, c);
        add (bass, b);
    }

    // Weights learnt by tools/key_training from 532 annotated songs turned into beats and 240 made-up beats.
    // Rows: note strength, its square root (quiet notes count more), bass. Columns: semitones above the root.
    static const double major[3][12] = {
        { 16.65, -11.22, 7.40, -13.66, 10.32, 0.47, -11.19, 12.98, -11.84, 2.06, -4.46, 2.51 },
        { -4.33, -0.86, -0.08, -0.67, 1.07, 1.80, -0.70, -0.98, 1.25, 5.12, -4.06, 2.44 },
        { 1.03, 8.82, 1.26, -1.33, -0.20, 2.27, -6.60, 1.16, 1.06, 2.68, -4.94, 0.09 } };
    static const double minor[3][12] = {
        { 17.90, -16.76, 3.07, 4.96, -12.80, 4.51, -10.83, 10.78, 1.88, -9.00, 7.93, -1.63 },
        { -7.89, -3.96, 0.73, 3.30, 3.15, 3.68, 2.13, -0.14, -0.42, -1.05, -0.02, 0.48 },
        { 3.46, -1.89, -1.18, 0.93, 1.22, 0.29, 0.60, -0.27, 2.89, -5.53, 0.80, 2.99 } };
    constexpr double minorBias = 4.62;

    const double top = *std::max_element (chroma.begin(), chroma.end()), bassTop = *std::max_element (bass.begin(), bass.end());
    if (top <= 0.0) return;
    std::array<double, 12> root {};
    for (size_t i = 0; i < 12; ++i)
    {
        root[i] = std::sqrt (chroma[i] / top);
        bass[i] = bassTop > 0.0 ? bass[i] / bassTop : 0.0;
    }
    for (auto* v : { &chroma, &root })      // zero mean, length one
    {
        double mean = 0.0, sq = 0.0;
        for (auto x : *v) mean += x / 12.0;
        for (auto& x : *v) { x -= mean; sq += x * x; }
        for (auto& x : *v) x /= std::sqrt (sq) + 1.0e-9;
    }
    std::array<double, 24> p {};            // C major ... B major, C minor ... B minor
    for (int k = 0; k < 24; ++k)
    {
        const auto& w = k < 12 ? major : minor;
        double s = k < 12 ? 0.0 : minorBias;
        for (int i = 0; i < 12; ++i)
        {
            const auto pc = (size_t) ((i + k) % 12);
            s += w[0][i] * chroma[pc] + w[1][i] * root[pc] + w[2][i] * bass[pc];
        }
        p[(size_t) k] = s;
    }
    const double most = *std::max_element (p.begin(), p.end());
    double sum = 0.0;
    for (auto& x : p) sum += x = std::exp ((x - most) / 2.0);     // softened until the odds matched beats it had not seen

    const auto notesOf = [] (int k) { return k < 12 ? k : (k + 3) % 12; };     // a key and its relative share all notes
    const int best = (int) (std::max_element (p.begin(), p.end()) - p.begin());
    int alt = -1;
    double same = 0.0;
    for (int k = 0; k < 24; ++k)
    {
        if (notesOf (k) == notesOf (best)) same += p[(size_t) k];
        else if (alt < 0 || p[(size_t) k] > p[(size_t) alt]) alt = k;
    }
    info.tonic = best % 12;
    info.minor = best >= 12;
    info.altTonic = alt % 12;
    info.altMinor = alt >= 12;
    info.keyConfidence = (float) (same / sum);
}

//==============================================================================
struct Rhythm
{
    Vec all, low;            // onset strength
    double rate = 0.0;       // frames per second

    bool run (const Vec& x, double sr, const std::function<bool (float)>& progress)
    {
        const int order = 10, size = 1 << order, hop = 128;
        rate = sr / hop;
        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);
        // about three bands per octave
        std::vector<int> edges;
        for (double f = 35.0; f < sr * 0.47; f *= 1.26)
        {
            const int bin = juce::jmax (1, (int) std::round (f * size / sr));
            if (edges.empty() || bin > edges.back()) edges.push_back (bin);
        }
        const int bands = (int) edges.size() - 1;
        Vec buf ((size_t) size * 2), previous ((size_t) bands, 0.0f), older ((size_t) bands, 0.0f);
        const int total = (int) x.size();
        for (int pos = -size / 2; pos + size / 2 < total; pos += hop)
        {
            if (progress != nullptr && (pos & 0x3fff) == 0 && ! progress ((float) juce::jmax (0, pos) / (float) total)) return false;
            for (int i = 0; i < size; ++i)
                buf[(size_t) i] = pos + i >= 0 && pos + i < total ? x[(size_t) (pos + i)] : 0.0f;
            std::fill (buf.begin() + size, buf.end(), 0.0f);
            window.multiplyWithWindowingTable (buf.data(), (size_t) size);
            fft.performFrequencyOnlyForwardTransform (buf.data(), true);
            float sum = 0.0f, bottom = 0.0f;
            for (int b = 0; b < bands; ++b)
            {
                float e = 0.0f;
                for (int i = edges[(size_t) b]; i < edges[(size_t) b + 1]; ++i) e += buf[(size_t) i];
                const float v = std::log (1.0f + 12.0f * e / (float) (edges[(size_t) b + 1] - edges[(size_t) b]));
                const float rise = juce::jmax (0.0f, v - older[(size_t) b]);
                sum += rise;
                if (edges[(size_t) b] * sr / size < 160.0) bottom += rise;
                older[(size_t) b] = previous[(size_t) b];
                previous[(size_t) b] = v;
            }
            all.push_back (sum / (float) bands);
            low.push_back (bottom);
        }
        for (auto* e : { &all, &low }) detrend (*e, (int) (rate * 0.5));
        return true;
    }

    static void detrend (Vec& e, int half)
    {
        std::vector<double> sum (e.size() + 1, 0.0);
        for (size_t i = 0; i < e.size(); ++i) sum[i + 1] = sum[i] + e[i];
        Vec out (e.size());
        double sq = 0.0;
        for (int i = 0; i < (int) e.size(); ++i)
        {
            const int a = juce::jmax (0, i - half), b = juce::jmin ((int) e.size(), i + half + 1);
            out[(size_t) i] = juce::jmax (0.0f, e[(size_t) i] - (float) ((sum[(size_t) b] - sum[(size_t) a]) / (b - a)));
            sq += out[(size_t) i] * out[(size_t) i];
        }
        const float g = sq > 0.0 ? (float) (1.0 / std::sqrt (sq / (double) e.size())) : 0.0f;
        for (auto& v : out) v *= g;
        e = std::move (out);
    }
};

// Strength of a regular pulse of `hz` in the onset curve: 0..1
std::complex<double> pulse (const Vec& e, double rate, double hz)
{
    const double w = juce::MathConstants<double>::twoPi * hz / rate;
    std::complex<double> z (1.0, 0.0), step (std::cos (w), -std::sin (w)), sum (0.0, 0.0);
    double total = 0.0;
    for (size_t i = 0; i < e.size(); ++i)
    {
        sum += z * (double) e[i];
        total += e[i];
        z *= step;
        if ((i & 1023) == 0) z /= std::abs (z);
    }
    return total > 0.0 ? sum / total : 0.0;
}

void findTempo (const Rhythm& r, BeatInfo& info)
{
    const int n = (int) r.all.size();
    if (n < r.rate * 6.0) return;

    // ---- autocorrelation of the onset curve ----
    int order = 1;
    while ((1 << order) < 2 * n) ++order;
    juce::dsp::FFT fft (order);
    const size_t size = (size_t) 1 << order;
    Vec acf (size * 2, 0.0f);
    std::copy (r.all.begin(), r.all.end(), acf.begin());
    double mean = 0.0;
    for (auto v : r.all) mean += v / n;
    for (int i = 0; i < n; ++i) acf[(size_t) i] -= (float) mean;
    fft.performRealOnlyForwardTransform (acf.data());
    for (size_t i = 0; i < size; ++i)
    {
        const float re = acf[2 * i], im = acf[2 * i + 1];
        acf[2 * i] = re * re + im * im;
        acf[2 * i + 1] = 0.0f;
    }
    fft.performRealOnlyInverseTransform (acf.data());
    const float zero = juce::jmax (1.0e-9f, acf[0]);
    const auto at = [&] (double lag)
    {
        const int i = (int) lag;
        if (i + 1 >= n) return 0.0;
        const double f = lag - i, v = (1.0 - f) * acf[(size_t) i] + f * acf[(size_t) i + 1];
        return v / zero * n / juce::jmax (1.0, n - lag);
    };
    const auto near = [&] (double lag, double width)     // best value close to a lag
    {
        double m = -1.0;
        for (double d = -width; d <= width; d += 0.5) m = juce::jmax (m, at (lag + d));
        return m;
    };

    double best = -1.0e9, bpm = 0.0;
    for (double t = 60.0; t <= 200.0; t *= 1.0025)
    {
        const double beat = r.rate * 60.0 / t;
        double s = 0.9 * near (beat, 1.0) + 1.0 * near (2.0 * beat, 1.5) + 1.2 * near (4.0 * beat, 2.0) + 0.6 * near (8.0 * beat, 2.0) + 0.5 * near (0.5 * beat, 1.0)
                 - 0.35 * near (beat * 4.0 / 3.0, 1.0) - 0.35 * near (beat * 2.0 / 3.0, 1.0);
        const double octaves = std::log2 (t / 126.0);
        s += 0.35;
        s *= std::exp (-0.5 * octaves * octaves / (0.62 * 0.62));     // most beats live around 90-170
        if (s > best) { best = s; bpm = t; }
    }

    // ---- exact value: the pulse has to stay in step from the first to the last second ----
    const double seconds = n / r.rate;
    const auto strength = [&] (double t)
    {
        double s = 0.0;
        for (int k : { 1, 2, 4 }) s += std::norm (pulse (r.all, r.rate, t / 60.0 * k)) * (k == 4 ? 0.7 : 1.0);
        return s;
    };
    double fine = bpm, top = -1.0;
    double span = bpm * 0.013, step = juce::jmax (0.004, 60.0 / seconds / 14.0);
    for (int pass = 0; pass < 3; ++pass)
    {
        const double c = fine;
        for (double t = c - span; t <= c + span; t += step)
        {
            const double s = strength (t);
            if (s > top) { top = s; fine = t; }
        }
        span = step * 1.5;
        step /= 6.0;
    }
    // beats are made at round tempos
    for (double grid : { 1.0, 0.5 })
    {
        const double snapped = std::round (fine / grid) * grid;
        if (std::abs (snapped - fine) < grid * juce::jlimit (0.015, 0.06, 2.5 / seconds) && strength (snapped) > top * 0.97) { fine = snapped; break; }
    }
    info.bpm = fine;
    const double regular = near (r.rate * 240.0 / fine, 2.0);
    info.tempoConfidence = (float) juce::jlimit (0.0, 1.0, (regular - 0.08) / 0.35);
    if (regular < 0.05) { info.bpm = 0.0; return; }

    // ---- first beat ----
    const double beat = r.rate * 60.0 / fine;
    double phaseBest = -1.0, phase = 0.0;
    for (double p = 0.0; p < beat; p += 0.5)
    {
        double s = 0.0;
        for (double x = p; x < n - 1; x += beat)
            s += r.all[(size_t) x] + 0.6 * r.low[(size_t) x];
        if (s > phaseBest) { phaseBest = s; phase = p; }
    }
    // start of the sound: nothing before it counts
    size_t start = 0;
    while (start < r.all.size() && r.all[start] < 0.8f) ++start;
    double first = phase;
    while (first + 0.06 * r.rate < (double) start) first += beat;
    info.firstBeat = juce::jmax (0.0, first / r.rate);
}
}

//==============================================================================
double BeatAnalysis::integratedLoudness (const juce::AudioBuffer<float>& b, double sr)
{
    // K-weighting: high shelf, then high pass (coefficients for any sample rate)
    struct Biquad
    {
        double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double run (double x) { const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
    };
    const auto shelf = [sr]
    {
        const double k = std::tan (juce::MathConstants<double>::pi * 1681.974450955533 / sr), q = 0.7071752369554196;
        const double vh = std::pow (10.0, 3.999843853973347 / 20.0), vb = std::pow (vh, 0.4996667741545416), a0 = 1.0 + k / q + k * k;
        return Biquad { (vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
    };
    const auto highPass = [sr]
    {
        const double k = std::tan (juce::MathConstants<double>::pi * 38.13547087602444 / sr), q = 0.5003270373238773, a0 = 1.0 + k / q + k * k;
        return Biquad { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
    };
    const int hop = juce::jmax (1, (int) std::round (sr * 0.1)), hops = b.getNumSamples() / hop;
    std::vector<double> power ((size_t) juce::jmax (0, hops), 0.0);
    for (int ch = 0; ch < juce::jmin (2, b.getNumChannels()); ++ch)
    {
        auto s = shelf();
        auto h = highPass();
        const float* x = b.getReadPointer (ch);
        for (int i = 0; i < hops; ++i)
            for (int k = 0; k < hop; ++k)
            {
                const double y = h.run (s.run (x[i * hop + k]));
                power[(size_t) i] += y * y / hop;
            }
    }
    std::vector<double> blocks;
    for (int i = 0; i + 4 <= hops; ++i)
        blocks.push_back ((power[(size_t) i] + power[(size_t) i + 1] + power[(size_t) i + 2] + power[(size_t) i + 3]) * 0.25);
    const auto gated = [&] (double limit)
    {
        double sum = 0.0;
        int n = 0;
        for (auto p : blocks) if (p > limit) { sum += p; ++n; }
        return n > 0 ? sum / n : 0.0;
    };
    const double absolute = std::pow (10.0, (-70.0 + 0.691) / 10.0);
    const double m = gated (juce::jmax (absolute, gated (absolute) * 0.1));
    return m > 0.0 ? -0.691 + 10.0 * std::log10 (m) : -100.0;
}

BeatInfo BeatAnalysis::analyse (const juce::AudioBuffer<float>& b, double sr, const std::function<bool (float)>& progress)
{
    BeatInfo info;
    info.seconds = b.getNumSamples() / sr;
    if (b.getNumSamples() < (int) (sr * 2.0)) return info;
    const auto part = [&] (float from, float to)
    {
        return [&progress, from, to] (float p) { return progress == nullptr || progress (from + (to - from) * p); };
    };

    info.peakDb = juce::Decibels::gainToDecibels ((double) b.getMagnitude (0, b.getNumSamples()));
    info.lufs = integratedLoudness (b, sr);
    if (! part (0.0f, 1.0f) (0.15f)) return info;
    {
        const int f = juce::jmax (1, (int) std::round (sr / 11025.0));
        const auto x = decimate (b, f);
        Harmony h;
        if (! h.run (x, sr / f, part (0.2f, 0.5f))) return info;
        findTuning (h, info);
        findKey (h, info);
    }
    {
        const int f = juce::jmax (1, (int) std::round (sr / 22050.0));
        const auto x = decimate (b, f);
        Rhythm r;
        if (! r.run (x, sr / f, part (0.55f, 0.85f))) return info;
        findTempo (r, info);
    }
    part (0.0f, 1.0f) (1.0f);
    return info;
}
