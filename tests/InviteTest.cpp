// Invite without a DAW: a processor that is fed a test signal in real time, plus the guards of its local server.
//   InviteTest <folder for snapshots> [seconds] [sample rate]
//   Prints "PAGE <address>" for the browser test (tests/invite_check.js), which plays the user and the friend.
//   Signal: 440 Hz left, 660 Hz right, once a second a loud 2 ms tick on both sides at a whole second of the clock.
#include <juce_audio_utils/juce_audio_utils.h>
#include "InviteEditor.h"
#include <iostream>
#include <csignal>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

static juce::File shots;
static void snapshot (InviteEditor& e, const char* name)
{
    e.refreshNow();
    const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 2.0f);
    auto f = shots.getChildFile (juce::String ("ui_") + name + ".png");
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
}

static juce::String ask (int port, const juce::String& request)
{
    juce::StreamingSocket s;
    if (! s.connect ("127.0.0.1", port, 1000)) return "refused";
    s.write (request.toRawUTF8(), (int) request.getNumBytesAsUTF8());
    juce::MemoryOutputStream out;
    char b[4096];
    while (s.waitUntilReady (true, 700) == 1)
    {
        const int n = s.read (b, sizeof (b), false);
        if (n <= 0 || out.getDataSize() > 3000000) break;
        out.write (b, (size_t) n);
    }
    return out.toString();
}

// plays the part of the sound card
struct Card : juce::Thread
{
    Card (InviteProcessor& p, double r, int b) : Thread ("card"), proc (p), rate (r), block (b) {}
    void run() override
    {
        juce::AudioBuffer<float> buffer (2, block);
        juce::MidiBuffer midi;
        const double start = juce::Time::getMillisecondCounterHiRes(), clock = (double) juce::Time::currentTimeMillis();
        juce::int64 done = 0;
        while (! threadShouldExit())
        {
            for (int i = 0; i < block; ++i)
            {
                const double t = (double) (done + i) / rate, wall = std::fmod (clock / 1000.0 + t, 1.0);
                const float tick = wall < 0.002 ? 0.6f : 0.0f;
                buffer.setSample (0, i, tick + 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * t));
                buffer.setSample (1, i, tick + 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 660.0 * t));
            }
            const float before = buffer.getSample (1, block / 2);
            proc.processBlock (buffer, midi);
            if (buffer.getSample (1, block / 2) != before) changed = true;
            done += block;
            const double due = start + 1000.0 * (double) done / rate, now = juce::Time::getMillisecondCounterHiRes();
            if (due > now) wait (juce::jmax (1, (int) (due - now)));
        }
    }
    InviteProcessor& proc;
    double rate;
    int block;
    std::atomic<bool> changed { false };
};

