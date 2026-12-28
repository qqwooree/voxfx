#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VoxLookAndFeel.h"
#include "VoxProcessorBase.h"
#include "VoxText.h"
#include "AethStyle.h"   // Spring, Ease (header only)

//==============================================================================
// A springy 0..1 value that repaints its component on every screen refresh while it moves.
class VoxFade
{
public:
    explicit VoxFade (juce::Component& c, float speed = 16.0f, float start = 0.0f) : comp (c), spring (speed, 1.0f, 0.002f)
    {
        spring.snap (start);
    }
    void to (float target);
    void snap (float v) { spring.snap (v); }
    operator float() const { return spring.value; }
    float target() const { return spring.target; }

    static bool instant;   // snapshots: jump to the end state

private:
    juce::Component& comp;
    Spring spring;
    std::unique_ptr<juce::VBlankAttachment> vblank;
    double last = 0.0;
    bool running = false;
};

// The one-line explanation the editor shows at the bottom while the mouse is over a component
void setHint (juce::Component&, const VoxText&);

//==============================================================================
class VoxButton : public juce::Button
{
public:
    enum class Style { primary, secondary, quiet, light, outlineOnDark, quietOnDark };

    VoxButton (Style s, const VoxText& t = {}, const juce::String& iconName = {}, float textSize = 15.0f);

    void setText (const VoxText& t, const juce::String& iconName = {});
    void setLabel (const juce::String&);        // a text that is not known beforehand, like a key or a tempo
    void setStyle (Style s) { if (style != s) { style = s; repaint(); } }
    int getIdealWidth() const;

private:
    void paintButton (juce::Graphics&, bool, bool) override;
    void buttonStateChanged() override { over.to (isOver() || isDown() ? 1.0f : 0.0f); }

    Style style;
    VoxText text;
    juce::String label, icon;
    float size;
    VoxFade over { *this };
};

//==============================================================================
// A row of choices with a sliding marker. Either free (tabs) or attached to a choice parameter.
class VoxSegments : public juce::Component
{
public:
    VoxSegments (std::vector<VoxText> labels, float textSize = 14.0f);
    VoxSegments (juce::AudioProcessorValueTreeState&, const juce::String& paramID, std::vector<VoxText> labels, float textSize = 14.0f);

    void setSelected (int index);
    int getSelected() const { return selected; }
    std::function<void (int)> onSelect;   // user clicks only

    void paint (juce::Graphics&) override;
    void resized() override { marker.snap ((float) selected); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.position.x)); }
    void mouseExit (const juce::MouseEvent&) override   { setHover (-1); }

private:
    int indexAt (float x) const;
    void setHover (int i) { if (hover != i) { hover = i; repaint(); } }

    std::vector<VoxText> labels;
    float size;
    int selected = 0, hover = -1;
    VoxFade marker { *this, 18.0f };
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
// Rotary knob: caption above, value below, attached to a parameter.
class VoxKnob : public juce::Component
{
public:
    VoxKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const VoxText& caption, const VoxText& hint);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;
    std::function<void()> onRelease;   // the user let go of the knob
    std::function<juce::String()> valueText;

