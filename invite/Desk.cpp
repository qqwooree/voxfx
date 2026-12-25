#include "RemoteHands.h"

#if JUCE_WINDOWS
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#pragma comment (lib, "dwmapi.lib")
#pragma comment (lib, "user32.lib")
#pragma comment (lib, "gdi32.lib")

namespace
{
// All places in real pixels, whatever the DAW has told Windows about itself.
struct RealPixels
{
    using Set = HANDLE (WINAPI*) (HANDLE);
    static Set find() { static const auto f = (Set) (void*) GetProcAddress (GetModuleHandleW (L"user32.dll"), "SetThreadDpiAwarenessContext"); return f; }
    RealPixels() { if (find() != nullptr) before = find() ((HANDLE) -4); if (before == nullptr && find() != nullptr) before = find() ((HANDLE) -3); }
    ~RealPixels() { if (before != nullptr) find() (before); }
    HANDLE before = nullptr;
};

const wchar_t* const panelMark = L"AethInvitePanel";

struct WindowsDesk : Desk
{
    static bool mine (HWND w) { DWORD pid = 0; GetWindowThreadProcessId (w, &pid); return pid == GetCurrentProcessId(); }
    static juce::Rectangle<int> toJuce (RECT r) { return juce::Rectangle<int>::leftTopRightBottom (r.left, r.top, r.right, r.bottom); }
    static juce::Rectangle<int> frame (HWND w)                     // without the invisible border, just as browsers capture it
    {
        RECT r {};
        if (FAILED (DwmGetWindowAttribute (w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof (r)))) GetWindowRect (w, &r);
        return toJuce (r);
    }
    static bool visible (HWND w)
    {
        DWORD cloaked = 0;
        DwmGetWindowAttribute (w, DWMWA_CLOAKED, &cloaked, sizeof (cloaked));
        return IsWindowVisible (w) && ! IsIconic (w) && cloaked == 0;
    }
    static bool hasClass (HWND w, const wchar_t* name) { wchar_t c[64] {}; GetClassNameW (w, c, 63); return lstrcmpiW (c, name) == 0; }
    static Owner ownerOf (HWND w)
    {
        if (w == nullptr) return Owner::other;
        const HWND root = GetAncestor (w, GA_ROOT);
        const HWND top = root != nullptr ? root : w;
        if (GetPropW (top, panelMark) != nullptr) return Owner::other;
        const HWND owner = GetAncestor (top, GA_ROOTOWNER);        // a bridged plug-in lives in a helper program, but its window belongs to FL
        if (! mine (top) && ! (owner != nullptr && mine (owner))) return Owner::other;
        return hasClass (top, L"#32770") ? Owner::dialog : Owner::fl;
    }
    static HWND mainWindow()
    {
        struct Best { HWND w = nullptr; juce::int64 size = 0; } best;
        EnumWindows ([] (HWND w, LPARAM p) -> BOOL
        {
            auto& b = *reinterpret_cast<Best*> (p);
            if (mine (w) && IsWindowVisible (w) && GetPropW (w, panelMark) == nullptr)
            {
                RECT r {};
                GetWindowRect (w, &r);
                const auto size = (juce::int64) (r.right - r.left) * (r.bottom - r.top);
                if (size > b.size) b = { w, size };
            }
            return TRUE;
        }, (LPARAM) &best);
        return best.w;
    }

    bool available() const override { return true; }
    bool attach (juce::int64 window, bool wholeScreen) override
    {
        const RealPixels rp;
        const auto w = (HWND) (juce::pointer_sized_int) window;
        whole = wholeScreen;
        if (! whole && w != nullptr)
        {
            if (! IsWindow (w) || ! mine (w)) return false;
            target = GetAncestor (w, GA_ROOT);
        }
        else target = mainWindow();
        return target != nullptr;
    }
    juce::Rectangle<int> area() override
    {
        const RealPixels rp;
        if (! IsWindow (target) || IsIconic (target)) return {};
        if (! whole) return frame (target);
        MONITORINFO m {};
        m.cbSize = sizeof (m);
        GetMonitorInfoW (MonitorFromWindow (target, MONITOR_DEFAULTTONEAREST), &m);
        return toJuce (m.rcMonitor);
    }
    juce::Rectangle<int> screen() override { const RealPixels rp; return { GetSystemMetrics (SM_XVIRTUALSCREEN), GetSystemMetrics (SM_YVIRTUALSCREEN), GetSystemMetrics (SM_CXVIRTUALSCREEN), GetSystemMetrics (SM_CYVIRTUALSCREEN) }; }
    juce::Point<int> cursor() override { const RealPixels rp; POINT p {}; GetCursorPos (&p); return { (int) p.x, (int) p.y }; }
    Owner at (juce::Point<int> p) override { const RealPixels rp; return ownerOf (WindowFromPoint ({ p.x, p.y })); }
    Owner keyboard() override { return ownerOf (GetForegroundWindow()); }

