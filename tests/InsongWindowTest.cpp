// Tests of the whole Insong plug-in without a DAW: recording, playing along, files, saving, the window.
//   InsongWindowTest check <out dir> [1 | 2]     pictures of the window go to the folder; 1 and 2 are halves that can run side by side
//   InsongWindowTest render <melody.mid | example | idea:number | drums> <genre> <out dir> [only this part]     the parts as WAV, for the ear and for the videos
#include "InsongEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include <set>

using namespace music;
using P = InsongProcessor;

static int failed = 0;
static void expect (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    if (! ok) ++failed;
}

struct Daw : juce::AudioPlayHead
{
    double bpm = 140.0, ppq = 0.0;
    bool playing = false;
    int metre = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm);
        i.setPpqPosition (ppq);
        i.setIsPlaying (playing);
        i.setTimeSignature (juce::AudioPlayHead::TimeSignature { metre, 4 });
        return i;
    }
};

static bool splitting = true;       // hosts that begin a new block when the pattern comes round, and hosts that do not
static float runBlocks (P& p, Daw* daw, double beats, const Notes* pattern = nullptr, double patternBeats = 16.0, juce::AudioBuffer<float>* keep = nullptr, double sr = 48000.0)
{
    // like FL Studio: plays the pattern round and round and sends its notes into the plug-in
    const double bpm = daw != nullptr ? daw->bpm : p.getBpm(), perSample = bpm / 60.0 / sr;
    float peak = 0.0f;
    int written = 0;
    for (double done = 0.0; done < beats;)
    {
        const bool runs = daw != nullptr && daw->playing;
        int size = 512;
        if (runs && splitting && pattern != nullptr) size = juce::jlimit (1, 512, (int) std::ceil ((patternBeats - daw->ppq) / perSample - 1.0e-6));
        juce::AudioBuffer<float> block (2, size);
        juce::MidiBuffer midi;
        if (runs && pattern != nullptr)
            for (auto& n : *pattern)
                for (double round : { 0.0, patternBeats })
                {
                    if (round > 0.0 && splitting) continue;                    // the next block brings it
                    const double on = (n.start + round - daw->ppq) / perSample, off = (juce::jmin (patternBeats - 0.001, n.end()) + round - daw->ppq) / perSample;
                    if (off >= 0 && off < size) midi.addEvent (juce::MidiMessage::noteOff (1, n.pitch), (int) off);
                    if (on >= -1.0e-6 && on < size) midi.addEvent (juce::MidiMessage::noteOn (1, n.pitch, n.velocity), juce::jmax (0, (int) on));
                }
        p.processBlock (block, midi);
        peak = juce::jmax (peak, block.getMagnitude (0, size));
        if (keep != nullptr && written + size <= keep->getNumSamples())
        {
            for (int ch = 0; ch < 2; ++ch) keep->copyFrom (ch, written, block, ch, 0, size);
            written += size;
        }
        if (runs)
        {
            daw->ppq += size * perSample;
            if (pattern != nullptr && daw->ppq >= patternBeats - 1.0e-9) daw->ppq = splitting ? 0.0 : daw->ppq - patternBeats;
        }
        done += size * perSample;
        p.pollNow();
    }
    return peak;
}

static Notes exampleNotes() { P p; p.loadExample(); return p.getMelody().notes; }
static bool same (const Notes& a, const Notes& b, double tolerance)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].pitch != b[i].pitch || std::abs (a[i].start - b[i].start) > tolerance || std::abs (a[i].length - b[i].length) > tolerance + 0.02) return false;
    return true;
}

static juce::File shots;
static void snapshot (InsongEditor& e, const char* name)
{
    e.refreshNow();
    const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 2.0f);
    auto f = shots.getChildFile (juce::String (name) + ".png");
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
}

static juce::StringArray chordsOf (const P& p) { juce::StringArray a; for (auto& c : p.getSong().chords) a.add (c.degree); return a; }

