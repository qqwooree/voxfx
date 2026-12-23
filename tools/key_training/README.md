# How Intake learnt keys

`BeatAnalysis.cpp` scores 24 keys with 73 numbers. They were fitted here, on beats whose key is known:

1. `songs.py 355` turns songs of the [POP909](https://github.com/music-x-lab/POP909-Dataset) data set (MIDI, MIT licence) into beats: other
   instruments, random transposition and detune, an 808 and drums. The songs themselves are not in this repository.
2. `tests/beat_check.py` and `sparse_beats.py` make up beats, the latter with few notes, where neighbouring keys are easy to mix up.
3. `note_dump.cpp` writes the notes Intake hears in each file, `train.py` fits the weights and prints them.

`KEY_WORK` is the working folder. Needs numpy, scipy, soundfile, mido and fluidsynth.

| Beats neither version had seen | 1.0.0 | 1.0.1 |
| --- | --- | --- |
| 222 songs, right notes | 178 | 215 |
| 120 made-up beats, right notes | 113 | 118 |

"Right notes" counts a key and its relative (E minor, G major) as the same. A better fit on familiar music is easy to get and means little:
`train.py` therefore also fits on songs and checks on made-up beats, and the other way round (lines `CROSS`).
