#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

// The friend's window inside the plug-in: the web view of the system (WebView2 on Windows, WebKit on a Mac) with our own page.
class WatchView : public juce::Component
{
public:
    explicit WatchView (const juce::String& address);
    ~WatchView() override;

    static bool isAvailable();                  // Windows without the WebView2 component cannot do it
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<juce::Component> view;
};
