#include "Drums.h"
#include "Inside.h"
#include <algorithm>
#include <cmath>

namespace music
{
using namespace inside;

// Two bars of sixteenths each, from calm to busy:
//   X loud   x normal   o quiet   . silence   2 3 so many hits inside this sixteenth   T three hits over an eighth
struct Kit
{
    std::vector<const char*> kick, snare, hat, open, perc;
    int snareNote_, percNote;
    bool withBass;                                       // the kick goes with the bass unless another one is chosen
    float rolls;                                         // how gladly the hats roll, 0..1
    double swing, late;                                  // beats: the second of two sixteenths, and the snare
};

static const Kit& kitOf (Genre genre)
{
    static const Kit all[] =
    {
        // ---- trap: the snare on three, the kick with the 808, hats that roll
        { { "X.........x....." "X..............." , "X.....x........." "X.........X....." , "X.....X...x....." "X.........X..x.." , "X..x......X....." "X.....x...X..x.." , "X..X......X..x.." "X..x..X...X..x.." , "X.x...X...X..x.." "X..X..x...X.x.X." },
          { "........X......." "........X......." , "........X......." "........X......o" , "........X..o...." "........X.....o." , "........X......." "....o...X..o..x." , "..o.....X..o...." "........X..o..xx" },
          { "x...x...x...x..." "x...x...x...x..." , "x.o.x.o.x.o.x.o." "x.o.x.o.x.o.x.o." , "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.T." , "x.xxx.x.x.x.x.x." "x.x.x.xxx.x.x.2." , "x.x.x.T.x.x.x.x." "x.xxx.x.x.T.x.3." , "xoxoxoxoxoxoxoxo" "xoxoxoxoxoxo2o3o" },
          { "..............x." "................" , "......x........." "..............x." , "..x............." "......x........." , "..x...........x." "..........x....." , "..x.......x....." "..x...........x." },
          { "................" "......x...x....." , "...x............" "..........x..x.." , "......x........." "...x......x....." , "..x..x........x." "......x......x.." , "...x..x...x..x.." "...x..x......xx." },
          snareNote, rimNote, true, 1.0f, 0.0, 0.0 },
        // ---- drill: hats in threes, the second snare comes late
        { { "X..............." "X.........x....." , "X.....x........." "X.........X....." , "X.....X...x....." "X..x............" , "X..x......X....." "X.....x..X......" , "X..X......X..x.." "X.....X..x...x.." , "X..x..X...X..x.." "X..X..x..X.x...." },
          { "........X......." "............X..." , "........X......." "............X..o" , "........X.....o." "......o.....X..." , "........X..o...." "...o........X..o" , "..o.....X..o..o." "......o.....X.oo" },
          { "x..x..x...x..x.." "x..x..x...x....." , "x..x..x.x..x..x." "x..x..x.x..x..x." , "x..x..T.x..x..x." "x..x..x.x..x..T." , "x..xo.x.x..xo.x." "x..xo.T.x..x..2." , "x.ox..T.x.ox..x." "x.ox..x.T.ox..3." , "xoox.oxoxoox.oT." "xooxoo2oxoox.o3." },
          { "................" "..............x." , "......x........." "......x........." , "...x............" "......x.......x." , "......x......x.." "...x......x....." , "...x..x......x.." "...x..x...x....." },
          { "................" "...x..x........." , "......x...x....." "................" , "...x......x....." "...x..x........." , "...x..x...x....." "......x..x....x." , "...x..x..x...x.." "..x..x..x....xx." },
          snareNote, clavesNote, true, 0.75f, 0.0, 0.0 },
        // ---- plugg: a clap on three and a kick that hops
        { { "X.......x......." "X..............." , "X.....x........." "X.....x...x....." , "X.....X...x....." "X..x..X........." , "X..x..X......x.." "X.....x...X..x.." , "X.x...X...x..x.." "X..x..X...X....." , "X.x..xX...X..x.." "X.xx..X...X.x.x." },
          { "........X......." "........X......." , "........X......." "........X.....o." , "........X......o" "........X...o..." , "....o...X......." "....o...X..o...." , "....o...X..o...." "..o.....X..o.xx." },
          { "x...x...x...x..." "x...x...x...x..." , "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.x." , "x.o.x.xxx.o.x.o." "x.o.x.o.x.xxx.o." , "x.x.xxx.x.x.x.xx" "x.x.xxx.x.x.x.T." , "xxx.x.xxx.x.xxx." "x.xxx.x.xxx.x.2." , "xoxxxoxoxoxxxoxo" "xoxxxoxoxo2oxoT." },
          { "................" "......x........." , "..x............." "..x............." , "......x........." "..x...........x." , "..x.......x....." "......x.......x." , "..x...x.......x." "..x.......x..x.." },
          { "................" "..........x..x.." , "......x........." "......x...x....." , "..x..x.........." "..........x..x.." , "..x..x....x....." "...x..x......x.." , "x..x..x...x..x.." "..x..x..x..x.xx." },
          clapNote, cowbellNote, true, 0.6f, 0.0, 0.0 },
        // ---- phonk: straight and hard, the bell knocks along
        { { "X.......X......." "X.......X......." , "X.....x.X......." "X.....x.X......." , "X..x....X.x....." "X..x....X.....x." , "X..X..X...X..X.." "X..X..X...X.X..." , "X.xX....X.xX...." "X.xX..x.X.xX..x." , "X...X...X...X..." "X...X...X...X.x." },
          { "....X.......X..." "....X.......X..." , "....X.......X..." "....X.......X..o" , "....X..o....X..." "....X..o....X.o." , "....X..o.o..X..o" "....X..o.o..X.xx" },
          { "x...x...x...x..." "x...x...x...x..." , "x...x.x.x...x.x." "x...x.x.x...x.x." , "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.x." , "x.xxx.xxx.xxx.xx" "x.xxx.xxx.xxx.2." , "xoxoxoxoxoxoxoxo" "xoxoxoxoxoxoxo2o" },
          { "................" "..............x." , "..............x." "..............x." , "......x.......x." "......x.......x." , "..x...x...x...x." "..x...x...x...x." },
          { "................" "..........x.x.x." , "x.....x.....x..." "x.....x.....x..." , "x..x..x...x..x.." "x..x..x...x..x.." , "x..x..x.x..x..x." "x..x..x.x.x.x.x." , "x.xx.xx.x.xx.xx." "x.xx.xx.x.x.xxx." },
          clapNote, cowbellNote, false, 0.25f, 0.0, 0.0 },
        // ---- r&b: soft kicks, quiet notes between the snares
        { { "X.........x....." "X.........x....." , "X......x..x....." "X.........X....." , "X.....x...X....." "X......x..X..x.." , "X..x...x..X....." "X..x......X..x.." , "X.x....x..X..x.." "X..x..x...X.x..." },
          { "....X.......X..." "....X.......X..." , "....X.......X..." "....X..o....X..." , "....X..o....X..." "....X..o.o..X..." , "....X..o.o..X..o" "....X..o.o..X.o." , ".o..X..o.o..X..o" ".o..X..o.oo.X.oo" },
          { "x...x...x...x..." "x...x...x...x..." , "x.o.x.o.x.o.x.o." "x.o.x.o.x.o.x.o." , "x.o.x.oox.o.x.o." "x.o.x.o.x.oox.o." , "x.oox.oox.oox.oo" "x.oox.oox.oox.T." , "xooxxooxxooxxoox" "xooxxooxxooxxo2o" },
          { "................" "..............x." , "......x........." "..............x." , "......x.......x." "......x........." , "..x...x......x.." "......x...x...x." },
          { "................" "......x........." , "..o...o...o...o." "..o...o...o...o." , "o.oxo.oxo.oxo.ox" "o.oxo.oxo.oxo.ox" , "ooxoooxoooxoooxo" "ooxoooxoooxoooxx" },
          snareNote, shakerNote, false, 0.35f, 0.02, 0.012 },
        // ---- lo-fi: a little behind the beat
        { { "X.........x....." "X.........x....." , "X......x..x....." "X......x..x....." , "X..x......X....." "X......x..X....." , "X..x...x..X....." "X......x..x..x.." , "X.x....x..X..x.." "X..x...x..X.x..." },
          { "....X.......X..." "....X.......X..." , "....X.......X..." "....X.......X..o" , "....X..o....X..." "....X.......X.o." , "....X..o....X..o" "....X..o.o..X..." },
          { "x...x...x...x..." "x...x...x...x..." , "x.o.x.o.x.o.x.o." "x.o.x.o.x.o.x.o." , "x.x.o.x.x.x.o.x." "x.x.o.x.x.x.o.xo" , "x.oxo.x.x.oxo.x." "x.oxo.x.x.oxo.xo" , "xoo.xoo.xooxxoo." "xoo.xooxxoo.xoxo" },
          { "................" "................" , "................" "..............x." , "......x........." "..............x." , "......x.......x." "......x........." },
          { "................" "...........x...." , "......o........." "...o......o....." , "...o......o..o.." "......o....o...." , "o..o..o..o..o..." "o..o..o..o..o.o." },
          snareNote, rimNote, false, 0.0f, 0.045, 0.02 },
        // ---- pop: clear and even
        { { "X.......X......." "X.......X......." , "X.......X.x....." "X.......X.x....." , "X.....x.X......." "X.....x.X.x....." , "X..x....X.x....." "X..x..x.X.x....." , "X...X...X...X..." "X...X...X...X.x." , "X..x..x.X..x..x." "X..x..x.X.x.x..." },
          { "....X.......X..." "....X.......X..." , "....X.......X..." "....X.......X..o" , "....X.......X.o." "....X..o....X..." , "....X..o....X..." "....X..o.o..X.xx" },
          { "x...x...x...x..." "x...x...x...x..." , "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.x." , "x.o.x.o.x.o.x.oo" "x.o.x.o.x.o.x.oo" , "x.oox.oox.oox.oo" "x.oox.oox.oox.oo" , "xoxoxoxoxoxoxoxo" "xoxoxoxoxoxoxoxx" },
          { "................" "..............x." , "......x........." "..............x." , "......x.......x." "......x.......x." , "..x...x...x...x." "..x...x...x...x." },
          { "................" "..........x...x." , "..o...o...o...o." "..o...o...o...o." , "x..x..x...x..x.." "x..x..x...x..x.." , "o.xoo.xoo.xoo.xo" "o.xoo.xoo.xoo.xx" },
          clapNote, shakerNote, false, 0.15f, 0.0, 0.0 },
        // ---- house: four on the floor, the open hat between them
        { { "X...X...X...X..." "X...X...X...X..." , "X...X...X...X..." "X...X...X...X..x" , "X...X...X...X.x." "X...X...X..xX..." , "X...X..xX...X..." "X...X..xX...X.x." , "X..xX...X..xX..." "X..xX...X.xxX..x" },
          { "....X.......X..." "....X.......X..." , "....X.......X..." "....X.......X..o" , "....X..o....X..." "....X..o....X..o" , "....X..o.o..X..." "....X..o.o..X.oo" },
          { "x...x...x...x..." "x...x...x...x..." , "x..ox..ox..ox..o" "x..ox..ox..ox..o" , "xo.oxo.oxo.oxo.o" "xo.oxo.oxo.oxo.o" , "xooxxooxxooxxoox" "xooxxooxxooxxoxx" , "xxoxxxoxxxoxxxox" "xxoxxxoxxxoxxx2x" },
          { "......x.......x." "......x.......x." , "..x...x...x...x." "..x...x...x...x." , "..x...x...x...x." "..x...x...x..xx." , "..x..xx...x...x." "..x..xx...x..xx." },
          { "................" "...x......x....." , "o.xoo.xoo.xoo.xo" "o.xoo.xoo.xoo.xo" , "...x..x....x..x." "...x..x....x.x.." , "x..x..x..x..x.x." "x..x..x..x..x.x." },
          clapNote, shakerNote, false, 0.1f, 0.018, 0.0 },
    };
    return all[(int) genre];
}

static const std::vector<const char*>& patternsOf (const Kit& k, Part p)
{
    return p == kickPart ? k.kick : p == snarePart ? k.snare : p == hatPart ? k.hat : p == openPart ? k.open : k.perc;
}

// the kick also has the way that follows the bass; where hats roll they have every pattern once more, with more rolls
int numDrumVariants (Genre genre, Part p)
{
    const auto& k = kitOf (genre);
    const int n = (int) patternsOf (k, p).size();
    return p == kickPart ? n + (genre == Genre::house ? 0 : 1) : p == hatPart && k.rolls > 0.5f ? n * 2 : n;
}

static bool hits (char c) { return c != '.' && c != 0; }

void addDrums (Song& song, const Choice& choice)
{
    const auto& kit = kitOf (choice.genre);
    const int perBar = song.beatsPerBar * 4, bars = juce::jmax (1, juce::roundToInt (song.beats / song.beatsPerBar));
    const auto variant = [&] (Part p) { return juce::jmax (0, choice.variant[(size_t) p]) % numDrumVariants (choice.genre, p); };
    const auto density = [&] (Part p) { return juce::jlimit (0.0f, 1.0f, choice.density[(size_t) p]); };
    const auto symbol = [&] (const char* pattern, int bar, int step) { return pattern[(bar % 2) * 16 + step % 16]; };
    // the pattern closest to the wanted density first
    const auto choose = [&] (Part p, int nth) -> std::pair<const char*, int>
    {
        const auto& list = patternsOf (kit, p);
        const double wanted = density (p) * (double) (list.size() - 1);
        std::vector<int> order;
        for (int i = 0; i < (int) list.size(); ++i) order.push_back (i);
        std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return std::abs (a - wanted) < std::abs (b - wanted); });
        const int at = order[(size_t) nth % order.size()];
        return { list[(size_t) at], at };
    };
    const auto strength = [] (char c) { return c == 'X' ? 0.96f : c == 'o' ? 0.42f : 0.74f; };
    const auto seedOf = [&] (Part p, int bar, int step) { return mix (mix ((juce::uint32) p * 977u + (juce::uint32) variant (p), (juce::uint32) choice.genre + 11u), (juce::uint32) (bar * 64 + step)); };
    const auto place = [&] (Part p, int note, int bar, int step, float velocity, double into = 0.0, double length = 0.25)
    {
        double t = bar * song.beatsPerBar + step * 0.25 + into;
        if (step % 2 == 1) t += kit.swing;
        if (p == snarePart) t += kit.late;
        length = juce::jmin (length, song.beats - t);
        if (length < 0.06) return;
        velocity *= 0.95f + 0.10f * chance (seedOf (p, bar, step) + (juce::uint32) (into * 100.0));
        song.parts[(size_t) p].push_back ({ t, length, note, juce::jlimit (0.25f, 1.0f, velocity) });
    };

    // ---- snare ----
    const auto snare = choose (snarePart, variant (snarePart));
    std::vector<char> onSnare ((size_t) (bars * perBar), 0);
    for (int b = 0; b < bars; ++b)
        for (int k = 0; k < perBar; ++k)
        {
            char c = symbol (snare.first, b, k);
            // every fourth bar leads on, if the part is not meant to be calm
            if (b % 4 == 3 && ! hits (c) && snare.second >= 2 && k >= perBar - 2 && chance (seedOf (snarePart, 3, 60)) < 0.6f) c = 'o';
            if (! hits (c)) continue;
            if (c == 'X') onSnare[(size_t) (b * perBar + k)] = 1;
            place (snarePart, kit.snareNote_, b, k, strength (c));
        }
    song.manner[snarePart] = snare.second == 0 ? "plain" : snare.second < 3 ? "ghosts" : "busy";

    // ---- kick ----
    const auto& bass = song.parts[bassPart];
    int nth = variant (kickPart);
    const int follow = choice.genre == Genre::house ? -1 : kit.withBass ? 0 : 1;
    const bool together = nth == follow && ! bass.empty();
    if (follow >= 0 && nth > follow) --nth;
    const auto kick = choose (kickPart, nth);
    if (together)
    {
        // calm: only the bass notes on whole beats and the first of the bar; busy: all of them
        const float d = density (kickPart);
        double before = -1.0;
        for (auto& n : bass)
        {
            const int step = juce::roundToInt (n.start * 4.0), b = step / perBar, k = step % perBar;
            if (b >= bars || std::abs (n.start * 4.0 - step) > 0.05 || onSnare[(size_t) step] || n.start - before < 0.24) continue;
            const bool strong = k == 0 || n.velocity > 0.8f;
            if (d < 0.25f && k % 4 != 0) continue;
            if (d < 0.6f && n.start - before < 0.49 && ! strong) continue;
            before = n.start;
            place (kickPart, kickNote, b, k, k == 0 ? 0.96f : strong ? 0.88f : 0.74f);
        }
        // a long bass note over two bars: the kick marks the second one
        for (int b = 0; b < bars && ! song.parts[kickPart].empty(); ++b)
        {
            const double from = b * song.beatsPerBar;
            if (! std::any_of (song.parts[kickPart].begin(), song.parts[kickPart].end(), [&] (const Note& n) { return n.start >= from && n.start < from + song.beatsPerBar; })) place (kickPart, kickNote, b, 0, 0.9f);
        }
    }
    if (song.parts[kickPart].empty())
        for (int b = 0; b < bars; ++b)
            for (int k = 0; k < perBar; ++k)
            {
                const char c = symbol (kick.first, b, k);
                if (! hits (c) || (choice.genre != Genre::house && onSnare[(size_t) (b * perBar + k)])) continue;
                if (b % 4 == 3 && k >= perBar - 4 && c != 'X' && chance (seedOf (kickPart, 3, 61)) < 0.35f) continue;      // makes room before the loop comes round
                place (kickPart, kickNote, b, k, strength (c));
            }
    song.manner[kickPart] = together ? "withbass" : choice.genre == Genre::house || (choice.genre == Genre::phonk && kick.second == 5) || (choice.genre == Genre::pop && kick.second == 4) ? "four" : kick.second <= 1 ? "calm" : kick.second <= 3 ? "bouncing" : "busy";

    // ---- open hat ----
    const auto open = choose (openPart, variant (openPart));
    std::vector<char> onOpen ((size_t) (bars * perBar), 0);
    for (int b = 0; b < bars; ++b)
        for (int k = 0; k < perBar; ++k)
            if (hits (symbol (open.first, b, k)) && ! onSnare[(size_t) (b * perBar + k)])
            {
                onOpen[(size_t) (b * perBar + k)] = 1;
                place (openPart, openNote, b, k, 0.72f, 0.0, 0.5);
            }
    song.manner[openPart] = open.second == 0 ? "rare" : open.second < 3 ? "accents" : "offbeat";

    // ---- hats ----
    const int hatPatterns = (int) kit.hat.size();
    const auto hat = choose (hatPart, variant (hatPart) % hatPatterns);
    const bool more = variant (hatPart) >= hatPatterns;
    bool rolled = false;
    for (int b = 0; b < bars; ++b)
        for (int k = 0; k < perBar; ++k)
        {
            char c = symbol (hat.first, b, k);
            const bool free = k + 1 < perBar && ! hits (symbol (hat.first, b, k + 1));
            // rolls of its own, other ones in every bar and for every variant
            if (hits (c) && kit.rolls > 0.0f && hat.second >= 1 && k % 4 == 2 && k > 2)
            {
                const float luck = chance (seedOf (hatPart, b, k + 7)), wish = kit.rolls * (0.10f + 0.28f * density (hatPart)) * (more ? 1.8f : 1.0f);
                if (luck < wish) c = luck < wish * 0.4f && free ? 'T' : luck < wish * 0.75f ? '2' : '3';
            }
            if (! hits (c) || onOpen[(size_t) (b * perBar + k)]) continue;       // the open one takes its place
            const bool beat = k % 4 == 0;
            if (c == 'T' && free)
            {
                for (int i = 0; i < 3; ++i) place (hatPart, hatNote, b, k, 0.56f + 0.10f * (float) i, i / 6.0, 1.0 / 6.0);
                rolled = true;
            }
            else if (c == '2' || c == '3' || c == 'T')
            {
                const int n = c == '3' ? 3 : 2;
                for (int i = 0; i < n; ++i) place (hatPart, hatNote, b, k, 0.54f + 0.12f * (float) i, 0.25 * i / n, 0.25 / n);
                rolled = true;
            }
            else place (hatPart, hatNote, b, k, strength (c) * (beat ? 1.05f : 0.94f));
        }
    song.manner[hatPart] = rolled ? "rolls" : choice.genre == Genre::drill ? "threes" : hat.second == 0 ? "quarters" : hat.second < 3 ? "eighths" : "sixteenths";

    // ---- percussion ----
    const auto perc = choose (percPart, variant (percPart));
    for (int b = 0; b < bars; ++b)
        for (int k = 0; k < perBar; ++k)
            if (const char c = symbol (perc.first, b, k); hits (c)) place (percPart, kit.percNote, b, k, strength (c) * 0.9f);
    song.manner[percPart] = kit.percNote == shakerNote ? "shaker" : kit.percNote == cowbellNote ? "cowbell" : kit.percNote == clavesNote ? "claves" : "rim";

    for (int p = numTuned; p < numParts; ++p)
    {
        auto& notes = song.parts[(size_t) p];
        std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
        letGo (notes);
    }
}
}
