#include "Music.h"
#include "Drums.h"
#include "Inside.h"
#include "Styles.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace music
{
using namespace inside;

//==============================================================================
int inside::wrap (int v) { return ((v % 12) + 12) % 12; }

// the same "chance" on every computer
juce::uint32 inside::mix (juce::uint32 a, juce::uint32 b)
{
    a ^= b + 0x9e3779b9u + (a << 6) + (a >> 2);
    a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; a ^= a >> 16;
    return a;
}
float inside::chance (juce::uint32 seed) { return (float) (mix (seed, 0x51ed270bu) & 0xffffff) / (float) 0x1000000; }

juce::String noteName (int pitch)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[wrap (pitch)];
}

juce::String Key::name() const { return noteName (tonic) + (minor ? " minor" : " major"); }

bool Key::has (int pitch) const
{
    static const int in[2] = { 0b101010110101, 0b010110101101 };      // major, natural minor; bit = semitones above the tonic
    return (in[minor ? 1 : 0] >> wrap (pitch - tonic)) & 1;
}

//==============================================================================
Melody tidy (Notes notes, int beatsPerBar, bool snapToGrid, int patternBars)
{
    Melody m;
    m.beatsPerBar = juce::jlimit (2, 7, beatsPerBar);
    const double bar = m.beatsPerBar;
    notes.erase (std::remove_if (notes.begin(), notes.end(), [] (const Note& n)
                 { return ! std::isfinite (n.start) || ! std::isfinite (n.length) || n.length <= 0.0 || n.pitch < 0 || n.pitch > 127 || n.start < -1.0 || n.start > 1.0e6; }), notes.end());
    if (notes.empty()) return m;
    if (snapToGrid)
        for (auto& n : notes)
        {
            const double end = std::round (n.end() * 4.0) / 4.0;
            n.start = juce::jmax (0.0, std::round (n.start * 4.0) / 4.0);
            n.length = juce::jmax (0.25, end - n.start);
        }
    std::sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });

    // a hair before the bar line still belongs to that bar
    const auto lengthFrom = [&] (double from)
    {
        double end = 0.0;
        for (auto& n : notes) end = juce::jmax (end, n.start + 0.05 - from, n.end() - 0.26 - from);      // a tail over the bar line is not a new bar
        for (int b : { 1, 2, 4, 8 }) if (end <= b * bar + 1.0e-6) return b;
        return 16;
    };
    double shift = 0.0;
    if (patternBars == 0)
    {
        shift = std::floor ((notes.front().start + 0.13) / bar) * bar;
        // a rest at the beginning belongs to it if the loop does not get longer: then the parts fit the same pattern
        const double four = std::floor ((notes.front().start + 0.13) / (4.0 * bar)) * 4.0 * bar;
        if (lengthFrom (four) == juce::jmax (4, lengthFrom (shift)) && lengthFrom (shift) > 1) shift = four;
    }
    m.bars = juce::jmax (lengthFrom (shift), patternBars);
    for (auto& n : notes) n.start = juce::jmax (0.0, n.start - shift);

    const double limit = 16.0 * bar;
    Notes kept;
    for (auto& n : notes)
    {
        if (n.start >= limit - 0.01) break;
        n.length = juce::jmin (n.length, limit - n.start);
        // the same key struck again ends the first one
        for (auto it = kept.rbegin(); it != kept.rend(); ++it)
            if (it->pitch == n.pitch)
            {
                if (it->end() > n.start) it->length = juce::jmax (0.05, n.start - it->start);
                break;
            }
        kept.push_back (n);
    }
    for (auto& n : kept) n.length = juce::jmin (n.length, m.beats() - n.start);
    m.notes = std::move (kept);
    return m;
}

Notes repeated (const Melody& m, double beats)
{
    Notes out;
    if (m.bars == 0) return out;
    for (double at = 0.0; at < beats - 1.0e-6; at += m.beats())
        for (auto n : m.notes)
        {
            n.start += at;
            if (n.start < beats - 1.0e-6) { n.length = juce::jmin (n.length, beats - n.start); out.push_back (n); }
        }
    return out;
}

//==============================================================================
double inside::accentAt (double start, int beatsPerBar)
{
    const double inBar = std::fmod (start + 1.0e-4, (double) beatsPerBar);
    if (inBar < 0.02) return 1.5;
    const double inBeat = std::fmod (inBar, 1.0);
    if (inBeat < 0.02) return beatsPerBar == 4 && std::abs (inBar - 2.0) < 0.02 ? 1.3 : 1.15;
    return std::abs (inBeat - 0.5) < 0.02 ? 1.0 : 0.85;
}

// Weights learnt from 2,786 pieces of real songs with known keys (POP909). Every row is counted from the tonic of the major scale.
namespace weights
{
    static const double sounding[12] = { 4.7, -0.81, -1.22, -0.09, 7.48, -3.75, -3.86, 1.13, 0.16, 3.08, -1.54, -5.27 },      // how long a note sounds
                        present[12] = { 3.06, -2.35, 1.18, -1.89, 2.59, -0.47, -3.64, 2.34, 0.25, 1.98, -3.89, 0.84 };        // whether it is there at all
    // minor against major once the scale is clear
    static const double minorSounding[12] = { -4.57, 0.05, 0.04, -0.02, 1.74, -1.11, 0.21, -7.0, 0.14, 6.18, 0.02, 4.31 },
                        minorLast[12] = { 0.43, 0.0, 0.26, -0.11, -0.39, -0.84, 0.05, 0.36, 0.15, -0.11, -0.17, 0.35 },
                        minorLowest[12] = { -0.14, -0.06, 0.15, 0.0, 0.11, 0.11, -0.53, -0.35, 1.07, -0.06, 0.32, -0.61 },
                        minorPhrase[12] = { -1.3, -0.31, -0.39, -0.03, 0.87, 0.12, 0.15, -0.42, 0.07, 1.02, 0.1, 0.13 };
    static constexpr double minorAlways = 0.07 + 0.7;                                                                         // most beats are in minor
}

