#include "InviteProcessor.h"
#include "InviteEditor.h"
#include "InvitePages.h"
#include "VoxBinary.h"
#include "VoxText.h"

InviteProcessor::InviteProcessor (std::unique_ptr<Desk> desk)
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      hands (std::move (desk)),
      ring ((size_t) fifoFrames * 2)
{
    hands.onChange = [this] { triggerAsyncUpdate(); };
    server.onPush = [this] (juce::MemoryBlock& b, bool& text) { return ! watchingFriend && hands.pull (b, text); };
    server.onGone = [this] { if (! watchingFriend) hands.stop(); };
    server.onPage = [this] (const juce::String& path) { return page (path); };
    server.onCall = [this] (const juce::String& path, const juce::String& body) { return call (path, body); };
    server.streamHeaders = [this]
    {
        const juce::ScopedLock sl (readLock);
        streamRate = rateChanges;
        listening = false;
        fifo.finishedRead (fifo.getNumReady());                    // nothing old
        listening = true;
        return "X-Rate: " + juce::String (juce::roundToInt (rate.load())) + "\r\n";
    };
    server.onPiece = [this] (const void* d, size_t n) { if (watchingFriend) player.push (d, n); };
    server.onNote = [this] (const juce::String& text) { note (text); };
    server.makeNote = [this, last = 0, still = 0]() mutable
    {
        const int now = blocks;                                    // is FL running its sound at all?
        still = now == last ? still + 1 : 0;
        last = now;
        const auto s = player.getState();
        return "{\"fill\":" + juce::String (s.fill, 4) + ",\"gaps\":" + juce::String (s.gaps) + ",\"lost\":" + juce::String (s.lost)
               + ",\"playing\":" + (s.playing ? "true" : "false") + ",\"idle\":" + (still > 6 ? "true" : "false") + "}";
    };
    server.onStream = [this] (void* d, int n) { return pull (d, n); };
}

InviteProcessor::~InviteProcessor()
{
    server.stop();
    hands.onChange = nullptr;
    hands.stop();
    cancelPendingUpdate();
}

void InviteProcessor::handleAsyncUpdate()
{
    if (hands.getState() == RemoteHands::State::none) panel.reset();
    else if (panel == nullptr) panel = std::make_unique<HandsPanel> (hands);
    else panel->refresh();
    sendChangeMessage();
}

//==============================================================================
juce::String InviteProcessor::findSecret (const juce::String& text)
{
    const auto tail = text.fromLastOccurrenceOf ("/invite/#", false, true).trim();
    int n = 0;
    while (n < tail.length() && (juce::CharacterFunctions::isLetterOrDigit (tail[n]) || tail[n] == '-' || tail[n] == '_') && tail[n] < 128) ++n;
    return text.containsIgnoreCase ("/invite/#") && n >= 20 && n <= 40 ? tail.substring (0, n) : juce::String();
}

bool InviteProcessor::watch (const juce::String& link)
{
    const auto found = findSecret (link);
    if (found.isEmpty()) return false;
    finish();
    if (! server.start()) return false;
    {
        const juce::ScopedLock sl (lock);
        watchSecret = found;
        viewReport.clear();
    }
    player.clear();
    player.setVolume (1.0f);
    watchingFriend = true;
    sendChangeMessage();
    return true;
}

void InviteProcessor::stopWatching()
{
    if (! watchingFriend) return;
    watchingFriend = false;
    server.stop();
    player.clear();
    {
        const juce::ScopedLock sl (lock);
        watchSecret.clear();
    }
    sendChangeMessage();
}

juce::String InviteProcessor::getWatchAddress() const
{
    const juce::ScopedLock sl (lock);
    if (watchSecret.isEmpty()) return {};
    // not behind a '#': JUCE's web view on the Mac turns it into %23. The address never leaves this computer.
    return "http://127.0.0.1:" + juce::String (server.getPort()) + "/aeth/invite/?" + watchSecret + "." + server.getToken() + (VoxSettings::russian() ? ".ru" : ".en");
}

juce::String InviteProcessor::getWatchedLink() const
{
    const juce::ScopedLock sl (lock);
    return watchSecret.isEmpty() ? juce::String() : friendPage + ("#" + watchSecret);
}

juce::String InviteProcessor::getViewReport() const
{
    const juce::ScopedLock sl (lock);
    return viewReport;
}

