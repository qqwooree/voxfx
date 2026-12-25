// Invite without a DAW: a processor that is fed a test signal in real time, plus the guards of its local server.
//   InviteTest <folder for snapshots> [seconds] [sample rate]
//   InviteTest watch <folder> <link> <seconds>   the friend's plug-in; prints "WATCH <address>" for a browser that plays its view,
//                                                records what the plug-in puts out into <folder>/watch.f32
//   InviteTest view <folder> [<link> <seconds>]  the same in a real window with the real web view (tests/invite_view.js)
//   InviteTest hands <folder> <seconds>          a real window that a friend controls for real (tests/invite_hands.js), Windows only
//   Prints "PAGE <address>" for the browser test (tests/invite_check.js), which plays the user and the friend.
//   Signal: 440 Hz left, 660 Hz right, once a second a loud 2 ms tick on both sides at a whole second of the clock.
#include <juce_audio_utils/juce_audio_utils.h>
#include "InviteEditor.h"
#include "HandsTest.h"
#include <iostream>
#include <csignal>
#if JUCE_LINUX
 #include <dlfcn.h>
#endif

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

// a network that is late, loses and mixes up pieces; returns the worst deviation of a 440 Hz tone after ten seconds
static void playerTest (const char* name, double src, double dst, int block, double jitter, double loss, float allowed, double maxDelay, double freeze = 0.0)
{
    DirectPlayer p;
    juce::Random rnd (5);
    struct Mail { double at; std::vector<char> d; };
    std::vector<Mail> mail;
    const double seconds = 30.0;
    for (int at = 0; at < (int) (seconds * src); at += 240)
    {
        Mail m { std::floor (at / 512) * 512.0 / src * 1000.0 + 20.0 + rnd.nextDouble() * jitter, std::vector<char> (12 + 960) };
        const juce::uint32 head[3] = { 7, (juce::uint32) src, (juce::uint32) at };
        std::memcpy (m.d.data(), head, 12);
        for (int i = 0; i < 240; ++i)
        {
            const auto v = (juce::int16) juce::roundToInt (9830.0 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * (at + i) / src));
            std::memcpy (m.d.data() + 12 + i * 4, &v, 2);
            std::memcpy (m.d.data() + 14 + i * 4, &v, 2);
        }
        if (rnd.nextDouble() >= loss) mail.push_back (std::move (m));
    }
    std::sort (mail.begin(), mail.end(), [] (const Mail& a, const Mail& b) { return a.at < b.at; });
    std::vector<float> L ((size_t) block), R ((size_t) block), out;
    size_t next = 0;
    double fill = 0.0;
    int fills = 0;
    for (int at = 0; at < (int) ((seconds - 0.2) * dst); at += block)
    {
        while (next < mail.size() && mail[next].at <= at / dst * 1000.0 + (at > dst * 12.0 ? freeze : 0.0)) { p.push (mail[next].d.data(), mail[next].d.size()); ++next; }
        std::fill (L.begin(), L.end(), 0.0f);
        std::fill (R.begin(), R.end(), 0.0f);
        p.render (L.data(), R.data(), block, dst);
        out.insert (out.end(), L.begin(), L.end());
        if (at > dst * 15.0) { fill += p.getState().fill; ++fills; }
    }
    float worst = 0.0f;                                             // peak of every 10 ms against what it should be
    const int w = (int) (dst / 100.0);
    for (size_t i = (size_t) (dst * 10.0); i + (size_t) w < out.size(); i += (size_t) w)
    {
        float peak = 0.0f;
        for (int k = 0; k < w; ++k) peak = juce::jmax (peak, std::abs (out[i + (size_t) k]));
        worst = juce::jmax (worst, std::abs (peak - 0.3f));
    }
    const auto s = p.getState();
    check (worst < allowed && fill / fills * 1000.0 < maxDelay, juce::String (name) + ": reserve " + juce::String (fill / fills * 1000.0, 1) + " ms, level off by at most "
           + juce::String (worst, 3) + ", mended " + juce::String (s.lost) + ", ran dry " + juce::String (s.gaps));
}

