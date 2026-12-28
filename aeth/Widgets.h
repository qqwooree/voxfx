#pragma once

#include "Artwork.h"

// UTF-8 text in the source (the interface is in Russian)
inline juce::String RU (const char* utf8) { return juce::String::fromUTF8 (utf8); }

// A line of text that rolls over to the next one.
class RollText : public juce::Component, private Animated
{
public:
    RollText (juce::Font f, juce::Colour c) : Animated (static_cast<juce::Component&> (*this)), font (f), colour (c)
    {
        v.snap (1.0f);
        setInterceptsMouseClicks (false, false);
    }
    void setText (const juce::String&, bool roll);
    void setFont (juce::Font f) { font = f; repaint(); }
    const juce::String& getText() const { return text; }
    void paint (juce::Graphics&) override;

private:
    bool animate (double dt) override { const bool b = v.tick (dt); repaint(); return b; }
    juce::Font font;
    juce::Colour colour;
    juce::String text, old;
    Spring v { 14.0f };
};

// Menu with one dark pill that flows from item to item (sidebar and tabs).
class PillMenu : public juce::Component, private Animated
{
public:
    PillMenu (float fontSize, int weight, float corner);

    void addItem (const juce::String& text, const juce::String& icon = {});
    void setItemBounds (int, juce::Rectangle<int>);
    void setSelected (int);
    int getSelected() const { return selected; }
    void setBadge (int, int count);
    void setTrailing (int, const juce::String&);
    int idealWidth (int) const;
    std::function<void (int)> onSelect;

    void paint (juce::Graphics&) override;

private:
    struct Item : public juce::Button
    {
        Item (PillMenu& m, const juce::String& t) : juce::Button (t), menu (m)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setMouseClickGrabsKeyboardFocus (false);
        }
        void paintButton (juce::Graphics&, bool, bool) override {}
        void buttonStateChanged() override { hover.target = isOver() || isDown() ? 1.0f : 0.0f; menu.kick(); }
        PillMenu& menu;
        juce::String icon, trailing;
        int badge = 0;
        Spring hover { 13.0f };
    };

    bool animate (double dt) override;
    void aim (bool jump);
    void drawItem (juce::Graphics&, const Item&, juce::Colour main, juce::Colour quiet, juce::Colour badgeFill, juce::Colour badgeText) const;

    const float fontSize, corner;
    const int weight;
    juce::OwnedArray<Item> items;
    int selected = 0;
    Spring l { 18.0f, 1.0f, 0.03f }, t { 18.0f, 1.0f, 0.03f }, r { 18.0f, 1.0f, 0.03f }, b { 18.0f, 1.0f, 0.03f };
};

// Round button whose arrow keeps turning while something is being checked.
class RefreshButton : public juce::Button, private Animated
{
public:
    RefreshButton();
    void setBusy (bool);
    void paintButton (juce::Graphics&, bool, bool) override;
    void buttonStateChanged() override { hover.target = isOver() ? 1.0f : 0.0f; press.target = isDown() ? 1.0f : 0.0f; kick(); }

private:
    bool animate (double dt) override;
    bool busy = false;
    Spring hover { 13.0f }, press { 30.0f, 0.8f }, speed { 6.0f }, angle { 7.0f, 1.0f, 0.004f };
};

// Round button that brings the news back.
class NewsButton : public juce::Button, private Animated
{
public:
    NewsButton();
    void setOpen (bool o) { if (std::exchange (isOpen, o) != o) { open.target = o ? 1.0f : 0.0f; kick(); } }
    void paintButton (juce::Graphics&, bool, bool) override;
    void buttonStateChanged() override { hover.target = isOver() ? 1.0f : 0.0f; press.target = isDown() ? 1.0f : 0.0f; kick(); }

private:
    bool animate (double dt) override;
    bool isOpen = false;
    Spring hover { 13.0f }, press { 30.0f, 0.8f }, open { 12.0f };
};

class SearchBox : public juce::Component, private Animated, private juce::FocusChangeListener
{
public:
    SearchBox();
    ~SearchBox() override;
    juce::TextEditor editor;
    std::function<void()> onChange;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void globalFocusChanged (juce::Component*) override;
    bool animate (double dt) override;
    AethButton clear { {}, AethButton::Style::link, "close" };
    Spring focus { 14.0f }, filled { 14.0f };
};

// Wheel notches glide instead of jumping; trackpads scroll natively.
class SmoothViewport : public juce::Viewport, private Animated
{
public:
    SmoothViewport();
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    bool animate (double dt) override;
    Spring pos { 15.0f, 1.0f, 0.2f };
    bool gliding = false;
};

// Mark + message in the middle of an empty page; the mark fills and empties while loading.
class EmptyState : public juce::Component, private Animated
{
public:
    EmptyState();
    void set (const juce::String& title, const juce::String& text, bool loading, const juce::String& button = {});
    bool isEmpty() const { return title.isEmpty(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    AethButton button { {}, AethButton::Style::primary };

private:
    bool animate (double dt) override;
    juce::String title, text;
    bool loading = false;
    double phase = 0.0;
    Spring fill { 6.0f };
};

// Message or question on top of the window.
class Sheet : public juce::Component, private Animated
{
public:
    Sheet (const juce::String& title, const juce::String& text, const juce::String& yes, const juce::String& no, std::function<void (bool)>);
    static void show (juce::Component& parent, const juce::String& title, const juce::String& text,
                      const juce::String& yes, const juce::String& no = {}, std::function<void (bool)> = nullptr);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct Card : public juce::Component
    {
        void paint (juce::Graphics&) override;
        juce::String title;
        juce::TextLayout layout;
    };
    void open();
    void close (bool);
    void takeBackdrop();
    bool animate (double dt) override;

    Card card;
    AethButton yes, no;
    std::function<void (bool)> done;
    juce::Image backdrop;
    float backdropScale = 1.0f;
    Spring v { 15.0f };
    bool closing = false, result = false;
};