int main (int argc, char** argv)
{
   #if ! JUCE_WINDOWS
    std::signal (SIGPIPE, SIG_IGN);
   #endif
    juce::ScopedJuceInitialiser_GUI gui;
    shots = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argc > 1 ? argv[1] : "."));
    shots.createDirectory();
    const double rate = argc > 3 ? juce::String (argv[3]).getDoubleValue() : 48000.0;
    const int seconds = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
    VoxFade::instant = true;
    VoxSettings::setRussian (true);
    const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    InviteProcessor proc;
    juce::String opened;
    proc.openBrowser = [&opened] (const juce::String& a) { opened = a; };
    proc.setRateAndBufferSizeDetails (rate, 512);
    proc.prepareToPlay (rate, 512);
    std::unique_ptr<InviteEditor> editor (new InviteEditor (proc));
    Card card (proc, rate, 512);
    card.startThread();
    pump (3000);
    snapshot (*editor, "1_off");
    check (proc.getLink().isEmpty() && opened.isEmpty(), "nothing is open before the button");

    editor->getCard().inviteButton.onClick();
    snapshot (*editor, "2_opening");
    const int port = opened.fromFirstOccurrenceOf ("127.0.0.1:", false, false).getIntValue();
    const auto token = opened.fromFirstOccurrenceOf ("#", false, false), host = "Host: 127.0.0.1:" + juce::String (port) + "\r\n", key = "X-Aeth: " + token + "\r\n";
    check (port > 0 && token.length() == 32, "page address with a token");
    check (proc.getLink().startsWith ("https://qqwooree.github.io/aeth/invite/#") && proc.getLink().fromFirstOccurrenceOf ("#", false, false).length() == 22, "link for the friend: " + proc.getLink());
    const auto code = [] (const juce::String& s) { return s.substring (9, 12); };
    const juce::String state = "{\"page\":\"p1\",\"first\":true,\"live\":false,\"watching\":0}";
    const auto post = [&] (const juce::String& headers, const juce::String& body) { return ask (port, "POST /state HTTP/1.1\r\n" + headers + "Content-Length: " + juce::String (body.length()) + "\r\n\r\n" + body); };
    check (code (ask (port, "GET / HTTP/1.1\r\n" + host + "\r\n")) == "200", "the page opens");
    check (! ask (port, "GET / HTTP/1.1\r\n" + host + "\r\n").contains (token), "the page does not contain the token");
    check (code (ask (port, "GET /nothing HTTP/1.1\r\n" + host + "\r\n")) == "404", "unknown address");
    check (code (ask (port, "GET / HTTP/1.1\r\nHost: evil.example\r\n\r\n")) == "403", "a foreign host name is refused");
    check (code (ask (port, "GET /audio HTTP/1.1\r\n" + host + "\r\n")) == "403", "no sound without the token");
    check (code (ask (port, "GET /audio HTTP/1.1\r\n" + host + "X-Aeth: " + token.replaceCharacters ("abcABC", "bcdBCD") + "x\r\n\r\n")) == "403", "no sound with a wrong token");
    check (code (ask (port, "GET /audio HTTP/1.1\r\n" + host + key + "Origin: https://evil.example\r\n\r\n")) == "403", "another web site gets nothing even with the token");
    check (code (post (host, state)) == "403" && ! post (host, state).contains ("secret"), "no link without the token");
    check (code (ask (port, "POST /state HTTP/1.1\r\n" + host + key + "Content-Length: 99999999\r\n\r\n")) == "413", "huge request refused");
    check (code (ask (port, "OPTIONS /state HTTP/1.1\r\n" + host + "\r\n")) == "403", "no cross-site permission");
    check (post (host + key, state).contains (proc.getLink()), "our page gets the link");
    pump (50);
    check (proc.getStatus().stage == InviteProcessor::Stage::choosing, "stage: choose a window");
    snapshot (*editor, "3_choosing");
    post (host + key, "{\"page\":\"p2\",\"first\":true}");
    check (post (host + key, "{\"page\":\"p1\"}").contains ("\"go\": false"), "an older page steps back");
    post (host + key, "{\"page\":\"p2\",\"live\":true,\"watching\":0}");
    pump (50);
    snapshot (*editor, "4_waiting");
    post (host + key, "{\"page\":\"p2\",\"live\":true,\"watching\":1}");
    pump (50);
    check (proc.getStatus().stage == InviteProcessor::Stage::live && proc.getStatus().watching == 1, "stage: the friend is watching");
    snapshot (*editor, "5_live");
    VoxSettings::setRussian (false);
    snapshot (*editor, "6_english");
    VoxSettings::setRussian (true);
    editor->showHelp();
    snapshot (*editor, "7_help");
    editor.reset (new InviteEditor (proc));
    post (host + key, "{\"page\":\"p2\",\"left\":true}");
    pump (50);
    const auto same = proc.getLink();
    check (proc.getStatus().stage == InviteProcessor::Stage::lost && same.isNotEmpty(), "closed page: stopped, link kept");
    snapshot (*editor, "8_lost");
    proc.openPage();
    check (proc.getLink() == same, "the same link after opening the page again");

    // the sound itself: exact copy, in order
    {
        juce::StreamingSocket s;
        s.connect ("127.0.0.1", port, 1000);
        const auto rq = "GET /audio HTTP/1.1\r\n" + host + key + "\r\n";
        s.write (rq.toRawUTF8(), (int) rq.getNumBytesAsUTF8());
        juce::MemoryBlock got;
        const auto until = juce::Time::getMillisecondCounter() + 1500;
        char b[8192];
        while (juce::Time::getMillisecondCounter() < until && s.waitUntilReady (true, 200) == 1) { const int n = s.read (b, sizeof (b), false); if (n <= 0) break; got.append (b, (size_t) n); }
        const auto* c = static_cast<const char*> (got.getData());
        size_t at = 0;
        while (at + 4 < got.getSize() && std::memcmp (c + at, "\r\n\r\n", 4) != 0) ++at;
        at += 4;
        const int frames = (int) ((got.getSize() - at) / 8);
        std::vector<float> f ((size_t) frames * 2);
        std::memcpy (f.data(), c + at, f.size() * 4);
        float worst = 0.0f;                                         // a sine obeys x[n+1] = 2cos(w)x[n] - x[n-1]: any lost sample shows
        for (int ch = 0; ch < 2; ++ch)
        {
            const float k = 2.0f * (float) std::cos (juce::MathConstants<double>::twoPi * (ch == 0 ? 440.0 : 660.0) / rate);
            for (int i = 2; i < frames; ++i)
            {
                const float a = f[(size_t) (2 * i + ch)], p = f[(size_t) (2 * i - 2 + ch)], q = f[(size_t) (2 * i - 4 + ch)];
                if (std::abs (a) < 0.21f && std::abs (p) < 0.21f && std::abs (q) < 0.21f && std::abs (a - p) < 0.1f && std::abs (p - q) < 0.1f) worst = juce::jmax (worst, std::abs (a - k * p + q));
            }
        }
        check (frames > 1.25 * rate && frames < 1.67 * rate, "sound arrives in real time: " + juce::String (frames) + " frames in 1.5 s");
        check (worst < 0.0001f, "sound is an exact copy without gaps: " + juce::String (worst, 7));
    }
    check (! card.changed, "the master passes through untouched");
    std::cout << (failures == 0 ? "UNITS PASSED" : "SOME TESTS FAILED") << std::endl;

    if (seconds > 0)
    {
        proc.finish();
        check (ask (port, "GET / HTTP/1.1\r\n" + host + "\r\n") == "refused", "after the end nothing listens");
        proc.invite();
        std::cout << "PAGE " << opened << std::endl;
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) seconds * 1000;
        int most = 0;
        while (juce::Time::getMillisecondCounter() < until)
        {
            pump (100);
            const auto s = proc.getStatus();
            if (s.watching > most) { most = s.watching; std::cout << "WATCHING " << most << std::endl; }
            if (shots.getChildFile ("stop").exists()) { shots.getChildFile ("stop").deleteFile(); proc.finish(); std::cout << "FINISHED" << std::endl; }
            if (shots.getChildFile ("quit").exists()) { shots.getChildFile ("quit").deleteFile(); break; }
        }
    }
    card.stopThread (1000);
    editor.reset();
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
