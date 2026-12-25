#include "RemoteHands.h"

using Owner = Desk::Owner;

RemoteHands::RemoteHands (std::unique_ptr<Desk> d) : juce::Thread ("Aeth Invite hands"), desk (std::move (d)) {}

RemoteHands::~RemoteHands()
{
    onChange = nullptr;
    stop();
    stopThread (3000);
}

//==============================================================================
void RemoteHands::push (const juce::String& text)
{
    const juce::ScopedLock sl (queueLock);
    if (queue.size() < 200) queue.push_back ({ true, juce::MemoryBlock (text.toRawUTF8(), text.getNumBytesAsUTF8()) });
}

bool RemoteHands::pull (juce::MemoryBlock& out, bool& text)
{
    const juce::ScopedLock sl (queueLock);
    if (queue.empty()) return false;
    text = queue.front().first;
    out = std::move (queue.front().second);
    queue.pop_front();
    return true;
}

void RemoteHands::change (State s, const char* why)
{
    state = s;
    push ("{\"hands\":\"" + juce::String (s == State::given ? "given" : s == State::asked ? "asked" : "none") + "\",\"why\":\"" + why + "\"}");
    if (onChange != nullptr) onChange();
}

void RemoteHands::say (const char* why)                            // not more often than the friend can read
{
    const auto now = juce::Time::getMillisecondCounter();
    if (said == why && now - saidAt < 1500) return;
    said = why;
    saidAt = now;
    push ("{\"why\":\"" + juce::String (why) + "\"}");
}

void RemoteHands::ask (juce::int64 window, bool wholeScreen)
{
    const juce::ScopedLock sl (lock);
    if (state == State::given) return;
    if (! desk->available()) return change (State::none, "system");
    if (! desk->attach (window, wholeScreen)) return change (State::none, "window");
    change (State::asked);
}

void RemoteHands::allow()
{
    {
        const juce::ScopedLock sl (lock);
        if (state != State::asked) return;
        area = desk->area();
        placed = afterDrag = false;
        shift = {};
        busyUntil = 0;
        said.clear();
        shownList.clear();
        shown.clear();
        waiting = false;
        lastInput = juce::Time::getMillisecondCounter();
        change (State::given);
    }
    desk->raise();
    stopThread (2000);                                             // one from an earlier time may be on its way out
    startThread();
}

void RemoteHands::stop()
{
    {
        const juce::ScopedLock sl (lock);
        if (state == State::none) return;
        releaseAll();
        change (State::none, state == State::asked ? "refused" : "ended");
    }
    signalThreadShouldExit();                                      // ends by itself; allow() waits for it
    notify();
}

void RemoteHands::releaseAll()
{
    if (! buttons.empty() && desk->at (desk->cursor()) != Owner::fl) desk->move (good);
    for (int b : buttons) desk->button (b, false);
    for (auto& k : keys)
    {
        int code;
        bool extended;
        if (findKey (k, code, extended)) desk->key (code, extended, false);
    }
    buttons.clear();
    keys.clear();
}

//==============================================================================
juce::Point<int> RemoteHands::place (int x, int y) const
{
    return { area.getX() + juce::roundToInt ((double) x * area.getWidth() / 65536.0), area.getY() + juce::roundToInt ((double) y * area.getHeight() / 65536.0) };
}

// The mouse is not where it was put: the user has moved it, so the friend waits a moment.
bool RemoteHands::userIsBusy()
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto where = desk->cursor();
    if (placed && buttons.empty() && where.getDistanceFrom (last) > 2)
    {
        if (! afterDrag) busyUntil = now + 450;                    // after a drag FL itself puts it back
        last = where;
    }
    if (buttons.empty()) afterDrag = false;
    if ((int) (busyUntil - now) <= 0 || busyUntil == 0) return false;
    say ("user");
    return true;
}

