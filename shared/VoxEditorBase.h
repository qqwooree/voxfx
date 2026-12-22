#pragma once

#include "VoxComponents.h"

// Everything the common editor says that differs between the plug-ins
struct VoxCopy
{
    const char* name;
    VoxText tagline;            // what the plug-in does, one line
    VoxText pickWord;           // step 2, as an instruction
    VoxText placeKnown;         // step 4 done: why the clip fits, what to do with the original word
    VoxText placeUnknown;
    std::vector<std::pair<VoxText, VoxText>> help;
};

// The big line that always says what to do now
class GuideLine : public juce::Component
{
public:
    GuideLine();
    void setTexts (const juce::String& title, const juce::String& text);
    juce::String getTitleText() const { return title; }
    void paint (juce::Graphics&) override;
    void resized() override;

    VoxButton action { VoxButton::Style::secondary, {}, {}, 14.0f };

private:
    juce::String title, text;
    VoxFade shown { *this, 12.0f, 1.0f };
};

// Common editor. From top to bottom:
//   header   name, what it does, tempo, language, help, settings
//   steps    1 Vocal – 2 Word – 3 Sound – 4 Into the song
//   guide    what to do right now, in words
//   vocal    record / open / try the example, then clickable words
//   result   listen + the finished clip that is dragged into the DAW
//   sound    ready-made styles, or the plug-in's own pages with controls
//   footer   explains whatever the mouse is over
class VoxEditorBase : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      public juce::FileDragAndDropTarget,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    VoxEditorBase (VoxProcessorBase&, const VoxCopy&);
    ~VoxEditorBase() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { fileOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override            { fileOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void mouseMove (const juce::MouseEvent&) override;   // from every child: finds the hint
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }

    static constexpr int defaultWidth = 760, defaultHeight = 750;

    // tests
    void refreshNow() { vocal.refresh(); clip.refresh(); updateState(); }
    void showPage (int index);
    int getStep() const { return steps.getCurrent(); }
    juce::String getGuideText() const { return guide.getTitleText(); }
    VocalView& getVocalView() { return vocal; }
    void showHelp() { help.setVisible (true); }

protected:
    virtual void drawLogo (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour) = 0;
    virtual void drawStylePicture (juce::Graphics&, int presetIndex, juce::Rectangle<float>, juce::Colour) = 0;

    void addPage (const VoxText& tab, juce::Component&);
    void finishSetup();         // call at the end of the subclass constructor
    void soundChanged();        // the user changed how it sounds: play it
    ResultClip& getClip() { return clip; }

    float presetValue (int preset, const char* id) const;

    VoxProcessorBase& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void updateState();
    void updateGuide (int step);
    void layoutVocalButtons();
    void audition();
    void startRecording();
    void loadExample();
    void showVocalMenu();
    void showSettingsMenu();
    void chooseFileToLoad();
    void chooseExportFile();
    void setLanguage (bool russian);
    bool isStandalone() const { return proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone; }
    juce::String distanceText() const;

    const VoxCopy copy;
    juce::Image mist;

    juce::Label bpmLabel;
    VoxButton languageButton, helpButton, gearButton;
    StepBar steps;
    GuideLine guide;
    VocalView vocal;
    VoxButton recordButton, fileButton, demoButton, doneButton, cancelButton, replaceButton;
    VoxButton listenButton, dryButton;
    ResultClip clip;
    std::unique_ptr<VoxSegments> tabs;
    std::vector<VoxText> tabNames;
    std::vector<juce::Component*> pages;
    juce::Component stylePage;
    std::vector<std::unique_ptr<StyleCard>> cards;
    HelpSheet help;

    juce::Rectangle<int> pageArea, footerArea;
    juce::String hint;
    bool fileOver = false;
    juce::uint32 lastBlock = 0;
    int stillTicks = 0, page = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};