static int watchMain (int argc, char** argv)
{
    const bool real = juce::String (argv[1]) == "view";
    const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])));
    const juce::String link = argc > 3 ? argv[3] : "https://qqwooree.github.io/aeth/invite/#" + LocalServer::randomText (16);
    const int seconds = argc > 4 ? juce::String (argv[4]).getIntValue() : 60;
    InviteProcessor proc;
    proc.setRateAndBufferSizeDetails (44100.0, 256);
    proc.prepareToPlay (44100.0, 256);
    if (! proc.watch (link)) { std::cout << "NOT A LINK" << std::endl; return 1; }
    struct Friend : juce::Thread
    {
        explicit Friend (InviteProcessor& p) : Thread ("friend"), proc (p) {}
        void run() override
        {
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer m;
            const double start = juce::Time::getMillisecondCounterHiRes();
            clock = juce::Time::currentTimeMillis();
            for (juce::int64 done = 0; ! threadShouldExit();)
            {
                b.clear();
                proc.processBlock (b, m);
                for (int i = 0; i < 256; ++i) { out.push_back (b.getSample (0, i)); out.push_back (b.getSample (1, i)); }
                done += 256;
                const double due = start + 1000.0 * (double) done / 44100.0, now = juce::Time::getMillisecondCounterHiRes();
                if (due > now) wait (juce::jmax (1, (int) (due - now)));
            }
        }
        InviteProcessor& proc;
        std::vector<float> out;
        juce::int64 clock = 0;
    } card (proc);
    card.out.reserve (44100u * 2u * (size_t) (seconds + 5));
    card.startThread (juce::Thread::Priority::highest);
    std::cout << "WATCH " << proc.getWatchAddress() << std::endl;
    std::unique_ptr<juce::DocumentWindow> window;
    if (real)
    {
        window = std::make_unique<juce::DocumentWindow> ("Invite", juce::Colours::grey, 0);
        window->setContentOwned (new InviteEditor (proc), true);
        window->setVisible (true);
        std::cout << "web view available: " << (WatchView::isAvailable() ? "yes" : "no") << std::endl;
    }
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) seconds * 1000;
    juce::String report, first;
    while (juce::Time::getMillisecondCounter() < until && ! dir.getChildFile ("quit_watch").exists())
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        if (report != proc.getViewReport()) { report = proc.getViewReport(); std::cout << "VIEW " << report << std::endl; if (first.isEmpty()) first = report; if (real && argc < 4) break; }
    }
    dir.getChildFile ("quit_watch").deleteFile();
    card.stopThread (1000);
    juce::File f (dir.getChildFile ("watch.f32"));
    f.replaceWithData (card.out.data(), card.out.size() * sizeof (float));
    std::cout << "CLOCK " << card.clock << std::endl;
    window.reset();
    proc.stopWatching();
    return ! real || (first.contains ("secure=true") && first.contains ("rtc=true") && first.contains ("keys=true")) ? 0 : 1;
}

