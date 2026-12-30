#pragma once

#include "Music.h"

namespace music
{
    // General MIDI numbers, the ones FPC and other drum kits know
    enum DrumNote { kickNote = 36, rimNote = 37, snareNote = 38, clapNote = 39, hatNote = 42, openNote = 46, cowbellNote = 56, shakerNote = 70, clavesNote = 75 };

    void addDrums (Song&, const Choice&);                // the kick knows the bass of the song
    int numDrumVariants (Genre, Part);
}
