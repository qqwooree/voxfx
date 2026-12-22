#include "WindowChrome.h"
#import <Cocoa/Cocoa.h>

void aethTintTitleBar (juce::Component& window, juce::Colour bar, juce::Colour)
{
    auto* view = (NSView*) window.getWindowHandle();
    NSWindow* w = [view window];
    if (w == nil) return;
    [w setAppearance: [NSAppearance appearanceNamed: NSAppearanceNameAqua]];
    [w setTitlebarAppearsTransparent: YES];
    [w setBackgroundColor: [NSColor colorWithSRGBRed: bar.getFloatRed() green: bar.getFloatGreen() blue: bar.getFloatBlue() alpha: 1.0]];
}
