#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LocalServer.h"
#include "DirectPlayer.h"
#include "HandsPanel.h"

// Invite: lets a friend see FL Studio and hear the master in a browser, by link.
// The plug-in only listens: it passes the sound through untouched and hands a copy to the page
// it opens in the user's own browser. That page captures the window the user picks and sends both to the friend.
class InviteProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::AsyncUpdater
{
public:
    explicit InviteProcessor (std::unique_ptr<Desk> desk = Desk::create());
    ~InviteProcessor() override;

    enum class Stage { off, opening, choosing, live, lost };       // lost: the page was closed or stopped answering
    struct Status { Stage stage = Stage::off; int watching = 0; juce::String problem; };
    Status getStatus() const;

    bool invite();                              // starts the server and a new link; false: no free port
    void openPage();                            // shows the page in the browser (again)
    void finish();                              // ends the show, the link stops working
    juce::String getLink() const;               // for the friend
    // ---- the other side: watching a friend's FL right here ----
    static juce::String findSecret (const juce::String& text);     // the secret in a link, or nothing
    bool watch (const juce::String& link);                         // false: not a link, or no free port
    void stopWatching();
    bool isWatching() const { return watchingFriend; }
    juce::String getWatchAddress() const;                          // what the view inside the plug-in opens
    juce::String getWatchedLink() const;                           // the same for a browser
    juce::String getViewReport() const;                            // what the view says about itself

    RemoteHands hands;                                             // the friend's mouse and keyboard, if the user allows it
    HandsPanel* getPanel() { return panel.get(); }                 // tests

    juce::String getPageAddress() const { return server.getAddress(); }
    std::function<void (const juce::String&)> openBrowser;         // tests

    float getLevel (int channel) const { return level[(size_t) channel]; }
    int getBlockCounter() const { return blocks; }
    double getRate() const { return rate; }

    static constexpr const char* friendPage = "https://qqwooree.github.io/aeth/invite/";

    // ---- AudioProcessor ----
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Invite"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}      // nothing about a show belongs into a project
    void setStateInformation (const void*, int) override {}

private:
    LocalServer::Reply page (const juce::String& path);
    LocalServer::Reply call (const juce::String& path, const juce::String& body);
    int pull (void*, int maxBytes);

    void note (const juce::String&);
    void handleAsyncUpdate() override;          // the little window that asks for permission
    std::unique_ptr<HandsPanel> panel;

    mutable juce::CriticalSection lock;         // status, secrets, page id, report
    juce::String watchSecret, viewReport;
    std::atomic<bool> watchingFriend { false };
    DirectPlayer player;
    Status status;
    juce::String secret, pageId;
    juce::uint32 lastSeen = 0;

    static constexpr int fifoFrames = 1 << 16;
    juce::AbstractFifo fifo { fifoFrames };
    std::vector<float> ring;                    // interleaved stereo
    std::atomic<bool> listening { false };
    std::atomic<double> rate { 0.0 };
    std::atomic<int> rateChanges { 0 }, blocks { 0 };
    juce::CriticalSection readLock;             // two pages may overlap for a moment
    int streamRate = 0;
    std::array<std::atomic<float>, 2> level { 0.0f, 0.0f };

    LocalServer server;                         // last: its threads use everything above
};
