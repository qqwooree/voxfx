#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Monochrome "paper" design shared by the plug-ins and the Aeth launcher.
struct VoxTheme
{
    juce::Colour bg;        // window background
    juce::Colour panel;     // raised surfaces
    juce::Colour band;      // control band
    juce::Colour ink;       // main dark colour (text, filled buttons, dark knobs)
    juce::Colour inkSoft;   // secondary text
    juce::Colour line;      // hairlines / borders
    juce::Colour waveBg;    // waveform display background
    juce::Colour waveFg;    // waveform colour

    static VoxTheme paper()
    {
        return { juce::Colour (0xffefeae2), juce::Colour (0xfff5f1eb), juce::Colour (0xffe6e0d7),
                 juce::Colour (0xff1d1d1b), juce::Colour (0xff66625b), juce::Colour (0xffcdc6bb),
                 juce::Colour (0xff262826), juce::Colour (0xffc8c6c0) };
    }

    static VoxTheme mist()   // cooler grey for the launcher
    {
        return { juce::Colour (0xffe9e9e8), juce::Colour (0xfff2f2f1), juce::Colour (0xffdfdfdd),
                 juce::Colour (0xff1b1b1b), juce::Colour (0xff5f5f5d), juce::Colour (0xffc9c9c6),
                 juce::Colour (0xff2a2a2a), juce::Colour (0xffcfcfcc) };
    }
};

class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit VoxLookAndFeel (const VoxTheme& t);

    static juce::Font font (float height, bool bold = false, float kerning = 0.0f);
    static juce::Font mono (float height);
    static void drawIcon (juce::Graphics&, const juce::String& name, juce::Rectangle<float> area, juce::Colour);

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

    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;

    const VoxTheme theme;
};

// Button properties understood by the look and feel:
//   "primary" (bool) – dark filled button
//   "link"    (bool) – text only, no frame
//   "tab"     (bool) – flat tab, dark when toggled on
//   "icon"    (string) – "power", "gear", "play", "more", "search" icon drawn instead of / before the text
//   "align"   ("left") – left aligned text (sidebar items)
//   "off"     (bool) – dimmed icon/text (e.g. bypassed power button)
// Slider property:
//   "dark" (bool) – black knob (hero control)
