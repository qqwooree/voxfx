#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Aeth design: a light, misty monochrome palette, embedded fonts, the half-moon mark,
// thin line icons, and the motion system every moving thing in the launcher uses.
namespace AethColours
{
    const juce::Colour bg       { 0xffdedfdf };   // main area, title bar
    const juce::Colour sideTop  { 0xffcdd0cf };   // sidebar
    const juce::Colour sideEnd  { 0xffc5c9c7 };
    const juce::Colour card     { 0xffe9eaea };
    const juce::Colour field    { 0xffe4e5e5 };
    const juce::Colour ink      { 0xff141514 };   // titles
    const juce::Colour dark     { 0xff2f302f };   // filled buttons, selection
    const juce::Colour darkHi   { 0xff4b4d4b };
    const juce::Colour text2    { 0xff4f5251 };
    const juce::Colour text3    { 0xff7a7e7c };
    const juce::Colour line     { 0xffb9bcbb };
    const juce::Colour lineSoft { 0xffcccfce };
    const juce::Colour paper    { 0xfff4f5f5 };   // text on dark
    const juce::Colour danger   { 0xffa8322a };
    const juce::Colour logoInk  { 0xff17221c };
}

namespace AethFonts
{
    juce::Font display (float height, float tracking = -0.004f);       // Inter Tight ExtraBold
    juce::Font body (float height, int weight = 400, float tracking = 0.0f);   // Inter 400/500/600/700
}

//==============================================================================
// Motion. A spring keeps its speed when the target changes, so interrupted
// movements bend instead of snapping.
struct Spring
{
    explicit Spring (float speed = 15.0f, float dampingRatio = 1.0f, float precision = 0.0008f)
        : omega (speed), damping (dampingRatio), eps (precision) {}

    float value = 0.0f, target = 0.0f, velocity = 0.0f;
    float omega, damping, eps;

    void snap (float v) { value = target = v; velocity = 0.0f; }
    bool tick (double dt)
    {
        const int steps = juce::jlimit (1, 400, (int) std::ceil (dt * 480.0));
        const float h = (float) (dt / steps);
        for (int i = 0; i < steps; ++i)
        {
            velocity += (omega * omega * (target - value) - 2.0f * damping * omega * velocity) * h;
            value += velocity * h;
        }
        if (std::abs (target - value) < eps && std::abs (velocity) < eps * omega)
        {
            value = target;
            velocity = 0.0f;
            return false;
        }
        return true;
    }
};

namespace Ease
{
    inline float clamp01 (float x)                      { return juce::jlimit (0.0f, 1.0f, x); }
    inline float range (double t, double a, double b)   { return clamp01 ((float) ((t - a) / (b - a))); }
    inline float inOut (float x)                        { return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f); }
    inline float out (float x)                          { return 1.0f - std::pow (1.0f - x, 4.0f); }
    inline float mix (float a, float b, float t)        { return a + (b - a) * t; }
}

// Mixin: runs animate(dt) on every screen refresh while it returns true.
class Animated
{
public:
    explicit Animated (juce::Component& c) : comp (c) {}
    virtual ~Animated() = default;
    void kick();
    static bool instantMode;          // snapshots/tests: jump to the end state at once
    static double timeScale;          // developer builds: AETH_SLOWMO=5 plays everything 5x slower (for filming)

protected:
    virtual bool animate (double dt) = 0;

private:
    juce::Component& comp;
    std::unique_ptr<juce::VBlankAttachment> vblank;
    double last = 0.0;
    bool running = false;
};

// Keeps a component as a ready-made picture while it moves. Unlike setBufferedToImage(), moving and
// fading re-uses the picture, so a frame costs one blit however rich the content is.
class Layer : public juce::CachedComponentImage
{
public:
    explicit Layer (juce::Component& c) : owner (c) {}

    // Shifts / fades the component. The picture exists only while it is off its place or see-through.
    static void move (juce::Component&, float dx, float dy, float alpha);

