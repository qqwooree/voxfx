#include "VoxEditorBase.h"

VoxEditorBase::VoxEditorBase (VoxProcessorBase& p, const VoxTheme& t, const juce::String& ttl,
                              const juce::String& sub, const juce::String& play)
    : AudioProcessorEditor (p), proc (p), lnf (t), theme (lnf.theme), wave (p, lnf.theme),
      gearButton (lnf.theme), title (ttl), subtitle (sub), playText (play)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (wave);

    captureButton.getProperties().set ("primary", true);
    captureButton.setTooltip ("Record the audio playing through this track. Press, then play your DAW. "
                              "Capture stops by itself when the DAW stops (or press again).");
    captureButton.onClick = [this]
    {
        if (proc.isCapturing()) proc.stopCapture();
        else { wave.setMode (WaveformView::Mode::source); proc.startCapture(); }
        updateState();
    };
    addAndMakeVisible (captureButton);

    playButton.setButtonText (playText);
    playButton.setTooltip ("Listen to the selected word");
    playButton.onClick = [this]
    {
        if (proc.getPlayKind() == VoxProcessorBase::PlayKind::selection) proc.stopPlayback();
        else { wave.setMode (WaveformView::Mode::source); proc.playSelection(); }
        updateState();
    };
    addAndMakeVisible (playButton);

    previewButton.setTooltip ("Listen to the processed result");
    previewButton.onClick = [this]
    {
        if (proc.getPlayKind() == VoxProcessorBase::PlayKind::preview) proc.stopPlayback();
        else { wave.setMode (WaveformView::Mode::result); proc.playPreview(); }
        updateState();
    };
    addAndMakeVisible (previewButton);

    dragButton.getProperties().set ("primary", true);
    dragButton.setTooltip ("Drag this button into your DAW playlist to drop the rendered audio. "
                           "Click to save the WAV into Music/VoxFX Renders.");
    dragButton.onDragExport = [this] { return proc.exportResult(); };
    dragButton.onClick = [this]
    {
        const auto f = proc.exportResult();
        if (f.existsAsFile())
            f.revealToUser();
    };
    addAndMakeVisible (dragButton);

    for (auto* b : { &viewSource, &viewResult })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        addAndMakeVisible (b);
    }
    viewSource.setToggleState (true, juce::dontSendNotification);
    viewSource.setTooltip ("Show the captured / loaded audio and select a word");
    viewResult.setTooltip ("Show the rendered result");
    viewSource.onClick = [this] { if (viewSource.getToggleState()) wave.setMode (WaveformView::Mode::source); };
    viewResult.onClick = [this] { if (viewResult.getToggleState()) wave.setMode (WaveformView::Mode::result); };

    prevWord.onClick = [this] { proc.selectNextWord (-1); };
    nextWord.onClick = [this] { proc.selectNextWord (1); };
    prevWord.setTooltip ("Previous word");
    nextWord.setTooltip ("Next word");
    addAndMakeVisible (prevWord);
    addAndMakeVisible (nextWord);

    wordCaption.setText ("WORD", juce::dontSendNotification);
    wordCaption.setFont (VoxLookAndFeel::font (11.0f, true, 0.15f));
    wordCaption.setColour (juce::Label::textColourId, theme.text.withAlpha (0.85f));
    addAndMakeVisible (wordCaption);

    wordLabel.setFont (VoxLookAndFeel::font (11.5f, true));
    wordLabel.setJustificationType (juce::Justification::centred);
    wordLabel.setColour (juce::Label::textColourId, theme.accent);
    addAndMakeVisible (wordLabel);

    for (auto* l : { &bpmValue, &sigValue })
    {
        l->setFont (VoxLookAndFeel::font (13.0f, true));
        l->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    }
    bpmValue.setEditable (false, true, false);
    bpmValue.setTooltip ("Tempo (follows the DAW). Double-click to type your own; reset in the settings menu.");
    bpmValue.onTextChange = [this]
    {
        const double v = bpmValue.getText().getDoubleValue();
        if (v >= 30.0 && v <= 300.0) proc.setManualBpm (v);
        updateState();
    };
    sigValue.setTooltip ("Time signature (from the DAW)");

    statusLabel.setFont (VoxLookAndFeel::font (11.0f, false, 0.03f));
    statusLabel.setJustificationType (juce::Justification::centred);
    statusLabel.setColour (juce::Label::textColourId, theme.textDim);
    addAndMakeVisible (statusLabel);

    gearButton.setTooltip ("Settings");
    gearButton.onClick = [this] { showSettingsMenu(); };
    addAndMakeVisible (gearButton);

    proc.addChangeListener (this);
    startTimerHz (15);
}

