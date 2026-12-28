#pragma once

#include <vector>

// What makes a genre, as data. Rhythms are strings of sixteenths, 16 per bar:
//   chords:  X hit all notes   x softer   1234 single notes from the bottom   - hold   . silence
//   bass:    R root   r root, soft   O octave above   5 fifth   3 third   7 seventh   L leads to the next chord   - hold   . silence
//   second:  x a note   X an accent   - hold   . silence
namespace music
{
    struct Rhythm { const char* manner; const char* steps; };

    struct Style
    {
        std::vector<const char*> minorChords, majorChords;   // progressions, the most typical first
        float slow;                                          // 0..1: how often a chord lasts two bars
        float seventh, ninth;                                // colour of the chords, 0..1
        std::vector<Rhythm> chords, bass;                    // sorted from calm to busy
        std::vector<const char*> second;                     // rhythms of the answers, calm to busy
        std::vector<const char*> manners;                    // order in which second melodies are offered
        float late;                                          // how far a chord is spread, in beats
        double slowest, fastest;                             // usual tempo
    };

    inline const Style& styleOf (int genre)
    {
        static const std::vector<const char*> answers {
            "........x---x---", "x-------....x---", "......x-x---x---", "x---..x-....x-x-", "..x-x---..x-x---", "x-x---x-..x-x---", "..x-x-x-..x-x-x-", "x-x-..x-x-x-..x-" };
        static const std::vector<const char*> triplets {
            "x-----x---x-----", "x--x--x---------", "......x--x--x---", "x--x--x-..x-x---", "..x--x--x--x--x-", "x--x--x--x--x-x-" };
        static const std::vector<const char*> lazy {
            "..........x-x---", "x-------..x-----", "......x---x-x---", "..x-----x-x-x---", "x--x----..x-x---", "..x-x-x---x-x-x-" };

        static const Style styles[] =
        {
            // ---- trap
            { { "i VI", "i i VI VI", "i VI III VII", "i VI iv V", "VI VII i i", "i iv VI V", "i i iv iv", "i VI VII i", "i v VI iv", "i bII", "i III VI V", "VI i VII i" },
              { "I vi", "vi IV I V", "I iii vi IV", "I IV", "vi iii IV I", "I vi ii V" },
              0.55f, 0.25f, 0.25f,
              { { "hold", "X---------------" }, { "hold", "X-----------X---" }, { "hits", "X-----x---------" }, { "broken", "1---2---3---4---" }, { "hits", "X--x--x---------" }, { "hits", "X--x--x---X--x--" }, { "broken", "1-2-3-4-3-2-3-4-" } },
              { { "long", "R---------------" }, { "long", "R---------R-----" }, { "bounce", "R-----r---R-----" }, { "bounce", "R--r------R-----" "R-----r---R---L-" }, { "bounce", "R--R------r-R---" }, { "drive", "R--R--r---R-O---" "R-----R-r-R---L-" }, { "drive", "R-r---R---r-R-L-" "R--R--O---R-5-L-" } },
              answers, { "answer", "high", "together", "long", "answer" }, 0.0f, 125.0, 172.0 },
            // ---- drill
            { { "i VI iv V", "i VI", "i i VI V", "i iv i V", "VI V i i", "i VI VII v", "i bII i VII", "iv i V i", "i III iv V", "i i iv V" },
              { "vi IV iii vi", "I vi IV V", "vi ii iii vi", "I iii IV iv" },
              0.45f, 0.15f, 0.25f,
              { { "hold", "X---------------" }, { "hits", "X-----X---------" }, { "hits", "X--X--X---------" }, { "broken", "1--2--3---4-----" }, { "hits", "X-----x--x--x---" }, { "broken", "1--2--3--4--3-2-" }, { "hits", "x--x--x--x--x-x-" } },
              { { "long", "R-------------L-" }, { "bounce", "R-----R---------" "R-----------O-L-" }, { "bounce", "R--R------R-----" "R-----R-----L---" }, { "slides", "R-----O---R-----" "R--R------5---L-" }, { "slides", "R--R--O---R--L--" "R-----R--O--R-L-" }, { "drive", "R--R--R--O--R-L-" "R--O--R---R-5-L-" } },
              triplets, { "answer", "high", "long", "together", "answer" }, 0.0f, 138.0, 146.0 },
            // ---- plugg
            { { "VI VII i III", "VI v i i", "iv v i i", "iv VII III VI", "VI VII", "i III VI VII", "VI v iv v", "iv v VI VII", "i VII VI v" },
              { "IV iii vi I", "IV V iii vi", "IV iii ii I", "ii iii IV V", "IV I", "I iii IV V", "ii V I vi" },
              0.35f, 0.95f, 0.7f,
              { { "hold", "X---------------" }, { "hold", "X-------X-------" }, { "hits", "X-----X---------" }, { "hits", "X-----x---x-----" }, { "broken", "1-2-3-4---------" }, { "hits", "X--x--x-..X--x--" }, { "broken", "1-3-2-4-3-4-2-3-" } },
              { { "long", "R---------------" }, { "long", "R-------R---R---" }, { "bounce", "R-----R---R-----" }, { "bounce", "R--R----r-R---L-" }, { "drive", "R-----R-O-R---L-" "R--R--R---5---L-" }, { "drive", "R-R---O-R---R-L-" "R-R---R-5-O-R-L-" } },
              answers, { "high", "answer", "together", "answer", "long" }, 0.0f, 140.0, 170.0 },
            // ---- phonk
            { { "i", "i i VI VII", "i bII", "i VII VI V", "i i iv v", "i VI i V", "i VII", "i i bII i", "i iv", "i v" },
              { "I bVII", "I bVII IV I", "I", "vi V IV V", "I iv" },
              0.5f, 0.05f, 0.05f,
              { { "hold", "X---------------" }, { "hits", "X-----X-----X---" }, { "hits", "X--X--X-X--X--X-" }, { "hits", "X-x-X-x-X-x-X-x-" }, { "broken", "1-1-3-1-2-1-3-2-" } },
              { { "long", "R-----------R---" }, { "bounce", "R-----R-----R---" }, { "bounce", "R--R--R---R-R---" }, { "drive", "R-R-R-R-R-R-R-L-" }, { "drive", "R-O-R-O-R-O-R-L-" }, { "drive", "..R-..R-..R-..R-" } },
              triplets, { "high", "answer", "answer", "together", "long" }, 0.0f, 100.0, 175.0 },
            // ---- r&b
            { { "iv v i i", "VI v i III", "i iv VII III", "iv VII III VI", "VI VII i i", "i VI iv v", "VI V i i", "iv i v i", "i III iv VI" },
              { "IV iii vi I", "ii V I vi", "I iii IV iv", "IV V vi I", "I vi ii V", "ii iii IV V", "IV iv I I" },
              0.25f, 0.95f, 0.75f,
              { { "hold", "X---------------" }, { "hold", "X---------x-----" }, { "hits", "X-----x---x-----" }, { "broken", "1---3-4-2-------" }, { "hits", "X--x----..x-x---" }, { "broken", "1-2-3-4-..3-4---" }, { "hits", "X-..x--x..x-X---" } },
              { { "long", "R-------------L-" }, { "long", "R---------R---L-" }, { "bounce", "R-----r-..R---L-" }, { "walk", "R-------5---7-L-" }, { "bounce", "R--R----..R-5-L-" }, { "walk", "R---..r-5---O-L-" "R-----3-5-..R-L-" }, { "drive", "R-r-..R-O---5-L-" } },
              lazy, { "answer", "together", "long", "high", "answer" }, 0.045f, 60.0, 105.0 },
            // ---- lo-fi
            { { "iv VII III VI", "VI v iv i", "i iv VII III", "iv v i i", "i VI iv v", "VI VII i i", "i VII VI v" },
              { "ii V I vi", "I vi ii V", "IV iii ii I", "I iii IV iv", "iii vi ii V", "IV iii vi I" },
              0.2f, 1.0f, 0.75f,
              { { "hold", "X---------------" }, { "hits", "X-------x-------" }, { "hits", "X-----x---x-----" }, { "broken", "1---2-3-4-------" }, { "hits", "X--x----x-..x---" }, { "broken", "1-2-3-4-3---2---" }, { "hits", "X-..x-x-..x-x---" } },
              { { "long", "R-------------L-" }, { "bounce", "R-------5-----L-" }, { "walk", "R-------R---5-L-" }, { "bounce", "R-----r-5-----L-" }, { "walk", "R---3---5---L---" }, { "walk", "R---5---O-5-3-L-" } },
              lazy, { "answer", "long", "together", "high", "answer" }, 0.05f, 65.0, 95.0 },
            // ---- pop
            { { "i VI III VII", "VI VII i i", "i VII VI VII", "VI III VII i", "i iv VI VII", "i III VII VI", "VI VII i III", "i VI iv V", "iv VI i VII" },
              { "I V vi IV", "vi IV I V", "I vi IV V", "IV I V vi", "IV V vi I", "I IV vi V", "I iii IV V", "vi V IV V" },
              0.2f, 0.12f, 0.35f,
              { { "hold", "X---------------" }, { "hold", "X-------x-------" }, { "hits", "X---x---x---x---" }, { "hits", "X-----x---x-x---" }, { "broken", "1-2-3-4-3-2-3-2-" }, { "hits", "X--x--x-..x-x---" }, { "broken", "1-3-4-3-2-3-4-3-" } },
              { { "long", "R---------------" }, { "long", "R-------R-----L-" }, { "bounce", "R-----R-R-----L-" }, { "drive", "R---R---R---R-L-" }, { "bounce", "R--R--R-..R-R-L-" }, { "drive", "R-R-R-R-R-R-R-L-" }, { "drive", "R-R-O-R-R-R-O-L-" } },
              answers, { "answer", "long", "together", "high", "answer" }, 0.0f, 90.0, 130.0 },
            // ---- house
            { { "i VI III VII", "i i VI VII", "i iv i v", "VI VII i v", "i VII VI VII", "iv v i i", "i III", "VI v i i", "i VII iv VI" },
              { "vi IV I V", "I V vi IV", "ii iii IV V", "IV V vi iii", "I iii IV IV" },
              0.35f, 0.65f, 0.4f,
              { { "hold", "X---------------" }, { "hits", "..X---..X-------" }, { "hits", "X-----X-----X---" }, { "hits", "X--X--X---X--X--" }, { "hits", "..X...X...X...X." }, { "hits", "X--X--X-..X-..X-" }, { "broken", "1-2-3-4-1-2-3-4-" } },
              { { "long", "R-----------R-L-" }, { "bounce", "R-----R-----R-L-" }, { "drive", "..R-..R-..R-..R-" }, { "bounce", "R--R--R---R--RL-" }, { "drive", "..R-..O-..R-..O-" }, { "drive", "R-R-..R-R-O-..L-" }, { "drive", "R-O-R-O-R-O-R-O-" } },
              answers, { "answer", "high", "long", "together", "answer" }, 0.0f, 118.0, 130.0 },
        };
        return styles[genre];
    }
}
