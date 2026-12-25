// A computer of paper for the tests of the remote control: notes what would have been pressed.
#pragma once
#include "RemoteHands.h"
#include <iostream>

struct PaperDesk : Desk
{
    bool available() const override { return works; }
    bool attach (juce::int64, bool) override { return isFl; }
    juce::Rectangle<int> area() override { return shown; }
    juce::Rectangle<int> screen() override { return { 0, 0, 1920, 1080 }; }
    juce::Point<int> cursor() override { return mouse; }
    Owner at (juce::Point<int> p) override { return stranger.contains (p) ? Owner::other : file.contains (p) ? Owner::dialog : shown.expanded (50).contains (p) ? Owner::fl : Owner::other; }
    Owner keyboard() override { return front; }
    void move (juce::Point<int> p) override { mouse = p; note ("m " + juce::String (p.x) + " " + juce::String (p.y)); if (knob && down > 0) { turned += p - hold; mouse = hold; } }
    void button (int b, bool d) override { down += d ? 1 : -1; hold = mouse; note (juce::String (d ? "d " : "u ") + juce::String (b)); }
    void wheel (int x, int y) override { note ("w " + juce::String (x) + " " + juce::String (y)); }
    void key (int c, bool e, bool d) override { note ("k " + juce::String (c) + (e ? "e" : "") + (d ? " 1" : " 0")); }
    void raise() override { note ("raise"); }
    void setPanel (void*) override {}
    std::vector<Popup> popups() override { return menus; }
    juce::Image grab (juce::Rectangle<int> r) override { juce::Image i (juce::Image::RGB, r.getWidth(), r.getHeight(), true, juce::SoftwareImageType()); juce::Graphics (i).fillAll (menuColour); return i; }

    void note (const juce::String& s) { const juce::ScopedLock sl (lock); all.add (s); if (loud) std::cout << "HAND " << s << std::endl; }
    juce::String take() { const juce::ScopedLock sl (lock); const auto s = all.joinIntoString (", "); all.clear(); return s; }

    bool works = true, isFl = true, knob = false, loud = false;
    juce::Rectangle<int> shown { 100, 50, 1280, 720 }, stranger, file;
    juce::Point<int> mouse, hold, turned;
    Owner front = Owner::fl;
    std::vector<Popup> menus;
    juce::Colour menuColour { juce::Colours::orange };
    int down = 0;
    juce::StringArray all;
    juce::CriticalSection lock;
};