bool RemoteHands::follow (juce::Point<int> wanted)
{
    const bool drag = ! buttons.empty();
    if (drag && placed) shift += desk->cursor() - last;            // FL holds the mouse in place while a knob is turned: go on from there
    const auto to = desk->screen().getConstrainedPoint (wanted + shift);
    const auto owner = desk->at (to);
    if (owner == Owner::fl) good = to;
    else if (! drag)                                               // a drag may leave the window, FL holds on to the mouse; see "u"
    {
        say (owner == Owner::dialog ? "dialog" : "covered");
        return false;
    }
    desk->move (to);
    last = to;
    placed = true;
    return true;
}

void RemoteHands::input (const juce::var& message)
{
    const auto* m = message.getArray();
    if (m == nullptr || m->isEmpty()) return;
    const juce::ScopedLock sl (lock);
    if (state != State::given) return;
    lastInput = juce::Time::getMillisecondCounter();
    const auto what = m->getReference (0).toString();
    const auto number = [m] (int i) { return i < m->size() ? juce::jlimit (-200000, 200000, (int) m->getReference (i)) : 0; };
    if (what == "p") return;                                       // still there
    if (what == "f") return releaseAll();                          // the friend's window has lost the keyboard

    if (what == "k")
    {
        const auto name = m->size() > 1 ? m->getReference (1).toString() : juce::String();
        const bool down = m->size() > 2 && (bool) m->getReference (2);
        int code;
        bool extended;
        if (! findKey (name, code, extended)) return;
        if (! down)
        {
            if (keys.erase (name) > 0) desk->key (code, extended, false);
            return;
        }
        const auto held = [this] (const char* a, const char* b) { return keys.count (a) + keys.count (b) > 0; };
        const bool alt = held ("AltLeft", "AltRight"), control = held ("ControlLeft", "ControlRight");
        if ((alt && (name == "Tab" || name == "Escape" || name == "F4" || name == "Space")) || (control && name == "Escape")) return;   // keys of Windows, not of FL
        const auto owner = desk->keyboard();
        if (owner != Owner::fl && ! (owner == Owner::dialog && name == "Escape")) return say (owner == Owner::dialog ? "dialog" : "covered");
        keys.insert (name);
        desk->key (code, extended, true);
        return;
    }

    area = desk->area();
    if (area.isEmpty()) return say ("minimised");
    if (what == "m")
    {
        if (! userIsBusy()) follow (place (number (1), number (2)));
    }
    else if (what == "d" || what == "u")
    {
        const int which = number (1);
        if (which < 0 || which > 2) return;
        const auto to = place (number (2), number (3));
        if (what == "u")
        {
            if (buttons.count (which) == 0) return;
            follow (to);
            if (desk->at (desk->cursor()) != Owner::fl) desk->move (good);     // nothing is dropped on another program
            desk->button (which, false);
            buttons.erase (which);
            afterDrag = true;
            if (buttons.empty()) shift = {};
            last = desk->cursor();
        }
        else if (buttons.count (which) == 0 && ! userIsBusy() && follow (to))
        {
            desk->button (which, true);
            buttons.insert (which);
        }
    }
    else if (what == "w")
    {
        if (! userIsBusy() && follow (place (number (1), number (2)))) desk->wheel (juce::jlimit (-1200, 1200, number (3)), juce::jlimit (-1200, 1200, number (4)));
    }
}

//==============================================================================
void RemoteHands::run()
{
    while (! threadShouldExit())
    {
        {
            const juce::ScopedLock sl (lock);
            if (state != State::given) return;
            // the connection hangs: nothing may stay pressed
            if (juce::Time::getMillisecondCounter() - lastInput > 1500 && ! (buttons.empty() && keys.empty())) releaseAll();
        }
        look();
        wait (35);
    }
}