static void ideasAndDrums()
{
    std::cout << "-- melodies and drums from nothing" << std::endl;
    juce::MemoryBlock block;
    {
        P p, other;
        p.prepareToPlay (48000.0, 512);
        expect (! p.hasSong() && ! p.canWrite (P::everything) && ! p.canUndo(), "empty at first");
        p.suggest();
        other.suggest();
        expect (p.isIdea() && p.getMelody().bars == 4 && p.getSong().chords.size() >= 1 && p.isPlaying() && p.areDrumsOn(), "an idea: melody, chords, drums, and it plays: " + p.getMelodyName() + ", " + p.getChoice().key.name());
        expect (! (p.getMelody().notes == other.getMelody().notes), "somebody else gets another melody");
        const float loud = runBlocks (p, nullptr, 16.0);
        expect (loud > 0.3f && loud <= 1.0f, "is heard, peak " + juce::String (loud, 2));
        const auto first = p.getMelody().notes;
        const auto key = p.getChoice().key;
        p.setBars (8);
        bool begins = p.getMelody().bars == 8 && p.getSong().beats == 32.0;
        for (size_t i = 0; begins && i < first.size(); ++i) begins = p.getMelody().notes[i] == first[i];
        expect (begins, "eight bars go on from the four");
        p.setBars (4);
        expect (p.getMelody().notes == first, "and back");
        p.suggest();
        expect (! (p.getMelody().notes == first) && p.getIdea() == 2 && p.getChoice().key == key, "another melody in the same key");
        p.setKey ({ (key.tonic + 5) % 12, key.minor });
        const auto moved = p.getMelody().notes;
        p.undo();
        const auto before = p.getMelody().notes;
        bool parallel = moved.size() == before.size();
        for (size_t i = 0; parallel && i < moved.size(); ++i) parallel = moved[i].start == before[i].start && moved[i].pitch - before[i].pitch == moved[0].pitch - before[0].pitch;
        expect (parallel && p.getChoice().key == key, "another key moves the melody, back brings the old key");
        p.undo();
        expect (p.getMelody().notes == first && p.getIdea() == 1, "back brings the first melody");
        // chords on the lock: new melodies over the same chords, also after others were chosen
        p.stepHarmony (2);
        const auto chords = chordsOf (p);
        p.setKept (chordPart, true);
        int stayed = 0;
        for (int i = 0; i < 20; ++i) { p.suggest(); stayed += chordsOf (p) == chords; }
        expect (stayed == 20, "locked chords stay for 20 new melodies: " + chords.joinIntoString (" "));
        const auto choice = p.getChoice();
        p.setKept (kickPart, true);
        bool kept = true, changed = true;
        const auto melody = p.getMelody().notes;
        for (int i = 0; i < 20; ++i)
        {
            const auto old = p.getChoice();
            p.shuffle (false);
            kept = kept && p.getChoice().variant[chordPart] == choice.variant[chordPart] && p.getChoice().harmony == choice.harmony && p.getMelody().notes == melody;
            changed = changed && p.getChoice().variant[bassPart] != old.variant[bassPart] && p.getChoice().variant[secondPart] != old.variant[secondPart] && p.getChoice().variant[hatPart] == old.variant[hatPart];
            p.shuffle (true);
            kept = kept && p.getChoice().variant[kickPart] == choice.variant[kickPart];
            changed = changed && p.getChoice().variant[hatPart] != old.variant[hatPart] && p.getChoice().variant[snarePart] != old.variant[snarePart];
        }
        expect (kept, "what is locked stays when everything is shuffled, the melody too");
        expect (changed, "the rest is another one every time");
        for (int i = 0; i < 40; ++i) p.undo();
        expect (p.getChoice() == choice, "forty steps back");
        // a slider that is moved is one step
        const auto was = p.getChoice().density[bassPart];
        for (int i = 0; i <= 10; ++i) p.setDensity (bassPart, (float) i / 10.0f);
        p.undo();
        expect (juce::exactlyEqual (p.getChoice().density[bassPart], was), "moving a slider is one step back");
        for (int i = 0; i < 100; ++i) p.stepVariant (hatPart, 1);
        int steps = 0;
        while (p.canUndo()) { p.undo(); ++steps; }
        expect (steps == 60, "remembers sixty steps");
        // in the project the melody is heard along, until it lies there itself
        Daw daw;
        p.stop();
        p.setPlayHead (&daw);
        daw.playing = true;
        for (int i = 0; i < numParts; ++i) p.setOn ((Part) i, false);
        runBlocks (p, &daw, 8.0);
        expect (runBlocks (p, &daw, 8.0) > 0.05f, "its own melody plays along with the project");
        p.taken (P::onlyMelody);
        runBlocks (p, &daw, 8.0);
        expect (runBlocks (p, &daw, 8.0) < 1.0e-3f && ! p.isQuietNow(), "and is silent once it was dragged there");
        p.getStateInformation (block);
        P q;
        q.setStateInformation (block.getData(), (int) block.getSize());
        expect (q.isIdea() && q.getMelodyName() == p.getMelodyName() && chordsOf (q) == chordsOf (p), "a project with an idea opens again");
        p.suggest(); q.suggest();
        expect (p.getMelody().notes == q.getMelody().notes, "and goes on with the same ideas");
    }
    {
        // a project that runs already has its drums
        P p; Daw daw;
        p.setPlayHead (&daw);
        p.prepareToPlay (48000.0, 512);
        daw.playing = true;
        runBlocks (p, &daw, 0.5);
        p.suggest();
        expect (! p.isPlaying() && p.isSounding() && ! p.areDrumsOn(), "with a running project: joins in, without drums");
        p.openDrums();
        expect (p.areDrumsOn(), "the first look at the drums switches them on");
        p.setDrumsOn (false);
        p.openDrums();
        expect (! p.areDrumsOn(), "but only the first one");
    }
    {
        P p;
        p.prepareToPlay (48000.0, 512);
        p.setGenre (Genre::drill);
        p.suggestDrums();
        expect (p.hasSong() && p.isDrumsAlone() && p.getSong().chords.empty() && p.isPlaying() && p.getChoice().genre == Genre::drill, "only drums");
        expect (runBlocks (p, nullptr, 16.0) > 0.3f, "are heard");
        p.shuffle (true);
        const auto kick = p.getSong().parts[snarePart];
        p.setBars (8);
        expect (p.getSong().beats == 32.0, "eight bars of drums");
        p.setBars (4);
        const auto variants = p.getChoice().variant;
        p.suggest();
        expect (! p.isDrumsAlone() && p.isIdea() && p.getChoice().genre == Genre::drill && p.getSong().parts[snarePart] == kick && p.getChoice().variant[hatPart] == variants[hatPart], "a melody joins, the drums stay");
        p.undo();
        expect (p.isDrumsAlone(), "back to the drums alone");
        {
            P t;
            t.setGenre (Genre::lofi);
            t.suggest();
            const bool slow = t.getBpm() == 80.0;
            t.setGenre (Genre::house);
            const bool fast = t.getBpm() == 124.0;
            t.undo();
            const bool back = t.getBpm() == 80.0;
            t.setBpm (95.0);
            t.setGenre (Genre::trap);
            expect (slow && fast && back && t.getBpm() == 95.0, "the usual tempo of the genre, until another one is chosen");
        }
        // files: every drum alone on C5, all of them with the numbers of a kit
        for (int part = kickPart; part < numParts; ++part)
        {
            const auto f = p.writeFile (part);
            const auto back = midifiles::read (f);
            const auto& want = p.getSong().parts[(size_t) part];
            bool c5 = back.notes.size() == want.size();
            for (auto& n : back.notes) c5 = c5 && n.pitch == 60;
            expect (c5, f.getFileName() + ": " + juce::String (want.size()) + " hits on C5");
        }
        juce::FileInputStream in (p.writeFile (P::allDrums));
        juce::MidiFile m;
        m.readFrom (in);
        std::set<int> notes;
        int count = 0, want = 0;
        for (auto* e : *m.getTrack (0)) if (e->message.isNoteOn()) { notes.insert (e->message.getNoteNumber()); count += e->message.getChannel() == 10; }
        for (int part = kickPart; part < numParts; ++part) want += (int) p.getSong().parts[(size_t) part].size();
        expect (m.getNumTracks() == 1 && count == want && notes.count (36) == 1 && notes.count (42) == 1, "all drums in one file for a drum kit, " + juce::String (count) + " hits");
        p.suggest();
        const auto all = midifiles::read (p.writeFile (P::everything)), alone = midifiles::read (p.writeFile (P::onlyMelody));
        expect (same (all.notes, p.getMelody().notes, 0.002) && same (alone.notes, p.getMelody().notes, 0.002), "the melody is in the files");
        p.clear();
        expect (! p.hasSong() && ! p.isPlaying(), "start again: empty");
        p.undo();
        expect (p.isIdea() && p.hasSong(), "and back");
        P::getFolder().deleteRecursively();
    }
}

