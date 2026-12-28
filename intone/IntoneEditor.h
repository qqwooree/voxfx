#pragma once

#include "IntoneProcessor.h"
#include "VoxEditorBase.h"

// The dark card: asks for a melody, then shows it together with everything that was found for it.
class SongCard : public juce::Component, private juce::Timer
{
public:
    explicit SongCard (IntoneProcessor&);
    void refresh();
    void setSpotlight (int part);                        // -1 = all the same

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (roll().contains (e.mouseDownPosition)) seek (e.position.x); }

    VoxButton recordButton, fileButton, exampleButton, cancelButton, doneButton, playButton, changeButton, melodyButton, previousButton, nextButton;

private:
    void timerCallback() override;
    juce::Rectangle<float> roll() const;
    juce::Rectangle<float> lane() const;
    void seek (float x);
    void paintNotes (juce::Graphics&, const music::Notes&, juce::Colour, double beats, juce::Range<int> pitches, float height, bool live);

    IntoneProcessor& proc;
    std::array<std::unique_ptr<VoxFade>, 4> light;       // chords, bass, second, melody
    float shownPosition = -1.0f, pulse = 0.0f;
};

// A thin slider from "simpler" to "busier"
class DensityBar : public juce::Component
{
public:
    DensityBar() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void set (float v) { if (! dragging) at.to (v); }
    std::function<void (float)> onChange;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { dragging = true; move (e.position.x); }
    void mouseDrag (const juce::MouseEvent& e) override { move (e.position.x); }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    juce::Rectangle<float> track() const;
    void move (float x);
    bool dragging = false;
    float sent = -1.0f;
    VoxFade at { *this, 20.0f, 0.5f };
};

// Something that is dragged into the DAW as a MIDI file
class MidiHandle : public juce::Component
{
public:
    MidiHandle (IntoneProcessor& p, int whichPart, const VoxText& label);
    void refresh();
    std::function<void()> onTaken;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { over.to (1.0f); }
    void mouseExit (const juce::MouseEvent&) override  { over.to (0.0f); }
    void mouseDown (const juce::MouseEvent&) override  { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    IntoneProcessor& proc;
    int part;
    VoxText text;
    bool dragging = false, usable = false;
    VoxFade over { *this }, focus { *this, 8.0f };
};

class PartCard : public juce::Component
{
public:
    PartCard (IntoneProcessor&, music::Part, const VoxText& title);
    void refresh();
    std::function<void (int)> onOver;                    // the part, or -1 when the mouse leaves

    void paint (juce::Graphics&) override;
    void resized() override;

    VoxSwitch onOff;
    VoxButton previousButton, nextButton;
    DensityBar density;
    MidiHandle handle;

private:
    IntoneProcessor& proc;
    music::Part part;
    VoxText title;
    juce::Rectangle<int> counter;
    VoxFade active { *this, 16.0f, 1.0f };
};

//==============================================================================
class IntoneEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget,
                     private juce::ChangeListener, private juce::Timer
{
public:
    explicit IntoneEditor (IntoneProcessor&);
    ~IntoneEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { setDragOver (true); }
    void fileDragExit (const juce::StringArray&) override            { setDragOver (false); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }
    void mouseExit (const juce::MouseEvent& e) override  { mouseMove (e); }

    static constexpr int width = 820, height = 750;

    // tests
    void refreshNow();
    int getStep() const { return steps.getCurrent(); }
    juce::String getGuideText() const { return guide.getTitleText(); }
    SongCard& getCard() { return card; }
    PartCard& getPart (int i) { return *parts[(size_t) i]; }
    void showHelp() { help.setVisible (true); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshNow(); }
    void timerCallback() override;
    void updateState();
    void chooseFile();
    void showKeyMenu();
    void showTempoMenu();
    void showSettingsMenu();
    void setLanguage (bool russian);
    void setDragOver (bool b) { dragOver = b; repaint(); }

    IntoneProcessor& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;
    juce::Image mist;

    VoxButton languageButton, helpButton, gearButton;
    StepBar steps;
    GuideLine guide;
    SongCard card;
    VoxSegments genres;
    VoxButton keyButton, tempoButton;
    std::array<std::unique_ptr<PartCard>, music::numParts> parts;
    VoxSwitch followSwitch;
    MidiHandle everything;
    HelpSheet help;

    juce::Rectangle<int> footerArea, followArea;
    juce::String hint;
    bool dragOver = false;
    int stillTicks = 0, lastBlock = 0, spotlight = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};
