#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

struct VoxTheme
{
    juce::Colour bgTop, bgBottom, panel, panelEdge, accent, accent2, text, textDim;

    static VoxTheme stutter()   // icy cyan / blue
    {
        return { juce::Colour (0xff07142a), juce::Colour (0xff02060f), juce::Colour (0xff0a1a33),
                 juce::Colour (0xff1d3d66), juce::Colour (0xff4fd2ff), juce::Colour (0xff1f7bff),
                 juce::Colour (0xffe6f6ff), juce::Colour (0xff7f9cbd) };
    }

    static VoxTheme riser()     // violet / pink
    {
        return { juce::Colour (0xff1a0b2e), juce::Colour (0xff07030d), juce::Colour (0xff1c0f30),
                 juce::Colour (0xff3e2566), juce::Colour (0xfff09cff), juce::Colour (0xff9b5cff),
                 juce::Colour (0xfff6eaff), juce::Colour (0xffa58cc4) };
    }
};

class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit VoxLookAndFeel (const VoxTheme& t);

    static juce::Font font (float height, bool bold = false, float kerning = 0.0f);

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;

    juce::Font getLabelFont (juce::Label&) override;

    const VoxTheme theme;
};