VoxEditorBase::~VoxEditorBase()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void VoxEditorBase::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    // background with glow
    juce::ColourGradient bg (theme.bgTop, b.getCentreX(), 0.0f, theme.bgBottom, b.getCentreX(), b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();
    juce::ColourGradient glow (theme.accent2.withAlpha (0.30f), b.getWidth() * 0.65f, -20.0f,
                               theme.accent2.withAlpha (0.0f), b.getWidth() * 0.65f, b.getHeight() * 0.45f, true);
    g.setGradientFill (glow);
    g.fillRect (b);
    juce::ColourGradient glow2 (theme.accent.withAlpha (0.16f), b.getCentreX(), b.getBottom() + 30.0f,
                                theme.accent.withAlpha (0.0f), b.getCentreX(), b.getBottom() - 160.0f, true);
    g.setGradientFill (glow2);
    g.fillRect (b);

    // frame
    g.setColour (theme.accent.withAlpha (0.35f));
    g.drawRoundedRectangle (b.reduced (2.0f), 12.0f, 1.2f);

    // logo: rounded badge with stacked bars
    auto logo = juce::Rectangle<float> (18.0f, (float) headerArea.getCentreY() - 19.0f, 38.0f, 38.0f);
    juce::ColourGradient lg (theme.accent, logo.getX(), logo.getY(), theme.accent2, logo.getRight(), logo.getBottom(), false);
    g.setGradientFill (lg);
    g.fillRoundedRectangle (logo, 10.0f);
    g.setColour (juce::Colour (0xff0b0614));
    const float heights[] = { 0.35f, 0.7f, 0.5f, 0.85f, 0.45f };
    for (int i = 0; i < 5; ++i)
    {
        const float bh = heights[i] * 24.0f;
        g.fillRoundedRectangle (logo.getX() + 7.0f + i * 5.2f, logo.getCentreY() - bh * 0.5f, 3.0f, bh, 1.5f);
    }

    // title
    g.setColour (theme.text);
    g.setFont (VoxLookAndFeel::font (25.0f, true, 0.22f));
    g.drawText (title, 66, headerArea.getY() + 10, 300, 28, juce::Justification::left);
    g.setColour (theme.accent.withAlpha (0.85f));
    g.setFont (VoxLookAndFeel::font (10.0f, true, 0.3f));
    g.drawText (subtitle, 68, headerArea.getY() + 38, 300, 14, juce::Justification::left);

    // BPM / time signature boxes
    g.setFont (VoxLookAndFeel::font (9.0f, true, 0.2f));
    for (auto [box, cap] : { std::pair { bpmBoxArea, juce::String ("BPM") }, std::pair { sigBoxArea, juce::String ("TIME SIG") } })
    {
        g.setColour (theme.textDim);
        g.drawText (cap, box.withHeight (12).translated (0, -14), juce::Justification::centred);
        g.setColour (theme.bgBottom.withAlpha (0.8f));
        g.fillRoundedRectangle (box.toFloat(), 7.0f);
        g.setColour (theme.panelEdge.brighter (0.3f));
        g.drawRoundedRectangle (box.toFloat(), 7.0f, 1.0f);
    }

    paintBody (g);
}

void VoxEditorBase::resized()
{
    auto r = getLocalBounds();
    headerArea = r.removeFromTop (70);

    auto h = headerArea.reduced (16, 0);
    gearButton.setBounds (h.removeFromRight (26).withSizeKeepingCentre (24, 24).translated (0, 6));
    h.removeFromRight (12);
    sigBoxArea = h.removeFromRight (62).withSizeKeepingCentre (62, 26).translated (0, 7);
    h.removeFromRight (10);
    bpmBoxArea = h.removeFromRight (62).withSizeKeepingCentre (62, 26).translated (0, 7);
    bpmValue.setBounds (bpmBoxArea);
    sigValue.setBounds (sigBoxArea);

    statusLabel.setBounds (r.removeFromBottom (24).reduced (16, 0));
    layoutBody (r.reduced (16, 0));
}

void VoxEditorBase::layoutTransport (juce::Rectangle<int> row)
{
    const int gap = 10;
    const int w = (row.getWidth() - gap * 3) / 4;
    for (auto* b : std::initializer_list<juce::Button*> { &captureButton, &playButton, &previewButton, &dragButton })
    {
        b->setBounds (row.removeFromLeft (w));
        row.removeFromLeft (gap);
    }
}

void VoxEditorBase::layoutWordRow (juce::Rectangle<int> row, bool withWordNavigator)
{
    auto right = row.removeFromRight (150);
    viewResult.setBounds (right.removeFromRight (74).reduced (0, 2));
    right.removeFromRight (2);
    viewSource.setBounds (right.removeFromRight (74).reduced (0, 2));

    wordCaption.setVisible (withWordNavigator);
    prevWord.setVisible (withWordNavigator);
    nextWord.setVisible (withWordNavigator);
    wordLabel.setVisible (withWordNavigator);
    if (! withWordNavigator) return;

    wordCaption.setBounds (row.removeFromLeft (44));
    prevWord.setBounds (row.removeFromLeft (26).reduced (0, 2));
    wordLabel.setBounds (row.removeFromLeft (170));
    nextWord.setBounds (row.removeFromLeft (26).reduced (0, 2));
}