template <typename Check>
void testHands (Check&& check)
{
    auto owned = std::make_unique<PaperDesk>();
    auto& d = *owned;
    RemoteHands h (std::move (owned));
    using State = RemoteHands::State;
    const auto in = [&h] (const char* text) { h.input (juce::JSON::parse (juce::String (text))); };
    const auto said = [&h] { juce::String s; juce::MemoryBlock b; bool text; while (h.pull (b, text)) if (text) s << b.toString(); return s; };
    const auto expect = [&] (const juce::String& wanted, const char* what) { const auto got = d.take(); check (got == wanted, juce::String (what) + (got == wanted ? "" : ": " + got + " instead of " + wanted)); };

    in ("[\"d\",0,100,100]");
    h.allow();
    in ("[\"k\",\"KeyA\",1]");
    expect ("", "hands: nothing happens before the friend asks and the user agrees");
    d.isFl = false;
    h.ask (5, false);
    check (h.getState() == State::none && said().contains ("window"), "hands: only a window of FL can be controlled");
    d.isFl = true;
    h.ask (5, false);
    in ("[\"d\",0,100,100]");
    expect ("", "hands: asking is not enough");
    check (h.getState() == State::asked, "hands: asked");
    h.stop();
    check (h.getState() == State::none && said().contains ("refused"), "hands: the user says no");
    h.ask (5, false);
    h.allow();
    expect ("raise", "hands: allowed, FL comes to the front");

    in ("[\"m\",32768,32768]");
    in ("[\"d\",0,32768,32768]");
    in ("[\"m\",49152,32768]");
    in ("[\"u\",0,49152,16384]");
    expect ("m 740 410, m 740 410, d 0, m 1060 410, m 1060 230, u 0", "hands: point, press, drag, let go");
    d.knob = true;                                                 // FL holds the mouse in place while a knob is turned
    in ("[\"m\",32768,32768]");
    in ("[\"d\",0,32768,32768]");
    for (int i = 1; i <= 20; ++i) in (("[\"m\",32768," + juce::String (32768 - i * 455) + "]").toRawUTF8());
    in ("[\"u\",0,32768,23668]");
    check (d.turned.y <= -98 && d.turned.y >= -102 && d.turned.x == 0, "hands: a knob turns exactly as far as the friend moves: " + juce::String (d.turned.y) + " of -100");
    d.mouse = { 300, 300 };                                        // and puts it back when the knob is let go
    d.take();
    in ("[\"m\",32768,32768]");
    expect ("m 740 410", "hands: after a knob the friend goes on at once");
    d.knob = false;
    in ("[\"d\",0,32768,32768]");
    in ("[\"m\",32768,-60000]");
    in ("[\"m\",32768,32768]");
    in ("[\"u\",0,32768,32768]");
    expect ("m 740 410, d 0, m 740 0, m 740 410, m 740 410, u 0", "hands: a drag may touch the edge of the screen and comes back");

    d.stranger = { 700, 300, 200, 200 };
    in ("[\"m\",32768,32768]");
    in ("[\"d\",0,32768,32768]");
    in ("[\"w\",32768,32768,0,120]");
    check (d.take().isEmpty() && said().contains ("covered"), "hands: another program's window cannot be touched");
    in ("[\"m\",3277,3277]");
    in ("[\"d\",0,3277,3277]");
    in ("[\"m\",32768,32768]");
    in ("[\"u\",0,32768,32768]");
    expect ("m 164 86, m 164 86, d 0, m 740 410, m 740 410, m 164 86, u 0", "hands: nor can anything be dropped on it");
    d.stranger = {};
    d.file = { 700, 300, 200, 200 };
    in ("[\"d\",0,32768,32768]");
    check (d.take().isEmpty() && said().contains ("dialog"), "hands: file dialogs are for the user alone");
    d.front = Desk::Owner::dialog;
    in ("[\"k\",\"KeyA\",1]");
    in ("[\"k\",\"Enter\",1]");
    in ("[\"k\",\"Escape\",1]");
    in ("[\"k\",\"Escape\",0]");
    expect ("k 1 1, k 1 0", "hands: in a dialog only Escape works");
    d.front = Desk::Owner::other;
    in ("[\"k\",\"KeyA\",1]");
    expect ("", "hands: no typing into other programs");
    d.front = Desk::Owner::fl;
    d.file = {};

    in ("[\"k\",\"ControlLeft\",1]");
    in ("[\"k\",\"Escape\",1]");
    in ("[\"k\",\"KeyZ\",1]");
    in ("[\"k\",\"KeyZ\",0]");
    in ("[\"k\",\"ControlLeft\",0]");
    in ("[\"k\",\"AltLeft\",1]");
    in ("[\"k\",\"F4\",1]");
    in ("[\"k\",\"Tab\",1]");
    in ("[\"k\",\"AltLeft\",0]");
    in ("[\"k\",\"MetaLeft\",1]");
    in ("[\"k\",\"PrintScreen\",1]");
    in ("[\"k\",\"ArrowUp\",1]");
    in ("[\"k\",\"ArrowUp\",0]");
    expect ("k 29 1, k 44 1, k 44 0, k 29 0, k 56 1, k 56 0, k 72e 1, k 72e 0", "hands: keys of FL yes, keys of Windows no");
    in ("[\"w\",6554,6554,0,-240]");
    expect ("m 228 122, w 0 -240", "hands: the wheel");

    in ("[\"m\",6554,6554]");
    d.take();
    d.mouse = { 900, 500 };                                        // the user moves the mouse
    in ("[\"m\",6554,6554]");
    in ("[\"d\",0,6554,6554]");
    check (d.take().isEmpty() && said().contains ("user"), "hands: the user's own mouse comes first");
    juce::Thread::sleep (500);
    in ("[\"d\",0,6554,6554]");
    in ("[\"k\",\"ShiftLeft\",1]");
    expect ("m 228 122, d 0, k 42 1", "hands: a moment later the friend goes on");
    juce::Thread::sleep (1700);
    check (d.take() == "u 0, k 42 0", "hands: the connection hangs, nothing stays pressed");
    in ("[\"d\",2,6554,6554]");
    in ("[\"k\",\"KeyQ\",1]");
    d.take();
    h.stop();
    expect ("u 2, k 16 0", "hands: taken back, everything is let go");
    in ("[\"m\",6554,6554]");
    in ("[\"d\",0,6554,6554]");
    expect ("", "hands: and nothing works any more");
    said();

    h.ask (5, false);
    h.allow();
    d.menus = { { 77, { 420, 230, 160, 240 }, false, false }, { 78, { 10, 10, 50, 50 }, false, true }, { 79, { 10, 10, 50, 50 }, true, false } };
    int images = 0;
    juce::String text;
    const auto collect = [&] (int ms) { for (int i = 0; i < ms / 10; ++i) { juce::Thread::sleep (10); juce::MemoryBlock b; bool t; while (h.pull (b, t)) if (t) text << b.toString(); else { ++images; h.next(); check (juce::ByteOrder::littleEndianInt64 (b.getData()) == 77 && juce::JPEGImageFormat::loadFrom (static_cast<const char*> (b.getData()) + 8, b.getSize() - 8).getWidth() == 160, "hands: the menu comes as a picture"); } } };
    collect (300);
    check (images == 1 && text.contains ("[77,16384,16384,8192,21845,0]") && text.contains ("[79,"), "hands: a menu is sent once, covered windows and dialogs only as a place " + juce::String (images));
    d.menuColour = juce::Colours::green;
    collect (200);
    check (images == 2, "hands: and again when it changes");
    d.menus.clear();
    text.clear();
    collect (150);
    check (text.contains ("\"wins\":[]"), "hands: the menu closes");
    d.take();
}
