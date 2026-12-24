#include "WatchView.h"
#include "VoxText.h"
#include "VoxLookAndFeel.h"

#if JUCE_WEB_BROWSER
#include <juce_gui_extra/juce_gui_extra.h>
#if JUCE_WINDOWS
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
#endif

// Browsers hold a moving picture back to make it look smooth, up to a tenth of a second when much of the window changes at once.
// Ours is to show every picture the moment it is there. Only WebView2 can be told so, and only while it is being created: through
// a variable that belongs to the whole DAW, so it is put back at once and other plug-ins never see it.
struct AtOnce
{
   #if JUCE_WINDOWS
    AtOnce()
    {
        std::vector<wchar_t> b (32768);
        const auto n = GetEnvironmentVariableW (name, b.data(), (DWORD) b.size());
        had = n > 0 && n < b.size();
        if (had) before = b.data();
        SetEnvironmentVariableW (name, (had ? before + L" " : std::wstring()).append (L"--force-fieldtrials=WebRTC-ForcePlayoutDelay/min_ms:0,max_ms:0/").c_str());
    }
    ~AtOnce() { SetEnvironmentVariableW (name, had ? before.c_str() : nullptr); }
    static constexpr const wchar_t* name = L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS";
    std::wstring before;
    bool had = false;
   #endif
};

static juce::WebBrowserComponent::Options options()
{
    using Options = juce::WebBrowserComponent::Options;
    auto o = Options{}.withKeepPageLoadedWhenBrowserIsHidden();
   #if JUCE_WINDOWS
    // the folder next to the DAW is not writable, so the view keeps its files with the other temporary ones
    o = o.withBackend (Options::Backend::webview2)
         .withWinWebView2Options (Options::WinWebView2{}.withStatusBarDisabled()
                                                        .withBackgroundColour (juce::Colour (0xffd3d5d4))
                                                        .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AethInviteView")));
   #endif
    return o;
}

struct OnlyOurPage : juce::WebBrowserComponent
{
    explicit OnlyOurPage (const juce::String& address) : WebBrowserComponent (options()), home (address.upToFirstOccurrenceOf ("?", false, false)) { goToURL (address); }
    bool pageAboutToLoad (const juce::String& url) override { return url.startsWith (home) || url == "about:blank"; }
    void newWindowAttemptingToLoad (const juce::String&) override {}
    const juce::String home;
};

bool WatchView::isAvailable() { [[maybe_unused]] AtOnce now; return juce::WebBrowserComponent::areOptionsSupported (options()); }
WatchView::WatchView (const juce::String& address)
{
    if (! isAvailable()) return;
    [[maybe_unused]] AtOnce now;
    view = std::make_unique<OnlyOurPage> (address);
    addAndMakeVisible (*view);
}
#else
bool WatchView::isAvailable() { return false; }
WatchView::WatchView (const juce::String&) {}
#endif

WatchView::~WatchView() = default;

void WatchView::resized() { if (view != nullptr) view->setBounds (getLocalBounds()); }

void WatchView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xffd3d5d4));
    if (view != nullptr) return;
    static const VoxText text { "This computer lacks the component that shows web pages inside programs (WebView2). Press \"Open in browser\" above: the picture and the sound will be there.",
                                "На этом компьютере нет компонента, который показывает страницы внутри программ (WebView2). Нажми сверху «Открыть в браузере»: картинка и звук будут там." };
    g.setColour (juce::Colour (0xff141514));
    g.setFont (VoxLookAndFeel::font (15.5f));
    g.drawFittedText (text.get(), getLocalBounds().withSizeKeepingCentre (juce::jmin (520, getWidth() - 40), 120), juce::Justification::centred, 5, 1.0f);
}
