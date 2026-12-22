#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The plug-ins' light design: the same greys and fonts as the Aeth launcher.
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

    static VoxTheme aeth()   // the launcher's light grey
    {
        return { juce::Colour (0xffdedfdf), juce::Colour (0xfff1f2f2), juce::Colour (0xffe9eaea),
                 juce::Colour (0xff1c1d1c), juce::Colour (0xff555857), juce::Colour (0xffc3c6c5),
                 juce::Colour (0xff232524), juce::Colour (0xffc9cccb) };
    }
};

class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit VoxLookAndFeel (const VoxTheme& t);

    static juce::Font font (float height, bool bold = false, float kerning = 0.0f);
    static juce::Font display (float height);            // Inter Tight ExtraBold
    static juce::Font mono (float height);
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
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
