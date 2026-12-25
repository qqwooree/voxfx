#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <map>

// A tiny web server for one visitor: the browser on this very computer.
// It listens on 127.0.0.1 only, so nobody on the network can reach it, and every request except the page itself
// must carry the secret token that only the page opened by the plug-in knows. A strange Host or Origin is refused,
// so a web site open in the same browser cannot listen in (cross-site requests, DNS rebinding).
class LocalServer : private juce::Thread
{
public:
    struct Reply { int code = 200; juce::String type; juce::MemoryBlock body; };

    LocalServer();
    ~LocalServer() override;

    bool start();                               // picks a free port
    void stop();
    int getPort() const { return port; }
    juce::String getAddress() const;            // what the browser opens; carries the token behind the '#'
    juce::String getToken() const { return token; }

    std::function<Reply (const juce::String& path)> onPage;                                    // open files: page, scripts, fonts
    std::function<Reply (const juce::String& path, const juce::String& body)> onCall;          // POST with the token
    // GET /audio with the token: writes until it returns false or the browser goes away
    std::function<juce::String()> streamHeaders;
    std::function<int (void* data, int maxBytes)> onStream;                                    // bytes written, 0 = nothing yet, -1 = end

    // WebSocket /sound: the first message must be the token. The page sends pieces of sound and short notes,
    // and gets a note back four times a second.
    std::function<void (const void* data, size_t bytes)> onPiece;
    std::function<void (const juce::String&)> onNote;
    std::function<juce::String()> makeNote;
    std::function<bool (juce::MemoryBlock&, bool& text)> onPush;                               // something to send at once, false: nothing
    std::function<void()> onGone;                                                              // the page has closed the socket

    static juce::String randomText (int bytes);   // from the system's random source, base64url

private:
    void run() override;
    void serve (juce::StreamingSocket&);
    void stream (juce::StreamingSocket&);
    void socket (juce::StreamingSocket&, const juce::String& key);
    static bool sendFrame (juce::StreamingSocket&, const void*, size_t, bool text);
    static bool sendAll (juce::StreamingSocket&, const void*, size_t);
    static void send (juce::StreamingSocket&, const Reply&);

    juce::StreamingSocket listener;
    juce::ThreadPool pool { 6 };
    juce::String token;
    std::atomic<int> port { 0 }, streamId { 0 }, socketId { 0 };
    std::atomic<bool> closing { false };
};