KeyGuess findKey (const Melody& m)
{
    KeyGuess g;
    if (m.notes.empty()) return g;
    double sounding[12] = {}, present[12] = {}, phrase[12] = {}, all = 0.0, phrases = 0.0;
    int last = 0, lowest = 0;
    for (size_t i = 0; i < m.notes.size(); ++i)
    {
        const auto& n = m.notes[i];
        const auto pc = (size_t) wrap (n.pitch);
        const double w = std::sqrt (juce::jlimit (0.1, 4.0, n.length)) * accentAt (n.start, m.beatsPerBar);
        sounding[pc] += w;
        all += w;
        present[pc] = 1.0;
        if (n.start >= m.notes[(size_t) last].start) last = (int) i;
        if (n.pitch < m.notes[(size_t) lowest].pitch) lowest = (int) i;
        if (i + 1 == m.notes.size() || m.notes[i + 1].start - n.end() >= 0.75 || n.length >= 1.9) { phrase[pc] += 1.0; phrases += 1.0; }
    }
    struct Score { Key key; double value; };
    std::array<Score, 12> scales;
    double top = -1.0e9, sum = 0.0;
    for (int t = 0; t < 12; ++t)
    {
        double scale = 0.0, minor = weights::minorAlways;
        for (int i = 0; i < 12; ++i)
        {
            const auto pc = (size_t) wrap (t + i);
            scale += weights::sounding[i] * sounding[pc] / all + weights::present[i] * present[pc];
            minor += weights::minorSounding[i] * sounding[pc] / all + weights::minorPhrase[i] * phrase[pc] / juce::jmax (1.0, phrases);
        }
        minor += weights::minorLast[wrap (m.notes[(size_t) last].pitch - t)] + weights::minorLowest[wrap (m.notes[(size_t) lowest].pitch - t)];
        const int first = wrap (m.notes.front().pitch - t), end = wrap (m.notes[(size_t) last].pitch - t);
        if (first == end && (first == 0 || first == 9)) scale += 0.8;                    // begins and ends at home
        scales[(size_t) t] = { minor > 0.0 ? Key { wrap (t + 9), true } : Key { t, false }, scale };
        top = juce::jmax (top, scale);
    }
    for (auto& s : scales) sum += std::exp (s.value - top);
    std::stable_sort (scales.begin(), scales.end(), [] (const Score& a, const Score& b) { return a.value > b.value; });
    g.best = scales[0].key;
    g.second = scales[1].key;
    g.confidence = (float) (1.0 / sum);
    return g;
}

//==============================================================================
// Degrees as they are written in Styles.h
Chord inside::chordOf (const char* degree, const Key& key)
{
    static const int minorSteps[] = { 0, 2, 3, 5, 7, 8, 10 }, majorSteps[] = { 0, 2, 4, 5, 7, 9, 11 };
    Chord c;
    c.degree = degree;
    const char* d = degree;
    const bool flat = *d == 'b';
    if (flat) ++d;
    juce::String roman;
    for (; *d == 'I' || *d == 'V' || *d == 'i' || *d == 'v'; ++d) roman << juce::String::charToString ((juce::juce_wchar) *d);
    static const juce::StringArray numerals { "I", "II", "III", "IV", "V", "VI", "VII" };
    const int step = juce::jmax (0, numerals.indexOf (roman, true));
    const int offset = flat ? majorSteps[step] - 1 : (key.minor ? minorSteps : majorSteps)[step];
    c.root = wrap (key.tonic + offset);
    c.kind = *d != 0 ? Chord::dim : roman[0] == 'I' || roman[0] == 'V' ? Chord::major : Chord::minor;
    return c;
}

std::vector<int> Chord::pitchClasses (const Key& key) const
{
    std::vector<int> p { root, wrap (root + (kind == major ? 4 : 3)), wrap (root + (kind == dim ? 6 : 7)) };
    if (colour & 1) p.push_back (wrap (root + (kind == major && ! key.has (root + 10) && key.has (root + 11) ? 11 : 10)));
    if (colour & 2) p.push_back (wrap (root + 2));
    return p;
}

juce::String Chord::name (const Key& key) const
{
    juce::String s = noteName (root) + (kind == minor ? "m" : kind == dim ? "dim" : "");
    const bool big = (colour & 1) && kind == major && pitchClasses (key)[3] == wrap (root + 11);
    if ((colour & 3) == 3) return s + (big ? "maj9" : "9");
    if (colour & 1) return s + (big ? "maj7" : "7");
    if (colour & 2) return s + "add9";
    return s;
}

// How a melody note sits on a chord: 1 = part of it, negative = it rubs
double inside::noteOnChord (int pitch, const Chord& c)
{
    static const double onMinor[12] = { 1.0, -1.5, 0.3, 1.1, -1.5, 0.3, -0.9, 0.9, -0.8, -0.2, 0.55, -0.9 },
                        onMajor[12] = { 1.0, -1.5, 0.35, -1.2, 1.1, -0.6, -0.3, 0.9, -1.1, 0.3, -0.2, 0.45 },
                        onDim[12]   = { 0.9, -1.5, -0.4, 1.0, -1.5, 0.1, 0.9, -1.2, 0.1, 0.5, 0.3, -1.0 };
    return (c.kind == Chord::minor ? onMinor : c.kind == Chord::major ? onMajor : onDim)[wrap (pitch - c.root)];
}

// weighted average over the notes that sound between from and to; weight returns how much there was to judge
static double fitIn (const Notes& melody, const Chord& c, double from, double to, int beatsPerBar, double& weight)
{
    double sum = 0.0;
    weight = 0.0;
    for (size_t i = 0; i < melody.size(); ++i)
    {
        const auto& n = melody[i];
        if (n.start >= to - 0.02) break;
        const double shared = juce::jmin (to, n.end()) - juce::jmax (from, n.start);
        if (shared <= 0.03) continue;
        double w = std::pow (juce::jmin (4.0, shared), 0.7) * (n.start >= from - 0.02 ? accentAt (n.start, beatsPerBar) : 0.7);
        double v = noteOnChord (n.pitch, c);
        // a short note that moves on by a step is only passing
        if (v < 0.0 && shared <= 0.5 && i + 1 < melody.size() && std::abs (melody[i + 1].pitch - n.pitch) <= 2 && melody[i + 1].start <= n.end() + 0.26) v *= 0.45;
        sum += w * v;
        weight += w;
    }
    return weight > 0.0 ? sum / weight : 0.0;
}

double fitOf (const Notes& melody, const Chords& chords, int beatsPerBar)
{
    double sum = 0.0, all = 0.0;
    for (auto& c : chords)
    {
        double w = 0.0;
        const double f = fitIn (melody, c, c.start, c.start + c.length, beatsPerBar, w);
        sum += f * w;
        all += w;
    }
    return all > 0.0 ? sum / all : 0.0;
}

//==============================================================================
struct Progression { std::vector<const char*> perBar; double score = 0.0, fit = 0.0; };

std::vector<const char*> inside::words (const char* text)
{
    // splits "i VI III VII" into pointers that live as long as the program
    static std::vector<std::pair<const char*, std::vector<const char*>>> done;
    static juce::CriticalSection lock;
    static juce::StringPool pool;
    const juce::ScopedLock sl (lock);
    for (auto& d : done) if (d.first == text) return d.second;
    std::vector<const char*> list;
    for (auto& w : juce::StringArray::fromTokens (text, " ", {})) list.push_back (pool.getPooledString (w).toRawUTF8());
    done.push_back ({ text, list });
    return list;
}

