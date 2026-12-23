#include "IntakeProcessor.h"
#include "IntakeEditor.h"
#include "WebmOpus.h"
#include "VoxText.h"

static juce::File settingsFile()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    dir = dir.getChildFile ("Application Support");
   #endif
    return dir.getChildFile ("Aeth").getChildFile ("intake.xml");
}

static juce::String shortKey (int tonic, bool minor) { return BeatInfo::noteName (tonic) + (minor ? "m" : ""); }
static juce::String bpmText (double bpm) { return std::abs (bpm - std::round (bpm)) < 0.005 ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 2); }

// Keeps '#' (F#m), removes what Windows does not allow
static juce::String fileName (juce::String s)
{
    s = s.removeCharacters ("\\/:*?\"<>|");
    juce::String out;
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
        if (const auto c = p.getAndAdvance(); c >= 32) out << juce::String::charToString (c);
    out = out.trim().substring (0, 90).trimCharactersAtEnd (". ");
    return out.isEmpty() ? "Beat" : out;
}

static void makePeaks (Beat& b)
{
    const int cols = 800, n = b.audio.getNumSamples();
    b.peaks.assign (cols, 0.0f);
    float top = 1.0e-5f;
    for (int c = 0; c < cols; ++c)
    {
        const int s = (int) ((juce::int64) c * n / cols), e = juce::jmax (s + 1, (int) ((juce::int64) (c + 1) * n / cols));
        if (s >= n) break;
        // between peak and average: loud beats still show their shape
        float rms = 0.0f;
        for (int ch = 0; ch < b.audio.getNumChannels(); ++ch) rms = juce::jmax (rms, b.audio.getRMSLevel (ch, s, juce::jmin (e, n) - s));
        b.peaks[(size_t) c] = 0.35f * b.audio.getMagnitude (s, juce::jmin (e, n) - s) + rms;
        top = juce::jmax (top, b.peaks[(size_t) c]);
    }
    for (auto& p : b.peaks) p /= top;
}

static bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& b, double rate, float level)
{
    const auto temp = file.getSiblingFile (file.getFileNameWithoutExtension() + ".part");
    temp.deleteFile();
    {
        auto out = temp.createOutputStream();
        if (out == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), rate, (unsigned int) b.getNumChannels(), 24, {}, 0));
        if (w == nullptr) return false;
        out.release();
        juce::AudioBuffer<float> block (b.getNumChannels(), 65536);
        for (int at = 0; at < b.getNumSamples(); at += block.getNumSamples())
        {
            const int n = juce::jmin (block.getNumSamples(), b.getNumSamples() - at);
            for (int ch = 0; ch < b.getNumChannels(); ++ch) block.copyFrom (ch, 0, b, ch, at, n);
            block.applyGain (0, n, level);
            if (! w->writeFromAudioSampleBuffer (block, 0, n)) { w.reset(); temp.deleteFile(); return false; }
        }
        if (! w->flush()) { w.reset(); temp.deleteFile(); return false; }
    }
    if (temp.moveFileTo (file)) return true;
    temp.deleteFile();
    return false;
}

static bool readAudio (const juce::File& file, Beat& b, const std::function<bool (float)>& keepGoing)
{
    if (file.hasFileExtension ("webm"))
    {
        juce::FileInputStream in (file);
        b.rate = WebmOpus::sampleRate;
        return in.openedOk() && WebmOpus::decode (in, b.audio, keepGoing).wasOk();
    }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
    if (r == nullptr || r->sampleRate < 8000.0 || r->lengthInSamples < 1) return false;
    const auto n = (int) juce::jmin (r->lengthInSamples, (juce::int64) (r->sampleRate * 60.0 * BeatDownloader::maxMinutes));
    b.rate = r->sampleRate;
    b.audio.setSize (2, n);
    for (int at = 0; at < n; at += 1 << 18)
    {
        if (! keepGoing ((float) at / (float) n)) return false;
        if (! r->read (&b.audio, at, juce::jmin (1 << 18, n - at), at, true, true)) return false;
    }
    return true;
}

