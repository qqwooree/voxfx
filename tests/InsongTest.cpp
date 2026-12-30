// Tests of Insong's musical part.
//   InsongTest check [1 | 2]         rules that must hold for every melody, genre and variant; 1 and 2 are halves that can run side by side
//   InsongTest songs <pieces> <answers>   the same rules on real melodies, see tests/insong_songs.py
//   InsongTest ideas <count> <out.txt>    melodies from nothing for tests/insong_copies.py: are they like known songs?
//   InsongTest show <out dir>        what it offers, as JSON for tests/insong_sheet.py, and MIDI files
#include "Drums.h"
#include "Ideas.h"
#include <iostream>
#include <map>
#include <set>

using namespace music;
static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    if (! ok || ! what.startsWith ("~")) std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

struct Example { const char* name; Key key; Genre genre; int beatsPerBar; const char* notes; };   // "pitch:length" in sixteenths, "-" = rest
static const Example examples[] =
{
    { "trap",   { 6, true },  Genre::trap, 4,  "78:3 73:3 76:2 73:2 71:2 69:4  78:3 73:3 76:2 80:2 78:2 76:4  78:3 73:3 76:2 73:2 71:2 69:4  71:3 73:3 69:2 68:4 66:4" },
    { "drill",  { 0, true },  Genre::drill, 4, "72:3 75:3 79:6 -:4  80:3 79:3 75:6 -:4  72:3 75:3 79:6 -:4  77:3 75:3 74:6 71:4" },
    { "plugg",  { 5, true },  Genre::plugg, 4, "80:4 77:2 75:2 77:8  80:4 77:2 75:2 72:8  80:4 82:2 84:2 82:4 80:4  77:6 75:2 77:8" },
    { "phonk",  { 4, true },  Genre::phonk, 4, "76:2 76:2 79:2 76:2 74:2 76:2 71:2 74:2  76:2 76:2 79:2 76:2 81:2 79:2 76:2 74:2" },
    { "rnb",    { 10, true }, Genre::rnb, 4,   "77:6 75:2 73:4 70:4  -:4 72:2 73:2 75:4 73:4  77:6 78:2 77:4 73:4  75:4 73:2 72:2 70:8" },
    { "lofi",   { 9, true },  Genre::lofi, 4,  "-:2 76:2 79:2 81:4 79:2 76:4  -:2 74:2 76:2 79:4 76:2 74:4  -:2 72:2 74:2 76:4 74:2 72:4  71:4 74:4 69:8" },
    { "pop",    { 7, false }, Genre::pop, 4,   "74:2 74:2 76:4 74:2 71:2 67:4  69:2 71:2 74:4 71:8  76:2 76:2 79:4 76:2 74:2 71:4  69:4 71:4 69:4 66:4" },
    { "house",  { 2, true },  Genre::house, 4, "74:3 77:3 81:2 79:3 77:3 76:2  74:3 77:3 81:2 82:3 81:3 77:2  74:3 77:3 81:2 79:3 77:3 76:2  72:3 76:3 79:2 77:4 76:4" },
    { "low",    { 9, true },  Genre::trap, 4,  "57:4 60:4 64:6 62:2  60:4 59:4 57:8" },                                          // two bars, low
    // old tunes with chords everybody knows
    { "korobeiniki", { 9, true }, Genre::pop, 4, "76:4 71:2 72:2 74:4 72:2 71:2  69:4 69:2 72:2 76:4 74:2 72:2  71:6 72:2 74:4 76:4  72:4 69:4 69:8" },
    { "ode",    { 2, false }, Genre::pop, 4,   "78:4 78:4 79:4 81:4  81:4 79:4 78:4 76:4  74:4 74:4 76:4 78:4  78:6 76:2 76:8  78:4 78:4 79:4 81:4  81:4 79:4 78:4 76:4  74:4 74:4 76:4 78:4  76:6 74:2 74:8" },
    { "twinkle", { 0, false }, Genre::pop, 4,  "72:4 72:4 79:4 79:4  81:4 81:4 79:8  77:4 77:4 76:4 76:4  74:4 74:4 72:8" },
    { "waltz",  { 9, true },  Genre::rnb, 3,   "69:4 72:8  74:4 76:6 77:2 76:4  74:8 71:4 67:6 69:2 71:4" },
};

