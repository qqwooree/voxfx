#pragma once

#include "InsongProcessor.h"
#include "VoxEditorBase.h"

// Something that is dragged into the DAW as a MIDI file
class MidiHandle : public juce::Component
{
public:
    MidiHandle (InsongProcessor& p, int whichPart, const VoxText& label);     // a part or one of InsongProcessor::everything...
    void set (int whichPart, const VoxText& label) { part = whichPart; text = label; }
    int getPart() const { return part; }
    int getIdealWidth() const;
    void refresh();
    std::function<void()> onTaken;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { over.to (1.0f); }
    void mouseExit (const juce::MouseEvent&) override  { over.to (0.0f); }
    void mouseDown (const juce::MouseEvent&) override  { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    InsongProcessor& proc;
    int part;
    VoxText text;
    bool dragging = false, usable = false;
    VoxFade over { *this }, focus { *this, 8.0f };
};

// The dark card: asks how to begin, then shows the melody together with everything that was found for it, or the drums.
class SongCard : public juce::Component, private juce::Timer
{
public:
    explicit SongCard (InsongProcessor&);
    void refresh();
    void setSpotlight (int part);                        // -1 = all the same
    void showDrums (bool);
    bool isBeginning() const { return beginning; }       // the ways to begin are on show

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (roll().contains (e.mouseDownPosition)) seek (e.position.x); }

    VoxButton ideaButton, beatButton, recordButton, fileButton, cancelButton, doneButton, playButton, changeButton, melodyButton, previousButton, nextButton, moreButton, barsButton;
    MidiHandle melodyHandle;

private:
    void timerCallback() override;
    juce::Rectangle<float> roll() const;
    juce::Rectangle<float> lane() const;
    void paintBeginning (juce::Graphics&);
    void paintDrums (juce::Graphics&);
    void paintHead (juce::Graphics&);
    void paintPosition (juce::Graphics&);
    juce::String headName() const;
    int columnWidth() const { return (getWidth() - 48) / 2; }
    void seek (float x);
    void paintNotes (juce::Graphics&, const music::Notes&, juce::Colour, double beats, juce::Range<int> pitches, float height, bool live);

    InsongProcessor& proc;
    std::array<std::unique_ptr<VoxFade>, music::numParts + 1> light;       // the parts, then the melody
    float shownPosition = -1.0f, pulse = 0.0f;
    bool drums = false, beginning = false;
};

// A thin slider from "simpler" to "busier"
class DensityBar : public juce::Component
{
public:
    DensityBar() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void set (float v) { if (! dragging) at.to (v); }
    std::function<void (float)> onChange;
    bool bare = false;                                   // no words, for narrow cards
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

class PartCard : public juce::Component
{
public:
    PartCard (InsongProcessor&, music::Part, const VoxText& title);
    void refresh();
    std::function<void (int)> onOver;                    // the part, or -1 when the mouse leaves

    void paint (juce::Graphics&) override;
    void resized() override;

    VoxSwitch onOff;
    VoxButton previousButton, nextButton, keepButton;
    DensityBar density;
    MidiHandle handle;

private:
    bool canPlay() const;
    InsongProcessor& proc;
    music::Part part;
    VoxText title;
    juce::Rectangle<int> counter;
    bool narrow() const { return getWidth() < 200; }
    VoxFade active { *this, 16.0f, 1.0f };
};

//==============================================================================
class InsongEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget,
                     private juce::ChangeListener, private juce::Timer
{
public:
    explicit InsongEditor (InsongProcessor&);
    ~InsongEditor() override;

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

    static constexpr int width = 820, height = 796;
    void setScaleFactor (float) override;                // smaller where the screen is not high enough

    // tests
    void refreshNow();
    int getStep() const { return steps.getCurrent(); }
    juce::String getGuideText() const { return guide.getTitleText(); }
    SongCard& getCard() { return card; }
    PartCard& getPart (int i) { return *parts[(size_t) i]; }
    void showHelp() { help.setVisible (true); }
    void showTab (int i);                                // 0 chords and bass, 1 drums
    int getTab() const { return tab; }
    MidiHandle& getEverything() { return everything; }
    VoxButton& getShuffle() { return shuffleButton; }
    VoxButton& getUndo() { return undoButton; }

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

    InsongProcessor& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;
    juce::Image mist;

    VoxButton languageButton, helpButton, gearButton;
    StepBar steps;
    GuideLine guide;
    SongCard card;
    VoxSegments genres;
    VoxButton keyButton, tempoButton;
    VoxSegments tabs;
    VoxButton shuffleButton, undoButton;
    VoxSwitch drumSwitch;
    std::array<std::unique_ptr<PartCard>, music::numParts> parts;
    VoxSwitch followSwitch;
    MidiHandle everything;
    HelpSheet help;

    juce::Rectangle<int> footerArea, followArea, drumArea;
    juce::String hint;
    bool dragOver = false, onlyDrums = false;
    int stillTicks = 0, lastBlock = 0, spotlight = -1, tab = 0;
    float fitting = 1.0f;
    std::unique_ptr<juce::FileChooser> chooser;
};