//==============================================================================
IntakeProcessor::IntakeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Aeth Intake")
{
    startThread();
}

IntakeProcessor::~IntakeProcessor()
{
    cancelled = true;
    signalThreadShouldExit();
    wake.signal();
    stopThread (30000);
    cancelPendingUpdate();
}

juce::File IntakeProcessor::getBeatsFolder()
{
    if (const auto custom = juce::SystemStats::getEnvironmentVariable ("AETH_INTAKE_BEATS", {}); custom.isNotEmpty())
        return juce::File (custom);
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Aeth Beats");
}

//==============================================================================
void IntakeProcessor::startTask (const Task& t)
{
    {
        const juce::ScopedLock sl (lock);
        cancelled = true;    // whatever runs now is out of date; the worker clears this when it takes the new task
        queued = t;
        if (t.kind != Task::Kind::clip)
        {
            last = t;
            status = {};
            status.phase = t.kind == Task::Kind::link ? Phase::looking : Phase::opening;
            status.progress = -1.0f;
        }
    }
    wake.signal();
    sendChangeMessage();
}

void IntakeProcessor::loadLink (const YouTubeLink& link)
{
    if (! link.isValid()) { setIssue (Issue::badLink); return; }
    loadUrlForTest (link.getUrl());
}

void IntakeProcessor::loadUrlForTest (const juce::String& url)
{
    stop();
    Task t;
    t.kind = Task::Kind::link;
    t.url = url;
    startTask (t);
}

void IntakeProcessor::loadFile (const juce::File& file)
{
    stop();
    Task t;
    t.kind = Task::Kind::file;
    t.file = file;
    for (auto& r : getRecents())
        if (r.file == file) { t.title = r.title; t.author = r.author; t.url = r.url; }
    startTask (t);
}

void IntakeProcessor::retry()
{
    Task t;
    {
        const juce::ScopedLock sl (lock);
        t = last;
    }
    if (t.kind == Task::Kind::restore) t.kind = t.url.isNotEmpty() ? Task::Kind::link : Task::Kind::file;
    if (t.kind == Task::Kind::link || t.kind == Task::Kind::file) startTask (t);
}

void IntakeProcessor::cancel()
{
    {
        const juce::ScopedLock sl (lock);
        if (status.phase == Phase::idle) return;
        cancelled = true;
        queued = {};
        status = {};
    }
    if (clipBusy) optionsChanged();          // it was waiting for its turn
    sendChangeMessage();
}

IntakeProcessor::Status IntakeProcessor::getStatus() const
{
    const juce::ScopedLock sl (lock);
    return status;
}

void IntakeProcessor::setIssue (Issue i)
{
    {
        const juce::ScopedLock sl (lock);
        if (status.phase != Phase::idle) return;
        status.issue = i;
        status.details.clear();
    }
    sendChangeMessage();
}

void IntakeProcessor::report (Phase p, float progress)
{
    if (cancelled) return;
    const juce::ScopedLock sl (lock);
    status.phase = p;
    status.progress = progress;
}

//==============================================================================
void IntakeProcessor::run()
{
    while (! threadShouldExit())
    {
        wake.wait (-1);
        for (;;)
        {
            Task t;
            {
                const juce::ScopedLock sl (lock);
                t = queued;
                queued = {};
                if (t.kind == Task::Kind::none || threadShouldExit()) break;
                cancelled = false;
            }
            if (t.kind == Task::Kind::clip)
            {
                Beat::Ptr b;
                {
                    const juce::SpinLock::ScopedLockType sl (audioLock);
                    b = audible;
                }
                if (b != nullptr) doClip (t, b);
            }
            else
                doLoad (t);
        }
    }
}

