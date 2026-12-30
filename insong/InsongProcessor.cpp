#include "InsongProcessor.h"
#include "InsongEditor.h"

using namespace music;

static InsongSynth::Sound soundOf (int part) { return (InsongSynth::Sound) (InsongSynth::chords + part); }
static_assert ((int) InsongSynth::perc - (int) InsongSynth::chords == (int) percPart, "sounds and parts have the same order");

// chords of a minor key say nothing in a major one
static bool knownIn (const juce::StringArray& degrees, bool minor)
{
    for (auto& d : degrees) if (d == (minor ? "i" : "I")) return true;
    return ! degrees.contains (minor ? "I" : "i");
}

InsongProcessor::InsongProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int p = 0; p < numParts; ++p) partAudible[(size_t) p] = on[(size_t) p];
    openKeys.fill (-1);
    startTimerHz (30);
}

InsongProcessor::~InsongProcessor() { stopTimer(); }

//==============================================================================
void InsongProcessor::startListening()
{
    stop();
    listening = Listening::off;
    heardCount = 0;
    heardEnough = false;
    heardFromHost = false;
    patternStart = patternEnd = -1.0;
    issue = Issue::none;
    listening = Listening::waiting;
    sendChangeMessage();
}

Notes InsongProcessor::getHeard() const
{
    Notes notes;
    const int n = heardCount;
    const double origin = patternStart >= 0.0 ? patternStart.load() : heardOrigin.load();
    for (int i = 0; i < n; ++i)
    {
        const auto& h = heard[(size_t) i];
        const double end = h.end;
        notes.push_back ({ h.start - origin, juce::jmax (0.05, (end < 0.0 ? h.start + 0.25 : end) - h.start), h.pitch, h.velocity });
    }
    return notes;
}

void InsongProcessor::finishListening (bool keep)
{
    if (listening == Listening::off) return;
    listening = Listening::off;
    auto notes = getHeard();
    if (! keep) { sendChangeMessage(); return; }
    if (notes.empty()) { issue = Issue::nothingHeard; sendChangeMessage(); return; }
    // notes from a pattern sit exactly on the grid already; played by hand they need a little help
    int loose = 0;
    for (auto& n : notes)
    {
        const auto away = [&n] (double grid) { return std::abs (n.start / grid - std::round (n.start / grid)) * grid; };
        loose += juce::jmin (away (0.25), away (1.0 / 6.0), away (0.125)) > 0.012 ? 1 : 0;
    }
    static const VoxText name { "Recorded melody", "Записанная мелодия" };
    const bool host = heardFromHost;
    const int metre = host ? hostMetre.load() : 4;
    const double first = patternStart, length = patternEnd - first;
    int bars = 0;
    if (host && first >= 0.0)
        for (int b : { 1, 2, 4, 8, 16 }) if (std::abs (length - b * metre) < 0.05) bars = b;
    setMelody (std::move (notes), metre, loose * 5 > heardCount, name.get(), bars, ! host ? -1.0 : first >= 0.0 ? first : heardOrigin.load());
    if (! host && ! hostPlaying) play();
}

void InsongProcessor::setMelody (Notes notes, int beatsPerBar, bool snap, const juce::String& name, int patternBars, double projectBeat)
{
    const double before = notes.empty() ? 0.0 : std::min_element (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; })->start;
    auto m = tidy (std::move (notes), beatsPerBar, snap, patternBars);
    if (m.isEmpty()) { issue = Issue::noNotes; sendChangeMessage(); return; }
    remember (0);
    listening = Listening::off;
    issue = Issue::none;
    melody = std::move (m);
    idea = 0;
    drumsOnly = false;
    choice.own.clear();
    phase = projectBeat < 0.0 ? 0.0 : std::fmod (projectBeat + std::round ((before - melody.notes.front().start) / melody.beatsPerBar) * melody.beatsPerBar, 16.0 * melody.beatsPerBar);
    melodyName = name;
    guess = findKey (melody);
    choice.key = guess.best;
    if (! genreChosen) choice.genre = guessGenre (getBpm());
    listened = false;
    resetVariants (false);
    seekTo = 0.0;
    rebuild();
}

