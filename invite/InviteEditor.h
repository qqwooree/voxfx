#pragma once

#include "InviteProcessor.h"
#include "VoxEditorBase.h"
#include "WatchView.h"

// The dark card: the sound that goes out, and the one button that matters now.
class ShowCard : public juce::Component, private juce::Timer
{
public:
    explicit ShowCard (InviteProcessor&);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    void askForLink (bool);                     // shows the field for the friend's link
    void setProblem (VoxText t) { problem = t; repaint(); }
    std::function<bool (const juce::String&)> onWatch;             // false: that was not a link

    VoxButton inviteButton, watchButton, copyButton, pageButton, stopButton, goButton, backButton, handsButton;
    juce::TextEditor field;

private:
    void timerCallback() override;
    InviteProcessor& proc;
    std::array<float, 150> history {};
    int copiedTicks = 0;
    bool asking = false;
    VoxText problem;
    juce::Rectangle<int> fieldArea;
};

class InviteEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit InviteEditor (InviteProcessor&);
    ~InviteEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }

    // tests
    void refreshNow();
    juce::String getGuideText() const { return guide.getTitleText(); }
    ShowCard& getCard() { return card; }
    WatchView* getView() { return view.get(); }
    void showHelp() { help.setVisible (true); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshNow(); }
    void timerCallback() override;
    void updateState();
    void updateMode();                          // the usual window, or the friend's one

    InviteProcessor& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;
    juce::Image mist;
    VoxButton languageButton, helpButton;
    StepBar steps;
    GuideLine guide;
    ShowCard card;
    HelpSheet help;
    std::unique_ptr<WatchView> view;
    VoxButton browserButton, leaveButton;
    juce::Point<int> viewSize { 1120, 690 };
    juce::Rectangle<int> footerArea, factsArea;
    juce::String hint;
    bool noPort = false;
    int stillTicks = 0, lastBlock = 0;
};
