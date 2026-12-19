#pragma once

#include "VoxComponents.h"

// Common editor in the light "paper" style:
//   header  – big title + spaced subtitle, preset menu, tempo, power (bypass), settings
//   wave    – dark waveform with word navigator and SRC / OUT switch
//   row     – CAPTURE · PLAY · PREVIEW · DRAG AUDIO
//   body    – plug-in specific controls (subclass)
//   footer  – status line
class VoxEditorBase : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      public juce::FileDragAndDropTarget,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    VoxEditorBase (VoxProcessorBase&, const juce::String& title, const juce::String& subtitle);
    ~VoxEditorBase() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    static constexpr int defaultWidth = 720, defaultHeight = 780;

protected:
    virtual void paintBody (juce::Graphics&) {}
    virtual void layoutBody (juce::Rectangle<int> area) = 0;
    virtual void addExtraMenuItems (juce::PopupMenu&) {}
    virtual void handleExtraMenuItem (int) {}
    virtual void updateExtra() {}

    // helpers for subclasses
    void drawSectionLabel (juce::Graphics&, juce::Rectangle<int>, const juce::String&) const;
    void drawVerticalRule (juce::Graphics&, int x, int y0, int y1) const;

    VoxProcessorBase& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;

    WaveformView wave;
    juce::TextButton captureButton { "CAPTURE" }, playButton { "PLAY" }, previewButton { "PREVIEW" };
    DragToDawButton dragButton;

    juce::ComboBox presetBox;
    juce::TextButton powerButton, gearButton;
    juce::Label bpmLabel, statusLabel;

    juce::Rectangle<int> headerArea, bodyArea;

    void updateState();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void showSettingsMenu();
    void chooseFileToLoad();
    void chooseExportFile();

    juce::String title, subtitle;
    int transportSeparatorX = 0;
    juce::TooltipWindow tooltips { this, 600 };
    std::unique_ptr<juce::FileChooser> chooser;
};