void IntakeProcessor::finish (std::shared_ptr<Beat> b, Issue issue, const juce::String& details)
{
    {
        const juce::ScopedLock sl (lock);
        if (cancelled) return;               // the user went on to something else
        status = {};
        status.issue = issue;
        status.details = details;
        loaded = std::move (b);
        hasLoaded = loaded != nullptr;
    }
    triggerAsyncUpdate();
}

void IntakeProcessor::doLoad (const Task& t)
{
    const auto going = [this] (Phase p, float from, float to)
    {
        return [this, p, from, to] (float v) { report (p, from + (to - from) * v); return ! cancelled.load() && ! threadShouldExit(); };
    };
    auto b = std::make_shared<Beat>();
    auto source = t.file;
    juce::File temporary;
    const juce::ScopeGuard clean { [&] { if (temporary != juce::File()) temporary.deleteRecursively(); } };

    if (t.kind == Task::Kind::link)
    {
        const auto r = BeatDownloader::fetchUrl (t.url, [this] (BeatDownloader::Stage s, float p)
        {
            report (s == BeatDownloader::Stage::tools ? Phase::tools : s == BeatDownloader::Stage::looking ? Phase::looking : Phase::downloading, p);
        }, cancelled);
        using P = BeatDownloader::Problem;
        switch (r.problem)
        {
            case P::none: break;
            case P::cancelled: return;
            case P::offline: return finish ({}, Issue::offline, r.details);
            case P::tools: return finish ({}, Issue::tools, r.details);
            case P::unavailable: return finish ({}, Issue::unavailable, r.details);
            case P::restricted: return finish ({}, Issue::restricted, r.details);
            case P::live: return finish ({}, Issue::live, r.details);
            case P::tooLong: return finish ({}, Issue::tooLong, r.details);
            case P::refused: return finish ({}, Issue::refused, r.details);
            case P::noSound: return finish ({}, Issue::noSound, r.details);
            case P::disk: return finish ({}, Issue::disk, r.details);
            case P::other: return finish ({}, Issue::other, r.details);
        }
        temporary = r.file.getParentDirectory();
        source = r.file;
        b->title = r.title;
        b->author = r.author;
        b->url = r.url;
    }
    else if (! source.existsAsFile())
        return finish ({}, t.kind == Task::Kind::restore ? Issue::fileGone : Issue::badFile, source.getFullPathName());

    if (t.kind == Task::Kind::file) { b->title = t.title; b->author = t.author; b->url = t.url; }
    if (t.kind == Task::Kind::restore) *b = *t.saved;
    if (! readAudio (source, *b, going (Phase::opening, 0.0f, 1.0f)))
        return finish ({}, t.kind == Task::Kind::link ? Issue::noSound : Issue::badFile, source.getFileName());
    if (b->audio.getNumSamples() < (int) (b->rate * 3.0))
        return finish ({}, Issue::badFile, "Shorter than three seconds");

    if (t.kind != Task::Kind::restore)
        b->info = BeatAnalysis::analyse (b->audio, b->rate, going (Phase::analysing, 0.0f, 1.0f));
    else if (b->info.keyConfidence < 0.0f)      // saved by 1.0.0, which mixed up neighbouring keys more often
    {
        const auto now = BeatAnalysis::analyse (b->audio, b->rate, going (Phase::analysing, 0.0f, 1.0f));
        b->info.tonic = now.tonic;       b->info.minor = now.minor;       b->info.keyConfidence = now.keyConfidence;
        b->info.altTonic = now.altTonic; b->info.altMinor = now.altMinor;
    }
    if (cancelled) return;
    makePeaks (*b);
    b->file = source;
    if (b->title.isEmpty()) b->title = source.getFileNameWithoutExtension();

    if (t.kind == Task::Kind::link)
    {
        report (Phase::saving, -1.0f);
        const auto folder = getBeatsFolder();
        folder.createDirectory();
        const auto name = fileName (b->title) + (b->info.bpm > 0.0 ? " - " + bpmText (b->info.bpm) + " BPM" : juce::String()) + " - " + shortKey (b->info.tonic, b->info.minor);
        b->file = folder.getChildFile (name + ".wav");
        // An existing file may already be in somebody's song: the same video leaves it alone, another one gets its own name
        bool sameVideo = false;
        if (b->file.existsAsFile())
        {
            for (auto& r : getRecents()) sameVideo = sameVideo || (r.file == b->file && r.url.isNotEmpty() && r.url == b->url);
            if (! sameVideo) b->file = b->file.getNonexistentSibling();
        }
        // decoded music may go slightly over full scale: turn it down instead of cutting the peaks
        const float peak = b->audio.getMagnitude (0, b->audio.getNumSamples());
        if (peak > 0.9999f) b->audio.applyGain (0.9999f / peak);
        if (! sameVideo && ! writeWav (b->file, b->audio, b->rate, 1.0f))
            return finish ({}, Issue::disk, b->file.getFullPathName());
    }
    if (t.kind != Task::Kind::restore && ! cancelled)
        remember (*b, shortKey (b->info.tonic, b->info.minor), b->info.bpm);
    {
        const juce::ScopedLock sl (lock);
        isRestored = t.kind == Task::Kind::restore;
    }
    finish (b, Issue::none);
}