static std::vector<Progression> findProgressions (const Notes& melody, int bars, int beatsPerBar, const Key& key, Genre genre)
{
    const auto& style = styleOf ((int) genre);
    const auto& typical = key.minor ? style.minorChords : style.majorChords;

    // every chord against every bar, once
    std::vector<const char*> vocabulary;
    const auto indexOf = [&] (const char* d)
    {
        for (size_t i = 0; i < vocabulary.size(); ++i) if (std::strcmp (vocabulary[i], d) == 0) return (int) i;
        vocabulary.push_back (d);
        return (int) vocabulary.size() - 1;
    };
    std::vector<std::vector<int>> lines;
    for (auto* t : typical) { lines.emplace_back(); for (auto* w : words (t)) lines.back().push_back (indexOf (w)); }
    for (auto* w : words (key.minor ? "i III iv v VI VII" : "I ii iii IV V vi")) indexOf (w);
    const int V = (int) vocabulary.size();
    std::vector<std::vector<double>> fit ((size_t) bars, std::vector<double> ((size_t) V)), weight = fit;
    double all = 0.0;
    for (int b = 0; b < bars; ++b)
        for (int v = 0; v < V; ++v)
        {
            fit[(size_t) b][(size_t) v] = fitIn (melody, chordOf (vocabulary[(size_t) v], key), b * beatsPerBar, (b + 1) * beatsPerBar, beatsPerBar, weight[(size_t) b][(size_t) v]);
            if (v == 0) all += weight[(size_t) b][0];
        }

    std::vector<Progression> found;
    const auto add = [&] (const std::vector<int>& perBar, double prior)
    {
        Progression p;
        for (int b = 0; b < bars; ++b)
        {
            const auto v = (size_t) perBar[(size_t) b];
            p.perBar.push_back (vocabulary[v]);
            p.fit += fit[(size_t) b][v] * weight[(size_t) b][v];
            // one bar that really rubs spoils the loop
            if (fit[(size_t) b][v] < -0.15 && weight[(size_t) b][v] > 0.2) p.score -= 0.35 * (-0.15 - fit[(size_t) b][v]);
        }
        p.fit /= juce::jmax (0.001, all);
        p.score += p.fit + prior;
        for (auto& f : found)
            if (f.perBar == p.perBar) { if (p.score > f.score) f = p; return; }
        found.push_back (std::move (p));
    };

    // the progressions of the genre, a chord per bar or per two bars
    std::vector<std::vector<double>> after ((size_t) V, std::vector<double> ((size_t) V, 0.02));
    for (size_t l = 0; l < lines.size(); ++l)
    {
        const auto& line = lines[l];
        const double liked = 0.22 * (1.0 - 0.6 * (double) l / (double) lines.size());
        for (size_t i = 0; i < line.size(); ++i) after[(size_t) line[i]][(size_t) line[(i + 1) % line.size()]] += 1.0;
        for (int each : { 1, 2, 4 })
        {
            if ((int) line.size() * each > bars) continue;
            if (each == 4 && line.size() > 2) continue;
            std::vector<int> perBar;
            for (int b = 0; b < bars; ++b) perBar.push_back (line[(size_t) (b / each) % line.size()]);
            const double pace = each == 1 ? (line.size() == 2 ? -0.05 : 0.06 * (1.0 - style.slow)) : each == 2 ? 0.06 * style.slow - (line.size() == 2 ? 0.05 : 0.0) : -0.05;
            add (perBar, liked + pace);
        }
    }

    // and the best path for exactly this melody, with a few detours
    for (int detour = 0; detour < 24; ++detour)
    {
        const int span = bars > 4 ? (detour % 3 == 0 ? bars : bars / 2) : bars;       // the second half may repeat the first
        std::vector<std::vector<double>> best ((size_t) span, std::vector<double> ((size_t) V, -1.0e9));
        std::vector<std::vector<int>> from ((size_t) span, std::vector<int> ((size_t) V, 0));
        const auto here = [&] (int b, int v)
        {
            double sum = 0.0, w = 0.0;
            for (int c = b; c < bars; c += span) { sum += fit[(size_t) c][(size_t) v] * weight[(size_t) c][(size_t) v]; w += weight[(size_t) c][(size_t) v]; }
            return (w > 0.0 ? 1.3 * sum / w : 0.0) + (detour == 0 ? 0.0 : 0.55 * chance (mix ((juce::uint32) detour * 977u, (juce::uint32) (b * 64 + v))));
        };
        for (int v = 0; v < V; ++v)
            best[0][(size_t) v] = here (0, v) + (chordOf (vocabulary[(size_t) v], key).root == key.tonic ? 0.35 : 0.0);
        for (int b = 1; b < span; ++b)
            for (int v = 0; v < V; ++v)
                for (int u = 0; u < V; ++u)
                {
                    double total = 0.0;
                    for (double x : after[(size_t) u]) total += x;
                    const double s = best[(size_t) b - 1][(size_t) u] + here (b, v) + 0.16 * std::log (after[(size_t) u][(size_t) v] / total + 0.01) - (u == v && b % 2 == 0 ? 0.25 : 0.0);
                    if (s > best[(size_t) b][(size_t) v]) { best[(size_t) b][(size_t) v] = s; from[(size_t) b][(size_t) v] = u; }
                }
        std::vector<int> path ((size_t) span);
        path[(size_t) span - 1] = (int) (std::max_element (best.back().begin(), best.back().end()) - best.back().begin());
        for (int b = span - 1; b > 0; --b) path[(size_t) b - 1] = from[(size_t) b][(size_t) path[(size_t) b]];
        std::vector<int> perBar;
        for (int b = 0; b < bars; ++b) perBar.push_back (path[(size_t) (b % span)]);
        int moves = 0;
        for (int b = 0; b < bars; ++b) if (perBar[(size_t) b] != perBar[(size_t) ((b + 1) % bars)]) ++moves;
        double habit = 0.0;
        for (int b = 0; b < bars; ++b)
            habit += after[(size_t) perBar[(size_t) b]][(size_t) perBar[(size_t) ((b + 1) % bars)]] > 0.5 || perBar[(size_t) b] == perBar[(size_t) ((b + 1) % bars)] ? 1.0 : 0.0;
        add (perBar, 0.02 + 0.10 * habit / bars - (moves == 0 ? 0.25 : 0.0));
    }

    // the best first, then ones that differ from what was already offered
    std::sort (found.begin(), found.end(), [] (const Progression& a, const Progression& b) { return a.score > b.score; });
    std::vector<Progression> list;
    while (! found.empty() && list.size() < 12)
    {
        size_t pick = 0;
        double top = -1.0e9;
        for (size_t i = 0; i < found.size(); ++i)
        {
            double same = 0.0;
            for (auto& l : list)
            {
                int equal = 0;
                for (int b = 0; b < bars; ++b) equal += l.perBar[(size_t) b] == found[i].perBar[(size_t) b] || std::strcmp (l.perBar[(size_t) b], found[i].perBar[(size_t) b]) == 0;
                same = juce::jmax (same, (double) equal / bars);
            }
            const double s = found[i].score - 0.45 * same * same;
            if (s > top) { top = s; pick = i; }
        }
        if (list.size() >= 3 && found[pick].score < list.front().score - 0.55) break;      // nothing good is left
        list.push_back (found[pick]);
        found.erase (found.begin() + (long) pick);
    }
    return list;
}