void InviteProcessor::note (const juce::String& text)
{
    const auto in = juce::JSON::parse (text);
    if (! watchingFriend)                       // the page of the user: what the friend wants
    {
        if (in.hasProperty ("h")) hands.input (in["h"]);
        if (in.hasProperty ("ask")) hands.ask ((juce::int64) in["ask"], (bool) in["screen"]);
        if (in.hasProperty ("unask")) hands.stop();
        if (in.hasProperty ("next")) hands.next();
        return;
    }
    if (in.hasProperty ("volume")) player.setVolume ((float) (double) in["volume"]);
    if ((bool) in["fresh"]) player.clear();
    if (in.hasProperty ("view"))
    {
        const juce::ScopedLock sl (lock);
        viewReport = in["view"].toString().substring (0, 300);
    }
}

bool InviteProcessor::invite()
{
    stopWatching();
    if (! server.start()) return false;
    {
        const juce::ScopedLock sl (lock);
        secret = LocalServer::randomText (16);
        pageId.clear();
        status = {};
    }
    openPage();
    return true;
}

void InviteProcessor::openPage()
{
    {
        const juce::ScopedLock sl (lock);
        status = {};
        status.stage = Stage::opening;
        lastSeen = juce::Time::getMillisecondCounter();
    }
    const auto address = server.getAddress();
    if (openBrowser != nullptr) openBrowser (address);
    else juce::Process::openDocument (address, {});
    sendChangeMessage();
}

void InviteProcessor::finish()
{
    {
        const juce::ScopedLock sl (lock);
        secret.clear();
        pageId.clear();
        status = {};
    }
    listening = false;
    hands.stop();
    server.stop();              // the page notices that at once and ends the show
    sendChangeMessage();
}

juce::String InviteProcessor::getLink() const
{
    const juce::ScopedLock sl (lock);
    return secret.isEmpty() ? juce::String() : friendPage + ("#" + secret);
}

InviteProcessor::Status InviteProcessor::getStatus() const
{
    const juce::ScopedLock sl (lock);
    auto s = status;
    const auto silent = juce::Time::getMillisecondCounter() - lastSeen;
    if ((s.stage == Stage::choosing || s.stage == Stage::live) && silent > 6000) { s.stage = Stage::lost; s.watching = 0; }
    if (s.stage == Stage::opening && silent > 25000) s.stage = Stage::lost;
    return s;
}

//==============================================================================
LocalServer::Reply InviteProcessor::page (const juce::String& path)
{
    const auto file = [] (const char* type, const void* data, int size) { return LocalServer::Reply { 200, type, juce::MemoryBlock (data, (size_t) size) }; };
    if (path == "/")             return file ("text/html; charset=utf-8", InvitePages::host_html, InvitePages::host_htmlSize);
    if (path == "/link.js")      return file ("text/javascript; charset=utf-8", InvitePages::link_js, InvitePages::link_jsSize);
    if (path == "/feed.js")      return file ("text/javascript; charset=utf-8", InvitePages::feed_js, InvitePages::feed_jsSize);
    if (path == "/worklet.js")   return file ("text/javascript; charset=utf-8", InvitePages::worklet_js, InvitePages::worklet_jsSize);
    if (path == "/mist.jpg")     return file ("image/jpeg", VoxBinary::mist_a_jpg, VoxBinary::mist_a_jpgSize);
    if (path == "/head.ttf")     return file ("font/ttf", VoxBinary::InterTight800_ttf, VoxBinary::InterTight800_ttfSize);
    if (path == "/text.ttf")     return file ("font/ttf", VoxBinary::Inter500_ttf, VoxBinary::Inter500_ttfSize);
    if (path == "/bold.ttf")     return file ("font/ttf", VoxBinary::Inter600_ttf, VoxBinary::Inter600_ttfSize);
    // the friend's page, the very same one as on the site
    if (path == "/aeth/invite/")          return file ("text/html; charset=utf-8", InvitePages::index_html, InvitePages::index_htmlSize);
    if (path == "/aeth/invite/link.js")   return file ("text/javascript; charset=utf-8", InvitePages::link_js, InvitePages::link_jsSize);
    if (path == "/aeth/invite/player.js") return file ("text/javascript; charset=utf-8", InvitePages::player_js, InvitePages::player_jsSize);
    if (path == "/aeth/img/mist_a.jpg")   return page ("/mist.jpg");
    if (path == "/aeth/fonts/InterTight-800.woff2") return page ("/head.ttf");       // browsers look at the content, not at the name
    if (path == "/aeth/fonts/Inter-500.woff2")      return page ("/text.ttf");
    if (path == "/aeth/fonts/Inter-600.woff2")      return page ("/bold.ttf");
    return { 404, {}, {} };
}