static void check (bool first, bool second)
{
    const auto notes = exampleNotes();
    // ---- recording from the piano roll ----
    if (first)
    for (bool split : { true, false })
    {
        splitting = split;
        std::cout << (split ? "-- a new block when the pattern comes round" : "-- blocks run over the end of the pattern") << std::endl;
        P p; Daw daw;
        p.setPlayHead (&daw);
        p.prepareToPlay (48000.0, 512);
        runBlocks (p, &daw, 2.0);
        expect (p.hasHostBpm() && p.getBpm() == 140.0, "takes the tempo of the project");
        p.startListening();
        daw.playing = true;
        runBlocks (p, &daw, 15.0, &notes);
        expect (p.getListening() == P::Listening::hearing && p.isHearingHost(), "hears the pattern");
        runBlocks (p, &daw, 3.0, &notes);
        expect (p.getListening() == P::Listening::off && same (p.getMelody().notes, notes, 0.01), "the pattern came round: melody taken as it was, " + juce::String (p.getMelody().notes.size()) + " notes");
        expect (p.getMelody().bars == 4, "four bars");
        // started in the middle: the first round is not whole, but the bars are right
        daw.ppq = 6.0;
        p.startListening();
        runBlocks (p, &daw, 11.0, &notes);
        expect (p.getListening() == P::Listening::hearing, "started in the middle: listens to one more round");
        runBlocks (p, &daw, 17.0, &notes);
        expect (p.getListening() == P::Listening::off && same (p.getMelody().notes, notes, 0.01), "and has the whole melody then");
        // rests at the beginning and at the end belong to the pattern
        for (double armed : { 0.0, 2.0, 6.5, 13.0 })
        {
            Notes few;
            for (auto n : notes) if (n.start >= 4.0 && n.start < 11.9) few.push_back (n);
            daw.ppq = armed;
            p.startListening();
            runBlocks (p, &daw, 34.0, &few);
            expect (p.getListening() == P::Listening::off && same (p.getMelody().notes, few, 0.01) && p.getMelody().bars == 4, "a pattern with empty bars stays in its place, armed at " + juce::String (armed));
        }
        // three quarters, and a pattern made of chords
        {
            Notes waltz, block;
            for (int i = 0; i < 12; ++i) waltz.push_back ({ (double) i, i % 3 == 0 ? 0.9 : 0.45, std::array<int, 6> { 69, 72, 76, 74, 71, 67 }[(size_t) (i % 6)], 0.8f });
            for (int i = 0; i < 4; ++i) for (int k : { 57, 60, 64, 69 }) block.push_back ({ i * 4.0, 3.5, k + std::array<int, 4> { 0, -4, 3, -2 }[(size_t) i], 0.7f });
            daw.metre = 3;
            daw.ppq = 0.0;
            p.startListening();
            runBlocks (p, &daw, 13.0, &waltz, 12.0);
            expect (p.getMelody().beatsPerBar == 3 && p.getMelody().bars == 4 && same (p.getMelody().notes, waltz, 0.01) && p.getSong().chords.size() >= 2, "three quarters");
            runBlocks (p, &daw, 24.0, nullptr, 12.0);
            expect (std::abs (std::fmod (p.getPosition() - daw.ppq + 24.0, 12.0)) < 0.05 || std::abs (std::fmod (p.getPosition() - daw.ppq + 24.0, 12.0) - 12.0) < 0.05, "runs with the project in three quarters");
            daw.metre = 4;
            daw.ppq = 0.0;
            p.startListening();
            runBlocks (p, &daw, 17.0, &block);
            expect (! p.getMelody().isEmpty() && p.getMelody().bars == 4 && p.getSong().parts[bassPart].size() > 0 && p.getSong().parts[secondPart].size() > 0, "chords instead of a melody: still gets an answer");
        }
        // an eight bar pattern that begins at bar 5 of the song: the parts have to run with it
        {
            Notes song;
            for (auto n : notes) { n.start += 16.0; song.push_back (n); }
            for (auto n : notes) { n.start += 32.0; n.pitch += 2; song.push_back (n); }
            daw.ppq = 10.0;
            p.startListening();
            runBlocks (p, &daw, 40.0, &song, 1000.0);
            daw.playing = false;
            runBlocks (p, &daw, 0.2);
            daw.playing = true;
            daw.ppq = 16.0;
            runBlocks (p, &daw, 3.0, nullptr, 1000.0);
            expect (p.getMelody().bars == 8 && std::abs (p.getPosition() - 3.0) < 0.05, "in the middle of a song: runs with the melody, not with bar 1");
        }
        // the project is stopped
        daw.ppq = 0.0;
        p.startListening();
        runBlocks (p, &daw, 7.9, &notes);
        daw.playing = false;
        runBlocks (p, &daw, 0.2, &notes);
        expect (p.getListening() == P::Listening::off && p.getMelody().bars == 2, "stop in the project ends the recording");
        // nothing was played
        p.startListening();
        runBlocks (p, &daw, 2.0);
        p.finishListening (true);
        expect (p.getIssue() == P::Issue::nothingHeard && ! p.getMelody().isEmpty(), "nothing heard: says so and keeps the old melody");
        // a key still held from an earlier try must not keep the recording open
        {
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer down, up;
            p.startListening();
            down.addEvent (juce::MidiMessage::noteOn (1, 40, 0.8f), 0);
            p.processBlock (b, down);
            p.finishListening (false);
            up.addEvent (juce::MidiMessage::noteOff (1, 40), 0);
            p.processBlock (b, up);
        }
        // played by hand, a little loose
        p.startListening();
        juce::Random r (3);
        juce::AudioBuffer<float> block (2, 512);
        const double perBlock = 512.0 / 48000.0 * 140.0 / 60.0;
        size_t next = 0;
        std::vector<std::pair<double, juce::MidiMessage>> played;
        for (auto& n : notes)
        {
            const double late = 0.7 + r.nextDouble() * 0.05;
            played.push_back ({ n.start + late, juce::MidiMessage::noteOn (1, n.pitch, 0.8f) });
            played.push_back ({ n.end() + late - 0.04, juce::MidiMessage::noteOff (1, n.pitch) });
        }
        std::stable_sort (played.begin(), played.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        for (double t = 0.0; t < 40.0 && p.getListening() != P::Listening::off; t += perBlock)
        {
            juce::MidiBuffer midi;
            for (; next < played.size() && played[next].first < t + perBlock; ++next) midi.addEvent (played[next].second, juce::jlimit (0, 511, (int) ((played[next].first - t) / perBlock * 512)));
            p.processBlock (block, midi);
            p.pollNow();
        }
        bool pitches = p.getMelody().notes.size() == notes.size(), grid = true;
        for (size_t i = 0; pitches && i < notes.size(); ++i) { pitches = p.getMelody().notes[i].pitch == notes[i].pitch; grid = grid && std::abs (p.getMelody().notes[i].start - notes[i].start) < 0.13; }
        expect (p.getListening() == P::Listening::off && pitches && grid, "played by hand: ends after two quiet bars, notes in place");
    }
    // ---- playing ----
    if (second)
    {
        P p;
        p.prepareToPlay (48000.0, 512);
        expect (runBlocks (p, nullptr, 2.0) < 1.0e-6f, "silent without a melody");
        p.loadExample();
        const float loud = runBlocks (p, nullptr, 16.0);
        expect (loud > 0.25f && loud < 1.0f, "plays by itself, peak " + juce::String (loud, 2));
        p.stop();
        runBlocks (p, nullptr, 8.0);
        expect (runBlocks (p, nullptr, 1.0) < 1.0e-3f, "silent after stop");
        // together with the project: starts with it, stops with it, no melody of its own
        Daw daw;
        p.setPlayHead (&daw);
        daw.playing = true;
        for (int i = 0; i < numParts; ++i) p.setOn ((Part) i, false);
        runBlocks (p, &daw, 8.0);
        expect (runBlocks (p, &daw, 8.0) < 1.0e-3f, "with the project the melody stays silent");
        for (int i = 0; i < numParts; ++i) p.setOn ((Part) i, true);
        expect (runBlocks (p, &daw, 8.0) > 0.1f, "with the project the parts are heard");
        expect (std::abs (std::fmod (daw.ppq, 16.0) - p.getPosition()) < 0.05, "at the same place as the project");
        p.followHost = false;
        runBlocks (p, &daw, 8.0);
        expect (runBlocks (p, &daw, 2.0) < 1.0e-3f, "and not when it is switched off");
        p.followHost = true;
        p.taken (-1);
        runBlocks (p, &daw, 8.0);
        expect (p.isQuietNow() && runBlocks (p, &daw, 2.0) < 1.0e-3f, "silent once the project has the notes");
        p.stepHarmony (1);
        expect (runBlocks (p, &daw, 8.0) > 0.1f && ! p.isQuietNow(), "heard again after a change");
        // changing everything while it plays
        juce::Random r (5);
        float top = 0.0f;
        for (int i = 0; i < 300; ++i)
        {
            switch (r.nextInt (14))
            {
                case 0: p.stepHarmony (1); break;
                case 1: p.stepVariant ((Part) r.nextInt (numParts), r.nextBool() ? 1 : -1); break;
                case 2: p.setDensity ((Part) r.nextInt (numParts), r.nextFloat()); break;
                case 3: p.setGenre ((Genre) r.nextInt (numGenres)); break;
                case 4: p.setKey ({ r.nextInt (12), r.nextBool() }); break;
                case 5: p.suggest(); break;
                case 6: p.shuffle (r.nextBool()); break;
                case 7: p.undo(); break;
                case 8: p.setBars (r.nextBool() ? 4 : 8); break;
                case 9: p.setKept ((Part) r.nextInt (numParts), r.nextBool()); break;
                case 10: if (r.nextInt (4) == 0) p.suggestDrums(); break;
                case 11: p.setDrumsOn (r.nextBool()); break;
                case 12: if (r.nextInt (6) == 0) p.loadExample(); break;
                default: p.setOn ((Part) r.nextInt (numParts), r.nextBool()); break;
            }
            top = juce::jmax (top, runBlocks (p, &daw, 0.2));
        }
        expect (top < 1.0f && std::isfinite (top), "300 changes while playing, peak " + juce::String (top, 2));
    }
    // ---- every note once, with any block and any numbers a host may give ----
    if (second)
    for (double sr : { 22050.0, 44100.0, 96000.0, 192000.0 })
        for (int style = 0; style < 4; ++style)
        {
            P p; Daw daw;
            if (style < 3) p.setPlayHead (&daw);
            daw.bpm = 137.31 + style;
            daw.playing = true;
            p.prepareToPlay (sr, 512);
            p.loadExample();
            if (style < 3) p.stop();
            const auto& s = p.getSong();
            int each = style == 3 ? (int) s.melody.size() : 0;
            for (auto& part : s.parts) each += (int) part.size();
            juce::Random r (style + 1);
            juce::MidiBuffer none;
            double beat = 0.0;
            bool finite = true;
            const double perSample = (style < 3 ? daw.bpm : p.getBpm()) / 60.0 / sr;
            const int rounds = 6;
            while (beat < rounds * 16.0 - 0.01)
            {
                const int size = style == 0 ? 512 : juce::jmin (1 + r.nextInt (2048), juce::jmax (1, (int) ((rounds * 16.0 - 0.005 - beat) / perSample)));
                juce::AudioBuffer<float> b (style == 2 ? 1 : 2, size);
                daw.ppq = style == 1 ? (double) (float) beat : beat;            // some hosts round their numbers
                p.processBlock (b, none);
                finite = finite && std::isfinite (b.getMagnitude (0, size)) && b.getMagnitude (0, size) <= 1.0f;
                beat += size * perSample;
            }
            expect (std::abs (p.getNumStarted() - each * rounds) <= (beat > rounds * 16.0 ? 8 : 1) && finite, "notes at " + juce::String (sr, 0) + " Hz, way " + juce::String (style) + ": " + juce::String (p.getNumStarted()) + " of " + juce::String (each * rounds));
        }
    // ---- files ----
    if (first)
    {
        P p;
        p.loadExample();
        const auto folder = P::getFolder();
        for (int part = -1; part < numParts; ++part)
        {
            const auto f = p.writeFile (part);
            expect (f.existsAsFile(), "file: " + f.getFileName());
            const auto back = midifiles::read (f);
            const auto& want = p.getSong().parts[(size_t) juce::jmax (0, part)];
            if (part >= 0) expect (back.notes.size() == want.size() && std::abs (back.bpm - p.getBpm()) < 0.01, "the same notes and tempo come back");
        }
        P q;
        q.loadFile (p.writeFile (-1));
        expect (! q.getMelody().isEmpty(), "all together opens as a melody again");
        // a file with drums, chords and a melody in one track
        const Notes chords { { 0, 4, 45, 0.7f }, { 0, 4, 52, 0.7f }, { 0, 4, 57, 0.7f }, { 4, 4, 41, 0.7f }, { 4, 4, 48, 0.7f }, { 4, 4, 53, 0.7f } };
        const auto both = shots.getChildFile ("both.mid");
        midifiles::write (both, { { "Harmony", &chords }, { "x", &p.getMelody().notes } }, 16.0, 95.0, 4);
        q.loadFile (both);
        expect (same (q.getMelody().notes, p.getMelody().notes, 0.002) && std::abs (q.getBpm() - 95.0) < 0.01, "finds the melody next to chords");
        const auto junk = shots.getChildFile ("junk.mid");
        junk.replaceWithText ("this is not a midi file at all, only a text with the wrong name");
        expect (! q.loadFile (junk) && q.getIssue() == P::Issue::badFile && ! q.getMelody().isEmpty(), "a broken file: says so, the old melody stays");
        juce::Random r (9);
        juce::MemoryBlock good;
        both.loadFileAsData (good);
        for (int i = 0; i < 400; ++i)
        {
            auto bad = good;
            for (int k = 0; k < 6; ++k) bad[(size_t) r.nextInt ((int) bad.getSize())] = (char) r.nextInt (256);
            junk.replaceWithData (bad.getData(), (size_t) r.nextInt ((int) bad.getSize()) + 1);
            midifiles::read (junk);
            q.loadFile (junk);
        }
        expect (true, "400 damaged files opened without a crash");
        junk.deleteFile();
        both.deleteFile();
        folder.deleteRecursively();
    }
    // ---- saving ----
    if (first)
    {
        P p, q;
        p.loadExample();
        p.setGenre (Genre::drill);
        p.stepHarmony (2);
        p.stepVariant (bassPart, 1);
        p.setDensity (secondPart, 0.8f);
        p.setOn (chordPart, false);
        p.stepVariant (hatPart, 3);
        p.setKept (kickPart, true);
        juce::MemoryBlock state, again;
        p.getStateInformation (state);
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.getStateInformation (again);
        bool equal = q.getSong().chords.size() == p.getSong().chords.size() && ! q.isOn (chordPart);
        for (size_t i = 0; i < numParts; ++i) equal = equal && same (p.getSong().parts[i], q.getSong().parts[i], 0.001);
        expect (equal && state == again, "a saved project comes back the same");
        juce::Random r (4);
        for (int i = 0; i < 300; ++i)
        {
            auto bad = state;
            for (int k = 0; k < 5; ++k) bad[(size_t) (8 + r.nextInt ((int) bad.getSize() - 8))] = (char) r.nextInt (256);
            q.setStateInformation (bad.getData(), (int) bad.getSize());
        }
        expect (true, "300 damaged projects opened without a crash");
    }
    if (first) ideasAndDrums();
    // ---- the window ----
    if (first)
    {
        VoxFade::instant = true;
        P p; Daw daw;
        daw.bpm = 142.0;
        p.setPlayHead (&daw);
        p.prepareToPlay (48000.0, 512);
        for (bool ru : { true, false })
        {
            VoxSettings::setRussian (ru);
            const juce::String lang = ru ? "ru_" : "en_";
            const auto shot = [&] (const char* n) { std::unique_ptr<InsongEditor> e (new InsongEditor (p)); snapshot (*e, (lang + n).toRawUTF8()); };
            p.clear();
            shot ("1_empty");
            p.startListening();
            shot ("2_waiting");
            daw.playing = true; daw.ppq = 0.0;
            runBlocks (p, &daw, 9.0, &notes);
            shot ("3_hearing");
            runBlocks (p, &daw, 8.0, &notes);
            daw.playing = false;
            runBlocks (p, &daw, 0.1);
            p.listened = false;
            {
                InsongEditor e (p);
                expect (e.getStep() == 1, "step 2 after the melody");
                snapshot (e, (lang + "4_found").toRawUTF8());
                p.play();
                runBlocks (p, &daw, 5.3);
                e.refreshNow();
                juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                snapshot (e, (lang + "5_playing").toRawUTF8());
                e.getCard().setSpotlight (secondPart);
                p.stop();
                p.taken (-1);
                snapshot (e, (lang + "6_done").toRawUTF8());
                expect (e.getStep() == 3, "all steps ticked after the drag");
                e.showHelp();
                snapshot (e, (lang + "7_help").toRawUTF8());
            }
            // from nothing
            p.clear();
            p.beginIdeasAt (4711);
            {
                InsongEditor e (p);
                expect (e.getCard().isBeginning() && e.getStep() == 0, "asks how to begin");
                p.setGenre (Genre::trap);
                p.suggest();
                p.play();
                runBlocks (p, &daw, 5.3);
                snapshot (e, (lang + "8_idea").toRawUTF8());
                expect (e.getTab() == 0 && e.getStep() == 1, "an idea shows its chords and bass");
                e.showTab (1);
                p.setKept (kickPart, true);
                snapshot (e, (lang + "9_drums").toRawUTF8());
                expect (e.getEverything().getPart() == P::allDrums, "the drum tab drags the drums");
                p.setBars (8);
                p.setGenre (Genre::drill);
                snapshot (e, (lang + "10_drums8").toRawUTF8());
                p.setBars (4);
                p.clear();
                p.suggestDrums();
                e.refreshNow();
                expect (e.getTab() == 1, "only drums: the drum tab opens");
                p.stop();
                e.showTab (0);
                snapshot (e, (lang + "11_add").toRawUTF8());
                expect (e.getCard().isBeginning(), "and offers a melody on the other one");
                p.setGenre (Genre::trap);
            }
        }
        // two windows, clicks everywhere
        InsongEditor a (p), b (p);
        juce::Random r (2);
        std::function<void (juce::Component&, std::vector<juce::Button*>&)> all = [&all] (juce::Component& c, std::vector<juce::Button*>& out)
        {
            for (auto* k : c.getChildren()) { if (auto* x = dynamic_cast<juce::Button*> (k); x != nullptr && x->isVisible() && x->isEnabled()) out.push_back (x); all (*k, out); }
        };
        for (int i = 0; i < 600; ++i)
        {
            std::vector<juce::Button*> buttons;
            all (r.nextBool() ? (juce::Component&) a : b, buttons);
            auto* x = buttons[(size_t) r.nextInt ((int) buttons.size())];
            if (x == &a.getCard().fileButton || x == &b.getCard().fileButton || ((x->getParentComponent() == &a || x->getParentComponent() == &b) && x->getHeight() < 40 && x != &a.getShuffle() && x != &b.getShuffle() && x != &a.getUndo() && x != &b.getUndo())) continue;      // opens a window or a menu
            x->triggerClick();
            if (r.nextInt (6) == 0) (r.nextBool() ? a : b).showTab (r.nextInt (2));
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
            daw.playing = r.nextInt (4) == 0;
            runBlocks (p, &daw, 0.3, &notes);
        }
        expect (true, "600 clicks in two windows");
    }
}

static int render (const juce::String& source, int genre, const juce::File& out, int only)
{
    P p;
    p.prepareToPlay (48000.0, 512);
    if (source.startsWith ("idea:")) { p.beginIdeasAt ((juce::uint32) source.substring (5).getLargeIntValue()); p.setGenre ((Genre) genre); p.suggest(); }
    else if (source == "drums") { p.setGenre ((Genre) genre); p.suggestDrums(); }
    else if (source == "example") p.loadExample();
    else if (! p.loadFile (juce::File (source))) return 1;
    p.setGenre ((Genre) genre);
    p.melodyOn = only < 0 || only == numParts;
    for (int i = 0; i < numParts; ++i) p.setOn ((Part) i, (only < 0 && (! isDrum (i) || ! source.startsWith ("example"))) || only == i);
    p.seek (0.0);
    p.play();
    p.pollNow();
    juce::AudioBuffer<float> all (2, (int) (p.getSong().beats * 2 * 60.0 / p.getBpm() * 48000.0));
    all.clear();
    runBlocks (p, nullptr, p.getSong().beats * 2, nullptr, 16.0, &all);
    out.createDirectory();
    const auto f = out.getChildFile ("genre" + juce::String (genre) + (only < 0 ? juce::String() : "_" + juce::String (only)) + ".wav");
    f.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), 48000.0, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
    std::cout << f.getFileName() << " peak " << all.getMagnitude (0, all.getNumSamples()) << " rms " << all.getRMSLevel (0, 0, all.getNumSamples()) << std::endl;
    return 0;
}