bool InsongProcessor::loadFile (const juce::File& file)
{
    auto loaded = midifiles::read (file);
    if (loaded.notes.empty())
    {
        issue = loaded.error == "no notes" ? Issue::noNotes : Issue::badFile;
        sendChangeMessage();
        return false;
    }
    if (loaded.bpm > 0.0 && ! hasHostBpm()) setBpm (loaded.bpm);
    setMelody (std::move (loaded.notes), loaded.beatsPerBar, false, file.getFileNameWithoutExtension());
    return issue == Issue::none;
}

void InsongProcessor::loadExample()
{
    static const int notes[][2] = { { 78, 3 }, { 73, 3 }, { 76, 2 }, { 73, 2 }, { 71, 2 }, { 69, 4 }, { 78, 3 }, { 73, 3 }, { 76, 2 }, { 80, 2 }, { 78, 2 }, { 76, 4 },
                                    { 78, 3 }, { 73, 3 }, { 76, 2 }, { 73, 2 }, { 71, 2 }, { 69, 4 }, { 71, 3 }, { 73, 3 }, { 69, 2 }, { 68, 4 }, { 66, 4 } };
    Notes list;
    double t = 0.0;
    for (auto& n : notes)
    {
        list.push_back ({ t, n[1] * 0.25, n[0], std::fmod (t, 1.0) == 0.0 ? 0.85f : 0.72f });
        t += n[1] * 0.25;
    }
    static const VoxText name { "Example", "Пример" };
    setMelody (std::move (list), 4, false, name.get());
    play();
}

void InsongProcessor::clear()
{
    remember (0);
    stop();
    listening = Listening::off;
    idea = 0;
    drumsOnly = false;
    choice.own.clear();
    melody = {};
    melodyName = {};
    issue = Issue::none;
    listened = exported = false;
    resetVariants();
    rebuild();
}

//==============================================================================
void InsongProcessor::remember (int change)
{
    const auto now = juce::Time::getMillisecondCounter();
    const bool same = change >= sliding && change == lastChange && now - lastTime < 1000 && ! past.empty();
    lastChange = change;
    lastTime = now;
    if (same) return;
    past.push_back ({ melody, melodyName, phase, guess, choice, on, kept, genreChosen, drumsOnly, idea, seed, ownBpm, bpmChosen });
    if (past.size() > 60) past.erase (past.begin());
}

void InsongProcessor::undo()
{
    if (past.empty()) return;
    const auto m = std::move (past.back());
    past.pop_back();
    lastChange = 0;
    listening = Listening::off;
    issue = Issue::none;
    melody = m.melody;
    melodyName = m.name;
    phase = m.phase;
    guess = m.guess;
    choice = m.choice;
    on = m.on;
    kept = m.kept;
    for (int p = 0; p < numParts; ++p) partAudible[(size_t) p] = on[(size_t) p];
    genreChosen = m.genreChosen;
    drumsOnly = m.drumsOnly;
    idea = m.idea;
    seed = m.seed;
    ownBpm = m.bpm;
    sharedBpm = ownBpm;
    bpmChosen = m.bpmChosen;
    rebuild();
    if (! hasSong()) stop();
}

//==============================================================================
void InsongProcessor::think()
{
    static const VoxText name { "Idea", "Идея" };
    const bool sameMode = choice.own.isEmpty() || knownIn (choice.own, choice.key.minor);
    auto next = makeIdea (choice.key, choice.genre, choice.bars, seed + (juce::uint32) idea, kept[chordPart] && sameMode ? choice.own : juce::StringArray());
    melody = std::move (next.melody);
    choice.own = next.chords;
    melodyName = juce::String (name.get()) + " " + juce::String (idea);
    guess = findKey (melody);
    guess.best = choice.key;                             // nobody has to guess here
    phase = 0.0;
    issue = Issue::none;
    drumsOnly = false;
}

void InsongProcessor::suggest()
{
    remember (0);
    listening = Listening::off;
    const bool first = idea == 0;
    if (first)
    {
        if (drumsOnly) genreChosen = true;               // the genre of the drums
        if (seed == 0) seed = (juce::uint32) juce::Random::getSystemRandom().nextInt() | 1u;
        if (! genreChosen) choice.genre = guessGenre (getBpm());
        choice.key = keyFor (choice.genre, seed);
        melody = {};
        usualTempo();
        choice.own.clear();
        if (! drumsSeen && ! hostPlaying) { drumsSeen = true; setDrumsHeard (true); }      // a whole beat at once, unless something plays already
        resetVariants (false);
        listened = false;
        melodyOn = true;
    }
    // chords that were stepped away from the first ones are the ones to keep
    if (! first && kept[chordPart])
    {
        juce::StringArray now;
        for (int b = 0; b < choice.bars; ++b)
            for (auto& c : song.chords) if (c.start <= b * 4.0 && c.start + c.length > b * 4.0) now.add (c.degree);
        choice.own = now;
    }
    if (++idea > 99999) idea = 1;
    choice.harmony = 0;
    think();
    seekTo = 0.0;
    rebuild();
    if (first && ! hostPlaying) play();
}