// The page reports once a second: POST /state { page, live, watching, problem }. The answer carries the secret of the link.
LocalServer::Reply InviteProcessor::call (const juce::String& path, const juce::String& body)
{
    if (path != "/state") return { 404, {}, {} };
    const auto in = juce::JSON::parse (body);
    const auto id = in["page"].toString();
    if (id.isEmpty() || id.length() > 64) return { 400, {}, {} };
    auto* out = new juce::DynamicObject();
    const juce::var reply (out);
    bool changed = false;
    {
        const juce::ScopedLock sl (lock);
        if ((bool) in["first"] || pageId.isEmpty()) pageId = id;   // the newest page is the one that counts
        const bool mine = pageId == id && secret.isNotEmpty();
        out->setProperty ("go", mine);
        if (mine)
        {
            out->setProperty ("secret", secret);
            out->setProperty ("link", friendPage + ("#" + secret));
            out->setProperty ("rate", juce::roundToInt (rate.load()));
            out->setProperty ("blocks", blocks.load());
            out->setProperty ("ru", VoxSettings::russian());
            out->setProperty ("hands", hands.available());
            Status now;
            now.stage = (bool) in["live"] ? Stage::live : Stage::choosing;
            now.watching = juce::jlimit (0, 99, (int) in["watching"]);
            now.problem = in["problem"].toString().substring (0, 40);
            if ((bool) in["left"]) now.stage = Stage::lost;         // the tab was closed: the link still works once it is opened again
            if ((bool) in["stop"]) { now = {}; secret.clear(); pageId.clear(); }
            changed = now.stage != status.stage || now.watching != status.watching || now.problem != status.problem;
            status = now;
            lastSeen = juce::Time::getMillisecondCounter();
        }
    }
    if (changed) sendChangeMessage();
    const auto text = juce::JSON::toString (reply, true);
    return { 200, "application/json", juce::MemoryBlock (text.toRawUTF8(), text.getNumBytesAsUTF8()) };
}

//==============================================================================
void InviteProcessor::prepareToPlay (double newRate, int)
{
    if (std::abs (rate.load() - newRate) > 0.5) { rate = newRate; ++rateChanges; }   // the page asks for the sound again
}

bool InviteProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void InviteProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    ++blocks;
    const int n = buffer.getNumSamples(), channels = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    for (int c = channels; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (channels == 0 || n == 0) return;
    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getReadPointer (channels > 1 ? 1 : 0);
    level[0] = juce::jmax (buffer.getMagnitude (0, 0, n), level[0] * 0.9f);
    level[1] = juce::jmax (buffer.getMagnitude (channels > 1 ? 1 : 0, 0, n), level[1] * 0.9f);
    if (watchingFriend && ! isNonRealtime())
        player.render (buffer.getWritePointer (0), channels > 1 ? buffer.getWritePointer (1) : nullptr, n, getSampleRate() > 0.0 ? getSampleRate() : 48000.0);
    if (! listening || isNonRealtime()) return;                    // an export runs faster than real time: nothing for the friend
    int s1, n1, s2, n2;
    fifo.prepareToWrite (n, s1, n1, s2, n2);                       // full: the rest is dropped, the audio thread never waits
    const auto put = [this] (int start, int count, const float* a, const float* b)
    {
        auto* d = ring.data() + (size_t) start * 2;
        for (int i = 0; i < count; ++i)
        {
            *d++ = std::isfinite (a[i]) ? a[i] : 0.0f;
            *d++ = std::isfinite (b[i]) ? b[i] : 0.0f;
        }
    };
    put (s1, n1, l, r);
    put (s2, n2, l + n1, r + n1);
    fifo.finishedWrite (n1 + n2);
}

int InviteProcessor::pull (void* data, int maxBytes)
{
    const juce::ScopedLock sl (readLock);                          // readers only, the audio thread never comes here
    if (streamRate != rateChanges) return -1;
    int s1, n1, s2, n2;
    fifo.prepareToRead (juce::jmin (fifo.getNumReady(), maxBytes / 8), s1, n1, s2, n2);
    auto* d = static_cast<char*> (data);
    std::memcpy (d, ring.data() + (size_t) s1 * 2, (size_t) n1 * 8);
    std::memcpy (d + n1 * 8, ring.data() + (size_t) s2 * 2, (size_t) n2 * 8);
    fifo.finishedRead (n1 + n2);
    return (n1 + n2) * 8;
}

juce::AudioProcessorEditor* InviteProcessor::createEditor() { return new InviteEditor (*this); }
#ifndef VOXFX_TESTS
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new InviteProcessor(); }
#endif
