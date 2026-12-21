#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Dark Aeth design: palette, embedded fonts, the circle-and-star mark,
// a small animation helper and the launcher's buttons.
namespace AethColours
{
    const juce::Colour bg       { 0xff0a0b0e };
    const juce::Colour sidebar  { 0xff0c0d10 };
    const juce::Colour card     { 0xff111216 };
    const juce::Colour cardHi   { 0xff16171c };
    const juce::Colour field    { 0xff131419 };
    const juce::Colour line     { 0x14ffffff };
    const juce::Colour lineHi   { 0x2bffffff };
    const juce::Colour text     { 0xfff2f2f0 };
    const juce::Colour text2    { 0xff9b9da4 };
    const juce::Colour text3    { 0xff62656d };
    const juce::Colour danger   { 0xffff7a7a };
    const juce::Colour ok       { 0xff86e3ae };
}

namespace AethFonts
{
    // Unbounded: wide display face for names and the logo. weight 500 or 700.
    juce::Font display (float height, float tracking = 0.06f, int weight = 700);
    // Manrope: everything else. weight 400, 500, 600, 700 or 800.
    juce::Font body (float height, int weight = 500, float tracking = 0.0f);
}

// Draws the Aeth mark (ring, four-point star, horizon bar) inside a circle of radius r.
// ring 0..1 draws the ring clockwise from the top; star and bar 0..1 fade/scale them in.
void drawAethMark (juce::Graphics&, juce::Point<float> centre, float r, juce::Colour,
                   float ring = 1.0f, float star = 1.0f, float bar = 1.0f);
juce::Path aethStarPath (juce::Point<float> centre, float rx, float ry);

// Extra icons on top of VoxLookAndFeel::drawIcon: "folder", "plus", "close", "refresh", "shield", "spark".
void drawAethIcon (juce::Graphics&, const juce::String& name, juce::Rectangle<float>, juce::Colour);

//==============================================================================
// Value that glides to its target. Call tick() every frame until it returns false.
struct Smooth
{
    float value = 0.0f, target = 0.0f;
    void snap (float v) { value = target = v; }
    bool tick (double dt, float speed = 14.0f)
    {
        const float d = target - value;
        if (std::abs (d) < 0.0015f) { value = target; return false; }
        value += d * (float) (1.0 - std::exp (-speed * dt));
        return true;
    }
};

// Mixin: runs animate(dt) on every screen refresh while it returns true.
class Animated
{
public:
    explicit Animated (juce::Component& c) : comp (c) {}
    virtual ~Animated() = default;
    void kick();
    static bool instantMode;          // snapshots/tests: jump to the end state at once

protected:
    virtual bool animate (double dt) = 0;

private:
    juce::Component& comp;
    std::unique_ptr<juce::VBlankAttachment> vblank;
    double last = 0.0;
    bool running = false;
};

//==============================================================================
class AethButton : public juce::Button, private Animated
{
public:
    enum class Style { primary, secondary, ghost, nav, chip, icon };

    AethButton (const juce::String& text = {}, Style = Style::secondary, const juce::String& icon = {});

    void setStyle (Style s) { style = s; repaint(); }
    void setIcon (const juce::String& i) { iconName = i; repaint(); }
    void setBadge (int n) { badge = n; repaint(); }
    void setFontSize (float f) { fontSize = f; repaint(); }
    int idealWidth() const;

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void buttonStateChanged() override;
    void enablementChanged() override { buttonStateChanged(); }

private:
    bool animate (double dt) override;

    Style style;
    juce::String iconName;
    int badge = 0;
    float fontSize = 14.0f;
    Smooth hover, press, on;
};

//==============================================================================
// Toggle switch with a sliding knob.
class AethSwitch : public juce::Button, private Animated
{
public:
    AethSwitch();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void buttonStateChanged() override;

private:
    bool animate (double dt) override;
    Smooth pos, hover;
};

//==============================================================================
class AethLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AethLookAndFeel();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return AethFonts::body (14.0f, 600); }

    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override { return AethFonts::body (14.5f, 500); }
    int getPopupMenuBorderSize() override { return 6; }

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;

    juce::Font getAlertWindowTitleFont() override   { return AethFonts::body (18.0f, 700); }
    juce::Font getAlertWindowMessageFont() override { return AethFonts::body (14.5f, 500); }
    juce::Font getAlertWindowFont() override        { return AethFonts::body (14.0f, 500); }
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override;
};