static Melody read (const Example& e)
{
    Notes notes;
    double t = 0.0;
    for (auto& w : juce::StringArray::fromTokens (e.notes, " ", {}))
    {
        if (w.isEmpty()) continue;
        const double length = w.fromFirstOccurrenceOf (":", false, false).getDoubleValue() / 4.0;
        if (! w.startsWith ("-")) notes.push_back ({ t, length, w.getIntValue(), 0.8f });
        t += length;
    }
    return tidy (notes, e.beatsPerBar, false);
}

static double clashes (const Notes& a, const Notes& b)       // share of the time two parts are a semitone apart
{
    double bad = 0.0, all = 0.0;
    for (auto& x : a)
        for (auto& y : b)
            if (const double s = juce::jmin (x.end(), y.end()) - juce::jmax (x.start, y.start); s > 0.02)
            {
                all += s;
                const int d = std::abs (x.pitch - y.pitch) % 12;
                if (d == 1 || d == 11) bad += s;
            }
    return all > 0.0 ? bad / all : 0.0;
}

static void drumRules (const Choice& c, const Song& s, const juce::String& where, std::set<juce::String>& manners)
{
    const auto again = s.chords.empty() ? drumsAlone (c) : Song();
    std::set<int> hats, opens;
    for (int p = numTuned; p < numParts; ++p)
    {
        const auto& part = s.parts[(size_t) p];
        const juce::String who = "drum " + juce::String (p) + " (" + s.manner[(size_t) p] + ")";
        if (s.chords.empty()) check (again.parts[(size_t) p] == part, where + "the same again, " + who);
        check (*s.manner[(size_t) p] != 0, where + who + " has a name");
        std::map<int, double> until;
        std::set<int> bars;
        double before = -1.0;
        for (auto& n : part)
        {
            check (n.start >= before && n.end() <= s.beats + 1.0e-6 && n.length > 0.05, where + "in order and inside the loop, " + who);
            check (n.velocity >= 0.25f && n.velocity <= 1.0f, where + "velocity " + who);
            const int note = n.pitch;
            check (p == kickPart ? note == kickNote : p == snarePart ? note == snareNote || note == clapNote : p == hatPart ? note == hatNote : p == openPart ? note == openNote : note == rimNote || note == cowbellNote || note == shakerNote || note == clavesNote, where + "the right drum, " + who);
            if (until.count (note)) check (until[note] <= n.start + 1.0e-6, where + "not struck while it is held, " + who);
            until[note] = n.end();
            before = n.start;
            bars.insert ((int) (n.start / s.beatsPerBar));
            if (p == hatPart) hats.insert ((int) std::floor (n.start * 4.0 + 0.01));
            if (p == openPart) opens.insert ((int) std::floor (n.start * 4.0 + 0.01));
        }
        if (p == kickPart || p == hatPart) check ((int) bars.size() == juce::roundToInt (s.beats / s.beatsPerBar), where + "plays in every bar, " + who);
        if (p == kickPart && ! part.empty() && std::strcmp (s.manner[kickPart], "withbass") != 0) check (part[0].start == 0.0, where + "the kick begins the loop, " + who);
        manners.insert (juce::String (p) + " " + s.manner[(size_t) p]);
    }
    for (int k : opens) check (hats.count (k) == 0, where + "one hat at a time");
}

// what must hold for every song
static void rules (const Melody& melody, const Choice& c, const Song& s, const juce::String& where, std::set<juce::String>& manners)
{
    drumRules (c, s, where, manners);
    const auto again = accompany (melody, c);
    for (int p = 0; p < numTuned; ++p)
    {
        const auto& part = s.parts[(size_t) p];
        check (again.parts[(size_t) p] == part, where + "the same again, part " + juce::String (p));
        check (! part.empty(), where + "part " + juce::String (p) + " has notes (" + s.manner[(size_t) p] + ")");
        std::map<int, double> until;
        double before = -1.0;
        for (auto& n : part)
        {
            check (n.start >= 0.0 && n.end() <= s.beats + 1.0e-6 && n.length > 0.05, where + "inside the loop, part " + juce::String (p));
            check (n.velocity > 0.2f && n.velocity <= 1.0f, where + "velocity " + juce::String (n.velocity));
            const int low = p == bassPart ? 26 : p == chordPart ? 43 : 48, high = p == bassPart ? 52 : p == chordPart ? 84 : 98;
            check (n.pitch >= low && n.pitch <= high, where + "part " + juce::String (p) + " (" + s.manner[(size_t) p] + ") pitch " + juce::String (n.pitch));
            if (until.count (n.pitch)) check (until[n.pitch] <= n.start + 1.0e-6, where + "a key is not struck while it is held, part " + juce::String (p) + " (" + s.manner[(size_t) p] + ")");
            until[n.pitch] = n.end();
            if (p == bassPart) { check (before <= n.start + 1.0e-6, where + "one bass note at a time"); before = n.end(); }
        }
        manners.insert (juce::String (p) + " " + s.manner[(size_t) p]);
    }
}