void IntakeProcessor::doClip (const Task& t, Beat::Ptr b)
{
    const int from = juce::jlimit (0, b->audio.getNumSamples() - 1, juce::roundToInt (t.start * b->rate));
    const auto source = b->audio.getNumSamples() - from;
    const int n = (int) ((double) source / t.speed);
    juce::AudioBuffer<float> out (b->audio.getNumChannels(), n);
    if (juce::approximatelyEqual (t.speed, 1.0))
        for (int ch = 0; ch < out.getNumChannels(); ++ch) out.copyFrom (ch, 0, b->audio, ch, from, n);
    else
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
        {
            // 32-point windowed sinc with a fractional position: clean up to the top octave
            constexpr int half = 16;
            const float* x = b->audio.getReadPointer (ch) + from;
            float* y = out.getWritePointer (ch);
            const double cut = juce::jmin (1.0, 1.0 / t.speed);
            constexpr int steps = 1024;
            std::vector<float> table ((size_t) ((steps + 1) * half * 2));
            for (int s = 0; s <= steps; ++s)
            {
                double sum = 0.0;
                auto* row = table.data() + s * half * 2;
                for (int k = 0; k < half * 2; ++k)
                {
                    const double d = (k - half + 1) - (double) s / steps, w = d / half;
                    const double sinc = std::abs (d) < 1.0e-9 ? cut : std::sin (juce::MathConstants<double>::pi * d * cut) / (juce::MathConstants<double>::pi * d);
                    const double window = std::abs (w) >= 1.0 ? 0.0 : 0.42 + 0.5 * std::cos (juce::MathConstants<double>::pi * w) + 0.08 * std::cos (juce::MathConstants<double>::twoPi * w);
                    row[k] = (float) (sinc * window);
                    sum += row[k];
                }
                for (int k = 0; k < half * 2; ++k) row[k] = (float) (row[k] / sum);
            }
            for (int i = 0; i < n; ++i)
            {
                if ((i & 0xffff) == 0 && (cancelled || threadShouldExit())) return;
                const double p = i * t.speed, f = (p - std::floor (p)) * steps;
                const int at = (int) p - half + 1, s = (int) f;
                const float m = (float) (f - s);
                const float *a = table.data() + s * half * 2, *c = a + half * 2;
                float v = 0.0f;
                if (at >= 0 && at + half * 2 <= source)
                    for (int k = 0; k < half * 2; ++k) v += x[at + k] * (a[k] + m * (c[k] - a[k]));
                else
                    for (int k = 0; k < half * 2; ++k)
                        if (at + k >= 0 && at + k < source) v += x[at + k] * (a[k] + m * (c[k] - a[k]));
                y[i] = v;
            }
        }
    if (t.start > 0.0) out.applyGainRamp (0, juce::jmin (n, 48), 0.0f, 1.0f);   // no click at the cut

    auto folder = getBeatsFolder();
    folder.createDirectory();
    const auto file = folder.getChildFile (fileName (b->file.getFileNameWithoutExtension()) + t.suffix + ".wav");
    const float peak = out.getMagnitude (0, n);
    const bool ok = writeWav (file, out, b->rate, peak > 0.9999f ? 0.9999f / peak : 1.0f);
    {
        const juce::ScopedLock sl (lock);
        if (cancelled) return;
        newClip = ok ? file : juce::File();
        hasClip = true;
        if (! ok && status.phase == Phase::idle) { status.issue = Issue::disk; status.details = file.getFullPathName(); }
    }
    triggerAsyncUpdate();
}

