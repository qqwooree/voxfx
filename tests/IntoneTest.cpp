// Tests of Intone's musical part.
//   IntoneTest check                 rules that must hold for every melody, genre and variant
//   IntoneTest songs <pieces> <answers>   the same rules on real melodies, see tests/intone_songs.py
//   IntoneTest show <out dir>        what it offers, as JSON for tests/intone_sheet.py, and MIDI files
#include "Music.h"
#include <iostream>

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

// what must hold for every song
static void rules (const Melody& melody, const Choice& c, const Song& s, const juce::String& where, std::set<juce::String>& manners)
{
    const auto again = accompany (melody, c);
    for (int p = 0; p < numParts; ++p)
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

// real melodies, see tests/intone_songs.py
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
            if (v > 0) { c.harmony = 1 + index % 7; c.variant = { index % 7, index % 5, index % 9 }; c.density = { (float) (index % 5) / 4.0f, (float) (index % 3) / 2.0f, (float) (index % 4) / 3.0f }; }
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
                c.variant = { v, v / 2, v };
                c.density = { (float) (v % 5) / 4.0f, (float) (v % 3) / 2.0f, (float) (v % 4) / 3.0f };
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
            c.variant = { v, v, v };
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
    else checkAll();
    if (failures > 0) std::cout << failures << " FAILED" << std::endl;
    return failures > 0 ? 1 : 0;
}