// real melodies, see tests/insong_songs.py
static void songs (const juce::File& pieces, const juce::File& answers)
{
    juce::StringArray lines, out;
    pieces.readLines (lines);
    std::set<juce::String> manners;
    std::vector<double> fits, second, chord, against;
    double ms = 0.0, slowest = 0.0;
    int index = 0;
    for (auto& line : lines)
    {
        const auto part = juce::StringArray::fromTokens (line, "|", {});
        if (part.size() < 3) continue;
        Notes notes;
        for (auto& n : juce::StringArray::fromTokens (part[2], ";", {}))
        {
            const auto v = juce::StringArray::fromTokens (n, " ", {});
            notes.push_back ({ v[0].getDoubleValue(), v[1].getDoubleValue(), v[2].getIntValue(), 0.8f });
        }
        const auto melody = tidy (notes, 4, false);
        const auto k = findKey (melody);
        out.add (part[0] + " " + juce::String (k.best.tonic) + " " + juce::String ((int) k.best.minor) + " " + juce::String (k.second.tonic) + " " + juce::String ((int) k.second.minor) + " " + juce::String (k.confidence, 2));
        for (int v = 0; v < 2; ++v)
        {
            Choice c;
            c.key = k.best;
            c.genre = (Genre) ((index + v * 3) % numGenres);
            if (v > 0) { c.harmony = 1 + index % 7; c.variant = { index % 7, index % 5, index % 9, index % 4, index % 5, index % 11, index % 3, index % 6 }; for (int p = 0; p < numParts; ++p) c.density[(size_t) p] = (float) ((index + p) % 5) / 4.0f; }
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto s = accompany (melody, c);
            const double took = juce::Time::getMillisecondCounterHiRes() - t0;
            ms += took;
            slowest = juce::jmax (slowest, took);
            const auto where = "~" + part[0] + "#" + juce::String (index) + " genre " + juce::String ((int) c.genre) + " variant " + juce::String (v) + ": ";
            rules (melody, c, s, where, manners);
            if (v == 0) fits.push_back (fitOf (s.melody, s.chords, 4));
            second.push_back (clashes (s.parts[secondPart], s.melody));
            chord.push_back (clashes (s.parts[chordPart], s.melody));
            against.push_back (clashes (s.parts[secondPart], s.parts[chordPart]));
        }
        ++index;
    }
    answers.replaceWithText (out.joinIntoString ("\n") + "\n", false, false, "\n");
    const auto say = [] (const char* what, std::vector<double> v)
    {
        std::sort (v.begin(), v.end());
        double sum = 0.0;
        for (double x : v) sum += x;
        std::cout << "      " << juce::String (what).paddedRight (' ', 34) << "mean " << juce::String (sum / (double) v.size(), 3) << "  1 % " << juce::String (v[v.size() / 100], 2) << "  median " << juce::String (v[v.size() / 2], 2)
                  << "  99 % " << juce::String (v[v.size() * 99 / 100], 2) << "  most " << juce::String (v.back(), 2) << std::endl;
    };
    say ("first chords carry the melody", fits);
    say ("second melody rubs with the first", second);
    say ("chords rub with the melody", chord);
    say ("second melody rubs with the chords", against);
    std::cout << "      " << index << " melodies, " << juce::String (ms / (2.0 * index), 2) << " ms each, slowest " << juce::String (slowest, 1) << std::endl;
}

