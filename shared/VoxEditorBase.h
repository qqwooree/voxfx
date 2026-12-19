#pragma once

#include "VoxComponents.h"

// Common editor: header (logo, BPM, time signature, settings), waveform,
// CAPTURE / PLAY / PREVIEW / DRAG TO DAW buttons, word navigator and status bar.
class VoxEditorBase : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      public juce::FileDragAndDropTarget,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    VoxEditorBase (VoxProcessorBase&, const VoxTheme&, const juce::String& title,
                   const juce::String& subtitle, const juce::String& playText);
    ~VoxEditorBase() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

protected:
    virtual void paintBody (juce::Graphics&) {}
    virtual void layoutBody (juce::Rectangle<int> area) = 0;
    virtual void addExtraMenuItems (juce::PopupMenu&) {}
    virtual void handleExtraMenuItem (int) {}
    virtual void updateExtra() {}

    // helpers for subclasses
    void layoutTransport (juce::Rectangle<int> row);   // the 4 main buttons
    void layoutWordRow (juce::Rectangle<int> row, bool withWordNavigator);

    VoxProcessorBase& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;

    WaveformView wave;
    juce::TextButton captureButton { "CAPTURE" }, playButton, previewButton { "PREVIEW" };
    DragToDawButton dragButton;

    juce::TextButton viewSource { "SOURCE" }, viewResult { "RESULT" };
    juce::TextButton prevWord { "<" }, nextWord { ">" };
    juce::Label wordLabel, wordCaption;

    juce::Label bpmValue, sigValue, statusLabel;
    GearButton gearButton;

    juce::Rectangle<int> headerArea, bpmBoxArea, sigBoxArea;

    void updateState();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void showSettingsMenu();
    void chooseFileToLoad();
    void chooseExportFile();

    juce::String title, subtitle, playText;
    juce::TooltipWindow tooltips { this, 600 };
    std::unique_ptr<juce::FileChooser> chooser;
};
