#include "Ideas.h"
#include "Inside.h"
#include "Styles.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace music
{
using namespace inside;

// How melodies of a genre move. Rhythms are halves of a bar: x a note, - it goes on, . a rest
struct Taste
{
    std::vector<const char*> halves;
    float repeat, leap;                                  // chances: the same note again, more than a step
    int centre;                                          // MIDI, where the melody lives
    double fewest, most;                                 // notes per bar
    float major;                                         // how often in a major key
};

static const Taste& tasteOf (Genre genre)
{
    static const Taste all[] =
    {
        // trap: a short figure that comes round, much on one note
        { { "x--x--x-", "x---x---", "x-x-x---", "x--x----", "x-x---x-", "..x-x-x-", "x-------", "x---x-x-", "..x---x-" }, 0.24f, 0.30f, 74, 3.0, 6.5, 0.05f },
        // drill: threes against the beat, wide jumps
        { { "x--x--x-", "x--x--x-", "x-----x-", "x--x----", "...x--x-", "x-------", "x--x-x--", "..x--x--" }, 0.14f, 0.40f, 73, 2.5, 6.0, 0.03f },
        // plugg: bright and bouncing
        { { "x-x---x-", "x---x-x-", "..x-x-x-", "x-x-x---", "x--x--x-", "x---x---", "..x-x---", "x-x-x-x-" }, 0.16f, 0.36f, 77, 3.5, 7.0, 0.30f },
        // phonk: a hard riff on few notes
        { { "x-x-x-x-", "x--x--x-", "x-x---x-", "x-x-x---", "x--x-x--", "x---x-x-" }, 0.34f, 0.26f, 71, 4.5, 8.0, 0.0f },
        // r&b: runs down the scale and long ends
        { { "..x-x-x-", "x-------", "x-x-x---", "x--x----", "....x-x-", "x---x-x-", "..x---x-", "x-x-----" }, 0.12f, 0.24f, 73, 2.5, 5.5, 0.20f },
        // lo-fi: lazy, often after the beat
        { { "..x-x---", "x-------", "..x-x-x-", "x-x-----", "....x-x-", "x---x---", "..x---x-", "x-x-x---" }, 0.12f, 0.28f, 74, 2.0, 5.0, 0.30f },
        // pop: to sing along
        { { "x---x---", "x-x-x---", "x---x-x-", "x-x-x-x-", "x--x--x-", "x-------", "..x-x-x-", "x-x---x-" }, 0.22f, 0.22f, 72, 3.5, 6.5, 0.40f },
        // house: between the beats
        { { "x--x--x-", "..x---x-", "x-x---x-", "..x-x-x-", "x--x--x-", "x---..x-", "x-x-x---", "x-------" }, 0.22f, 0.30f, 75, 3.5, 7.0, 0.05f },
    };
    return all[(int) genre];
}

Key keyFor (Genre genre, juce::uint32 seed)
{
    static const int common[] = { 6, 1, 8, 9, 4, 11, 5, 0, 7, 2, 3, 10 };       // the first ones more often
    Dice d { mix (seed, 0x6b65u) };
    const float x = d.next();
    return { common[juce::jmin (11, (int) (x * x * 12.0f))], ! d.lucky (tasteOf (genre).major) };
}

//==============================================================================
namespace
{
    struct Hit { int step, length; };                    // sixteenths
    struct Figure
    {
        juce::String rhythm;                             // one bar
        std::vector<int> line;                           // steps on the scale, counted from its first note
    };

    std::vector<Hit> hitsOf (const juce::String& rhythm)
    {
        std::vector<Hit> hits;
        for (int i = 0; i < rhythm.length(); ++i)
        {
            if (rhythm[i] == 'x') hits.push_back ({ i, 1 });
            else if (rhythm[i] == '-' && ! hits.empty() && hits.back().step + hits.back().length == i) ++hits.back().length;
        }
        return hits;
    }

    // a walk on the scale: small steps, a jump is answered by going back, and it stays within an octave
    std::vector<int> walk (Dice& d, const Taste& t, int count, int direction)
    {
        std::vector<int> line;
        int at = 0, last = 0;
        for (int i = 0; i < count; ++i)
        {
            if (i > 0)
            {
                int step;
                if (std::abs (last) >= 3) step = last > 0 ? -1 : 1;
                else if (d.lucky (t.repeat) && last != 0) step = 0;
                else
                {
                    const bool on = d.lucky (0.62f);
                    const int way = on ? direction : -direction;
                    step = way * (d.lucky (t.leap) ? 2 + d.below (3) : 1);
                    if (! on) direction = -direction;
                }
                if (std::abs (at + step) > 5) step = -step;
                at += step;
                last = step;
            }
            line.push_back (at);
        }
        return line;
    }

    juce::String barRhythm (Dice& d, const Taste& t)
    {
        for (int i = 0; i < 12; ++i)
        {
            const juce::String s = juce::String (d.from (t.halves)) + d.from (t.halves);
            const double n = (double) hitsOf (s).size();
            if (n >= t.fewest && n <= t.most && (s[0] == 'x' || d.lucky (0.3f))) return s;
        }
        return "x---x---x-------";
    }

    // a relative of a figure: the beginning is known, the end is new
    Figure answerTo (Dice& d, const Taste& t, const Figure& a)
    {
        Figure b = a;
        const float how = d.next();
        if (how < 0.55f) b.rhythm = a.rhythm.substring (0, 8) + d.from (t.halves);
        else if (how < 0.75f) b.rhythm = juce::String (d.from (t.halves)) + a.rhythm.substring (8);
        const int n = (int) hitsOf (b.rhythm).size(), keep = juce::jmin ((int) a.line.size(), n, how < 0.75f && how >= 0.55f ? 1 : (int) hitsOf (a.rhythm.substring (0, 8)).size());
        const auto tail = walk (d, t, n - keep + 1, d.lucky (0.5f) ? 1 : -1);
        b.line.assign (a.line.begin(), a.line.begin() + keep);
        const int from = keep > 0 ? b.line.back() : 0;
        for (int i = keep; i < n; ++i) b.line.push_back (juce::jlimit (-5, 5, from + tail[(size_t) (i - keep + 1)]));
        return b;
    }

    // the last bar comes to rest
    Figure ending (Dice& d, const Taste& t, const Figure& a)
    {
        static const std::vector<const char*> rests { "x-------", "x---....", "x-------", "x---x---", "x-----x-" };
        Figure c;
        c.rhythm = a.rhythm.substring (0, 8) + d.from (rests);
        const int n = (int) hitsOf (c.rhythm).size(), known = juce::jmin ((int) a.line.size(), (int) hitsOf (a.rhythm.substring (0, 8)).size());
        c.line.assign (a.line.begin(), a.line.begin() + juce::jmin (known, n));
        while ((int) c.line.size() < n) c.line.push_back (juce::jlimit (-5, 5, (c.line.empty() ? 0 : c.line.back()) + (d.lucky (0.65f) ? -1 : 1) * (d.lucky (t.leap) ? 2 : 1)));
        return c;
    }

    // a step on the scale of the key, 0 = the tonic in the octave of the melody; relative to that tonic
    int semitones (int degree, bool minor)
    {
        static const int minorSteps[] = { 0, 2, 3, 5, 7, 8, 10 }, majorSteps[] = { 0, 2, 4, 5, 7, 9, 11 };
        const int octave = (int) std::floor (degree / 7.0), in = degree - octave * 7;
        return octave * 12 + (minor ? minorSteps : majorSteps)[in];
    }

    // a chord with a note from outside the key pulls its neighbour along: G becomes G# over E major in A minor
    int onto (int pitch, const Chord& c, const Key& home)
    {
        if (noteOnChord (pitch, c) >= 0.85) return pitch;
        for (int p : c.pitchClasses (home))
            for (int by : { 1, -1 })
                if (wrap (pitch + by) == p && ! home.has (p)) return pitch + by;
        return pitch;
    }

    struct Candidate { Idea idea; double score = -1.0e9; };

    Candidate write (const Key& home, Genre genre, juce::uint32 seed, const juce::StringArray& over)
    {
        constexpr int bars = 4;
        // everything is written with the tonic at 0 and moved to its place at the end
        const auto& t = tasteOf (genre);
        const auto& style = styleOf ((int) genre);
        Dice d { seed };
        Candidate c;
        std::vector<const char*> degrees;
        if (! over.isEmpty())
        {
            for (auto& o : over) if (auto* known = knownDegree (o)) degrees.push_back (known);
        }
        if (degrees.empty())
        {
            const auto& list = home.minor ? style.minorChords : style.majorChords;
            const float x = d.next();
            const auto chosen = words (list[(size_t) juce::jmin ((int) list.size() - 1, (int) (x * std::sqrt (x) * (float) list.size()))]);
            const bool slow = chosen.size() == 2 && d.lucky (0.3f + 0.7f * style.slow);
            for (int b = 0; b < bars; ++b) degrees.push_back (chosen[(size_t) (slow ? b / 2 : b) % chosen.size()]);
        }
        std::vector<Chord> chords;
        for (int b = 0; b < bars; ++b)
        {
            c.idea.chords.add (degrees[(size_t) b % degrees.size()]);
            chords.push_back (chordOf (degrees[(size_t) b % degrees.size()], home));
        }

        // ---- the figures and their order ----
        std::vector<Figure> figures (4);
        figures[0].rhythm = barRhythm (d, t);
        figures[0].line = walk (d, t, (int) hitsOf (figures[0].rhythm).size(), d.lucky (0.5f) ? 1 : -1);
        figures[1] = answerTo (d, t, figures[0]);
        figures[2] = ending (d, t, d.lucky (0.6f) ? figures[0] : figures[1]);
        figures[3] = answerTo (d, t, figures[1]);
        static const std::vector<const char*> forms { "0102", "0001", "0101", "0012", "0102", "0132" };
        const char* form = d.from (forms);

        // ---- onto the chords ----
        const int middle = 2 + d.below (4);
        int before = 1000;
        std::vector<std::pair<int, int>> done;           // figure and place of every bar, so that a bar that returns sounds the same
        std::vector<int> degreeOf;
        auto& notes = c.idea.melody.notes;
        for (int b = 0; b < bars; ++b)
        {
            const int which = form[b] - '0';
            const auto& f = figures[(size_t) which];
            const auto hits = hitsOf (f.rhythm);
            const auto& chord = chords[(size_t) b];
            int best = middle;
            double top = -1.0e9;
            for (int at = middle - 3; at <= middle + 3; ++at)
            {
                double s = -0.07 * std::abs (at - middle);
                for (size_t i = 0; i < hits.size(); ++i)
                {
                    const int p = onto (semitones (at + f.line[i], home.minor) + home.tonic, chord, home);
                    s += noteOnChord (p, chord) * accentAt (hits[i].step * 0.25, 4) * std::pow (hits[i].length * 0.25, 0.7) / 3.0;
                }
                for (auto& o : done) if (o.first == which && o.second == at) s += 0.35;
                if (before < 1000 && ! hits.empty()) s -= 0.10 * juce::jmax (0, std::abs (at + f.line[0] - before) - 2);
                if (s > top) { top = s; best = at; }
            }
            done.push_back ({ which, best });
            for (size_t i = 0; i < hits.size(); ++i)
            {
                int degree = best + f.line[i];
                const auto pitchAt = [&] (int deg) { return onto (semitones (deg, home.minor) + home.tonic, chord, home); };
                // long and accented notes have to belong to the chord
                const bool stands = hits[i].length >= 4 || hits[i].step % 8 == 0;
                if (stands && noteOnChord (pitchAt (degree), chord) < 0.3)
                {
                    const int way = before < 1000 && before > degree ? 1 : -1;
                    for (int by : { way, -way, 2 * way, -2 * way }) if (noteOnChord (pitchAt (degree + by), chord) >= 0.85) { degree += by; break; }
                }
                before = degree;
                degreeOf.push_back (degree);
                const float accent = (float) accentAt (hits[i].step * 0.25, 4);
                notes.push_back ({ b * 4.0 + hits[i].step * 0.25, hits[i].length * 0.25, pitchAt (degree), juce::jlimit (0.4f, 1.0f, 0.34f + 0.34f * accent + 0.08f * (d.next() - 0.5f)) });
            }
        }
        if (notes.size() < 5) return c;

        // ---- how good is it ----
        double score = 0.0;
        {
            Chords timed = chords;
            for (int b = 0; b < bars; ++b) { timed[(size_t) b].start = b * 4.0; timed[(size_t) b].length = 4.0; }
            score += 1.6 * fitOf (notes, timed, 4);
        }
        int low = 999, high = -999, steps = 0, run = 1, longest = 1, wide = 0, peaks = 0;
        std::set<int> used;
        for (size_t i = 0; i < notes.size(); ++i)
        {
            low = juce::jmin (low, notes[i].pitch);
            high = juce::jmax (high, notes[i].pitch);
            used.insert (notes[i].pitch);
            if (i == 0) continue;
            const int by = notes[i].pitch - notes[i - 1].pitch, size = std::abs (by);
            steps += size >= 1 && size <= 2;
            run = size == 0 ? run + 1 : 1;
            longest = juce::jmax (longest, run);
            if (size > 9 || size == 6) ++wide;
            if (i > 1 && size > 4 && (notes[i - 1].pitch - notes[i - 2].pitch) * by > 0 && std::abs (notes[i - 1].pitch - notes[i - 2].pitch) > 4) ++wide;      // two jumps the same way
        }
        for (auto& n : notes) peaks += n.pitch == high;
        const int range = high - low;
        const double perBar = (double) notes.size() / bars, share = (double) steps / (double) (notes.size() - 1);
        score -= 0.09 * juce::jmax (0, 5 - range) + 0.12 * juce::jmax (0, range - 14);
        score -= 0.30 * wide + 0.35 * juce::jmax (0, longest - (t.repeat > 0.3f ? 4 : 3));
        score -= 1.2 * std::abs (juce::jlimit (0.35, 0.8, share) - share);
        score -= 0.35 * juce::jmax (0, 4 - (int) used.size());
        score -= 0.25 * (juce::jmax (0.0, t.fewest - perBar) + juce::jmax (0.0, perBar - t.most));
        if (peaks <= bars / 2) score += 0.15;            // one place to look forward to
        score -= 0.06 * juce::jmax (0, std::abs (notes.back().pitch - notes.front().pitch) - 4);         // it comes round
        const int last = wrap (notes.back().pitch - home.tonic);
        score += last == 0 ? 0.15 : last == 7 || last == 3 || last == 4 ? 0.08 : 0.0;
        c.idea.melody.bars = bars;
        const auto heard = findKey (c.idea.melody).best;
        if (heard == home) score += 0.35;
        else if (heard.minor != home.minor && wrap (heard.tonic - home.tonic) == (home.minor ? 3 : 9)) score += 0.12;
        c.score = score;

        // ---- to its place ----
        const double mean = (low + high) * 0.5;
        const int up = (int) std::floor ((t.centre - (mean - home.tonic) - 6.0) / 12.0 + 0.5) * 12 - (home.tonic > 6 ? 12 : 0);       // seen from the tonic, so that another key only transposes
        const int by = up + (low + up < 53 ? 12 : high + up > 94 ? -12 : 0);
        for (auto& n : notes) n.pitch += by;
        return c;
    }
}

// eight bars: the same melody again, but it answers itself and ends another way
static void goOn (Idea& idea, const Key& key, juce::uint32 seed)
{
    auto& m = idea.melody;
    const auto first = m.notes;
    Dice d { mix (seed, 0x7061u) };
    const bool lift = d.lucky (0.4f);
    const auto move = [&key] (int pitch, int by, const Chord& c)
    {
        while (! key.has (pitch)) ++pitch;
        for (int left = std::abs (by); left > 0;) { pitch += by > 0 ? 1 : -1; if (key.has (pitch)) --left; }
        return onto (pitch, c, key);
    };
    for (int b = 0; b < 4; ++b)
    {
        const auto chord = chordOf (knownDegree (idea.chords[b]), key);
        Notes bar;
        for (auto n : first) if (n.start >= b * 4.0 && n.start < b * 4.0 + 4.0) { n.start += 16.0; bar.push_back (n); }
        const bool changes = b == 1 || b == 3 || (b == 2 && lift);
        if (changes && ! bar.empty())
        {
            const double from = b == 2 ? 0.0 : bar.back().start < 16.0 + b * 4.0 + 2.0 ? bar.back().start : 16.0 + b * 4.0 + 2.0;
            Notes best = bar;
            double top = -1.0e9;
            for (int by : { -3, -2, -1, 1, 2, 3 })
            {
                Notes other = bar;
                double s = -0.05 * std::abs (by) + 0.12 * d.next() + (b == 2 && by > 0 ? 0.4 : 0.0);
                for (auto& n : other)
                {
                    if (n.start < from - 0.01) continue;
                    const int was = n.pitch;
                    n.pitch = move (n.pitch, by, chord);
                    s += noteOnChord (n.pitch, chord) * accentAt (n.start, 4) * std::pow (n.length, 0.7) / 2.0;
                    if (b == 3 && n.start == other.back().start && wrap (n.pitch - key.tonic) == 0) s += 0.5;
                    if (n.pitch == was) s -= 0.3;
                }
                if (s > top) { top = s; best = other; }
            }
            bar = best;
        }
        m.notes.insert (m.notes.end(), bar.begin(), bar.end());
    }
    m.bars = 8;
    for (int b = 0; b < 4; ++b) idea.chords.add (juce::String (idea.chords[b]));
}

Idea makeIdea (const Key& key, Genre genre, int bars, juce::uint32 seed, const juce::StringArray& over)
{
    Candidate best;
    for (juce::uint32 i = 0; i < 40; ++i)
    {
        auto c = write (key, genre, mix (seed, i + 1u), over);
        if (c.score > best.score) best = std::move (c);
    }
    if (bars >= 8) goOn (best.idea, key, seed);
    letGo (best.idea.melody.notes);
    return best.idea;
}
}
