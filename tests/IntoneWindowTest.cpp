// Tests of the whole Intone plug-in without a DAW: recording, playing along, files, saving, the window.
//   IntoneWindowTest check <out dir>      pictures of the window go to the folder
//   IntoneWindowTest render <melody.mid | example> <genre> <out dir> [only this part]     the parts as WAV, for the ear and for the videos
#include "IntoneEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

using namespace music;
using P = IntoneProcessor;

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
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm);
        i.setPpqPosition (ppq);
        i.setIsPlaying (playing);
        i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return i;
    }
};

static float runBlocks (P& p, Daw* daw, double beats, const Notes* pattern = nullptr, double patternBeats = 16.0, juce::AudioBuffer<float>* keep = nullptr, double sr = 48000.0)
{
    // like FL Studio: plays the pattern round and round and sends its notes into the plug-in
    const double bpm = daw != nullptr ? daw->bpm : p.getBpm(), perSample = bpm / 60.0 / sr;
    juce::AudioBuffer<float> block (2, 512);
    float peak = 0.0f;
    int written = 0;
    for (double done = 0.0; done < beats; done += 512 * perSample)
    {
        juce::MidiBuffer midi;
        if (daw != nullptr && daw->playing && pattern != nullptr)
            for (auto& n : *pattern)
            {
                const double on = (n.start - daw->ppq) / perSample, off = (juce::jmin (patternBeats - 0.001, n.end()) - daw->ppq) / perSample;
                if (on >= 0 && on < 512) midi.addEvent (juce::MidiMessage::noteOn (1, n.pitch, n.velocity), (int) on);
                if (off >= 0 && off < 512) midi.addEvent (juce::MidiMessage::noteOff (1, n.pitch), (int) off);
            }
        p.processBlock (block, midi);
        peak = juce::jmax (peak, block.getMagnitude (0, 512));
        if (keep != nullptr && written + 512 <= keep->getNumSamples())
        {
            for (int ch = 0; ch < 2; ++ch) keep->copyFrom (ch, written, block, ch, 0, 512);
            written += 512;
        }
        if (daw != nullptr && daw->playing)
        {
            daw->ppq += 512 * perSample;
            if (pattern != nullptr && daw->ppq >= patternBeats) daw->ppq -= patternBeats;
        }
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
static void snapshot (IntoneEditor& e, const char* name)
{
    e.refreshNow();
    const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 2.0f);
    auto f = shots.getChildFile (juce::String (name) + ".png");
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
}

static void check()
{
    const auto notes = exampleNotes();
    // ---- recording from the piano roll ----
    {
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
        expect (p.getListening() == P::Listening::off && ! p.getMelody().isEmpty(), "started in the middle, stops at the end of the round");
        expect (std::abs (p.getMelody().notes.front().start - std::round (p.getMelody().notes.front().start * 4.0) / 4.0) < 0.01, "and stays on the grid");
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
            switch (r.nextInt (6))
            {
                case 0: p.stepHarmony (1); break;
                case 1: p.stepVariant ((Part) r.nextInt (3), r.nextBool() ? 1 : -1); break;
                case 2: p.setDensity ((Part) r.nextInt (3), r.nextFloat()); break;
                case 3: p.setGenre ((Genre) r.nextInt (numGenres)); break;
                case 4: p.setKey ({ r.nextInt (12), r.nextBool() }); break;
                default: p.setOn ((Part) r.nextInt (3), r.nextBool()); break;
            }
            top = juce::jmax (top, runBlocks (p, &daw, 0.2));
        }
        expect (top < 1.0f && std::isfinite (top), "300 changes while playing, peak " + juce::String (top, 2));
    }
    // ---- files ----
    {
        P p;
        p.loadExample();
        const auto folder = P::getFolder();
        for (int part : { -1, 0, 1, 2 })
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
    {
        P p, q;
        p.loadExample();
        p.setGenre (Genre::drill);
        p.stepHarmony (2);
        p.stepVariant (bassPart, 1);
        p.setDensity (secondPart, 0.8f);
        p.setOn (chordPart, false);
        juce::MemoryBlock state, again;
        p.getStateInformation (state);
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.getStateInformation (again);
        bool equal = q.getSong().chords.size() == p.getSong().chords.size() && ! q.isOn (chordPart);
        for (size_t i = 0; i < 3; ++i) equal = equal && same (p.getSong().parts[i], q.getSong().parts[i], 0.001);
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
    // ---- the window ----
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
            const auto shot = [&] (const char* n) { std::unique_ptr<IntoneEditor> e (new IntoneEditor (p)); snapshot (*e, (lang + n).toRawUTF8()); };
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
                IntoneEditor e (p);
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
        }
        // two windows, clicks everywhere
        IntoneEditor a (p), b (p);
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
            if (x == &a.getCard().fileButton || x == &b.getCard().fileButton || ((x->getParentComponent() == &a || x->getParentComponent() == &b) && x->getHeight() < 40)) continue;      // opens a window or a menu
            x->triggerClick();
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
    if (source == "example") p.loadExample();
    else if (! p.loadFile (juce::File (source))) return 1;
    p.setGenre ((Genre) genre);
    p.melodyOn = only < 0 || only == 3;
    for (int i = 0; i < numParts; ++i) p.setOn ((Part) i, only < 0 || only == i);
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
    IntoneEditor e (p);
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
    check();
    std::cout << (failed == 0 ? "all good" : juce::String (failed) + " FAILED") << std::endl;
    return failed == 0 ? 0 : 1;
}
