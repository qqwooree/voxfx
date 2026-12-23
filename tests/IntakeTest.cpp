// Tests of Intake that need no window: links, WebM/Opus decoding, the downloader.
//   IntakeTest units <work dir with ref.wav + *.webm>
//   IntakeTest fetch <direct url>        downloads the real tools
//   IntakeTest plugin <beat.wav> <out dir> [direct url]   the whole plug-in without a DAW, writes ui_*.png
//                                        set HOME, AETH_INTAKE_BEATS, AETH_INTAKE_TOOLS to scratch folders
#include <juce_audio_utils/juce_audio_utils.h>
#include "BeatDownloader.h"
#include "WebmOpus.h"
#include "IntakeEditor.h"
#include <iostream>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

static void links()
{
    const auto id = [] (const char* s) { return YouTubeLink::parse (s).videoId; };
    check (id ("https://www.youtube.com/watch?v=dQw4w9WgXcQ") == "dQw4w9WgXcQ", "watch link");
    check (id ("youtube.com/watch?app=desktop&v=dQw4w9WgXcQ&t=30s&list=PL123") == "dQw4w9WgXcQ", "watch link with list and time");
    check (id ("https://youtu.be/dQw4w9WgXcQ?si=abc") == "dQw4w9WgXcQ", "short link");
    check (id ("https://m.youtube.com/shorts/dQw4w9WgXcQ?feature=share") == "dQw4w9WgXcQ", "shorts");
    check (id ("https://music.youtube.com/watch?v=dQw4w9WgXcQ&si=x") == "dQw4w9WgXcQ", "YouTube Music");
    check (id ("\xd0\xb1\xd0\xb8\xd1\x82: https://youtu.be/a_b-C1d2E3f \xd0\xbd\xd0\xb0") == "a_b-C1d2E3f", "link inside a message");
    for (auto* bad : { "", "https://www.youtube.com/", "https://www.youtube.com/@artist", "https://youtube.com.evil.com/watch?v=dQw4w9WgXcQ", "https://evil.com/?u=youtube.com/watch?v=dQw4w9WgXcQ",
                       "--exec rm", "https://youtu.be/short", "https://www.youtube.com/playlist?list=PL123456789012" })
        check (id (bad).isEmpty(), "refused: " + juce::String (bad));
    using P = BeatDownloader::Problem;
    const auto c = [] (const char* s) { return BeatDownloader::classify (s); };
    check (c ("[download] Beat does not pass filter (!is_live & duration<=?900), skipping ..") == P::tooLong, "too long");
    check (c ("ERROR: [youtube] x: Sign in to confirm you\xe2\x80\x99re not a bot.") == P::refused, "bot check");
    check (c ("ERROR: [youtube] x: Sign in to confirm your age") == P::restricted, "age limit");
    check (c ("ERROR: [youtube] x: Video unavailable") == P::unavailable, "gone");
    check (c ("ERROR: Unable to download webpage: <urlopen error [Errno 11001] getaddrinfo failed>") == P::offline, "offline");
}

static bool load (const juce::File& f, juce::AudioBuffer<float>& b)
{
    juce::AudioFormatManager m;
    m.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (f));
    if (r == nullptr) return false;
    b.setSize (2, (int) r->lengthInSamples);
    return r->read (&b, 0, b.getNumSamples(), 0, true, true);
}

static void webm (const juce::File& dir)
{
    juce::AudioBuffer<float> ref;
    check (load (dir.getChildFile ("ref.wav"), ref), "reference");
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.webm"))
    {
        juce::FileInputStream in (f);
        juce::AudioBuffer<float> got;
        const auto r = WebmOpus::decode (in, got);
        if (f.getFileName().startsWith ("hurt")) { check (true, f.getFileName() + " survived"); continue; }   // damaged sound: anything but a crash
        if (f.getFileName().startsWith ("bad")) { check (r.failed(), f.getFileName() + " refused: " + r.getErrorMessage()); continue; }
        if (r.failed()) { check (false, f.getFileName() + ": " + r.getErrorMessage()); continue; }
        // same decoder in ffmpeg: compare with what it made of the file
        juce::AudioBuffer<float> want;
        load (f.withFileExtension ("wav"), want);
        const int n = juce::jmin (want.getNumSamples(), got.getNumSamples());
        double err = 0.0, sig = 1.0e-9;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) { const double w = want.getSample (c, i), d = got.getSample (c, i) - w; err += d * d; sig += w * w; }
        const double db = 10.0 * std::log10 (err / sig + 1.0e-12);
        check (db < -60.0 && std::abs (got.getNumSamples() - ref.getNumSamples()) <= 2, f.getFileName() + "  difference from ffmpeg " + juce::String (db, 1) + " dB, length " + juce::String (got.getNumSamples()) + " of " + juce::String (ref.getNumSamples()));
    }
}