static void checkAll()
{
    int keysRight = 0;
    for (auto& e : examples)
    {
        const auto g = findKey (read (e));
        const bool right = g.best == e.key;
        keysRight += right;
        std::cout << "      " << e.name << ": " << read (e).bars << " bars, " << g.best.name() << (right ? "" : "  (expected " + e.key.name() + ", second " + g.second.name() + ")") << "  " << juce::String (g.confidence, 2) << std::endl;
    }
    check (keysRight >= (int) std::size (examples) - 1, juce::String (keysRight) + " of " + juce::String ((int) std::size (examples)) + " keys right");

    juce::int64 songs = 0;
    double worstFit = 9.0, firstFit = 0.0, clashSum = 0.0, chordClash = 0.0;
    std::set<juce::String> manners;
    for (auto& e : examples)
        for (int genre = 0; genre < numGenres; ++genre)
        {
            const auto melody = read (e);
            Choice c;
            c.key = e.key;
            c.genre = (Genre) genre;
            const int harmonies = numHarmonies (melody, c);
            check (harmonies >= 3, "~" + juce::String (e.name) + " has " + juce::String (harmonies) + " harmonies in genre " + juce::String (genre));
            for (int v = 0; v < 24; ++v)
            {
                c.harmony = v % harmonies;
                c.variant = { v, v / 2, v, v, v / 2, v, v / 3, v };
                c.density = { (float) (v % 5) / 4.0f, (float) (v % 3) / 2.0f, (float) (v % 4) / 3.0f, (float) (v % 5) / 4.0f, (float) (v % 4) / 3.0f, (float) (v % 3) / 2.0f, (float) (v % 5) / 4.0f, (float) (v % 4) / 3.0f };
                const auto s = accompany (melody, c);
                ++songs;
                const juce::String where = "~" + juce::String (e.name) + " genre " + juce::String (genre) + " variant " + juce::String (v) + ": ";
                const double fit = fitOf (s.melody, s.chords, s.beatsPerBar);
                worstFit = juce::jmin (worstFit, fit);
                if (v == 0) firstFit += fit;
                rules (melody, c, s, where, manners);
                clashSum += clashes (s.parts[secondPart], s.melody);
                chordClash += clashes (s.parts[chordPart], s.melody);
                const double sc = clashes (s.parts[secondPart], s.parts[chordPart]);
                check (sc < 0.30, where + "second melody against the chords " + juce::String (sc, 2) + " (" + s.manner[secondPart] + ")");
            }
        }
    firstFit /= (double) std::size (examples) * numGenres;
    std::cout << "      " << songs << " songs, manners: " << manners.size() << std::endl;
    check (firstFit > 0.55, "the first offer carries the melody: " + juce::String (firstFit, 2) + " of 1");
    check (worstFit > 0.0, "the worst offer still does: " + juce::String (worstFit, 2));
    check (clashSum / (double) songs < 0.02, "second melody rubs with the first " + juce::String (100.0 * clashSum / (double) songs, 1) + " % of the time");
    check (chordClash / (double) songs < 0.06, "chords rub with the melody " + juce::String (100.0 * chordClash / (double) songs, 1) + " % of the time");

    // odd input
    check (tidy ({}, 4, true).isEmpty() && accompany ({}, {}).chords.empty(), "nothing in, nothing out");
    Notes odd { { 0.0, 0.25, 60, 0.8f } };
    for (int bpb : { 2, 3, 4, 5, 6, 7 })
    {
        const auto s = accompany (tidy (odd, bpb, true), {});
        check (! s.chords.empty() && ! s.parts[bassPart].empty(), "one note in " + juce::String (bpb) + "/4");
    }
    odd = { { std::nan (""), 1.0, 60, 0.8f }, { 0.0, -1.0, 60, 0.8f }, { 3.0, 1.0e9, 200, 0.8f }, { 5.0, 1.0e9, 64, 0.8f } };
    check (tidy (odd, 4, false).notes.size() == 1 && tidy (odd, 4, false).bars == 16, "broken notes are left out");
    Notes wall;
    for (int i = 0; i < 4000; ++i) wall.push_back ({ i * 0.02, 0.5, 40 + i * 7 % 50, 0.8f });
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    const auto s = accompany (tidy (wall, 4, false), {});
    check (! s.chords.empty(), "a wall of 4000 notes: " + juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) + " ms");
    const auto late = tidy ({ { 8.0, 1.0, 60, 0.8f }, { 15.0, 1.1, 62, 0.8f } }, 4, false);
    const auto rest = tidy ({ { 20.0, 1.0, 60, 0.8f }, { 30.0, 1.1, 62, 0.8f } }, 4, false);
    check (rest.bars == 4 && rest.notes[0].start == 4.0 && tidy (rest.notes, 4, false).notes == rest.notes, "an empty first bar of four stays");
    check (late.bars == 4 && late.notes[0].start == 8.0, "two empty bars before two full ones stay, a tail is not a new bar");
    const auto far = tidy ({ { 40.0, 1.0, 60, 0.8f }, { 47.0, 1.1, 62, 0.8f }, { 70.0, 1.0, 62, 0.8f } }, 4, false);
    check (far.bars == 8 && far.notes[0].start == 0.0, "but never make the loop longer");
}