void InsongProcessor::suggestDrums()
{
    remember (0);
    listening = Listening::off;
    issue = Issue::none;
    if (! genreChosen) choice.genre = guessGenre (getBpm());
    melody = {};
    melodyName = {};
    idea = 0;
    choice.own.clear();
    drumsOnly = drumsSeen = true;
    usualTempo();
    phase = 0.0;
    listened = false;
    setDrumsHeard (true);
    resetVariants();
    seekTo = 0.0;
    rebuild();
    if (! hostPlaying) play();
}

void InsongProcessor::setBars (int bars)
{
    bars = bars >= 8 ? 8 : 4;
    if (bars == getBars() || ! (isIdea() || drumsOnly)) return;
    remember (0);
    choice.bars = bars;
    if (isIdea()) think();
    seekTo = 0.0;
    rebuild();
}

void InsongProcessor::setDrumsHeard (bool b)
{
    for (int p = numTuned; p < numParts; ++p) { on[(size_t) p] = b; partAudible[(size_t) p] = b; }
}

bool InsongProcessor::areDrumsOn() const { return std::any_of (on.begin() + numTuned, on.end(), [] (bool b) { return b; }); }

void InsongProcessor::setDrumsOn (bool b)
{
    remember (0);
    drumsSeen = true;
    setDrumsHeard (b);
    exported = false;
    sendChangeMessage();
}

void InsongProcessor::openDrums()
{
    if (std::exchange (drumsSeen, true) || areDrumsOn()) return;
    setDrumsHeard (true);
    sendChangeMessage();
}

void InsongProcessor::shuffle (bool drums)
{
    if (! hasSong()) return;
    remember (0);
    auto& r = juce::Random::getSystemRandom();
    for (int p = drums ? numTuned : 0; p < (drums ? (int) numParts : numTuned); ++p)
    {
        if (kept[(size_t) p]) continue;
        const int count = getNumVariants ((Part) p);
        auto& v = choice.variant[(size_t) p];
        v = count < 2 ? 0 : (v + 1 + r.nextInt (count - 1)) % count;      // always another one
        if (p == chordPart && harmonies > 1) choice.harmony = (choice.harmony + 1 + r.nextInt (harmonies - 1)) % harmonies;
    }
    rebuild();
}

void InsongProcessor::setKept (Part p, bool b)
{
    if (kept[(size_t) p] == b) return;
    remember (0);
    kept[(size_t) p] = b;
    sendChangeMessage();
}

//==============================================================================
void InsongProcessor::resetVariants (bool drums)
{
    choice.harmony = 0;
    for (int p = 0; p < (drums ? (int) numParts : numTuned); ++p) choice.variant[(size_t) p] = 0;
}

int InsongProcessor::getNumVariants (Part p) const { return numVariants (choice.genre, p); }