void IntakeProcessor::handleAsyncUpdate()
{
    std::shared_ptr<Beat> b;
    bool clip = false, restored = false;
    juce::File file;
    {
        const juce::ScopedLock sl (lock);
        if (hasLoaded) b = std::move (loaded);
        hasLoaded = false;
        restored = isRestored;
        clip = hasClip;
        hasClip = false;
        file = newClip;
    }
    if (b != nullptr)
    {
        if (! restored)
        {
            keyChanged = false;
            tempoFactor = 1.0;
            removeDetune = fromFirstBeat = listened = exported = false;
        }
        const bool was = exported;
        setBeat (b);
        optionsChanged();
        exported = was;
    }
    else if (clip)
    {
        clipFile = file;
        clipBusy = false;
    }
    else if (clipBusy && ! isBusy())
        optionsChanged();                    // a failed download had pushed the clip aside
    sendChangeMessage();
}

void IntakeProcessor::setBeat (Beat::Ptr b)
{
    stop();
    beat = b;
    {
        const juce::SpinLock::ScopedLockType sl (audioLock);
        std::swap (audible, b);              // the old one is let go here, not on the audio thread
    }
    position = 0.0;
}

void IntakeProcessor::unload()
{
    cancel();
    setBeat ({});
    clipFile = juce::File();
    setIssue (Issue::none);
    sendChangeMessage();
}

//==============================================================================
BeatInfo IntakeProcessor::getInfo() const
{
    BeatInfo i;
    if (beat == nullptr) return i;
    i = beat->info;
    if (keyChanged) { i.tonic = userTonic; i.minor = userMinor; }
    i.bpm *= tempoFactor;
    return i;
}

void IntakeProcessor::setKey (int tonic, bool minor)
{
    if (beat == nullptr) return;
    userTonic = tonic;
    userMinor = minor;
    keyChanged = tonic != beat->info.tonic || minor != beat->info.minor;
    sendChangeMessage();
}

void IntakeProcessor::changeTempo (double factor)
{
    if (beat == nullptr) return;
    const double now = beat->info.bpm * tempoFactor * factor;
    if (now < 40.0 || now > 320.0) return;
    tempoFactor *= factor;
    clickBpm = getInfo().bpm;
    sendChangeMessage();
}

double IntakeProcessor::getSpeed() const
{
    return beat != nullptr && removeDetune ? std::pow (2.0, -beat->info.cents / 1200.0) : 1.0;
}

void IntakeProcessor::optionsChanged()
{
    if (beat == nullptr) return;
    speed = getSpeed();
    clickBpm = getInfo().bpm;
    clickStart = beat->info.firstBeat;
    noteTuning = std::pow (2.0, removeDetune ? 0.0 : beat->info.cents / 1200.0);
    exported = false;

    const bool trim = fromFirstBeat && beat->info.firstBeat > 0.002;
    if (! trim && ! removeDetune)
    {
        {
            const juce::ScopedLock sl (lock);
            if (queued.kind == Task::Kind::clip) queued = {};
        }
        if (clipBusy) cancelled = true;
        clipBusy = false;
        clipFile = beat->file;
    }
    else
    {
        static const VoxText start { "from the first beat", "с первого удара" };
        Task t;
        t.kind = Task::Kind::clip;
        t.speed = getSpeed();
        t.start = trim ? beat->info.firstBeat : 0.0;
        t.suffix = (removeDetune ? juce::String (" - A440") : juce::String()) + (trim ? " - " + start.get() : juce::String());
        clipBusy = true;
        startTask (t);
    }
    sendChangeMessage();
}