// stands in for FL: a red square to press, a knob that holds the mouse, a menu, a file dialog, a line to type
struct Target : juce::Component
{
    Target() { setSize (900, 600); setWantsKeyboardFocus (true); }
    static void got (const juce::String& s) { std::cout << "GOT " << s << std::endl; }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff303432));
        g.setColour (juce::Colour (0xffff0000));
        g.fillRect (square);
        g.setColour (juce::Colour (0xff00ff00));
        g.fillEllipse (knob.toFloat());
        g.setColour (juce::Colour (0xff0000ff));
        g.fillRect (file);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        got ("down " + juce::String (e.x) + " " + juce::String (e.y) + (e.mods.isRightButtonDown() ? " right" : ""));
        turned = {};
        if (knob.contains (e.getPosition())) e.source.enableUnboundedMouseMovement (true);
        if (e.mods.isRightButtonDown())
        {
            juce::PopupMenu m;
            for (int i = 1; i <= 6; ++i) m.addItem (i, "Item number " + juce::String (i));
            m.showMenuAsync ({}, [] (int r) { got ("menu " + juce::String (r)); });
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override { turned = e.getOffsetFromDragStart(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        got ("up " + juce::String (e.x) + " " + juce::String (e.y) + " turned " + juce::String (turned.x) + " " + juce::String (turned.y));
        if (file.contains (e.getPosition()))
        {
            chooser = std::make_unique<juce::FileChooser> ("Choose a file");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [] (const juce::FileChooser&) { got ("file closed"); });
        }
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { got ("wheel " + juce::String (w.deltaY > 0 ? "up" : "down")); }
    bool keyPressed (const juce::KeyPress& k) override { got ("key " + k.getTextDescription()); return true; }
    juce::Rectangle<int> square { 700, 400, 60, 60 }, knob { 100, 100, 80, 80 }, file { 100, 400, 60, 60 };
    juce::Point<int> turned;
    std::unique_ptr<juce::FileChooser> chooser;
};

static int handsMain (char** argv)
{
    const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])));
    dir.createDirectory();
    InviteProcessor proc;
    juce::String opened;
    proc.openBrowser = [&opened] (const juce::String& a) { opened = a; };
    proc.setRateAndBufferSizeDetails (48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    Card card (proc, 48000.0, 512);
    card.startThread();
    juce::DocumentWindow window ("Aeth control test", juce::Colours::grey, juce::DocumentWindow::allButtons);
    window.setUsingNativeTitleBar (true);
    window.setContentOwned (new Target(), true);
    window.setTopLeftPosition (60, 40);
    window.setVisible (true);
    proc.invite();
    std::cout << "PAGE " << opened << std::endl;
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) juce::String (argv[3]).getIntValue() * 1000;
    while (juce::Time::getMillisecondCounter() < until && ! dir.getChildFile ("quit").exists())
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const auto word = [&dir] (const char* w) { const auto f = dir.getChildFile (w); const bool is = f.exists(); if (is) f.deleteFile(); return is; };
        if (word ("allow") && proc.getPanel() != nullptr)
        {
            auto& d = proc.hands.getDesk();
            proc.getPanel()->yes.onClick();
            const auto a = d.area();
            std::cout << "AREA " << a.toString() << " outside: " << (d.at ({ a.getRight() + 40, a.getBottom() + 40 }) == Desk::Owner::other ? "stranger" : "ours") << std::endl;
        }
        if (word ("panel") && proc.getPanel() != nullptr)
        {
            const auto c = proc.getPanel()->getScreenBounds().getCentre();
            std::cout << "PANEL " << (proc.hands.getDesk().at (c) == Desk::Owner::other ? "stranger" : "ours") << std::endl;
        }
        if (word ("jolt")) juce::Desktop::setMousePosition ({ 20, 20 });
        if (word ("back")) proc.hands.stop();
    }
    dir.getChildFile ("quit").deleteFile();
    card.stopThread (1000);
    proc.finish();
    return 0;
}