void InsongProcessor::rebuild()
{
    if (std::exchange (quietNow, false)) followHost = true;       // something new to hear
    exported = false;
    harmonies = numHarmonies (melody, choice);
    song = drumsOnly ? drumsAlone (choice) : accompany (melody, choice);
    auto next = std::make_shared<Loop>();
    next->beats = song.beats;
    const auto add = [&next] (const Notes& notes, InsongSynth::Sound sound)
    {
        for (auto& n : notes) next->events.push_back ({ n.start, n.length, n.pitch, n.velocity, sound });
    };
    add (song.melody, InsongSynth::melody);
    for (int p = 0; p < numParts; ++p) add (song.parts[(size_t) p], soundOf (p));
    std::stable_sort (next->events.begin(), next->events.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    if (next->events.empty()) next = nullptr;
    {
        const juce::SpinLock::ScopedLockType sl (loopLock);
        retired = std::move (loop);
        loop = std::move (next);
    }
    retired = nullptr;                                   // let go here, not on the audio thread
    silence = true;                                      // what still rings belongs to the old notes
    sendChangeMessage();
}

void InsongProcessor::setKey (Key k)
{
    if (k == choice.key) return;
    remember (1);
    const bool transpose = isIdea() && k.minor == choice.key.minor;
    choice.key = k;
    if (! transpose) resetVariants (false);
    if (isIdea()) think();                               // the same idea in the new key
    rebuild();
}

void InsongProcessor::setGenre (Genre g)
{
    genreChosen = true;
    if (g == choice.genre) return;
    remember (2);
    choice.genre = g;
    resetVariants();
    usualTempo();
    if (isIdea()) think();                               // melodies sound different there, too
    rebuild();
}

static int stepped (int now, int by, int count) { return count <= 0 ? 0 : ((now + by) % count + count) % count; }

void InsongProcessor::stepHarmony (int by)
{
    remember (3);
    choice.harmony = stepped (choice.harmony, by, harmonies);
    rebuild();
}

void InsongProcessor::stepVariant (Part p, int by)
{
    remember (10 + p);
    auto& v = choice.variant[(size_t) p];
    v = stepped (v, by, getNumVariants (p));
    on[(size_t) p] = partAudible[(size_t) p] = true;
    rebuild();
}

void InsongProcessor::setDensity (Part p, float d)
{
    d = juce::jlimit (0.0f, 1.0f, d);
    if (juce::exactlyEqual (choice.density[(size_t) p], d)) return;
    remember (sliding + p);
    choice.density[(size_t) p] = d;
    choice.variant[(size_t) p] = p == secondPart ? choice.variant[(size_t) p] : 0;      // the slider asks for the best rhythm of that density
    rebuild();
}

void InsongProcessor::setOn (Part p, bool b)
{
    if (on[(size_t) p] == b) return;
    remember (20 + p);
    if (isDrum (p)) drumsSeen = true;
    on[(size_t) p] = b;
    partAudible[(size_t) p] = b;
    exported = false;
    sendChangeMessage();
}

double InsongProcessor::getBpm() const { return hostBpm > 0.0 ? hostBpm.load() : ownBpm; }

void InsongProcessor::setBpm (double b)
{
    ownBpm = juce::jlimit (40.0, 240.0, b);
    sharedBpm = ownBpm;
    bpmChosen = true;
    sendChangeMessage();
}

void InsongProcessor::usualTempo()
{
    static const double usual[numGenres] = { 140.0, 142.0, 155.0, 130.0, 78.0, 80.0, 110.0, 124.0 };
    if (bpmChosen || hasHostBpm() || (! melody.isEmpty() && ! isIdea())) return;       // a recorded melody keeps the speed it was played in
    ownBpm = usual[(int) choice.genre];
    sharedBpm = ownBpm;
}

//==============================================================================
void InsongProcessor::play()
{
    if (! hasSong()) return;
    listening = Listening::off;
    playing = true;
    listened = true;
    sendChangeMessage();
}

void InsongProcessor::stop() { if (playing.exchange (false)) sendChangeMessage(); }

void InsongProcessor::timerCallback()
{
    melodyAudible = melodyOn;
    ownMelody = isIdea();
    const bool wasPlaying = hostPlaying;
    juce::ignoreUnused (wasPlaying);
    if (heardEnough.exchange (false)) finishListening (true);
    if (! listened && followHost && hostPlaying && hasSong() && listening == Listening::off)
    {
        listened = true;                                 // it plays along with the project already
        sendChangeMessage();
    }
}

//==============================================================================
juce::File InsongProcessor::getFolder()
{
   #if VOXFX_TESTS
    if (const auto dir = juce::SystemStats::getEnvironmentVariable ("AETH_INSONG_FOLDER", {}); dir.isNotEmpty()) return juce::File (dir);
   #endif
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Aeth MIDI");
}

static const char* const fileNames[] = { "Chords", "Bass", "Second melody", "Kick", "Snare", "Hat", "Open hat", "Percussion" };

juce::String InsongProcessor::describeFile (int part) const
{
    const juce::String key = isDrum (part) || part == allDrums || drumsOnly ? juce::String() : choice.key.name().replace (" minor", "m").replace (" major", "") + " ";
    return juce::String (part == onlyMelody ? "Melody" : part == allDrums ? "Drums" : part < 0 ? "Insong" : fileNames[part]) + " " + key + juce::String (juce::roundToInt (getBpm()));
}

void InsongProcessor::taken (int part)
{
    exported = true;
    if (part == onlyMelody) melodyAudible = melodyOn = false;      // the project plays it now
    if ((part == everything || (part == allDrums && drumsOnly)) && followHost)                          // otherwise everything would sound twice
    {
        followHost = false;
        quietNow = true;
    }
    sendChangeMessage();
}

bool InsongProcessor::canWrite (int part) const
{
    if (! hasSong() || listening != Listening::off) return false;
    if (part >= 0) return ! song.parts[(size_t) part].empty();
    if (part == onlyMelody) return isIdea();
    if (part == allDrums) return areDrumsOn();
    return isIdea() || std::any_of (on.begin() + (drumsOnly ? (int) numTuned : 0), on.end(), [] (bool b) { return b; });
}

juce::File InsongProcessor::writeFile (int part)
{
    if (! canWrite (part)) return {};
    std::vector<midifiles::Track> tracks;
    Notes drums;
    if (part == onlyMelody || (part == everything && isIdea())) tracks.push_back ({ "Melody", &melody.notes });
    for (int p = 0; p < numTuned; ++p)
        if (part == p || (part == everything && on[(size_t) p] && ! drumsOnly)) tracks.push_back ({ fileNames[p], &song.parts[(size_t) p] });
    if (isDrum (part))
    {
        // for a channel with one sample: at C5 (60) FL Studio plays it as it is
        drums = song.parts[(size_t) part];
        for (auto& n : drums) n.pitch = 60;
        tracks.push_back ({ fileNames[part], &drums });
    }
    else if (part == everything || part == allDrums)
    {
        for (int p = numTuned; p < numParts; ++p)
            if (on[(size_t) p]) drums.insert (drums.end(), song.parts[(size_t) p].begin(), song.parts[(size_t) p].end());
        std::stable_sort (drums.begin(), drums.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
        if (! drums.empty()) tracks.push_back ({ "Drums", &drums, 10 });
    }
    if (tracks.empty()) return {};
    const auto file = getFolder().getChildFile (describeFile (part) + ".mid");
    if (midifiles::write (file, tracks, song.beats, getBpm(), song.beatsPerBar)) return file;
    issue = Issue::disk;
    sendChangeMessage();
    return {};
}

//==============================================================================
void InsongProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    synth.prepare (sr, block);
    expectedPpq = -1.0;
    wasSounding = false;
}

bool InsongProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void InsongProcessor::hear (const juce::MidiMessage& m, double beat)
{
    const auto now = listening.load();
    if (now == Listening::off) return;
    if (m.isNoteOn())
    {
        const int i = heardCount;
        if (i >= maxHeard) { heardEnough = true; return; }
        if (now == Listening::waiting)
        {
            openKeys.fill (-1);                          // keys held since an earlier recording
            const double bar = heardFromHost ? hostMetre.load() : 4.0;
            heardOrigin = heardFromHost ? std::floor ((beat + 0.13) / bar) * bar : beat;      // by hand: the first key is the first beat
            auto expected = Listening::waiting;
            if (! listening.compare_exchange_strong (expected, Listening::hearing)) return;
        }
        auto& h = heard[(size_t) i];
        h.start = beat;
        h.end = -1.0;
        h.pitch = m.getNoteNumber();
        h.velocity = m.getFloatVelocity();
        openKeys[(size_t) h.pitch] = i;
        lastHeard = beat;
        heardCount = i + 1;
    }
    else if (m.isNoteOff())
    {
        auto& open = openKeys[(size_t) m.getNoteNumber()];
        if (open >= 0 && open < heardCount) { heard[(size_t) open].end = beat; lastHeard = beat; }
        open = -1;
    }
}

void InsongProcessor::closeOpenKeys (double beat)
{
    for (auto& open : openKeys)
    {
        if (open >= 0 && open < heardCount) heard[(size_t) open].end = juce::jmax (beat, heard[(size_t) open].start + 0.1);
        open = -1;
    }
}

double InsongProcessor::playLoop (const Loop& l, double from, double beats, double samplesPerBeat, bool withMelody)
{
    // from is inside the loop; a block may go over its end
    double offset = 0.0;
    while (beats > 0.0)
    {
        const bool over = from + beats >= l.beats;
        const double to = over ? l.beats : from + beats;
        auto e = std::lower_bound (l.events.begin(), l.events.end(), from, [] (const Loop::Event& ev, double t) { return ev.start < t; });
        for (; e != l.events.end() && e->start < to; ++e)
        {
            if (e->sound == InsongSynth::melody && ! withMelody) continue;
            ++started;
            synth.noteOn (e->sound, e->pitch, e->velocity, juce::jmax (0, (int) (offset + (e->start - from) * samplesPerBeat)), juce::jmax (1, (int) (e->length * samplesPerBeat)));
        }
        if (! over) return to;
        beats -= to - from;
        offset += (to - from) * samplesPerBeat;
        from = 0.0;
    }
    return from;
}

void InsongProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    ++blocks;
    buffer.clear();
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;

    double bpm = sharedBpm, ppq = 0.0;
    bool hostRuns = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm(); b && *b > 1.0) { hostBpm = *b; bpm = *b; }
            if (auto t = pos->getTimeSignature()) if (t->denominator > 0 && t->numerator * 4 % t->denominator == 0) hostMetre = juce::jlimit (2, 7, t->numerator * 4 / t->denominator);
            if (auto p = pos->getPpqPosition()) { ppq = *p; hostRuns = pos->getIsPlaying(); }
        }
    const double samplesPerBeat = sampleRate * 60.0 / juce::jlimit (20.0, 999.0, bpm), blockBeats = n / samplesPerBeat;
    const bool jumped = hostRuns && (expectedPpq < 0.0 || std::abs (ppq - expectedPpq) > 0.02);
    if (listening != Listening::off)
    {
        // the pattern came round or the project stopped: that was the melody
        const bool moved = hostRuns && jumped && expectedPpq >= 0.0, cameRound = moved && ppq < expectedPpq;
        if (listening == Listening::waiting)
        {
            if (hostRuns && (! heardFromHost || moved)) { armedAt = ppq; secondRound = cameRound; }
            heardFromHost = hostRuns;
        }
        else if (heardFromHost && (! hostRuns || moved))
        {
            const double bar = hostMetre, start = std::floor ((ppq + 0.13) / bar) * bar, rounded = std::round (expectedPpq / bar) * bar;
            const double end = std::abs (rounded - expectedPpq) < 0.3 ? rounded : expectedPpq;
            const bool again = cameRound && ! secondRound && ppq < armedAt - 0.05;
            // some hosts put the first notes of the new round into the last block of the old one
            int kept = 0;
            for (int i = 0; cameRound && i < heardCount; ++i)
            {
                auto& h = heard[(size_t) i];
                if (h.start < end - 0.005) { if (! again) ++kept; continue; }
                const int key = h.pitch;
                const bool held = openKeys[(size_t) key] == i;
                auto& to = heard[(size_t) kept];
                to.start = juce::jmax (start, h.start - end + start);
                to.end = held ? -1.0 : h.end - end + start;
                to.pitch = key;
                to.velocity = h.velocity;
                if (held) openKeys[(size_t) key] = -1;
                if (again && held) openKeys[(size_t) key] = kept;
                if (! again)                             // the round is complete: it was heard at its beginning already
                {
                    bool there = false;
                    for (int k = 0; k < kept; ++k) there = there || (heard[(size_t) k].pitch == key && std::abs (heard[(size_t) k].start - to.start) < 0.05);
                    if (there) continue;
                    if (held) to.end = to.start + 0.25;
                }
                ++kept;
            }
            if (cameRound && ! again) heardCount = kept;
            if (! again) closeOpenKeys (juce::jmin (expectedPpq, end));
            if (again)
            {
                for (int k = 0; k < 128; ++k) if (openKeys[(size_t) k] >= kept) openKeys[(size_t) k] = -1;
                heardCount = kept;                       // it began in the middle of the pattern: once more, from the start
                heardOrigin = start;
                secondRound = true;
            }
            else
            {
                if (cameRound)                           // bars before the first note belong to the pattern as well
                {
                    if (start <= heardOrigin + 0.001) { patternEnd = end; patternStart = start; }
                }
                heardEnough = true;
            }
        }
        if (hostRuns && listening == Listening::hearing && heardFromHost && ppq - heardOrigin > 16.0 * hostMetre) { closeOpenKeys (ppq); heardEnough = true; }
        // by hand: two bars of silence end it
        if (! heardFromHost && listening == Listening::hearing && clock - lastHeard > 8.0 && std::all_of (openKeys.begin(), openKeys.end(), [] (int k) { return k < 0; })) heardEnough = true;
    }
    hostPlaying = hostRuns;
    expectedPpq = hostRuns ? ppq + blockBeats : -1.0;

    // ---- what is played into the plug-in ----
    if (silence.exchange (false)) synth.releaseAll();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int at = juce::jlimit (0, n - 1, meta.samplePosition);
        if (! heardEnough) hear (m, (heardFromHost || (hostRuns && listening == Listening::waiting) ? ppq : clock) + at / samplesPerBeat);
        if (m.isNoteOn()) synth.noteOn (InsongSynth::melody, m.getNoteNumber(), m.getFloatVelocity(), at, -1);
        else if (m.isNoteOff()) synth.noteOff (InsongSynth::melody, m.getNoteNumber(), at);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.releaseAll();
    }
    clock += blockBeats;

    // ---- the loop ----
    for (int p = 0; p < numParts; ++p) synth.setLevel (soundOf (p), partAudible[(size_t) p] ? 1.0f : 0.0f);
    const bool here = playing, along = ! here && hostRuns && followHost && listening == Listening::off;
    bool sounding = false;
    if (const juce::SpinLock::ScopedTryLockType sl (loopLock); sl.isLocked() && loop != nullptr && (here || along))
    {
        sounding = true;
        const double length = loop->beats;
        double from = position, span = blockBeats;
        if (along)
        {
            from = std::fmod (ppq - phase, length);
            if (from < 0.0) from += length;
            if (jumped || ! wasSounding) synth.releaseAll();
            else
            {
                // go on exactly where the last block ended, so that no note falls between two blocks
                double off = from - position;
                if (off > length * 0.5) off -= length;
                if (off < -length * 0.5) off += length;
                if (std::abs (off) < 0.05) { from = position; span = juce::jmax (0.0, blockBeats + off); }
            }
        }
        else if (const double s = seekTo.exchange (-1.0); s >= 0.0) { from = juce::jlimit (0.0, length - 0.001, s); synth.releaseAll(); }
        if (from >= length) from = 0.0;
        position = playLoop (*loop, from, span, samplesPerBeat, melodyAudible && (here || ownMelody));      // a melody of the user's is in the project already
    }
    else if (! here && ! along) sounding = false;
    else sounding = wasSounding;                          // the loop was just being replaced
    if (wasSounding && ! sounding) synth.releaseAll();
    wasSounding = sounding;

    synth.render (buffer, 0, n);
    buffer.applyGain (0.76f);                             // room for the kick on top of the bass
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)  // never louder than full scale, softly
    {
        auto* x = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i) if (std::abs (x[i]) > 0.7f) x[i] = (x[i] > 0 ? 1.0f : -1.0f) * (0.7f + 0.3f * std::tanh ((std::abs (x[i]) - 0.7f) / 0.3f));
    }
    midi.clear();
}