//==============================================================================
void IntakeProcessor::play (double from)
{
    if (beat == nullptr) return;
    seekTo = juce::jlimit (0.0, juce::jmax (0.0, beat->info.seconds - 0.05), from);
    playing = true;
    listened = true;
    sendChangeMessage();
}

void IntakeProcessor::stop() { if (playing.exchange (false)) sendChangeMessage(); }

double IntakeProcessor::getPlayPosition() const
{
    const double s = seekTo;
    return s >= 0.0 ? s : beat != nullptr ? position / beat->rate : 0.0;
}

void IntakeProcessor::playNote (int midi) { noteRequest = midi; }

void IntakeProcessor::prepareToPlay (double sr, int) { sampleRate = sr; }

bool IntakeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && l.getMainInputChannelSet() == o;
}

void IntakeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    ++blocks;
    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, buffer.getNumSamples());
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;

    const int n = buffer.getNumSamples(), outs = juce::jmin (2, buffer.getNumChannels());
    if (outs == 0) return;
    float* out[2] = { buffer.getWritePointer (0), buffer.getWritePointer (outs - 1) };
    const float side = outs == 1 ? 0.5f : 1.0f;

    // ---- the beat ----
    if (const juce::SpinLock::ScopedTryLockType sl (audioLock); sl.isLocked() && audible != nullptr && (playing || gain > 0.0f))
    {
        const auto& a = audible->audio;
        const int total = a.getNumSamples();
        const float *l = a.getReadPointer (0), *r = a.getReadPointer (a.getNumChannels() - 1);
        const double step = audible->rate / sampleRate * speed, perSecond = audible->rate;
        const double beatLength = clickBpm > 0.0 ? perSecond * 60.0 / clickBpm : 0.0, beatStart = clickStart * perSecond;
        const float fade = (float) (1.0 / (0.008 * sampleRate));
        double p = position;
        for (int i = 0; i < n; ++i)
        {
            const double wanted = seekTo;
            const bool on = playing && wanted < 0.0;
            gain = juce::jlimit (0.0f, 1.0f, gain + (on ? fade : -fade));
            if (gain <= 0.0f)
            {
                if (wanted >= 0.0) { p = wanted * perSecond; seekTo = -1.0; continue; }   // jump while silent
                if (! playing) break;
            }
            const int at = (int) p;
            if (at + 3 >= total) { playing = false; gain = 0.0f; p = 0.0; break; }
            const float f = (float) (p - at);
            const auto cubic = [at, f] (const float* x)
            {
                const float xm = at > 0 ? x[at - 1] : x[at], x0 = x[at], x1 = x[at + 1], x2 = x[at + 2];
                const float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
                return ((c3 * f + c2) * f + c1) * f + x0;
            };
            out[0][i] += cubic (l) * gain * side;
            out[1][i] += cubic (r) * gain * side;

            if (click && beatLength > 0.0 && p >= beatStart)
            {
                const double b = (p - beatStart) / beatLength, before = (p - step - beatStart) / beatLength;
                if (std::floor (b) > std::floor (before)) { clickLevel = 0.5f * gain; clickPhase = 0.0; clickHz = (juce::int64) std::floor (b) % 4 == 0 ? 1760.0f : 1320.0f; }
            }
            p += step;
        }
        position = p;
    }

    // ---- clicks and notes ----
    if (clickLevel > 1.0e-4f)
    {
        const float decay = std::exp (-1.0f / (0.012f * (float) sampleRate));
        for (int i = 0; i < n; ++i)
        {
            const float v = std::sin ((float) clickPhase) * clickLevel * side;
            out[0][i] += v; out[1][i] += v;
            clickPhase += juce::MathConstants<double>::twoPi * clickHz / sampleRate;
            clickLevel *= decay;
        }
    }
    if (const int note = noteRequest.exchange (-1); note >= 0)
    {
        auto& v = voices[(size_t) (nextVoice++ % (int) voices.size())];
        v = { 0.0, juce::MathConstants<double>::twoPi * 440.0 * std::pow (2.0, (note - 69) / 12.0) * noteTuning / sampleRate, 0.30f, 0.0f };
    }
    const float decay = std::exp (-1.0f / (0.55f * (float) sampleRate)), rise = 1.0f / (0.006f * (float) sampleRate);
    for (auto& v : voices)
        if (v.level > 1.0e-4f)
            for (int i = 0; i < n; ++i)
            {
                v.attack = juce::jmin (1.0f, v.attack + rise);
                const float q = (float) v.phase, s = (std::sin (q) + 0.35f * std::sin (2.0f * q) + 0.15f * std::sin (3.0f * q)) * v.level * v.attack * side;
                out[0][i] += s; out[1][i] += s;
                v.phase += v.step;
                if (v.phase > juce::MathConstants<double>::twoPi) v.phase -= juce::MathConstants<double>::twoPi;
                v.level *= decay;
            }
}