const char* inside::knownDegree (const juce::String& name)
{
    static const auto all = []
    {
        std::vector<const char*> list;
        const auto take = [&list] (const char* text) { for (auto* w : words (text)) list.push_back (w); };
        for (int g = 0; g < numGenres; ++g)
        {
            for (auto* t : styleOf (g).minorChords) take (t);
            for (auto* t : styleOf (g).majorChords) take (t);
        }
        take ("i III iv v VI VII");
        take ("I ii iii IV V vi");
        return list;
    }();
    for (auto* w : all) if (name == w) return w;
    return nullptr;
}

// the chords a melody was written over come first, then what else fits it
static std::vector<Progression> offersFor (const Notes& melody, int bars, int beatsPerBar, const Choice& c)
{
    auto list = findProgressions (melody, bars, beatsPerBar, c.key, c.genre);
    Progression own;
    for (int b = 0; b < bars && ! c.own.isEmpty(); ++b) if (auto* d = knownDegree (c.own[b % c.own.size()])) own.perBar.push_back (d);
    if ((int) own.perBar.size() != bars) return list;
    const auto equal = [&own] (const Progression& p) { for (size_t b = 0; b < own.perBar.size(); ++b) if (std::strcmp (p.perBar[b], own.perBar[b]) != 0) return false; return true; };
    list.erase (std::remove_if (list.begin(), list.end(), equal), list.end());
    list.insert (list.begin(), own);
    return list;
}

int numHarmonies (const Melody& m, const Choice& c)
{
    if (m.isEmpty()) return 0;
    const int bars = juce::jmax (4, m.bars);
    return (int) offersFor (repeated (m, bars * m.beatsPerBar), bars, m.beatsPerBar, c).size();
}

//==============================================================================
static bool rubs (const Notes& melody, int pitchClass, double from, double to)
{
    double bad = 0.0;
    for (auto& n : melody)
    {
        const double shared = juce::jmin (to, n.end()) - juce::jmax (from, n.start);
        if (shared > 0.0 && (wrap (n.pitch - pitchClass) == 1 || wrap (n.pitch - pitchClass) == 11)) bad += shared;
    }
    return bad > 0.12 * (to - from);
}

static double percentile (const Notes& notes, double p)
{
    std::vector<int> v;
    for (auto& n : notes) v.push_back (n.pitch);
    if (v.empty()) return 67.0;
    std::sort (v.begin(), v.end());
    return v[(size_t) juce::jlimit (0, (int) v.size() - 1, (int) (p * (double) v.size()))];
}

using Voicing = std::vector<int>;

static std::vector<Voicing> voicingsOf (const Chord& c, const Key& key, double centre)
{
    auto pcs = c.pitchClasses (key);
    if (pcs.size() == 5) pcs.erase (pcs.begin() + 2);            // with a seventh and a ninth nobody misses the fifth
    std::vector<Voicing> out;
    const int n = (int) pcs.size();
    std::vector<int> order = pcs;
    std::sort (order.begin(), order.end());
    for (int inversion = 0; inversion < n; ++inversion)
        for (int base = (int) centre - 14; base <= (int) centre + 5; ++base)
        {
            if (wrap (base) != order[(size_t) inversion]) continue;
            Voicing v { base };
            for (int i = 1; i < n; ++i)
            {
                int p = v.back() + 1;
                while (wrap (p) != order[(size_t) ((inversion + i) % n)]) ++p;
                v.push_back (p);
            }
            out.push_back (v);
            if (n == 4)                                          // open: the second voice from the top goes down an octave
            {
                Voicing o = v;
                o[2] -= 12;
                std::sort (o.begin(), o.end());
                out.push_back (o);
            }
            else
            {
                Voicing o = v;
                o[1] += 12;
                std::sort (o.begin(), o.end());
                out.push_back (o);
            }
        }
    return out;
}

static std::vector<Voicing> voiceLeading (const Chords& chords, const Key& key, double melodyLow, juce::uint32 seed)
{
    const double centre = juce::jlimit (54.0, 63.0, melodyLow - 6.0);
    std::vector<std::vector<Voicing>> options;
    for (auto& c : chords) options.push_back (voicingsOf (c, key, centre));
    const auto own = [&] (size_t i, const Voicing& v)
    {
        double mean = 0.0, cost = 0.0;
        for (int p : v) mean += (double) p / (double) v.size();
        cost += 0.28 * std::abs (mean - centre);
        cost += 0.35 * juce::jmax (0.0, v.back() - melodyLow - 2.0);
        for (size_t k = 1; k < v.size(); ++k)
        {
            const int gap = v[k] - v[k - 1];
            if (gap == 1) cost += k + 1 == v.size() ? 3.0 : 1.2;
            if (v[k - 1] < 50 && gap < 5) cost += 1.0;                // thirds down low are mud
        }
        if (v.front() < 45) cost += 3.0;
        if (v.back() - v.front() > 17) cost += 1.0;
        if (wrap (v.front()) == chords[i].root) cost -= 0.35;
        return cost + 0.5 * chance (mix (seed + 31u, (juce::uint32) (v.front() * 131 + v.back())));
    };
    const auto move = [] (const Voicing& a, const Voicing& b)
    {
        double cost = 0.0;
        for (int p : b)
        {
            int nearest = 99;
            for (int q : a) nearest = juce::jmin (nearest, std::abs (p - q));
            cost += 0.22 * nearest;
        }
        return cost + 0.12 * std::abs (a.back() - b.back()) + 0.05 * std::abs (a.front() - b.front());
    };
    const size_t n = chords.size();
    std::vector<std::vector<double>> best (n);
    std::vector<std::vector<int>> from (n);
    for (size_t i = 0; i < n; ++i)
        for (auto& v : options[i])
        {
            double top = i == 0 ? 0.0 : 1.0e9;
            int prev = 0;
            if (i > 0)
                for (size_t u = 0; u < options[i - 1].size(); ++u)
                    if (const double s = best[i - 1][u] + move (options[i - 1][u], v); s < top) { top = s; prev = (int) u; }
            best[i].push_back (top + own (i, v));
            from[i].push_back (prev);
        }
    std::vector<Voicing> result (n);
    int at = (int) (std::min_element (best[n - 1].begin(), best[n - 1].end()) - best[n - 1].begin());
    for (size_t i = n; i-- > 0;) { result[i] = options[i][(size_t) at]; at = from[i][(size_t) at]; }
    return result;
}