//==============================================================================
juce::AudioProcessorEditor* InsongProcessor::createEditor() { return new InsongEditor (*this); }

void InsongProcessor::getStateInformation (juce::MemoryBlock& block)
{
    juce::XmlElement x ("INSONG_STATE");
    x.setAttribute ("version", 1);
    juce::String notes;
    for (auto& n : melody.notes)
        notes << juce::String (n.start, 4) << " " << juce::String (n.length, 4) << " " << n.pitch << " " << juce::String (n.velocity, 3) << ";";
    x.setAttribute ("melody", notes);
    x.setAttribute ("name", melodyName);
    x.setAttribute ("bars", melody.bars);
    x.setAttribute ("metre", melody.beatsPerBar);
    x.setAttribute ("phase", phase.load());
    x.setAttribute ("tonic", choice.key.tonic);
    x.setAttribute ("minor", choice.key.minor);
    x.setAttribute ("genre", (int) choice.genre);
    x.setAttribute ("genreChosen", genreChosen);
    x.setAttribute ("harmony", choice.harmony);
    for (int p = 0; p < numParts; ++p)
    {
        const juce::String i (p);
        x.setAttribute ("variant" + i, choice.variant[(size_t) p]);
        x.setAttribute ("density" + i, choice.density[(size_t) p]);
        x.setAttribute ("on" + i, on[(size_t) p]);
        x.setAttribute ("kept" + i, kept[(size_t) p]);
    }
    x.setAttribute ("own", choice.own.joinIntoString (" "));
    x.setAttribute ("length", choice.bars);
    x.setAttribute ("idea", idea);
    x.setAttribute ("seed", juce::String (seed));
    x.setAttribute ("drumsOnly", drumsOnly);
    x.setAttribute ("drumsSeen", drumsSeen);
    x.setAttribute ("bpm", ownBpm);
    x.setAttribute ("bpmChosen", bpmChosen);
    x.setAttribute ("melodyOn", melodyOn);
    x.setAttribute ("followHost", followHost.load());
    x.setAttribute ("quietNow", quietNow);
    x.setAttribute ("listened", listened);
    x.setAttribute ("exported", exported);
    copyXmlToBinary (x, block);
}

