#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Paints the native title bar in the launcher's own grey where the system allows it
// (Windows 11, macOS). Elsewhere it does nothing.
void aethTintTitleBar (juce::Component& window, juce::Colour bar, juce::Colour text);
