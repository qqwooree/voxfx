#pragma once

#include "IntakeProcessor.h"
#include "VoxEditorBase.h"

// The dark card: asks for a link, shows the download, then the beat itself with play and seek.
class BeatCard : public juce::Component, private juce::Timer
{
public:
    explicit BeatCard (IntakeProcessor&);

    void refresh();
    std::function<void (const juce::String&)> onLink;     // text from the field or the clipboard
    std::function<void()> onOpenFile, onChange;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { mouseDown (e); }

    juce::TextEditor field;
    VoxButton pasteButton, fileButton, cancelButton, playButton, clickButton, changeButton;

private:
    void timerCallback() override;
    void labelPaste();
    juce::Rectangle<float> wave() const;

    IntakeProcessor& proc;
    float shownProgress = 0.0f, spin = 0.0f;
    bool loaded = false, busy = false;
    double seekHold = -1.0;
};

// One result: caption, a big value, what it means. A click copies the value.
class BeatTile : public juce::Component
{
public:
    explicit BeatTile (const VoxText& captionText);
    void set (const juce::String& value, const juce::String& unit, const juce::String& line, const juce::String& toCopy);
    void addButton (VoxButton&);                           // right side of the caption

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { over.to (1.0f); }
    void mouseExit (const juce::MouseEvent&) override  { over.to (0.0f); }
    void mouseUp (const juce::MouseEvent&) override;

private:
    VoxText caption;
    juce::String value, unit, line, copyText;
    juce::Array<VoxButton*> buttons;
    VoxFade over { *this }, copied { *this, 9.0f }, shown { *this, 9.0f };
    int copyCount = 0;
};

// Two octaves; the notes of the key are marked, a click plays one in the tuning of the beat.
class KeyStrip : public juce::Component
{
public:
    explicit KeyStrip (IntakeProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { const int k = keyAt (e.position); if (k >= 0 && k != pressed) press (k); }
    void mouseUp (const juce::MouseEvent&) override { pressed = -1; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override { const int k = keyAt (e.position); if (k != hover) { hover = k; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    static constexpr int keys = 24, lowest = 60;
    juce::Rectangle<float> keyArea (int index) const;

private:
    int keyAt (juce::Point<float>) const;
    void press (int);
    IntakeProcessor& proc;
    int hover = -1, pressed = -1;
};

class OptionRow : public juce::Component
{
public:
    OptionRow (const VoxText& t) : text (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void set (bool isOn, bool usable) { on.to (isOn ? 1.0f : 0.0f); if (enabled != usable) { enabled = usable; repaint(); } }
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (enabled && contains (e.getPosition()) && onClick != nullptr) onClick(); }

private:
    VoxText text;
    bool enabled = true;
    VoxFade on { *this, 18.0f };
};

// The file for the playlist
class BeatClip : public juce::Component
{
public:
    explicit BeatClip (IntakeProcessor& p) : proc (p) {}
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { over.to (1.0f); }
    void mouseExit (const juce::MouseEvent&) override  { over.to (0.0f); }
    void mouseDown (const juce::MouseEvent&) override  { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    std::function<void()> onTaken;

private:
    IntakeProcessor& proc;
    bool dragging = false;
    VoxFade over { *this }, focus { *this, 8.0f };
};

// Beats that were opened before
class RecentList : public juce::Component
{
public:
    RecentList() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void refresh() { items = IntakeProcessor::getRecents(); repaint(); }
    bool isEmpty() const { return items.empty(); }
    std::function<void (const juce::File&)> onPick;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int r = rowAt (e.y); if (r != hover) { hover = r; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { const int r = rowAt (e.y); if (r >= 0 && onPick != nullptr) onPick (items[(size_t) r].file); }

private:
    static constexpr int head = 30, row = 36;
    int rowAt (int y) const { const int r = (y - head) / row; return y >= head && r < shown() ? r : -1; }
    int shown() const { return juce::jmin ((int) items.size(), (getHeight() - head) / row); }
    std::vector<IntakeProcessor::Recent> items;
    int hover = -1;
};

//==============================================================================
class IntakeEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer,
                     public juce::FileDragAndDropTarget, public juce::TextDragAndDropTarget,
                     private juce::ChangeListener, private juce::Timer
{
public:
    explicit IntakeEditor (IntakeProcessor&);
    ~IntakeEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { setDragOver (true); }
    void fileDragExit (const juce::StringArray&) override            { setDragOver (false); }
    void filesDropped (const juce::StringArray&, int, int) override;
    bool isInterestedInTextDrag (const juce::String& s) override { return YouTubeLink::parse (s).isValid(); }
    void textDragEnter (const juce::String&, int, int) override  { setDragOver (true); }
    void textDragExit (const juce::String&) override             { setDragOver (false); }
    void textDropped (const juce::String& s, int, int) override  { setDragOver (false); takeLink (s); }

    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }

    // tests
    void refreshNow();
    int getStep() const { return steps.getCurrent(); }
    juce::String getGuideText() const { return guide.getTitleText(); }
    BeatCard& getCard() { return card; }
    void showHelp() { help.setVisible (true); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshNow(); }
    void timerCallback() override;
    void updateState();
    void takeLink (const juce::String&);
    void chooseFile();
    void showKeyMenu();
    void showSettingsMenu();
    void setLanguage (bool russian);
    void setDragOver (bool b) { dragOver = b; repaint(); }

    IntakeProcessor& proc;
    VoxLookAndFeel lnf;
    const VoxTheme& theme;
    juce::Image mist;

    VoxButton languageButton, helpButton, gearButton;
    StepBar steps;
    GuideLine guide;
    BeatCard card;
    BeatTile keyTile, tuneTile, tempoTile;
    VoxButton keyButton, halfButton, doubleButton;
    KeyStrip strip;
    OptionRow detuneOption, startOption;
    BeatClip clip;
    RecentList recents;
    HelpSheet help;

    juce::Rectangle<int> footerArea, notesArea;
    juce::String hint;
    bool dragOver = false;
    int stillTicks = 0, lastBlock = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};