int main (int argc, char** argv)
{
   #if ! JUCE_WINDOWS
    std::signal (SIGPIPE, SIG_IGN);
   #endif
   #if JUCE_LINUX
    // a bare X server without a window manager lacks the names JUCE expects for windows of its own
    if (void* x = dlopen ("libX11.so.6", RTLD_NOW))
        if (void* display = reinterpret_cast<void* (*) (const char*)> (dlsym (x, "XOpenDisplay")) (nullptr))
        {
            for (auto* n : { "WM_PROTOCOLS", "WM_TAKE_FOCUS", "WM_DELETE_WINDOW", "WM_CHANGE_STATE", "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN", "_NET_WM_ALLOWED_ACTIONS", "_NET_WM_STATE_ABOVE", "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_WM_WINDOW_TYPE_COMBO", "_KDE_NET_WM_WINDOW_TYPE_OVERRIDE", "_NET_WM_STATE_SKIP_TASKBAR", "_NET_WM_STATE_SKIP_PAGER", "_MOTIF_WM_HINTS", "_NET_WM_PID", "_NET_WM_PING", "WM_STATE", "_NET_ACTIVE_WINDOW", "_NET_WM_NAME", "_NET_WM_ICON" })
                reinterpret_cast<unsigned long (*) (void*, const char*, int)> (dlsym (x, "XInternAtom")) (display, n, 0);
            reinterpret_cast<int (*) (void*, int)> (dlsym (x, "XSync")) (display, 0);
        }
   #endif
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && (juce::String (argv[1]) == "watch" || juce::String (argv[1]) == "view")) { VoxSettings::setRussian (true); return watchMain (argc, argv); }
    if (argc > 3 && juce::String (argv[1]) == "hands") return handsMain (argv);
    shots = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argc > 1 ? argv[1] : "."));
    shots.createDirectory();
    const double rate = argc > 3 ? juce::String (argv[3]).getDoubleValue() : 48000.0;
    const int seconds = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
    VoxFade::instant = true;
    VoxSettings::setRussian (true);
    const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    auto paperDesk = std::make_unique<PaperDesk>();
    auto& desk = *paperDesk;
    InviteProcessor proc (std::move (paperDesk));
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
    proc.hands.ask (0, false);
    pump (100);
    snapshot (*editor, "12_asked");
    const auto panelShot = [&] (const char* name) { const auto i = proc.getPanel()->createComponentSnapshot (proc.getPanel()->getLocalBounds(), true, 2.0f); auto f = shots.getChildFile (juce::String ("ui_") + name + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (i, o); };
    check (proc.getPanel() != nullptr && proc.getPanel()->isOnDesktop() && proc.getPanel()->yes.isVisible(), "the question comes up above all windows");
    if (proc.getPanel() != nullptr) { panelShot ("13_panel_asked"); proc.getPanel()->yes.onClick(); }
    pump (100);
    check (proc.hands.getState() == RemoteHands::State::given && desk.take().contains ("raise"), "one press gives the control");
    snapshot (*editor, "14_given");
    if (proc.getPanel() != nullptr) { panelShot ("15_panel_given"); proc.getPanel()->no.onClick(); }
    pump (100);
    check (proc.hands.getState() == RemoteHands::State::none && proc.getPanel() == nullptr, "one press takes it back");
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
    testHands ([] (bool ok, const juce::String& what) { check (ok, what); });
    playerTest ("player, good network", 48000.0, 48000.0, 512, 1.0, 0.0, 0.01f, 40.0);
    playerTest ("player, 44.1 to 48 kHz, small blocks", 44100.0, 48000.0, 128, 6.0, 0.0, 0.01f, 40.0);
    playerTest ("player, bad Wi-Fi, 1% lost", 48000.0, 44100.0, 512, 15.0, 0.01, 0.09f, 60.0);

    playerTest ("player, the DAW stands still for 90 ms", 48000.0, 48000.0, 512, 1.0, 0.0, 0.06f, 40.0, 90.0);

    // the other side: watching
    check (InviteProcessor::findSecret ("https://qqwooree.github.io/aeth/invite/#tZy-M8ZH_XWfc5dBxkjE3w") == "tZy-M8ZH_XWfc5dBxkjE3w"
           && InviteProcessor::findSecret (juce::String::fromUTF8 ("смотри https://qqwooree.github.io/aeth/invite/#tZy-M8ZH_XWfc5dBxkjE3w вот")) == "tZy-M8ZH_XWfc5dBxkjE3w"
           && InviteProcessor::findSecret ("https://qqwooree.github.io/aeth/").isEmpty() && InviteProcessor::findSecret ("hello").isEmpty()
           && InviteProcessor::findSecret ("https://x/invite/#short").isEmpty(), "links are recognised");
    {
        InviteProcessor other;
        other.setRateAndBufferSizeDetails (48000.0, 512);
        other.prepareToPlay (48000.0, 512);
        std::unique_ptr<InviteEditor> e (new InviteEditor (other));
        juce::SystemClipboard::copyTextToClipboard ("nothing");
        e->getCard().watchButton.onClick();
        snapshot (*e, "9_ask");
        e->getCard().field.setText ("hello", juce::sendNotificationSync);
        e->getCard().goButton.onClick();
        snapshot (*e, "10_wrong");
        check (! other.isWatching(), "a wrong link is refused");
        juce::SystemClipboard::copyTextToClipboard (same);
        e->getCard().backButton.onClick();
        check (e->getCard().onWatch (same) && other.isWatching(), "a link starts the view");
        snapshot (*e, "11_watch");
        check (e->getView() != nullptr && e->getWidth() == 1120, "the window grows for the picture");
        const auto address = other.getWatchAddress();
        const int p2 = address.fromFirstOccurrenceOf ("127.0.0.1:", false, false).getIntValue();
        const juce::String h2 = "Host: 127.0.0.1:" + juce::String (p2) + "\r\n", up = "Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n", o2 = "Origin: http://127.0.0.1:" + juce::String (p2) + "\r\n";
        check (code (ask (p2, "GET /aeth/invite/ HTTP/1.1\r\n" + h2 + "\r\n")) == "200" && code (ask (p2, "GET /aeth/invite/player.js HTTP/1.1\r\n" + h2 + "\r\n")) == "200", "the view has its page");
        check (code (ask (p2, "GET /sound HTTP/1.1\r\n" + h2 + up + "Origin: https://evil.example\r\n\r\n")) == "403" && code (ask (p2, "GET /sound HTTP/1.1\r\n" + h2 + up + "\r\n")) == "403", "no sound from other web sites");
        const auto shake = ask (p2, "GET /sound HTTP/1.1\r\n" + h2 + up + o2 + "\r\n");
        check (shake.contains ("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") && ! shake.contains ("gaps"), "handshake as in the standard, nothing before the token");
        other.stopWatching();
        e->refreshNow();
        check (e->getView() == nullptr && e->getWidth() == 760, "and back to the usual window");
        check (ask (p2, "GET /aeth/invite/ HTTP/1.1\r\n" + h2 + "\r\n") == "refused", "after watching nothing listens");
    }
    check (! card.changed, "the master passes through untouched");
    std::cout << (failures == 0 ? "UNITS PASSED" : "SOME TESTS FAILED") << std::endl;

    if (seconds > 0)
    {
        proc.finish();
        check (ask (port, "GET / HTTP/1.1\r\n" + host + "\r\n") == "refused", "after the end nothing listens");
        proc.invite();
        desk.loud = true;
        desk.take();
        std::cout << "PAGE " << opened << std::endl;
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) seconds * 1000;
        int most = 0;
        while (juce::Time::getMillisecondCounter() < until)
        {
            pump (100);
            const auto s = proc.getStatus();
            if (s.watching > most) { most = s.watching; std::cout << "WATCHING " << most << std::endl; }
            for (const char* word : { "allow", "back", "menu", "nomenu" })          // what the user does, asked for by the browser test
            {
                const auto f = shots.getChildFile (word);
                if (! f.exists()) continue;
                f.deleteFile();
                const juce::String w (word);
                if (w == "allow" && proc.getPanel() != nullptr) proc.getPanel()->yes.onClick();
                if (w == "back" && proc.getPanel() != nullptr) proc.getPanel()->no.onClick();
                if (w == "menu") desk.menus = { { 77, { 420, 230, 160, 240 }, false, false } };
                if (w == "nomenu") desk.menus.clear();
            }
            if (shots.getChildFile ("stop").exists()) { shots.getChildFile ("stop").deleteFile(); proc.finish(); std::cout << "FINISHED" << std::endl; }
            if (shots.getChildFile ("quit").exists()) { shots.getChildFile ("quit").deleteFile(); break; }
        }
    }
    card.stopThread (1000);
    editor.reset();
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