void InsongProcessor::setStateInformation (const void* data, int size)
{
    // a damaged project: JUCE trusts the text to be real UTF-8, so look first
    if (data == nullptr || size <= 8 || ! juce::CharPointer_UTF8::isValidString (static_cast<const char*> (data) + 8, size - 8)) return;
    const auto x = getXmlFromBinary (data, size);
    if (x == nullptr || ! x->hasTagName ("INSONG_STATE")) return;
    Notes notes;
    for (auto& line : juce::StringArray::fromTokens (x->getStringAttribute ("melody"), ";", {}))
    {
        const auto v = juce::StringArray::fromTokens (line, " ", {});
        if (v.size() == 4 && notes.size() < maxHeard)
            notes.push_back ({ v[0].getDoubleValue(), v[1].getDoubleValue(), v[2].getIntValue(), juce::jlimit (0.05f, 1.0f, v[3].getFloatValue()) });
    }
    stop();
    listening = Listening::off;
    issue = Issue::none;
    const int bars = x->getIntAttribute ("bars");
    melody = tidy (std::move (notes), x->getIntAttribute ("metre", 4), false, bars == 1 || bars == 2 || bars == 4 || bars == 8 || bars == 16 ? bars : 0);
    const double saved = x->getDoubleAttribute ("phase");
    phase = std::isfinite (saved) && saved >= 0.0 && saved < 1000.0 ? saved : 0.0;
    melodyName = x->getStringAttribute ("name").substring (0, 120);
    guess = findKey (melody);
    choice.key = { juce::jlimit (0, 11, x->getIntAttribute ("tonic", 9)), x->getBoolAttribute ("minor", true) };
    choice.genre = (Genre) juce::jlimit (0, numGenres - 1, x->getIntAttribute ("genre"));
    genreChosen = x->getBoolAttribute ("genreChosen");
    choice.harmony = juce::jlimit (0, 99, x->getIntAttribute ("harmony"));
    idea = melody.isEmpty() ? 0 : juce::jlimit (0, 99999, x->getIntAttribute ("idea"));
    seed = (juce::uint32) x->getStringAttribute ("seed").getLargeIntValue();
    drumsOnly = melody.isEmpty() && x->getBoolAttribute ("drumsOnly");
    drumsSeen = x->getBoolAttribute ("drumsSeen");
    choice.bars = x->getIntAttribute ("length", 4) >= 8 ? 8 : 4;
    choice.own = juce::StringArray::fromTokens (x->getStringAttribute ("own"), " ", {});
    choice.own.removeEmptyStrings();
    if (choice.own.size() > 16) choice.own.clear();
    past.clear();
    const Choice usual;
    for (int p = 0; p < numParts; ++p)
    {
        const juce::String i (p);
        choice.variant[(size_t) p] = juce::jlimit (0, 99, x->getIntAttribute ("variant" + i));
        const auto d = (float) x->getDoubleAttribute ("density" + i, usual.density[(size_t) p]);
        choice.density[(size_t) p] = std::isfinite (d) ? juce::jlimit (0.0f, 1.0f, d) : 0.4f;
        on[(size_t) p] = x->getBoolAttribute ("on" + i, ! isDrum (p));
        kept[(size_t) p] = x->getBoolAttribute ("kept" + i);
        partAudible[(size_t) p] = on[(size_t) p];
    }
    ownBpm = juce::jlimit (40.0, 240.0, x->getDoubleAttribute ("bpm", 140.0));
    bpmChosen = x->getBoolAttribute ("bpmChosen", true);
    sharedBpm = ownBpm;
    melodyOn = x->getBoolAttribute ("melodyOn", true);
    followHost = x->getBoolAttribute ("followHost", true);
    quietNow = false;
    rebuild();
    quietNow = x->getBoolAttribute ("quietNow") && ! followHost;
    listened = x->getBoolAttribute ("listened");
    exported = x->getBoolAttribute ("exported");
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new InsongProcessor(); }