//==============================================================================
void IntakeProcessor::remember (const Beat& b, const juce::String& key, double bpm)
{
    auto file = settingsFile();
    auto xml = juce::parseXMLIfTagMatches (file, "INTAKE");
    if (xml == nullptr) xml = std::make_unique<juce::XmlElement> ("INTAKE");
    for (auto* e = xml->getFirstChildElement(); e != nullptr;)
    {
        auto* next = e->getNextElement();
        if (e->getStringAttribute ("file") == b.file.getFullPathName()) xml->removeChildElement (e, true);
        e = next;
    }
    auto* e = new juce::XmlElement ("BEAT");
    e->setAttribute ("file", b.file.getFullPathName());
    e->setAttribute ("title", b.title);
    e->setAttribute ("author", b.author);
    e->setAttribute ("url", b.url);
    e->setAttribute ("key", key);
    e->setAttribute ("bpm", bpm);
    xml->prependChildElement (e);
    while (xml->getNumChildElements() > 12) xml->removeChildElement (xml->getChildElement (xml->getNumChildElements() - 1), true);
    if (file.getParentDirectory().createDirectory()) xml->writeTo (file);
}

std::vector<IntakeProcessor::Recent> IntakeProcessor::getRecents()
{
    std::vector<Recent> list;
    if (auto xml = juce::parseXMLIfTagMatches (settingsFile(), "INTAKE"))
        for (auto* e : xml->getChildIterator())
            if (const juce::File f (e->getStringAttribute ("file")); f.existsAsFile())
                list.push_back ({ f, e->getStringAttribute ("title"), e->getStringAttribute ("key"), e->getDoubleAttribute ("bpm"),
                                  e->getStringAttribute ("author"), e->getStringAttribute ("url") });
    return list;
}

