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

    if (method == "GET" && path == "/sound" && headers["upgrade"].equalsIgnoreCase ("websocket"))
    {
        if (headers["origin"].isEmpty() || headers["sec-websocket-key"].isEmpty()) send (s, { 403, {}, {} });
        else socket (s, headers["sec-websocket-key"]);
    }
    else if (method == "GET" && path == "/audio")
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

// The handshake of WebSocket asks for SHA-1. It protects nothing here, it only shows that the server speaks the protocol.
static juce::String sha1 (const juce::String& text)
{
    juce::MemoryBlock m (text.toRawUTF8(), text.getNumBytesAsUTF8());
    const auto bits = (juce::uint64) m.getSize() * 8;
    const char one = (char) 0x80, zero = 0;
    m.append (&one, 1);
    while (m.getSize() % 64 != 56) m.append (&zero, 1);
    const auto length = juce::ByteOrder::swapIfLittleEndian (bits);
    m.append (&length, 8);
    juce::uint32 h[5] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0 };
    const auto turn = [] (juce::uint32 x, int by) { return (x << by) | (x >> (32 - by)); };
    for (size_t at = 0; at < m.getSize(); at += 64)
    {
        juce::uint32 w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 16; ++i) w[i] = juce::ByteOrder::bigEndianInt (static_cast<const char*> (m.getData()) + at + i * 4);
        for (int i = 16; i < 80; ++i) w[i] = turn (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        for (int i = 0; i < 80; ++i)
        {
            const auto f = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999u : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1u : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdcu : (b ^ c ^ d) + 0xca62c1d6u;
            const auto t = turn (a, 5) + f + e + w[i];
            e = d; d = c; c = turn (b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    for (auto& x : h) x = juce::ByteOrder::swapIfLittleEndian (x);
    return juce::Base64::toBase64 (h, 20);
}

bool LocalServer::sendFrame (juce::StreamingSocket& s, const void* data, size_t size, bool text)
{
    juce::uint8 head[10] = { (juce::uint8) (text ? 0x81 : 0x82) };
    size_t n = 2;
    if (size < 126) head[1] = (juce::uint8) size;
    else
    {
        const int bytes = size < 65536 ? 2 : 8;
        head[1] = bytes == 2 ? 126 : 127;
        for (int i = 0; i < bytes; ++i) head[2 + i] = (juce::uint8) ((juce::uint64) size >> (8 * (bytes - 1 - i)));
        n += (size_t) bytes;
    }
    return sendAll (s, head, n) && sendAll (s, data, size);
}

void LocalServer::socket (juce::StreamingSocket& s, const juce::String& key)
{
    const juce::String hello = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: "
                               + sha1 (key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11") + "\r\n\r\n";
    if (! sendAll (s, hello.toRawUTF8(), hello.getNumBytesAsUTF8())) return;
    const auto began = juce::Time::getMillisecondCounter();
    auto noted = began;
    bool known = false;
    int id = 0;
    const juce::ScopeGuard gone { [&] { if (known && id == socketId && onGone != nullptr) onGone(); } };
    std::vector<juce::uint8> in;
    in.reserve (65536);
    juce::HeapBlock<char> buffer (16384);
    while (! closing && (! known || id == socketId))
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (! known && now - began > 3000) return;
        if (known && now - noted >= 250)
        {
            noted = now;
            const auto note = makeNote != nullptr ? makeNote() : juce::String ("{}");
            if (! sendFrame (s, note.toRawUTF8(), note.getNumBytesAsUTF8(), true)) return;
        }
        juce::MemoryBlock piece;
        for (bool text = false; known && onPush != nullptr && onPush (piece, text);)
            if (! sendFrame (s, piece.getData(), piece.getSize(), text)) return;
        const int ready = s.waitUntilReady (true, onPush != nullptr ? 12 : 50);
        if (ready < 0) return;
        if (ready == 0) continue;
        const int n = s.read (buffer, 16384, false);
        if (n <= 0) return;
        in.insert (in.end(), buffer.get(), buffer.get() + n);
        size_t used = 0;
        for (;;)
        {
            const auto* d = in.data() + used;
            const auto have = in.size() - used;
            if (have < 6) break;
            size_t size = d[1] & 127, head = 2;
            if ((d[0] & 0x80) == 0 || (d[1] & 0x80) == 0 || size == 127) return;       // in parts, not masked, or huge: not our page
            if (size == 126) { if (have < 8) break; size = (size_t) d[2] << 8 | d[3]; head = 4; }
            if (size > 4096) return;
            if (have < head + 4 + size) break;
            juce::uint8 body[4096];
            for (size_t i = 0; i < size; ++i) body[i] = d[head + 4 + i] ^ d[head + (i & 3)];
            used += head + 4 + size;
            const int type = d[0] & 15;
            if (type == 8) return;
            if (type != 1 && type != 2) continue;
            if (! known)
            {
                if (type != 1 || ! sameSecret (juce::String::fromUTF8 ((const char*) body, (int) size), token)) return;
                known = true;
                id = ++socketId;                                   // the newest page takes over
            }
            else if (type == 2) { if (onPiece != nullptr) onPiece (body, size); }
            else if (onNote != nullptr) onNote (juce::String::fromUTF8 ((const char*) body, (int) size));
        }
        in.erase (in.begin(), in.begin() + (std::ptrdiff_t) used);
    }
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