    void paint (juce::Graphics&) override;
    bool invalidateAll() override                               { if (moving != &owner) valid.clear(); return true; }
    bool invalidate (const juce::Rectangle<int>& a) override    { if (moving != &owner) valid.subtract (a); return true; }
    void releaseResources() override                            { image = {}; }

private:
    static juce::Component* moving;
    juce::Component& owner;
    juce::Image image;
    juce::RectangleList<int> valid;
};

// Brings a component in, lets it glide to a new place, or sends it away.
class Mover : private Animated
{
public:
    explicit Mover (juce::Component&, float speed = 13.0f);

    void enter (juce::Point<float> from, double delay = 0.0, bool fade = true);
    void leave (juce::Point<float> to);                 // hidden at the end
    void place (juce::Rectangle<int> newBounds, bool glide);
    void settle();
    bool isLeaving() const { return leaving; }
    bool isMoving() const  { return active; }

private:
    bool animate (double dt) override;
    juce::Component& target;
    const float speed;
    Spring x { 13.0f, 1.0f, 0.03f }, y { 13.0f, 1.0f, 0.03f }, a { 13.0f, 1.0f, 0.003f };
    double wait = 0.0;
    bool leaving = false, active = false;
};

//==============================================================================
// Half-moon mark + AETH wordmark. r is the radius of the mark, everything scales with it.
// ring / fill 0..1 draw the circle and pour in the dark half; letters[i] 0..1 raise each letter.
struct AethLockup
{
    float ring = 1.0f, fill = 1.0f;
    float letters[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

    void draw (juce::Graphics&, juce::Point<float> markCentre, float r, juce::Colour) const;
    static float wordStart (float r)  { return r * 1.92f; }     // from the mark's centre
    static float width (float r);                               // from the mark's left edge to the end of the word
};

// Line icons on a 24-unit grid. motion 0..1 is the hover gesture of the icon (gear turns, arrow drops, ...).
void drawAethIcon (juce::Graphics&, const juce::String& name, juce::Rectangle<float>, juce::Colour,
                   float motion = 0.0f, float stroke = 1.7f);

//==============================================================================
class AethButton : public juce::Button, private Animated
{
public:
    enum class Style { primary, outline, soft, link };

    AethButton (const juce::String& text = {}, Style = Style::outline, const juce::String& icon = {});

    void setStyle (Style);
    void setLabel (const juce::String& text, const juce::String& icon, bool roll = true);
    void setProgress (float p);          // < 0: normal button, 0..1: the button is the progress bar
    void setFontSize (float f) { fontSize = f; repaint(); }
    int idealWidth() const;

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void buttonStateChanged() override;
    void enablementChanged() override { buttonStateChanged(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    bool animate (double dt) override;
    void drawContent (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
    void drawLabel (juce::Graphics&, juce::Rectangle<float>, juce::Colour, const juce::String&, const juce::String& icon) const;

    Style style;
    juce::String iconName, oldText, oldIcon;
    float fontSize = 15.0f;
    juce::Point<float> origin;           // where the pointer came in: the hover colour grows from there
    Spring hover { 13.0f }, press { 34.0f, 0.75f }, rollIn { 15.0f }, progress { 7.0f }, busy { 14.0f }, enabledness { 14.0f };
};

//==============================================================================
class AethSwitch : public juce::Button, private Animated
{
public:
    AethSwitch();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void buttonStateChanged() override;

private:
    bool animate (double dt) override;
    Spring pos { 20.0f, 0.8f }, squash { 26.0f };
};

//==============================================================================
class AethLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AethLookAndFeel();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override {}
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override {}
    juce::Font getPopupMenuFont() override { return AethFonts::body (14.5f, 500); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut,
                            const juce::Drawable*, const juce::Colour*) override;
    void getIdealPopupMenuItemSize (const juce::String&, bool isSeparator, int standardHeight, int& w, int& h) override;
    int getPopupMenuBorderSize() override { return 6; }
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override;
};