// every frame of the window for the promo video: 16 bars at 140 BPM, 60 pictures a second; worker k of n
static int film (const juce::File& out, int k, int n)
{
    VoxFade::instant = true;
    VoxSettings::setRussian (true);
    out.createDirectory();
    const auto notes = exampleNotes();
    P p; Daw daw;
    p.setPlayHead (&daw);
    p.prepareToPlay (48000.0, 512);
    runBlocks (p, &daw, 0.1);
    p.startListening();
    daw.playing = true;
    InsongEditor e (p);
    int scene = -1;
    juce::AudioBuffer<float> block (2, 512);
    for (int f = 0; f < 1646; ++f)
    {
        const double beat = f / 60.0 * 140.0 / 60.0;
        if (beat < 15.95) { if (beat > daw.ppq) runBlocks (p, &daw, beat - daw.ppq, &notes); }
        else
        {
            const int now = beat < 23.98 ? 0 : beat < 31.98 ? 1 : beat < 39.98 ? 2 : beat < 47.98 ? 3 : 4;
            if (scene < 0) { daw.playing = false; p.setMelody (notes, 4, false, VoxText { "Recorded melody", "Записанная мелодия" }.get()); p.play(); }
            if (scene != now)
            {
                scene = now;
                p.setOn (bassPart, now >= 1);
                p.setOn (secondPart, now >= 2);
                if (now == 3) p.setGenre (Genre::drill);
                if (now == 4) p.setGenre (Genre::rnb);
            }
            if (f % n == k)
            {
                juce::MidiBuffer midi;
                p.seek (std::fmod (beat, 16.0));
                p.processBlock (block, midi);
                p.pollNow();
            }
        }
        if (f % n != k) continue;
        e.refreshNow();
        const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 2.4f);
        juce::FileOutputStream o (out.getChildFile (juce::String (f).paddedLeft ('0', 5) + ".jpg"));
        juce::JPEGImageFormat j;
        j.setQuality (0.95f);
        j.writeImageToStream (img, o);
    }
    if (k == 0) for (int part = 0; part < numParts; ++part) p.writeFile (part);      // the notes for the last scene
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::StringArray a (argv + 1, argc - 1);
    if (a.size() >= 4 && a[0] == "render") return render (a[1], a[2].getIntValue(), juce::File (a[3]), a.size() > 4 ? a[4].getIntValue() : -1);
    if (a.size() >= 4 && a[0] == "film") return film (juce::File (a[1]), a[2].getIntValue(), a[3].getIntValue());
    if (a.size() < 2 || a[0] != "check") { std::cout << "check <dir> | render <file|example> <genre> <dir>" << std::endl; return 2; }
    shots = juce::File (a[1]);
    shots.createDirectory();
    check (a[2] != "2", a[2] != "1");
    std::cout << (failed == 0 ? "all good" : juce::String (failed) + " FAILED") << std::endl;
    return failed == 0 ? 0 : 1;
}
