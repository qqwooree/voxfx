#pragma once

#include <juce_graphics/juce_graphics.h>
#include <deque>
#include <map>
#include <set>

// The computer as the friend's mouse and keyboard see it. All places are real pixels of the screen.
struct Desk
{
    enum class Owner { fl, dialog, other };     // dialog: a window of the system inside FL, like "Open file"
    struct Popup { juce::int64 id = 0; juce::Rectangle<int> area; bool dialog = false, covered = false; };

    virtual ~Desk() = default;
    virtual bool available() const = 0;
    // The window the browser shows (0: not known) or the whole screen. False: that is not a window of this program
    virtual bool attach (juce::int64 window, bool wholeScreen) = 0;
    virtual juce::Rectangle<int> area() = 0;    // what the picture shows; empty while the window is minimised
    virtual juce::Rectangle<int> screen() = 0;  // where the mouse can be at all
    virtual juce::Point<int> cursor() = 0;
    virtual Owner at (juce::Point<int>) = 0;
    virtual Owner keyboard() = 0;
    virtual void move (juce::Point<int>) = 0;
    virtual void button (int which, bool down) = 0;                // 0 left, 1 middle, 2 right, as in browsers
    virtual void wheel (int x, int y) = 0;                         // 120 is one notch
    virtual void key (int scanCode, bool extended, bool down) = 0;
    virtual void raise() = 0;                                      // brings the window to the front
    virtual void setPanel (void* nativeWindow) = 0;                // our own little window: not for the friend
    virtual std::vector<Popup> popups() = 0;                       // menus and separate windows of FL above the shown one, topmost first
    virtual juce::Image grab (juce::Rectangle<int>) = 0;

    static std::unique_ptr<Desk> create();
};

// The friend's hands. Nothing moves before the user has said yes in the plug-in, and only windows of FL can be touched:
// no other program, no file dialogs, no keys of the system. The user's own mouse always comes first.
class RemoteHands : private juce::Thread
{
public:
    enum class State { none, asked, given };
    explicit RemoteHands (std::unique_ptr<Desk>);
    ~RemoteHands() override;

    bool available() const { return desk->available(); }
    State getState() const { return state; }
    std::function<void()> onChange;             // any thread

    // ---- the user ----
    void allow();                               // answers yes to the friend who asked
    void stop();                                // no, or enough

    // ---- the page in the browser ----
    void ask (juce::int64 window, bool wholeScreen);
    void input (const juce::var&);              // ["m",x,y] ["d",button,x,y] ["u",button,x,y] ["w",x,y,right,down] ["k",name,down] ["f"] ["p"]
    void next() { waiting = false; }            // the last picture is on its way
    bool pull (juce::MemoryBlock&, bool& text); // something for the page

    Desk& getDesk() { return *desk; }
    static bool findKey (const juce::String& name, int& scanCode, bool& extended);

private:
    void run() override;
    void look();
    void releaseAll();
    void change (State, const char* why = "");
    void say (const char* why);
    void push (const juce::String&);
    juce::Point<int> place (int x, int y) const;
    bool follow (juce::Point<int> wanted);      // moves the mouse there if it may go there
    bool userIsBusy();

    std::unique_ptr<Desk> desk;
    std::atomic<State> state { State::none };
    std::atomic<bool> waiting { false };
    juce::CriticalSection lock;                 // everything below
    juce::Rectangle<int> area;
    std::set<int> buttons;
    std::set<juce::String> keys;
    juce::Point<int> last, shift;               // where the mouse was put; how far FL itself has moved it during a drag
    juce::Point<int> good;                      // the last place inside FL during a drag
    bool placed = false, afterDrag = false;
    juce::uint32 lastInput = 0, busyUntil = 0, saidAt = 0, sentAt = 0;
    juce::String said, shownList;
    std::map<juce::int64, juce::uint64> shown;  // popup, content
    juce::CriticalSection queueLock;
    std::deque<std::pair<bool, juce::MemoryBlock>> queue;
};