// random damage must never crash the DAW
static void fuzz (const juce::File& f, int seconds)
{
    juce::MemoryBlock good;
    f.loadFileAsData (good);
    good.setSize (juce::jmin (good.getSize(), (size_t) 60000));
    juce::Random rnd (5);
    int n = 0;
    for (const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) seconds * 1000; juce::Time::getMillisecondCounter() < end; ++n)
    {
        auto d = good;
        for (int k = rnd.nextInt (12) + 1; --k >= 0;)
            d[(size_t) rnd.nextInt (rnd.nextBool() ? 600 : (int) d.getSize())] = (char) rnd.nextInt (256);
        if (rnd.nextInt (4) == 0) d.setSize ((size_t) rnd.nextInt ((int) d.getSize()) + 1);
        juce::MemoryInputStream in (d, false);
        juce::AudioBuffer<float> out;
        WebmOpus::decode (in, out);
    }
    check (true, "survived " + juce::String (n) + " damaged files");
}

static int fetch (const juce::String& url, int cancelAfterMs)
{
    std::atomic<bool> cancel { false };
    std::thread stopper;
    if (cancelAfterMs > 0) stopper = std::thread ([&] { juce::Thread::sleep (cancelAfterMs); cancel = true; });
    int last = -1000;
    const auto t0 = juce::Time::getMillisecondCounter();
    const auto r = BeatDownloader::fetchUrl (url, [&] (BeatDownloader::Stage s, float p)
    {
        const int now = (int) s * 1000 + (int) (p * 4.0f);
        if (now != last) std::cout << "stage " << (int) s << " " << p << " @" << juce::Time::getMillisecondCounter() - t0 << std::endl;
        last = now;
    }, cancel);
    if (stopper.joinable()) stopper.join();
    std::cout << "problem " << (int) r.problem << "\ntitle " << r.title << "\nauthor " << r.author << "\nfile " << r.file.getFullPathName() << " " << r.file.getSize() << "\n" << r.details << "\n" << juce::Time::getMillisecondCounter() - t0 << " ms" << std::endl;
    if (r.file.existsAsFile())
    {
        juce::FileInputStream in (r.file);
        juce::AudioBuffer<float> b;
        std::cout << WebmOpus::decode (in, b).getErrorMessage() << " samples " << b.getNumSamples() << std::endl;
        r.file.getParentDirectory().deleteRecursively();
    }
    return r.problem == BeatDownloader::Problem::none ? 0 : 1;
}

//==============================================================================
static juce::File shots;
static void snapshot (IntakeEditor& e, const char* name)
{
    e.refreshNow();
    const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 2.0f);
    auto f = shots.getChildFile (juce::String ("ui_") + name + ".png");
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
}

struct Daw : juce::AudioPlayHead
{
    double bpm = 130.0;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); return i; }
};

// runs the plug-in for a while over a quiet constant input, returns what it added
static juce::AudioBuffer<float> runFor (IntakeProcessor& p, double seconds, double sr)
{
    juce::AudioBuffer<float> all (2, (int) (seconds * sr)), block (2, 512);
    all.clear();
    juce::MidiBuffer midi;
    for (int at = 0; at + 512 <= all.getNumSamples(); at += 512)
    {
        for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill (block.getWritePointer (ch), 0.125f, 512);
        p.processBlock (block, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            juce::FloatVectorOperations::add (block.getWritePointer (ch), -0.125f, 512);
            all.copyFrom (ch, at, block, ch, 0, 512);
        }
    }
    return all;
}