void IntakeProcessor::getStateInformation (juce::MemoryBlock& block)
{
    juce::XmlElement x ("INTAKE_STATE");
    x.setAttribute ("version", 2);
    if (beat != nullptr)
    {
        const auto& i = beat->info;
        x.setAttribute ("file", beat->file.getFullPathName());
        x.setAttribute ("title", beat->title);
        x.setAttribute ("author", beat->author);
        x.setAttribute ("url", beat->url);
        x.setAttribute ("tonic", i.tonic);           x.setAttribute ("minor", i.minor);          x.setAttribute ("keyConfidence", i.keyConfidence);
        x.setAttribute ("altTonic", i.altTonic);     x.setAttribute ("altMinor", i.altMinor);
        x.setAttribute ("cents", i.cents);           x.setAttribute ("tuningConfidence", i.tuningConfidence);
        x.setAttribute ("bpm", i.bpm);               x.setAttribute ("tempoConfidence", i.tempoConfidence); x.setAttribute ("firstBeat", i.firstBeat);
        x.setAttribute ("seconds", i.seconds);       x.setAttribute ("lufs", i.lufs);            x.setAttribute ("peak", i.peakDb);
        if (keyChanged) { x.setAttribute ("userTonic", userTonic); x.setAttribute ("userMinor", userMinor); }
        x.setAttribute ("tempoFactor", tempoFactor);
        x.setAttribute ("removeDetune", removeDetune);
        x.setAttribute ("fromFirstBeat", fromFirstBeat);
        x.setAttribute ("listened", listened);
        x.setAttribute ("exported", exported);
    }
    copyXmlToBinary (x, block);
}

void IntakeProcessor::setStateInformation (const void* data, int size)
{
    const auto x = getXmlFromBinary (data, size);
    if (x == nullptr || ! x->hasTagName ("INTAKE_STATE") || x->getStringAttribute ("file").isEmpty()) return;
    auto b = std::make_shared<Beat>();
    auto& i = b->info;
    b->file = juce::File (x->getStringAttribute ("file"));
    b->title = x->getStringAttribute ("title");
    b->author = x->getStringAttribute ("author");
    b->url = x->getStringAttribute ("url");
    i.tonic = juce::jlimit (0, 11, x->getIntAttribute ("tonic"));       i.minor = x->getBoolAttribute ("minor", true);
    i.keyConfidence = x->getIntAttribute ("version") < 2 ? -1.0f : (float) x->getDoubleAttribute ("keyConfidence");
    i.altTonic = juce::jlimit (0, 11, x->getIntAttribute ("altTonic")); i.altMinor = x->getBoolAttribute ("altMinor");
    i.cents = juce::jlimit (-50.0, 50.0, x->getDoubleAttribute ("cents")); i.tuningConfidence = (float) x->getDoubleAttribute ("tuningConfidence");
    i.bpm = juce::jlimit (0.0, 320.0, x->getDoubleAttribute ("bpm"));   i.tempoConfidence = (float) x->getDoubleAttribute ("tempoConfidence");
    i.firstBeat = juce::jmax (0.0, x->getDoubleAttribute ("firstBeat")); i.seconds = x->getDoubleAttribute ("seconds");
    i.lufs = x->getDoubleAttribute ("lufs");                            i.peakDb = x->getDoubleAttribute ("peak");
    keyChanged = x->hasAttribute ("userTonic");
    userTonic = juce::jlimit (0, 11, x->getIntAttribute ("userTonic"));
    userMinor = x->getBoolAttribute ("userMinor", true);
    tempoFactor = juce::jlimit (0.125, 8.0, x->getDoubleAttribute ("tempoFactor", 1.0));
    removeDetune = x->getBoolAttribute ("removeDetune");
    fromFirstBeat = x->getBoolAttribute ("fromFirstBeat");
    listened = x->getBoolAttribute ("listened");
    exported = x->getBoolAttribute ("exported");

    Task t;
    t.kind = Task::Kind::restore;
    t.file = b->file;
    t.url = YouTubeLink::parse (b->url).isValid() ? YouTubeLink::parse (b->url).getUrl() : juce::String();   // a project file is not trusted
    t.saved = b;
    startTask (t);
}

void IntakeProcessor::waitUntilIdle()
{
    for (int i = 0; i < 3000; ++i)
    {
        juce::Thread::sleep (10);
        handleUpdateNowIfNeeded();
        if (! isBusy() && ! clipBusy && ! isUpdatePending()) return;
    }
}

juce::AudioProcessorEditor* IntakeProcessor::createEditor() { return new IntakeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new IntakeProcessor(); }