//==============================================================================
static juce::String written (const Notes& notes) { juce::String t; for (auto& n : notes) t << juce::String (n.start, 2) << " " << juce::String (n.length, 2) << " " << n.pitch << ";"; return t; }

static void checkIdeas()
{
    std::set<juce::String> manners;
    double ms = 0.0, slowest = 0.0;
    for (int g = 0; g < numGenres; ++g)
    {
        std::set<juce::String> all;
        double fit = 0.0, perBar = 0.0, steps = 0.0, right = 0.0, again = 0.0;
        int low = 127, high = 0, wide = 0, minor = 0, moves = 0;
        constexpr int count = 300;
        for (int i = 0; i < count; ++i)
        {
            const auto seed = (juce::uint32) (i * 7919 + g);
            const auto key = keyFor ((Genre) g, seed);
            minor += key.minor;
            const juce::String where = "~idea " + juce::String (i) + " genre " + juce::String (g) + ": ";
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto idea = makeIdea (key, (Genre) g, 4, seed);
            const double took = juce::Time::getMillisecondCounterHiRes() - t0;
            ms += took;
            slowest = juce::jmax (slowest, took);
            const auto& notes = idea.melody.notes;
            all.insert (written (notes));
            check (notes.size() >= 6 && idea.melody.bars == 4 && idea.chords.size() == 4, where + "whole, " + juce::String (notes.size()) + " notes");
            check (makeIdea (key, (Genre) g, 4, seed).melody.notes == notes, where + "the same again");
            double end = 0.0;
            for (size_t k = 0; k < notes.size(); ++k)
            {
                auto& n = notes[k];
                check (n.start >= end - 1.0e-6 && n.end() <= 16.0 && n.length >= 0.2, where + "one note after the other");
                check (n.velocity > 0.3f && n.velocity <= 1.0f, where + "velocity");
                end = n.end();
                low = juce::jmin (low, n.pitch);
                high = juce::jmax (high, n.pitch);
                if (k == 0) continue;
                const int by = std::abs (n.pitch - notes[k - 1].pitch);
                ++moves;
                steps += by <= 2;
                wide += by > 12;
            }
            perBar += (double) notes.size() / 4.0;
            // the first two bars come back in some way: a melody is remembered by that
            const auto rhythm = [&notes] (int bar) { juce::String r; for (auto& n : notes) if (n.start >= bar * 4.0 && n.start < bar * 4.0 + 2.0) r << juce::String (n.start - bar * 4.0, 2) << " "; return r; };
            again += rhythm (0) == rhythm (2) || rhythm (0) == rhythm (1);
            // its own chords come first, and they carry it
            Choice c;
            c.key = key;
            c.genre = (Genre) g;
            c.own = idea.chords;
            const auto s = accompany (idea.melody, c);
            juce::StringArray first;
            for (int b = 0; b < 4; ++b) for (auto& ch : s.chords) if (ch.start <= b * 4.0 && ch.start + ch.length > b * 4.0) first.add (ch.degree);
            check (first == idea.chords, where + "its own chords first: " + first.joinIntoString (" ") + " / " + idea.chords.joinIntoString (" "));
            const double f = fitOf (s.melody, s.chords, 4);
            fit += f;
            check (f > 0.15, where + "its chords carry it " + juce::String (f, 2));
            check (numHarmonies (idea.melody, c) >= 3, where + "has other chords as well");
            for (int v = 0; v < 6; ++v)
            {
                c.harmony = v;
                c.variant.fill (v);
                c.density.fill ((float) (v % 5) / 4.0f);
                rules (idea.melody, c, accompany (idea.melody, c), where + "variant " + juce::String (v) + ": ", manners);
            }
            const auto guess = findKey (idea.melody);
            right += guess.best == key || (guess.best.minor != key.minor && (guess.best.tonic - key.tonic + 12) % 12 == (key.minor ? 3 : 9));
            // another key only moves it
            const Key other { (key.tonic + 1 + i % 11) % 12, key.minor };
            const auto moved = makeIdea (other, (Genre) g, 4, seed);
            bool parallel = moved.melody.notes.size() == notes.size() && moved.chords == idea.chords;
            for (size_t k = 1; parallel && k < notes.size(); ++k) parallel = moved.melody.notes[k].pitch - notes[k].pitch == moved.melody.notes[0].pitch - notes[0].pitch && moved.melody.notes[k].start == notes[k].start;
            check (parallel, where + "transposed to " + other.name());
            // eight bars begin like the four
            const auto eight = makeIdea (key, (Genre) g, 8, seed);
            bool begins = eight.melody.bars == 8 && eight.chords.size() == 8 && eight.melody.notes.size() == 2 * notes.size(), differs = false;
            for (size_t k = 0; begins && k < notes.size(); ++k) { begins = eight.melody.notes[k] == notes[k]; differs = differs || eight.melody.notes[k + notes.size()].pitch != notes[k].pitch; }
            check (begins && differs, where + "eight bars go on from the four");
            c = {};
            c.key = key; c.genre = (Genre) g; c.own = eight.chords;
            rules (eight.melody, c, accompany (eight.melody, c), where + "eight bars: ", manners);
            // over chords that were kept
            const juce::StringArray kept = juce::StringArray::fromTokens (key.minor ? "i VI iv V" : "I V vi IV", " ", {});
            const auto on = makeIdea (key, (Genre) g, 4, seed, kept);
            c = {};
            c.key = key; c.genre = (Genre) g; c.own = on.chords;
            const auto over = accompany (on.melody, c);
            check (on.chords == kept && fitOf (over.melody, over.chords, 4) > 0.15, where + "over given chords");
        }
        std::cout << "      genre " << g << ": carried by its chords " << juce::String (fit / count, 2) << ", " << juce::String (perBar / count, 1) << " notes a bar, steps " << juce::roundToInt (100.0 * steps / moves) << " %, key heard "
                  << juce::roundToInt (100.0 * right / count) << " %, comes back " << juce::roundToInt (100.0 * again / count) << " %, minor " << juce::roundToInt (100.0 * minor / count) << " %, " << noteName (low) << low / 12 << " to " << noteName (high) << high / 12 << std::endl;
        check ((int) all.size() == count, "genre " + juce::String (g) + ": " + juce::String ((int) all.size()) + " different melodies of " + juce::String (count));
        check (fit / count > 0.55 && right / count > 0.7 && again / count > 0.7 && wide < count / 20, "genre " + juce::String (g) + ": in the key, carried by the chords, with something that comes back");
    }
    std::cout << "      " << juce::String (ms / (300.0 * numGenres), 2) << " ms an idea, slowest " << juce::String (slowest, 1) << std::endl;

    // ---- drums alone ----
    int beats = 0;
    for (int g = 0; g < numGenres; ++g)
        for (int v = 0; v < 60; ++v)
        {
            Choice c;
            c.genre = (Genre) g;
            c.bars = v % 2 == 0 ? 4 : 8;
            for (int p = 0; p < numParts; ++p) { c.variant[(size_t) p] = v / (1 + p % 3); c.density[(size_t) p] = (float) ((v + p) % 6) / 5.0f; }
            const auto s = drumsAlone (c);
            check (s.beats == c.bars * 4.0 && s.chords.empty(), "~only drums");
            drumRules (c, s, "~beat " + juce::String (v) + " genre " + juce::String (g) + ": ", manners);
            ++beats;
        }
    // more is more: a busier slider never plays less
    for (int g = 0; g < numGenres; ++g)
        for (int p = numTuned; p < numParts; ++p)
        {
            Choice c;
            c.genre = (Genre) g;
            std::array<size_t, 2> count {};
            for (int i = 0; i < 2; ++i) { c.density.fill ((float) i); count[(size_t) i] = drumsAlone (c).parts[(size_t) p].size(); }
            check (count[1] > count[0] || (g == (int) Genre::house && p == kickPart), "~busier plays more: genre " + juce::String (g) + " drum " + juce::String (p) + " " + juce::String (count[0]) + " " + juce::String (count[1]));
            std::set<juce::String> all;
            c.density.fill (0.5f);
            const int n = numVariants ((Genre) g, (Part) p);
            for (int v = 0; v < n; ++v) { c.variant.fill (v); const auto beat = drumsAlone (c); juce::String t; for (auto& x : beat.parts[(size_t) p]) t << juce::String (x.start, 2) << (x.velocity > 0.55f ? "x" : "o"); all.insert (t); }
            check ((int) all.size() >= n - 1, "~variants differ: genre " + juce::String (g) + " drum " + juce::String (p) + " " + juce::String ((int) all.size()) + " of " + juce::String (n));
        }
    std::cout << "      " << beats << " beats, manners: " << manners.size() << std::endl;
    check (true, "ideas and drums keep all the rules");
}