//==============================================================================
static int onsets (const char* steps)
{
    int n = 0;
    for (; *steps != 0; ++steps) n += *steps != '-' && *steps != '.' ? 1 : 0;
    return n;
}

// The rhythms of a genre, the most suitable first
static const Rhythm& pickRhythm (const std::vector<Rhythm>& list, float density, int variant, const Notes& melody, int beatsPerBar)
{
    std::vector<std::pair<double, size_t>> order;
    const double wanted = density * (double) (list.size() - 1);
    for (size_t i = 0; i < list.size(); ++i)
    {
        // hits together with the melody lock in, hits a sixteenth away from it stumble
        double together = 0.0;
        const char* s = list[i].steps;
        const int length = (int) std::strlen (s), perBar = beatsPerBar * 4;
        for (int k = 0; k < length; ++k)
        {
            if (s[k] == '-' || s[k] == '.' || k % 16 >= perBar) continue;
            const double t = (k / 16 * perBar + k % 16) * 0.25;
            double v = 0.0;
            for (auto& n : melody)
            {
                const double d = std::abs (n.start - t);
                if (d < 0.05) { v = 1.0; break; }
                if (d < 0.3) v = -0.4;
            }
            together += v / juce::jmax (1, onsets (s));
        }
        order.push_back ({ std::abs ((double) i - wanted) - 0.7 * together, i });
    }
    std::stable_sort (order.begin(), order.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    return list[order[(size_t) variant % order.size()].second];
}

static int chordIndexAt (const Chords& chords, double beat)
{
    int at = 0;
    for (size_t i = 0; i < chords.size(); ++i) if (chords[i].start <= beat + 1.0e-6) at = (int) i;
    return at;
}

// Goes through a rhythm step by step. onHit (time, length, symbol, bar)
template <typename Hit>
static void playRhythm (const char* const* perBar, int bars, int beatsPerBar, const Chords& chords, bool tieBars, Hit&& onHit)
{
    const int steps = beatsPerBar * 4;
    struct Event { double start, length; char symbol; int bar; };
    std::vector<Event> events;
    for (int b = 0; b < bars; ++b)
    {
        const char* s = perBar[b];
        const bool twoBars = std::strlen (s) == 32;
        if (twoBars && b % 2 == 1) s += 16;
        for (int k = 0; k < steps; ++k)
        {
            const char c = k < 16 ? s[k] : '-';
            const double t = b * beatsPerBar + k * 0.25;
            const bool turn = std::abs (chords[(size_t) chordIndexAt (chords, t)].start - t) < 1.0e-6;
            if (c == '.') continue;
            if (c == '-')
            {
                if (events.empty() || std::abs (events.back().start + events.back().length - t) > 1.0e-6) continue;
                if (turn) events.push_back ({ t, 0.25, events.back().symbol, b });          // a new chord under a held note
                else events.back().length += 0.25;
                continue;
            }
            if (k == 0 && tieBars && ! turn && ! events.empty() && std::strcmp (perBar[b], perBar[juce::jmax (0, b - 1)]) == 0 && onsets (s) == 1
                && b % 2 == 1 && std::abs (events.back().start + events.back().length - t) < 1.0e-6)
            {
                events.back().length += 0.25;                                               // the same chord goes on: no new hit
                continue;
            }
            events.push_back ({ t, 0.25, c, b });
        }
    }
    for (auto& e : events) onHit (e.start, e.length, e.symbol, e.bar);
}

// a key has to be let go before it is struck again
void inside::letGo (Notes& notes)
{
    for (size_t i = 0; i < notes.size(); ++i)
        for (size_t k = i + 1; k < notes.size() && notes[k].start < notes[i].end() + 1.0; ++k)      // nearly in order: a spread chord is a little late
            if (notes[k].pitch == notes[i].pitch && notes[k].start > notes[i].start && notes[k].start < notes[i].end())
                notes[i].length = juce::jmax (0.05, notes[k].start - notes[i].start);
}

static Notes makeChords (const Song& song, const Key& key, const Style& style, const Rhythm& rhythm, juce::uint32 seed)
{
    Notes out;
    const auto voicings = voiceLeading (song.chords, key, percentile (song.melody, 0.2), seed);
    const int bars = juce::roundToInt (song.beats / song.beatsPerBar);
    const std::vector<const char*> perBar ((size_t) bars, rhythm.steps);
    playRhythm (perBar.data(), bars, song.beatsPerBar, song.chords, true, [&] (double t, double length, char c, int)
    {
        const auto& v = voicings[(size_t) chordIndexAt (song.chords, t)];
        const float strong = (float) (accentAt (t, song.beatsPerBar) - 0.85) * 0.18f;
        if (c >= '1' && c <= '9')
        {
            const int i = c - '1', n = (int) v.size();
            // a broken chord rings on a little
            const double rest = song.chords[(size_t) chordIndexAt (song.chords, t)].start + song.chords[(size_t) chordIndexAt (song.chords, t)].length - t;
            out.push_back ({ t, juce::jmin (rest, length + 0.25), v[(size_t) (i % n)] + 12 * (i / n), 0.6f + strong });
            return;
        }
        for (size_t i = 0; i < v.size(); ++i)
        {
            const double spread = style.late * (double) i / (double) juce::jmax ((size_t) 1, v.size() - 1);
            out.push_back ({ t + spread, juce::jmax (0.1, length - spread - (length > 1.0 ? 0.02 : 0.05)), v[i], (c == 'X' ? 0.68f : 0.54f) + strong - (i == 0 ? 0.04f : 0.0f) });
        }
    });
    return out;
}

static Notes makeBass (const Song& song, const Key& key, const Style& style, const Rhythm& rhythm, const Rhythm& fill)
{
    Notes out;
    const auto& chords = song.chords;
    const int bars = juce::roundToInt (song.beats / song.beatsPerBar);
    std::vector<const char*> perBar ((size_t) bars, rhythm.steps);
    for (int b = 3; b < bars; b += 4) perBar[(size_t) b] = fill.steps;                      // something happens before the loop turns
    juce::ignoreUnused (style);
    const auto rootOf = [] (const Chord& c) { const int p = 24 + c.root; return p < 28 ? p + 12 : p; };
    playRhythm (perBar.data(), bars, song.beatsPerBar, chords, juce::String (rhythm.manner) == "long", [&] (double t, double length, char c, int)
    {
        const int i = chordIndexAt (chords, t);
        const auto& chord = chords[(size_t) i];
        const auto& next = chords[(size_t) (i + 1) % chords.size()];
        const int root = rootOf (chord), fifth = chord.kind == Chord::dim ? 6 : 7;
        int p = root;
        float v = 0.92f;
        switch (c)
        {
            case 'r': v = 0.74f; break;
            case 'O': p = root + 12; v = 0.84f; break;
            case '5': p = root + fifth > 43 ? root + fifth - 12 : root + fifth; v = 0.8f; break;
            case '3': p = root + (chord.kind == Chord::major ? 4 : 3); v = 0.78f; break;
            case '7': p = root + (key.has (root + 10) ? 10 : 11); if (p > 45) p -= 12; v = 0.78f; break;
            case 'L':
            {
                v = 0.76f;
                const double left = chord.start + chord.length - t;
                const int target = rootOf (next);
                if (left > song.beatsPerBar || target == root) { p = root + 12; break; }      // nowhere to lead: an octave
                p = target - 1;
                int cost = 99;
                for (int d : { -2, 2, -1, 1, 7, -5 })
                    if (key.has (target + d) && target + d >= 26 && target + d != root)
                        if (const int far = std::abs (target + d - root) + (std::abs (d) > 2 ? 5 : 0); far < cost) { cost = far; p = target + d; }
                break;
            }
            default: break;
        }
        out.push_back ({ t, juce::jmax (0.1, length - 0.02), p, v });
    });
    return out;
}

//==============================================================================
struct Line { double start, length; bool strong; int motif; };       // motif: the place inside the idea, the same number = the same turn

// The notes over a given rhythm: chord tones where it matters, small steps between them, no rubbing with the melody
static Notes sing (const Song& song, const Key& key, const std::vector<Line>& line, double centre, double reach, juce::uint32 seed, float wild)
{
    Notes out;
    if (line.empty()) return out;
    const int low = juce::jlimit (36, 100, juce::roundToInt (centre - reach)), high = juce::jlimit (low + 7, 103, juce::roundToInt (centre + reach)), S = high - low + 1;
    const size_t n = line.size();
    std::vector<std::vector<double>> best (n, std::vector<double> ((size_t) S, 1.0e9));
    std::vector<std::vector<int>> from (n, std::vector<int> ((size_t) S, 0));
    for (size_t i = 0; i < n; ++i)
    {
        const auto& l = line[i];
        const auto& chord = song.chords[(size_t) chordIndexAt (song.chords, l.start)];
        const auto pcs = chord.pitchClasses (key);
        const bool lastOne = i + 1 == n || line[i + 1].start > l.start + l.length + 0.9;
        for (int s = 0; s < S; ++s)
        {
            const int p = low + s, pc = wrap (p);
            const auto in = std::find (pcs.begin(), pcs.end(), pc);
            double cost = 0.035 * std::abs (p - centre);
            if (in == pcs.end())
            {
                if (! key.has (p)) continue;
                bool against = false;                       // G over a chord with G#: not in this bar
                for (int c : pcs) against = against || (! key.has (c) && (wrap (c - pc) == 1 || wrap (c - pc) == 11));
                if (against) continue;
                cost += l.strong || l.length > 0.8 ? 1.5 : 0.4;
                for (int c : pcs) if (wrap (c - pc) == 1 || wrap (c - pc) == 11) cost += 0.9 * juce::jmin (1.0, l.length);
                if (lastOne) cost += 1.0;
            }
            else
            {
                cost += in - pcs.begin() == 0 ? 0.12 : in - pcs.begin() >= 3 ? (lastOne ? 0.4 : 0.15) : 0.0;
                for (int c : pcs) if (l.length > 0.4 && (wrap (c - pc) == 1 || wrap (c - pc) == 11)) cost += 0.5;      // the root right next to a held major seventh
            }
            for (auto& m : song.melody)
            {
                if (m.start >= l.start + l.length) break;
                const double shared = juce::jmin (m.end(), l.start + l.length) - juce::jmax (m.start, l.start);
                if (shared < 0.05) continue;
                const int d = std::abs (m.pitch - p), w = d % 12;
                const double much = juce::jmin (1.0, 0.35 + shared);
                cost += much * (d == 0 ? 0.8 : w == 1 || w == 11 ? 2.6 : w == 6 ? 0.7 : w == 2 || w == 10 ? 0.5 : w == 0 ? 0.25 : 0.0);
            }
            cost += wild * chance (mix (mix (seed, (juce::uint32) l.motif * 7919u), (juce::uint32) (wrap (p - chord.root) + 12 * (s / 12))));
            double top = i == 0 ? 0.0 : 1.0e9;
            int prev = 0;
            if (i > 0)
                for (int u = 0; u < S; ++u)
                {
                    if (best[i - 1][(size_t) u] > 1.0e8) continue;
                    const int d = std::abs (u - s);
                    const bool phrase = l.start - line[i - 1].start - line[i - 1].length > 0.9;
                    const double jump = phrase ? 0.03 * d : d == 0 ? 0.45 : d <= 2 ? 0.0 : d <= 4 ? 0.22 : d <= 5 ? 0.4 : d == 7 ? 0.6 : d == 12 ? 0.9 : 0.5 + 0.16 * d;
                    if (const double c = best[i - 1][(size_t) u] + jump; c < top) { top = c; prev = u; }
                }
            best[i][(size_t) s] = top + cost;
            from[i][(size_t) s] = prev;
        }
    }
    int at = (int) (std::min_element (best[n - 1].begin(), best[n - 1].end()) - best[n - 1].begin());
    std::vector<int> pitches (n);
    for (size_t i = n; i-- > 0;) { pitches[i] = low + at; at = from[i][(size_t) at]; }
    for (size_t i = 0; i < n; ++i)
        out.push_back ({ line[i].start, juce::jmax (0.1, line[i].length - 0.03), pitches[i], line[i].strong ? 0.74f : 0.62f });
    return out;
}

static Notes makeSecond (const Song& song, const Key& key, const Style& style, const char* manner, float density, juce::uint32 seed)
{
    const int perBar = song.beatsPerBar * 4, bars = juce::roundToInt (song.beats / song.beatsPerBar), total = bars * perBar;
    std::vector<float> busy ((size_t) total, 0.0f);
    std::vector<char> hit ((size_t) total, 0);
    for (auto& n : song.melody)
    {
        const int a = juce::jlimit (0, total - 1, juce::roundToInt (n.start * 4.0)), b = juce::jlimit (a + 1, total, juce::roundToInt (n.end() * 4.0));
        for (int s = a; s < b; ++s) busy[(size_t) s] = juce::jmax (busy[(size_t) s], s - a < 3 ? 0.6f : 0.25f);       // a long note leaves room after a while
        busy[(size_t) a] = 1.0f;
        hit[(size_t) a] = 1;
    }
    const auto alike = [&] (int a, int b)
    {
        for (int k = 0; k < perBar; ++k) if (hit[(size_t) (a * perBar + k)] != hit[(size_t) (b * perBar + k)]) return false;
        return true;
    };
    const double middle = percentile (song.melody, 0.5);
    const juce::String how (manner);
    std::vector<Line> line;

    if (how == "together")
    {
        // under the melody, or over it when the melody is low
        const bool above = middle < 62.0;
        Notes out;
        const double least = density > 0.66f ? 0.0 : density > 0.33f ? 0.45 : 0.9;
        Note top;
        double lastStart = -1.0;
        int before = -1, melodyBefore = -1;
        for (size_t i = 0; i < song.melody.size(); ++i)
        {
            top = song.melody[i];
            if (i + 1 < song.melody.size() && std::abs (song.melody[i + 1].start - top.start) < 0.02) continue;     // the top note of a chord
            const bool onBeat = std::fmod (top.start + 1.0e-4, 1.0) < 0.02;
            if ((top.length < least && ! onBeat) || top.start - lastStart < 0.2) continue;
            const auto pcs = song.chords[(size_t) chordIndexAt (song.chords, top.start)].pitchClasses (key);
            int best = -1;
            double cost = 1.0e9;
            for (int d : { 3, 4, 5, 7, 8, 9, 12 })
            {
                const int p = above ? top.pitch + d : top.pitch - d;
                if (p < 48 || p > 98) continue;
                const bool in = std::find (pcs.begin(), pcs.end(), wrap (p)) != pcs.end();
                if (! in && ! key.has (p)) continue;
                double c = (d == 3 || d == 4 ? 0.0 : d == 8 || d == 9 ? 0.15 : d == 5 || d == 7 ? 0.7 : 1.1) + (in ? 0.0 : top.length > 0.45 || onBeat ? 0.9 : 0.25);
                bool against = false;
                for (int q : pcs) against = against || (! in && ! key.has (q) && (wrap (q - p) == 1 || wrap (q - p) == 11));
                if (against) continue;
                if (before >= 0) c += 0.05 * std::abs (p - before) + (p == before && top.pitch != melodyBefore ? 0.2 : 0.0);
                c += 0.35 * chance (mix (seed, (juce::uint32) (d * 17 + (int) (i % 5))));
                if (c < cost) { cost = c; best = p; }
            }
            if (best < 0) continue;
            out.push_back ({ top.start, juce::jmax (0.1, top.length - 0.02), best, juce::jlimit (0.3f, 0.75f, top.velocity * 0.8f) });
            before = best;
            melodyBefore = top.pitch;
            lastStart = top.start;
        }
        return out;
    }

    if (how == "long")
    {
        // one or two held notes per chord, close to each other: strings, a choir
        for (auto& c : song.chords)
        {
            const double each = density > 0.6f ? 2.0 : density > 0.25f ? (double) song.beatsPerBar : 2.0 * song.beatsPerBar;
            for (double t = c.start; t < c.start + c.length - 0.01; t += each)
                line.push_back ({ t, juce::jmin (each, c.start + c.length - t), true, (int) std::fmod (t, 2.0 * song.beatsPerBar) });
        }
        // the same height for the whole part, away from the melody
        return sing (song, key, line, middle > 79.0 ? middle - 10.0 : middle + 9.0, 8.0, seed, 0.6f);
    }

    if (how == "high")
    {
        // a pattern of chord notes up high that keeps going
        static const char* const patterns[] = { "x-------x-------", "x-----x-----x---", "x---x---x---x---", "x--x--x--x--x-x-", "x-x-x-x-x-x-x-x-", "x-xxx-xxx-xxx-xx" };
        static const int turns[][4] = { { 0, 1, 2, 1 }, { 2, 1, 0, 1 }, { 0, 2, 1, 2 }, { 1, 2, 0, 2 }, { 2, 0, 1, 0 } };
        const char* p = patterns[juce::jlimit (0, 5, juce::roundToInt (density * 4.0f + (float) (seed % 2)))];
        const int* turn = turns[(seed / 2) % 5];
        const double base = juce::jlimit (70.0, 82.0, middle + 9.0);
        Notes out;
        int k = 0, lastChord = -1;
        for (int s = 0; s < total; ++s)
        {
            const int in = s % perBar;
            if (in == 0 && (s / perBar) % 2 == 0) k = 0;
            const char c = in < 16 ? p[in] : '-';
            if (c == '-') { if (! out.empty() && std::abs (out.back().end() - s * 0.25) < 0.01) out.back().length += 0.25; continue; }
            const int ci = chordIndexAt (song.chords, s * 0.25);
            const auto pcs = song.chords[(size_t) ci].pitchClasses (key);
            juce::ignoreUnused (lastChord);
            std::vector<int> tones;
            for (size_t i = 0; i < pcs.size() && tones.size() < 3; ++i)
            {
                // the root gives way to a colour when there is one
                const size_t pickOne = pcs.size() > 3 && i == 0 ? pcs.size() - 1 : i;
                int t = juce::roundToInt (base) - 6;
                while (wrap (t) != pcs[pickOne]) ++t;
                tones.push_back (t);
            }
            std::sort (tones.begin(), tones.end());
            out.push_back ({ s * 0.25, 0.25, tones[(size_t) turn[k % 4]], accentAt (s * 0.25, song.beatsPerBar) > 1.1 ? 0.62f : 0.5f });
            ++k;
        }
        for (auto& n : out) n.length = juce::jmax (0.1, n.length - 0.03);
        return out;
    }

    // ---- "answer": speaks where the melody is silent
    const float wanted = 1.6f + 4.6f * density;
    float full = 0.0f;                                       // a melody without rests leaves only the ends of the phrases
    for (float b : busy) full += b / (float) total;
    const bool everyOther = bars > 1 && density < juce::jlimit (0.34f, 0.8f, 0.34f + (full - 0.45f) * 1.4f);
    std::vector<int> chosen ((size_t) bars, -1);
    for (int b = 0; b < bars; ++b)
    {
        for (int e = b - 2; e >= 0 && chosen[(size_t) b] < 0; e -= 2)
            if (alike (e, b) && (b % 4 != 3 || density < 0.3f)) chosen[(size_t) b] = chosen[(size_t) e];
        if (chosen[(size_t) b] >= 0) continue;
        double top = -1.0e9;
        for (size_t r = 0; r < style.second.size(); ++r)
        {
            double s = 0.0;
            const int count = onsets (style.second[r]);
            for (int k = 0; k < juce::jmin (16, perBar); ++k)
                if (style.second[r][k] == 'x') s += (0.75 - 1.5 * busy[(size_t) (b * perBar + k)]) / juce::jmax (1, count);
            s -= 0.16 * std::abs ((float) count - wanted);
            s += 0.5 * chance (mix (seed + 5u, (juce::uint32) (r * 31 + (size_t) (b % 4))));
            if (s > top) { top = s; chosen[(size_t) b] = (int) r; }
        }
        // in a full bar it is better to be silent, unless a busy part was asked for
        if (top < -0.55 + 0.2 * density) chosen[(size_t) b] = 1000;
    }
    for (int b = 0; b < bars; ++b)
    {
        if (everyOther && b % 2 == 0) continue;
        if (chosen[(size_t) b] == 1000) continue;
        const char* s = style.second[(size_t) chosen[(size_t) b]];
        for (int k = 0; k < juce::jmin (16, perBar); ++k)
        {
            const double t = b * song.beatsPerBar + k * 0.25;
            if (s[k] == 'x') line.push_back ({ t, 0.25, k % 4 == 0, chosen[(size_t) b] * 16 + k });
            else if (s[k] == '-' && ! line.empty() && std::abs (line.back().start + line.back().length - t) < 0.01 && std::abs (song.chords[(size_t) chordIndexAt (song.chords, t)].start - t) > 0.01)
                line.back().length += 0.25;
        }
    }
    if (line.empty())                                                             // no room at all: one short answer at the end
        for (double before : { 2.0, 1.0 })
            line.push_back ({ song.beats - before, 1.0, true, (int) before });
    const double centre = middle > 79.0 ? middle - 10.0 : middle + 8.0;
    return sing (song, key, line, centre, 8.0, seed, 0.95f);
}

//==============================================================================
Song accompany (const Melody& m, const Choice& choice)
{
    Song song;
    if (m.isEmpty()) return song;
    const auto& style = styleOf ((int) choice.genre);
    const auto& key = choice.key;
    const int bars = juce::jmax (4, m.bars);
    song.beatsPerBar = m.beatsPerBar;
    song.beats = bars * m.beatsPerBar;
    song.melody = repeated (m, song.beats);

    const auto list = offersFor (song.melody, bars, m.beatsPerBar, choice);
    const auto& chosen = list[(size_t) juce::jmax (0, choice.harmony) % list.size()];
    for (int b = 0; b < bars; ++b)
    {
        auto c = chordOf (chosen.perBar[(size_t) b], key);
        c.start = b * m.beatsPerBar;
        c.length = m.beatsPerBar;
        // the same chord goes on, but never longer than two bars and never over the middle of the loop
        if (! song.chords.empty() && b % 2 == 1 && song.chords.back().root == c.root && song.chords.back().kind == c.kind) song.chords.back().length += c.length;
        else song.chords.push_back (c);
    }
    for (auto& c : song.chords)
    {
        const auto place = mix ((juce::uint32) (choice.harmony + 1) * 101u, (juce::uint32) (c.root * 4 + c.kind));
        const double end = c.start + c.length;
        if (c.kind != Chord::dim && style.seventh > 0.2f + 0.6f * chance (place))
        {
            const int seventh = key.has (c.root + 10) ? c.root + 10 : key.has (c.root + 11) && c.kind == Chord::major ? c.root + 11 : -1;
            if (seventh >= 0 && ! rubs (song.melody, wrap (seventh), c.start, end)) c.colour |= 1;
        }
        if (c.kind != Chord::dim && key.has (c.root + 2) && style.ninth > 0.2f + 0.6f * chance (place + 1u) && ! rubs (song.melody, wrap (c.root + 2), c.start, end)) c.colour |= 2;
    }

    const auto variant = [&] (Part p) { return juce::jmax (0, choice.variant[(size_t) p]); };
    const auto density = [&] (Part p) { return juce::jlimit (0.0f, 1.0f, choice.density[(size_t) p]); };
    const auto& chordRhythm = pickRhythm (style.chords, density (chordPart), variant (chordPart), song.melody, m.beatsPerBar);
    const auto& bassRhythm = pickRhythm (style.bass, density (bassPart), variant (bassPart), song.melody, m.beatsPerBar);
    const Rhythm* fill = &bassRhythm;
    if (density (bassPart) > 0.25f)
        for (size_t i = 0; i + 1 < style.bass.size(); ++i) if (&style.bass[i] == &bassRhythm) fill = &style.bass[i + 1];
    const char* manner = style.manners[(size_t) variant (secondPart) % style.manners.size()];
    song.parts[chordPart] = makeChords (song, key, style, chordRhythm, (juce::uint32) (variant (chordPart) / (int) style.chords.size()));
    song.parts[bassPart] = makeBass (song, key, style, bassRhythm, *fill);
    song.parts[secondPart] = makeSecond (song, key, style, manner, density (secondPart), mix (77u, (juce::uint32) variant (secondPart)));
    if (song.parts[secondPart].empty())                  // nothing of that kind fits such a melody
        song.parts[secondPart] = makeSecond (song, key, style, manner = "answer", juce::jmax (0.4f, density (secondPart)), 5u);
    for (auto& part : song.parts) letGo (part);
    song.manner[chordPart] = chordRhythm.manner;
    song.manner[bassPart] = bassRhythm.manner;
    song.manner[secondPart] = manner;
    addDrums (song, choice);
    return song;
}

Song drumsAlone (const Choice& choice)
{
    Song song;
    song.beats = (choice.bars >= 8 ? 8 : 4) * 4.0;
    addDrums (song, choice);
    return song;
}

int numVariants (Genre genre, Part p)
{
    const auto& s = styleOf ((int) genre);
    return isDrum (p) ? numDrumVariants (genre, p) : p == chordPart ? (int) s.chords.size() : p == bassPart ? (int) s.bass.size() : (int) s.manners.size() * 3;
}

Genre guessGenre (double bpm)
{
    return bpm <= 0.0 ? Genre::trap : bpm < 92.0 ? Genre::rnb : bpm < 117.0 ? Genre::pop : bpm < 131.0 ? Genre::house : Genre::trap;
}
}
