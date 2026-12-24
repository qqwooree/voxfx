#include "LocalServer.h"
#include <random>

LocalServer::LocalServer() : juce::Thread ("Aeth Invite server") {}
LocalServer::~LocalServer() { stop(); }

juce::String LocalServer::randomText (int bytes)
{
    std::random_device device;      // the operating system's generator on Windows, macOS and Linux
    juce::MemoryBlock b ((size_t) bytes);
    for (int i = 0; i < bytes; ++i) b[i] = (char) (device() & 0xff);
    return juce::Base64::toBase64 (b.getData(), b.getSize()).replaceCharacters ("+/", "-_").removeCharacters ("=");
}

bool LocalServer::start()
{
    if (isThreadRunning()) return true;
    closing = false;
    if (! listener.createListener (0, "127.0.0.1")) return false;
    port = listener.getBoundPort();
    if (port <= 0) { listener.close(); return false; }
    token = randomText (24);
    startThread();
    return true;
}

void LocalServer::stop()
{
    closing = true;
    ++streamId;
    signalThreadShouldExit();
    stopThread (3000);
    listener.close();
    pool.removeAllJobs (true, 5000);
    port = 0;
}

juce::String LocalServer::getAddress() const { return "http://127.0.0.1:" + juce::String (port.load()) + "/#" + token; }

void LocalServer::run()
{
    while (! threadShouldExit())
    {
        const int ready = listener.waitUntilReady (true, 200);
        if (ready < 0) { wait (200); continue; }
        if (ready == 0) continue;
        std::shared_ptr<juce::StreamingSocket> s (listener.waitForNextConnection());
        if (s == nullptr) continue;
        if (pool.getNumJobs() > 24) continue;                     // somebody floods the port: drop it
        pool.addJob ([this, s] { serve (*s); s->close(); });
    }
}

//==============================================================================
bool LocalServer::sendAll (juce::StreamingSocket& s, const void* data, size_t size)
{
    auto* d = static_cast<const char*> (data);
    while (size > 0)
    {
        if (s.waitUntilReady (false, 2000) != 1) return false;    // the browser stopped reading
        const int n = s.write (d, (int) juce::jmin (size, (size_t) 32768));
        if (n <= 0) return false;
        d += n;
        size -= (size_t) n;
    }
    return true;
}

void LocalServer::send (juce::StreamingSocket& s, const Reply& r)
{
    juce::String head;
    head << "HTTP/1.1 " << r.code << (r.code == 200 ? " OK" : " Refused") << "\r\nContent-Length: " << (juce::int64) r.body.getSize()
         << "\r\nContent-Type: " << (r.type.isEmpty() ? juce::String ("text/plain; charset=utf-8") : r.type)
         << "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY"
            "\r\nCross-Origin-Resource-Policy: same-origin\r\nConnection: close\r\n\r\n";
    if (sendAll (s, head.toRawUTF8(), head.getNumBytesAsUTF8())) sendAll (s, r.body.getData(), r.body.getSize());
}

static bool sameSecret (const juce::String& a, const juce::String& b)
{
    if (a.length() != b.length() || a.isEmpty()) return false;
    int diff = 0;
    for (int i = 0; i < a.length(); ++i) diff |= (int) (a[i] ^ b[i]);
    return diff == 0;
}

void LocalServer::serve (juce::StreamingSocket& s)
{
    // ---- read the request: small, and within two seconds ----
    juce::MemoryBlock in;
    const auto until = juce::Time::getMillisecondCounter() + 2000;
    const auto more = [&]
    {
        char buffer[4096];
        const int left = (int) (until - juce::Time::getMillisecondCounter());
        if (closing || left <= 0 || in.getSize() > 65536 || s.waitUntilReady (true, left) != 1) return false;
        const int n = s.read (buffer, sizeof (buffer), false);
        if (n <= 0) return false;
        in.append (buffer, (size_t) n);
        return true;
    };
    int headEnd = -1;
    while (headEnd < 0)
    {
        if (! more()) return;
        headEnd = in.toString().indexOf ("\r\n\r\n");             // the head is plain ASCII, so characters are bytes
    }
    const auto lines = juce::StringArray::fromLines (juce::String::fromUTF8 ((const char*) in.getData(), headEnd));
    const auto first = juce::StringArray::fromTokens (lines[0], " ", {});
    std::map<juce::String, juce::String> headers;
    for (int i = 1; i < lines.size(); ++i)
        headers[lines[i].upToFirstOccurrenceOf (":", false, false).trim().toLowerCase()] = lines[i].fromFirstOccurrenceOf (":", false, false).trim();
    const auto method = first[0], path = first[1].upToFirstOccurrenceOf ("?", false, false);

    // ---- only our own page may talk to us ----
    const auto here = "127.0.0.1:" + juce::String (port.load());
    if (headers["host"] != here || (headers["origin"].isNotEmpty() && headers["origin"] != "http://" + here)) { send (s, { 403, {}, {} }); return; }
    const bool known = sameSecret (headers["x-aeth"], token);

    if (method == "GET" && path == "/audio")
    {
        if (known) stream (s); else send (s, { 403, {}, {} });
    }
    else if (method == "GET")
        send (s, onPage != nullptr ? onPage (path) : Reply { 404, {}, {} });
    else if (method == "POST" && known)
    {
        const int length = headers["content-length"].getIntValue(), start = headEnd + 4;
        if (length < 0 || length > 32768) { send (s, { 413, {}, {} }); return; }
        while ((int) in.getSize() < start + length)
            if (! more()) return;
        send (s, onCall != nullptr ? onCall (path, juce::String::fromUTF8 ((const char*) in.getData() + start, length)) : Reply { 404, {}, {} });
    }
    else
        send (s, { 403, {}, {} });
}

void LocalServer::stream (juce::StreamingSocket& s)
{
    const int id = ++streamId;                                     // a newer page takes the sound over
    juce::String head = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nCache-Control: no-store\r\nConnection: close\r\n";
    if (streamHeaders != nullptr) head << streamHeaders();
    head << "\r\n";
    if (! sendAll (s, head.toRawUTF8(), head.getNumBytesAsUTF8())) return;
    juce::HeapBlock<char> buffer (65536);
    while (! closing && id == streamId)
    {
        const int n = onStream != nullptr ? onStream (buffer, 65536) : -1;
        if (n < 0) return;
        if (n == 0) { juce::Thread::sleep (1); continue; }
        if (! sendAll (s, buffer, (size_t) n)) return;
    }
}