static double pitchOf (const juce::AudioBuffer<float>& b, double sr)
{
    double best = 0.0, at = 0.0;
    for (double f = 200.0; f < 1100.0; f *= 1.0004)
    {
        std::complex<double> z;
        for (int i = 0; i < 16384; ++i) z += (double) b.getSample (0, i + 600) * std::polar (0.5 - 0.5 * std::cos (6.283185307 * i / 16384), -6.283185307 * f * i / sr);
        if (std::abs (z) > best) { best = std::abs (z); at = f; }
    }
    return at;
}

static void plugin (const juce::File& wav, const juce::String& url)
{
    using P = IntakeProcessor;
    VoxFade::instant = true;
    VoxSettings::setRussian (true);
    IntakeProcessor p;
    Daw daw;
    p.setPlayHead (&daw);
    p.setPlayConfigDetails (2, 2, 44100.0, 512);
    p.prepareToPlay (44100.0, 512);
    std::unique_ptr<IntakeEditor> e (new IntakeEditor (p));
    snapshot (*e, "1_empty");
    check (e->getStep() == 0, "starts at step 1");
    check (runFor (p, 0.1, 44100.0).getMagnitude (0, 4096) == 0.0f, "silent and transparent without a beat");

    p.loadLink (YouTubeLink::parse ("hello"));
    check (p.getStatus().issue == P::Issue::badLink, "not a link");
    snapshot (*e, "2_badlink");
    p.loadFile (wav.getSiblingFile ("nothing.wav"));
    p.waitUntilIdle();
    check (p.getStatus().issue == P::Issue::badFile, "missing file");

    // ---- a file ----
    p.loadFile (wav);
    check (p.isBusy() && p.getStatus().issue == P::Issue::none, "busy at once");
    p.waitUntilIdle();
    const auto beat = p.getBeat();
    e->refreshNow();
    check (beat != nullptr && e->getStep() == 1, "beat opened " + p.getStatus().details);
    if (beat == nullptr) return;
    const auto info = p.getInfo();
    std::cout << "      " << info.keyName() << " " << info.cents << " c, " << info.bpm << " BPM, first beat " << info.firstBeat << std::endl;
    check (p.isClipReady() && p.getClip() == wav, "the clip is the file itself");
    snapshot (*e, "3_ready");

    // ---- playing ----
    p.play (0.0);
    auto out = runFor (p, 4.0, 44100.0);
    juce::AudioBuffer<float> want;
    load (wav, want);
    double err = 0.0, sig = 0.0;
    for (int i = 4000; i < 100000; ++i)      // 512 samples of nothing at most: the jump happens while silent
    {
        const double d = out.getSample (0, i) - want.getSample (0, i - 1), d0 = out.getSample (0, i) - want.getSample (0, i);
        err += juce::jmin (d * d, d0 * d0);
        sig += want.getSample (0, i) * want.getSample (0, i);
    }
    check (beat->rate != 44100.0 || err < sig * 1.0e-6, "plays the beat unchanged");
    check (std::abs (p.getPlayPosition() - 4.0) < 0.05, "position follows");
    check (std::abs (p.getHostBpm() - 130.0) < 1.0e-9, "reads the project tempo");
    snapshot (*e, "4_listened");
    p.play (20.0);
    runFor (p, 0.5, 44100.0);
    check (std::abs (p.getPlayPosition() - 20.5) < 0.05, "jumps");
    p.stop();
    out = runFor (p, 0.5, 44100.0);
    check (out.getMagnitude (0, 11025, 11025) == 0.0f, "stops");
    p.play (info.seconds - 0.3);
    runFor (p, 1.0, 44100.0);
    check (! p.isPlaying(), "ends by itself");

    p.playNote (69);
    out = runFor (p, 0.5, 44100.0);
    const double a4 = pitchOf (out, 44100.0);
    check (std::abs (1200.0 * std::log2 (a4 / info.referenceHz())) < 1.5, "keys sound in the tuning of the beat: " + juce::String (a4, 2) + " Hz");
    check (out.getMagnitude (0, out.getNumSamples()) < 0.7f, "keys are not too loud");

    p.click = true;
    p.play (0.0);
    out = runFor (p, 3.0, 44100.0);
    p.click = false;
    p.stop();
    check (out.getMagnitude (0, out.getNumSamples()) < 2.0f, "metronome");

    // ---- corrections ----
    p.changeTempo (0.5);
    check (std::abs (p.getInfo().bpm - info.bpm * 0.5) < 1.0e-6, "half tempo");
    p.changeTempo (2.0);
    p.setKey ((info.tonic + 3) % 12, ! info.minor);
    check (p.isKeyChanged(), "another key");
    p.setKey (info.tonic, info.minor);
    check (! p.isKeyChanged(), "back to the found key");

    // ---- the clip without detune, from the first beat ----
    p.removeDetune = p.fromFirstBeat = true;
    p.optionsChanged();
    check (! p.isClipReady(), "clip is being prepared");
    snapshot (*e, "5_preparing");
    const auto t0 = juce::Time::getMillisecondCounter();
    p.waitUntilIdle();
    std::cout << "      prepared in " << juce::Time::getMillisecondCounter() - t0 << " ms: " << p.getClip().getFileName() << std::endl;
    snapshot (*e, "6_options");
    juce::AudioBuffer<float> clip;
    check (p.isClipReady() && load (p.getClip(), clip), "clip written");
    const auto after = BeatAnalysis::analyse (clip, beat->rate);
    check (std::abs (after.cents) < 1.5, "no detune left: " + juce::String (after.cents, 2) + " cents");
    check (after.tonic == info.tonic && after.minor == info.minor, "same key");
    const double ratio = after.bpm / p.getBpm();
    check (std::abs (ratio - 1.0) < 0.0006 || std::abs (ratio - 2.0) < 0.0012 || std::abs (ratio - 0.5) < 0.0003, "tempo as announced: " + juce::String (after.bpm, 3) + " / " + juce::String (p.getBpm(), 3));
    const double beatLength = 60.0 / after.bpm, off = std::fmod (after.firstBeat + beatLength * 0.5, beatLength) - beatLength * 0.5;
    check (std::abs (off) < 0.02, "starts on a beat: " + juce::String (off * 1000.0, 1) + " ms");
    check (clip.getMagnitude (0, clip.getNumSamples()) <= 1.0f, "not clipped");

    // ---- the project is saved and opened again ----
    p.setKey ((info.tonic + 3) % 12, ! info.minor);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    {
        IntakeProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.waitUntilIdle();
        check (q.getBeat() != nullptr && q.removeDetune && q.fromFirstBeat && q.isKeyChanged() && q.listened, "project restored");
        check (q.getBeat() != nullptr && std::abs (q.getBpm() - p.getBpm()) < 1.0e-6 && q.isClipReady(), "same numbers and clip");
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        auto old = std::make_unique<juce::XmlElement> (*xml);       // a project of 1.0.0 with a wrong key
        old->setAttribute ("version", 1);
        old->setAttribute ("tonic", (info.tonic + 5) % 12);
        old->setAttribute ("keyConfidence", 0.1);
        old->removeAttribute ("userTonic");
        juce::MemoryBlock before;
        juce::AudioProcessor::copyXmlToBinary (*old, before);
        q.setStateInformation (before.getData(), (int) before.getSize());
        q.waitUntilIdle();
        check (q.getBeat() != nullptr && q.getInfo().tonic == info.tonic && q.getInfo().minor == info.minor && q.getInfo().keyConfidence > 0.0f && q.removeDetune, "an old project gets the better key");
        xml->setAttribute ("file", "/gone/beat.wav");
        juce::AudioProcessor::copyXmlToBinary (*xml, state);
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.waitUntilIdle();
        check (q.getStatus().issue == P::Issue::fileGone, "missing file of a project is reported");
        for (int i = 0; i < 40; ++i)          // quick changes of mind, then closing in the middle
        {
            q.loadFile (wav);
            juce::Thread::sleep (i % 7 * 8);
            if (i % 3 == 0) q.cancel();
        }
        q.loadFile (wav);
        q.waitUntilIdle();
        check (q.getBeat() != nullptr && ! q.isBusy(), "survives changes of mind");
        q.loadFile (wav);
    }
    p.exported = true;
    snapshot (*e, "7_done");
    VoxSettings::setRussian (false);
    e.reset (new IntakeEditor (p));
    snapshot (*e, "8_english");
    VoxSettings::setRussian (true);
    e.reset (new IntakeEditor (p));
    e->showHelp();
    snapshot (*e, "9_help");
    e.reset (new IntakeEditor (p));
    p.unload();
    snapshot (*e, "10_recents");
    check (e->getStep() == 0 && p.getBeat() == nullptr, "back to the start");

    // ---- a link, with the real downloader ----
    if (url.isNotEmpty())
    {
        p.loadUrlForTest (url);
        for (int i = 0; i < 6000 && p.getStatus().phase != P::Phase::downloading && p.isBusy(); ++i) juce::Thread::sleep (5);
        juce::Thread::sleep (700);
        for (int i = 0; i < 30; ++i) { juce::MessageManager::getInstance()->runDispatchLoopUntil (20); }
        snapshot (*e, "11_downloading");
        p.waitUntilIdle();
        const auto b = p.getBeat();
        check (b != nullptr && b->file.existsAsFile() && b->file.getParentDirectory() == IntakeProcessor::getBeatsFolder(), "downloaded: " + (b != nullptr ? b->file.getFileName() : p.getStatus().details));
        if (b != nullptr)
        {
            check (std::abs (b->info.cents - info.cents) < 1.5 && std::abs (b->info.bpm - info.bpm) < 0.1 && b->info.tonic == info.tonic, "same numbers through Opus");
            juce::AudioBuffer<float> saved;
            check (load (b->file, saved) && saved.getNumSamples() == b->audio.getNumSamples(), "saved as WAV");
        }
        snapshot (*e, "12_downloaded");
        const auto made = b != nullptr ? b->file.getLastModificationTime() : juce::Time();
        const auto count = [] { return IntakeProcessor::getBeatsFolder().getNumberOfChildFiles (juce::File::findFiles, "night-drive*"); };
        p.loadUrlForTest (url);
        p.waitUntilIdle();
        check (p.getBeat() != nullptr && count() == 1 && p.getBeat()->file.getLastModificationTime() == made, "the same video again leaves its file alone");
        p.loadUrlForTest (url.replace ("night-drive", "other/night-drive"));
        p.waitUntilIdle();
        check (count() == 2 && p.getBeat() != nullptr && p.getBeat()->file != b->file, "another video with the same name gets its own file");
        p.loadFile (b->file);
        p.waitUntilIdle();
        check (p.getBeat()->title == b->title && p.getBeat()->url == b->url, "a beat from the list keeps its title");
        const auto now = p.getBeat();
        p.loadUrlForTest (url);
        juce::Thread::sleep (1200);
        p.cancel();
        p.waitUntilIdle();
        check (p.getStatus().issue == P::Issue::none && p.getBeat() == now, "cancel keeps the old beat");
        p.loadUrlForTest (url + ".missing");
        p.waitUntilIdle();
        check (p.getStatus().issue == P::Issue::unavailable, "missing video " + p.getStatus().details.substring (0, 200));
        p.loadUrlForTest (url);
        juce::Thread::sleep (900);            // closing the window and the plug-in in the middle of a download
        const auto t1 = juce::Time::getMillisecondCounter();
        e.reset();
        std::cout << "      closing at " << t1 << std::endl;
    }
    e.reset();
}

int main (int argc, char** argv)
{
    if (argc > 2 && juce::String (argv[1]) == "fetch") return fetch (argv[2], argc > 3 ? juce::String (argv[3]).getIntValue() : 0);
    if (argc > 3 && juce::String (argv[1]) == "plugin")
    {
        juce::ScopedJuceInitialiser_GUI gui;
        shots = juce::File (argv[3]);
        shots.createDirectory();
        plugin (juce::File (juce::String::fromUTF8 (argv[2])), argc > 4 ? argv[4] : "");
        std::cout << (failures == 0 ? "ALL TESTS PASSED" : "FAILED") << std::endl;
        return failures;
    }
    links();
    if (argc > 2)
    {
        webm (juce::File (argv[2]));
        fuzz (juce::File (argv[2]).getChildFile ("std.webm"), 8);
    }
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "FAILED") << std::endl;
    return failures;
}