// The browser shows one window only. Menus and separate windows of FL are windows of their own, so they are sent as pictures.
void RemoteHands::look()
{
    const auto all = desk->popups();
    const auto whole = desk->area();
    if (whole.isEmpty()) return;
    juce::String list;
    std::set<juce::int64> now;
    for (auto& p : all)
    {
        now.insert (p.id);
        const auto part = [] (int v, int size) { return juce::roundToInt (v * 65536.0 / size); };
        list << (list.isEmpty() ? "" : ",") << "[" << p.id << "," << part (p.area.getX() - whole.getX(), whole.getWidth()) << "," << part (p.area.getY() - whole.getY(), whole.getHeight())
             << "," << part (p.area.getWidth(), whole.getWidth()) << "," << part (p.area.getHeight(), whole.getHeight()) << "," << (p.dialog ? 1 : 0) << "]";
    }
    if (list != shownList)
    {
        shownList = list;
        push ("{\"wins\":[" + list + "]}");
    }
    for (auto i = shown.begin(); i != shown.end();) i = now.count (i->first) > 0 ? std::next (i) : shown.erase (i);
    if (waiting && juce::Time::getMillisecondCounter() - sentAt < 3000) return;
    for (auto& p : all)
    {
        if (p.dialog || p.covered || p.area.getWidth() > 5000 || p.area.getHeight() > 4000) continue;
        const auto image = desk->grab (p.area);
        if (! image.isValid()) continue;
        juce::uint64 content = 1469598103934665603ull;
        {
            const juce::Image::BitmapData d (image, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < d.height; ++y)
                for (int x = 0; x + 8 <= d.width * d.pixelStride; x += 8)
                {
                    juce::uint64 v;
                    std::memcpy (&v, d.getLinePointer (y) + x, 8);
                    content = (content ^ v) * 1099511628211ull;
                }
        }
        const auto known = shown.find (p.id);
        if (known != shown.end() && known->second == content) continue;
        juce::MemoryOutputStream out;
        out.writeInt64 (p.id);
        juce::JPEGImageFormat jpeg;
        jpeg.setQuality (0.88f);
        if (! jpeg.writeImageToStream (image, out)) continue;
        shown[p.id] = content;
        waiting = true;
        sentAt = juce::Time::getMillisecondCounter();
        const juce::ScopedLock sl (queueLock);
        queue.push_back ({ false, out.getMemoryBlock() });
        return;                                                    // one at a time: the next one when this one is on its way
    }
}

//==============================================================================
// The names browsers give to the keys, by their place on the keyboard. What is not here cannot be pressed (Windows key, Print Screen, media keys).
bool RemoteHands::findKey (const juce::String& name, int& code, bool& extended)
{
    static const std::map<juce::String, int> all = []
    {
        std::map<juce::String, int> k;
        const auto row = [&k] (int from, const char* names) { for (auto& n : juce::StringArray::fromTokens (names, " ", {})) k[n] = from++; };
        row (0x01, "Escape Digit1 Digit2 Digit3 Digit4 Digit5 Digit6 Digit7 Digit8 Digit9 Digit0 Minus Equal Backspace Tab");
        row (0x10, "KeyQ KeyW KeyE KeyR KeyT KeyY KeyU KeyI KeyO KeyP BracketLeft BracketRight Enter ControlLeft");
        row (0x1e, "KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon Quote Backquote ShiftLeft Backslash");
        row (0x2c, "KeyZ KeyX KeyC KeyV KeyB KeyN KeyM Comma Period Slash ShiftRight NumpadMultiply AltLeft Space CapsLock");
        row (0x3b, "F1 F2 F3 F4 F5 F6 F7 F8 F9 F10");
        row (0x47, "Numpad7 Numpad8 Numpad9 NumpadSubtract Numpad4 Numpad5 Numpad6 NumpadAdd Numpad1 Numpad2 Numpad3 Numpad0 NumpadDecimal");
        row (0x56, "IntlBackslash F11 F12");
        const std::pair<const char*, int> far[] { { "NumpadEnter", 0x1c }, { "ControlRight", 0x1d }, { "NumpadDivide", 0x35 }, { "AltRight", 0x38 }, { "Home", 0x47 }, { "ArrowUp", 0x48 }, { "PageUp", 0x49 },
                                                  { "ArrowLeft", 0x4b }, { "ArrowRight", 0x4d }, { "End", 0x4f }, { "ArrowDown", 0x50 }, { "PageDown", 0x51 }, { "Insert", 0x52 }, { "Delete", 0x53 } };
        for (auto& f : far) k[f.first] = f.second | 0x100;
        return k;
    }();
    const auto i = all.find (name);
    if (i == all.end()) return false;
    code = i->second & 0xff;
    extended = i->second > 0xff;
    return true;
}