//==============================================================================
bool VoxEditorBase::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"))
            return true;
    return false;
}

void VoxEditorBase::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
    {
        juce::File file (f);
        if (file.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"))
        {
            wave.setMode (WaveformView::Mode::source);
            proc.loadFile (file);
            break;
        }
    }
}

//==============================================================================
void VoxEditorBase::changeListenerCallback (juce::ChangeBroadcaster*)
{
    wave.refresh();
    updateState();
}

void VoxEditorBase::timerCallback()
{
    updateState();
}

void VoxEditorBase::updateState()
{
    // capture button
    const bool cap = proc.isCapturing();
    captureButton.getProperties().set ("recording", cap);
    captureButton.setButtonText (cap ? "STOP CAPTURE" : "CAPTURE");
    captureButton.repaint();

    const bool has = proc.hasSource();
    const auto kind = proc.getPlayKind();
    playButton.setButtonText (kind == VoxProcessorBase::PlayKind::selection ? juce::String ("STOP") : playText);
    previewButton.setButtonText (kind == VoxProcessorBase::PlayKind::preview ? juce::String ("STOP") : juce::String ("PREVIEW"));
    playButton.setEnabled (has && ! cap);
    previewButton.setEnabled (has && ! cap);
    dragButton.setEnabled (has && ! cap);
    viewResult.setEnabled (has);

    const bool showResult = wave.getMode() == WaveformView::Mode::result;
    viewResult.setToggleState (showResult, juce::dontSendNotification);
    viewSource.setToggleState (! showResult, juce::dontSendNotification);

    // tempo
    if (! bpmValue.isBeingEdited())
    {
        const double bpm = proc.getBpm();
        const bool whole = std::abs (bpm - std::round (bpm)) < 0.01;
        bpmValue.setText (whole ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 1), juce::dontSendNotification);
        bpmValue.setColour (juce::Label::textColourId, proc.isBpmManual() ? theme.accent : theme.text);
    }
    sigValue.setText (juce::String (proc.getTimeSigNumerator()) + "/" + juce::String (proc.getTimeSigDenominator()),
                      juce::dontSendNotification);

    // word navigator
    const auto& ws = proc.getWords();
    const int idx = proc.getCurrentWordIndex();
    const auto sel = proc.getSelection();
    const double rate = proc.getSourceRate();
    juce::String wt;
    if (! has) wt = "-";
    else
        wt = (idx >= 0 ? juce::String (idx + 1) : juce::String ("*")) + " / " + juce::String ((int) ws.size())
             + "   " + VoxUI::formatTime (sel.getStart() / rate) + " - " + VoxUI::formatTime (sel.getEnd() / rate);
    wordLabel.setText (wt, juce::dontSendNotification);
    prevWord.setEnabled (has && ! ws.empty());
    nextWord.setEnabled (has && ! ws.empty());

    statusLabel.setText (proc.getStatus(), juce::dontSendNotification);
    updateExtra();
}

//==============================================================================
void VoxEditorBase::showSettingsMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Load audio file...");
    m.addItem (2, "Export WAV as...", proc.hasSource());
    m.addItem (3, "Open renders folder");
    m.addItem (4, "Clear audio", proc.hasSource());
    m.addSeparator();
    m.addItem (5, "Sync tempo to DAW", proc.isBpmManual(), ! proc.isBpmManual());
    addExtraMenuItems (m);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearButton),
                     [safe = juce::Component::SafePointer<VoxEditorBase> (this)] (int id)
                     {
                         if (safe == nullptr || id == 0) return;
                         auto& self = *safe;
                         switch (id)
                         {
                             case 1: self.chooseFileToLoad(); break;
                             case 2: self.chooseExportFile(); break;
                             case 3:
                             {
                                 auto folder = self.proc.getRendersFolder();
                                 folder.createDirectory();
                                 folder.startAsProcess();
                                 break;
                             }
                             case 4: self.proc.clearSource(); self.wave.setMode (WaveformView::Mode::source); break;
                             case 5: self.proc.clearManualBpm(); break;
                             default: self.handleExtraMenuItem (id); break;
                         }
                         self.updateState();
                     });
}

void VoxEditorBase::chooseFileToLoad()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a vocal", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<VoxEditorBase> (this)] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr) return;
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                              {
                                  safe->wave.setMode (WaveformView::Mode::source);
                                  safe->proc.loadFile (f);
                              }
                          });
}

void VoxEditorBase::chooseExportFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Export WAV", proc.getRendersFolder().getChildFile (title + ".wav"), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<VoxEditorBase> (this)] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr) return;
                              auto f = fc.getResult();
                              if (f != juce::File())
                                  safe->proc.exportResult (f.withFileExtension ("wav"));
                          });
}