    static void send (INPUT& i) { SendInput (1, &i, sizeof (INPUT)); }
    static void mouse (DWORD flags, LONG x = 0, LONG y = 0, int data = 0)
    {
        INPUT i {};
        i.type = INPUT_MOUSE;
        i.mi.dx = x;
        i.mi.dy = y;
        i.mi.mouseData = (DWORD) data;
        i.mi.dwFlags = flags;
        send (i);
    }
    void move (juce::Point<int> p) override
    {
        const RealPixels rp;
        const auto scaled = [] (int v, int from, int size) { return (LONG) (((juce::int64) (v - from) * 65536 + size - 1) / juce::jmax (1, size)); };   // Windows rounds down
        mouse (MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK, scaled (p.x, GetSystemMetrics (SM_XVIRTUALSCREEN), GetSystemMetrics (SM_CXVIRTUALSCREEN)),
               scaled (p.y, GetSystemMetrics (SM_YVIRTUALSCREEN), GetSystemMetrics (SM_CYVIRTUALSCREEN)));
    }
    void button (int which, bool down) override
    {
        if (which != 1 && GetSystemMetrics (SM_SWAPBUTTON) != 0) which = 2 - which;
        mouse (which == 0 ? (down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP) : which == 1 ? (down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP) : (down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP));
    }
    void wheel (int x, int y) override
    {
        if (y != 0) mouse (MOUSEEVENTF_WHEEL, 0, 0, y);
        if (x != 0) mouse (MOUSEEVENTF_HWHEEL, 0, 0, x);
    }
    void key (int scanCode, bool extended, bool down) override
    {
        INPUT i {};
        i.type = INPUT_KEYBOARD;
        i.ki.wScan = (WORD) scanCode;
        i.ki.dwFlags = KEYEVENTF_SCANCODE | (extended ? KEYEVENTF_EXTENDEDKEY : 0u) | (down ? 0u : KEYEVENTF_KEYUP);
        send (i);
    }
    void raise() override { if (IsWindow (target)) SetForegroundWindow (target); }
    void setPanel (void* w) override { if (w != nullptr) SetPropW ((HWND) w, panelMark, (HANDLE) 1); }

    std::vector<Popup> popups() override
    {
        std::vector<Popup> found;
        if (whole || ! IsWindow (target)) return found;           // the whole screen shows them anyway
        const RealPixels rp;
        struct All { HWND target; std::vector<Popup>& found; std::vector<juce::Rectangle<int>> strangers; } all { target, found, {} };
        EnumWindows ([] (HWND w, LPARAM p) -> BOOL                 // from the topmost down
        {
            auto& a = *reinterpret_cast<All*> (p);
            if (w == a.target) return FALSE;
            if (! visible (w)) return TRUE;
            const auto r = frame (w);
            if (r.getWidth() < 4 || r.getHeight() < 4) return TRUE;
            const auto owner = ownerOf (w);
            const auto style = GetWindowLongPtrW (w, GWL_EXSTYLE);
            if ((style & WS_EX_TRANSPARENT) != 0 || hasClass (w, L"SysShadow")) return TRUE;
            if (owner == Owner::other) { a.strangers.push_back (r); return TRUE; }
            Popup f;
            f.id = (juce::int64) (juce::pointer_sized_int) w;
            f.area = r;
            f.dialog = owner == Owner::dialog;
            for (auto& s : a.strangers) f.covered = f.covered || s.intersects (r);      // somebody else's window must not get into the picture
            if (a.found.size() < 12) a.found.push_back (f);
            return TRUE;
        }, (LPARAM) &all);
        return found;
    }
    juce::Image grab (juce::Rectangle<int> r) override
    {
        const RealPixels rp;
        const int w = r.getWidth(), h = r.getHeight();
        BITMAPINFO info {};
        info.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        const HDC from = GetDC (nullptr);
        const HDC to = CreateCompatibleDC (from);
        const HBITMAP map = CreateDIBSection (from, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        juce::Image image;
        if (map != nullptr && bits != nullptr)
        {
            const auto old = SelectObject (to, map);
            if (BitBlt (to, 0, 0, w, h, from, r.getX(), r.getY(), SRCCOPY))
            {
                GdiFlush();
                image = juce::Image (juce::Image::RGB, w, h, false, juce::SoftwareImageType());
                juce::Image::BitmapData d (image, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < h; ++y)
                {
                    const auto* s = static_cast<const juce::uint8*> (bits) + (size_t) y * (size_t) w * 4;
                    auto* o = d.getLinePointer (y);
                    for (int x = 0; x < w; ++x, s += 4, o += d.pixelStride) reinterpret_cast<juce::PixelRGB*> (o)->setARGB (255, s[2], s[1], s[0]);
                }
            }
            SelectObject (to, old);
        }
        if (map != nullptr) DeleteObject (map);
        DeleteDC (to);
        ReleaseDC (nullptr, from);
        return image;
    }

    std::atomic<HWND> target { nullptr };
    std::atomic<bool> whole { false };
};
}

std::unique_ptr<Desk> Desk::create() { return std::make_unique<WindowsDesk>(); }

#else
// On the Mac the friend can watch and also control others, but nobody controls a Mac yet
namespace
{
struct NoDesk : Desk
{
    bool available() const override { return false; }
    bool attach (juce::int64, bool) override { return false; }
    juce::Rectangle<int> area() override { return {}; }
    juce::Rectangle<int> screen() override { return {}; }
    juce::Point<int> cursor() override { return {}; }
    Owner at (juce::Point<int>) override { return Owner::other; }
    Owner keyboard() override { return Owner::other; }
    void move (juce::Point<int>) override {}
    void button (int, bool) override {}
    void wheel (int, int) override {}
    void key (int, bool, bool) override {}
    void raise() override {}
    void setPanel (void*) override {}
    std::vector<Popup> popups() override { return {}; }
    juce::Image grab (juce::Rectangle<int>) override { return {}; }
};
}
std::unique_ptr<Desk> Desk::create() { return std::make_unique<NoDesk>(); }
#endif