static void ideas (int count, const juce::File& out)
{
    juce::String t;
    for (int i = 0; i < count; ++i)
    {
        const auto g = (Genre) (i % numGenres);
        const auto key = keyFor (g, (juce::uint32) i * 104729u + 5u);
        t << i << "|" << key.name() << "|" << written (makeIdea (key, g, 4, (juce::uint32) i * 104729u + 5u).melody.notes) << "\n";
    }
    out.replaceWithText (t, false, false, "\n");
}

static void show (const juce::File& dir)
{
    dir.createDirectory();
    for (auto& e : examples)
    {
        const auto melody = read (e);
        juce::Array<juce::var> offers;
        for (int v = 0; v < 6; ++v)
        {
            Choice c;
            c.key = e.key;
            c.genre = e.genre;
            c.harmony = v;
            c.variant.fill (v);
            const auto s = accompany (melody, c);
            auto* o = new juce::DynamicObject();
            juce::StringArray names;
            juce::Array<juce::var> chords;
            for (auto& ch : s.chords)
            {
                names.add (ch.name (e.key));
                chords.add (juce::Array<juce::var> { ch.start, ch.length, ch.name (e.key), ch.degree });
            }
            o->setProperty ("chords", chords);
            o->setProperty ("beats", s.beats);
            const auto notes = [] (const Notes& n) { juce::Array<juce::var> a; for (auto& x : n) a.add (juce::Array<juce::var> { x.start, x.length, x.pitch, x.velocity }); return a; };
            o->setProperty ("melody", notes (s.melody));
            juce::Array<juce::var> parts, manners;
            for (int p = 0; p < numParts; ++p) { parts.add (notes (s.parts[(size_t) p])); manners.add (juce::String (s.manner[(size_t) p])); }
            o->setProperty ("parts", parts);
            o->setProperty ("manner", manners);
            o->setProperty ("fit", fitOf (s.melody, s.chords, s.beatsPerBar));
            offers.add (juce::var (o));
            std::cout << juce::String (e.name).paddedRight (' ', 12) << v + 1 << "  " << juce::String (fitOf (s.melody, s.chords, s.beatsPerBar), 2) << "  " << names.joinIntoString (" | ").paddedRight (' ', 60) << s.manner[0] << ", " << s.manner[1] << ", " << s.manner[2] << std::endl;
        }
        dir.getChildFile (juce::String (e.name) + ".json").replaceWithText (juce::JSON::toString (offers, true));
    }
}

int main (int argc, char** argv)
{
    const juce::StringArray args (argv + 1, argc - 1);
    if (args[0] == "show") show (juce::File::getCurrentWorkingDirectory().getChildFile (args[1]));
    else if (args[0] == "songs") songs (juce::File (args[1]), juce::File (args[2]));
    else if (args[0] == "ideas") ideas (args[1].getIntValue(), juce::File (args[2]));
    else { if (args[1] != "2") checkAll(); if (args[1] != "1") checkIdeas(); }
    if (failures > 0) std::cout << failures << " FAILED" << std::endl;
    return failures > 0 ? 1 : 0;
}
