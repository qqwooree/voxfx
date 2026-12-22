#include "WindowChrome.h"

#if JUCE_WINDOWS
 #include <windows.h>

void aethTintTitleBar (juce::Component& window, juce::Colour bar, juce::Colour text)
{
    auto hwnd = (HWND) window.getWindowHandle();
    auto lib = LoadLibraryW (L"dwmapi.dll");
    if (hwnd == nullptr || lib == nullptr) return;
    using SetAttribute = HRESULT (WINAPI*) (HWND, DWORD, LPCVOID, DWORD);
    if (auto set = (SetAttribute) (void*) GetProcAddress (lib, "DwmSetWindowAttribute"))
    {
        auto ref = [] (juce::Colour c) { return (COLORREF) RGB (c.getRed(), c.getGreen(), c.getBlue()); };
        const COLORREF b = ref (bar), t = ref (text);
        set (hwnd, 35, &b, sizeof (b));     // DWMWA_CAPTION_COLOR (Windows 11; older systems ignore it)
        set (hwnd, 36, &t, sizeof (t));     // DWMWA_TEXT_COLOR
    }
    FreeLibrary (lib);
}

#elif ! JUCE_MAC
void aethTintTitleBar (juce::Component&, juce::Colour, juce::Colour) {}
#endif