private:
    VoxText caption;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class VoxSwitch : public juce::ToggleButton
{
public:
    VoxSwitch() = default;
    VoxSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
// A ready-made sound: little picture, name, one-line description. One click = apply and listen.
class StyleCard : public juce::Component
{
public:
    std::function<void()> onClick;
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> drawPicture;

    void setTexts (const VoxText& name, const VoxText& description) { title = name; text = description; }
    void setState (bool isSelected, bool isModified);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { over.to (1.0f); }
    void mouseExit (const juce::MouseEvent&) override  { over.to (0.0f); }
    void mouseUp (const juce::MouseEvent&) override;

private:
    VoxText title, text;
    bool selected = false, modified = false;
    VoxFade over { *this }, on { *this, 20.0f };
};

//==============================================================================
// Shows where the user is: numbered steps, the current one filled, finished ones ticked.
class StepBar : public juce::Component
{
public:
    explicit StepBar (std::vector<VoxText> names);
    void setCurrent (int index);
    int getCurrent() const { return current; }
    void paint (juce::Graphics&) override;

private:
    std::vector<VoxText> names;
    int current = 0;
    VoxFade pos { *this, 12.0f };
};

//==============================================================================
// The recorded vocal: every detected word is a block that can be clicked.
class VocalView : public juce::Component, private juce::Timer
{
public:
    explicit VocalView (VoxProcessorBase&);

    void refresh();                          // new audio, new selection
    std::function<void()> onWordPicked;      // the user chose a word (or dragged a range)
    bool highlightWords = false;             // step "choose a word": the blocks breathe

    void paint (juce::Graphics&) override;
    void resized() override { refresh(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    juce::Point<int> getWordCentre (int index) const;   // tests

private:
    void timerCallback() override;
    juce::Rectangle<float> area() const;
    juce::Rectangle<float> mapArea() const;             // overview strip of a long recording
    bool hasMap() const { return viewLength < total - 1; }
    double toX (double sample) const;
    int toSample (float x) const;
    int wordAt (float x) const;
    void setViewStart (double sample, bool glide);
    void paintCapture (juce::Graphics&);

    enum class Drag { none, start, end, press, create, map };

    VoxProcessorBase& proc;
    std::vector<float> peaks;                // one per 128 samples, normalised
    int total = 0;
    const void* lastBuffer = nullptr;
    double viewLength = 1.0;
    juce::Range<int> lastSelection, dragSel;
    Drag drag = Drag::none;
    int hover = -1, anchor = 0;
    double mapGrab = 0.0;
    std::vector<float> meter;                // loudness history while recording
    VoxFade view { *this, 11.0f };           // left edge of the visible part, 0..1 of the recording
};

//==============================================================================
// The finished clip. Looks like a clip in the playlist and is dragged there.
class ResultClip : public juce::Component, private juce::Timer
{
public:
    explicit ResultClip (VoxProcessorBase&);

    struct Marker { int sample = 0; juce::String label; };
    std::function<std::vector<Marker>()> getMarkers;     // what happens inside the clip
    std::function<void()> onClick;

    void refresh();
    void setReady (bool isReady, bool isInFocus);        // focus: "now drag me"

    void paint (juce::Graphics&) override;
    void resized() override { refresh(); }
    void mouseEnter (const juce::MouseEvent&) override { over.to (1.0f); }
    void mouseExit (const juce::MouseEvent&) override  { over.to (0.0f); }
    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> wave() const;

    VoxProcessorBase& proc;
    std::vector<float> peaks;
    std::vector<Marker> markers;
    bool ready = false, focus = false, dragging = false;
    VoxFade over { *this }, glow { *this, 8.0f };
};

//==============================================================================
// A page with controls: cards with a title, an optional switch and a line that explains the group.
class VoxPage : public juce::Component
{
public:
    struct Group
    {
        VoxText title, text;
        VoxSwitch* onOff = nullptr;
        std::vector<VoxKnob*> knobs;
        juce::Rectangle<int> bounds;
        float weight = 1.0f;          // share of the width
    };
    std::vector<Group> groups;
    std::function<void()> onChange;   // the user moved something

    void add (Group);                 // call once per card, left to right
    void paint (juce::Graphics&) override;
    void resized() override;

protected:
    // places anything that is not a knob; returns what is left for the knobs
    virtual juce::Rectangle<int> layoutGroup (int, juce::Rectangle<int> area) { return area; }
    void changed() { if (onChange != nullptr) onChange(); }
};

//==============================================================================
// Four short sentences about how it works, over the whole window.
class HelpSheet : public juce::Component
{
public:
    HelpSheet (std::vector<std::pair<VoxText, VoxText>> lines);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override { if (! sheet().contains (e.getPosition())) setVisible (false); }

    VoxButton close;

private:
    juce::Rectangle<int> sheet() const;
    std::vector<std::pair<VoxText, VoxText>> lines;
};
