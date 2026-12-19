#include "VoxEditorBase.h"

static bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"); }

VoxEditorBase::VoxEditorBase (VoxProcessorBase& p, const juce::String& ttl, const juce::String& sub)
    : AudioProcessorEditor (p), proc (p), lnf (VoxTheme::paper()), theme (lnf.theme), wave (p, lnf.theme),
      title (ttl), subtitle (sub)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (wave);

    // ---- header ----
    int id = 1;
    for (auto& preset : proc.getPresets())
        presetBox.addItem (preset.name, id++);
    presetBox.setTextWhenNothingSelected ("Preset");
    presetBox.setTooltip ("Factory presets (choosing the same one again resets it)");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            proc.applyPreset (idx);
    };
    addAndMakeVisible (presetBox);

    powerButton.getProperties().set ("link", true);
    powerButton.getProperties().set ("icon", "power");
    powerButton.getProperties().set ("iconSize", 20.0f);
    powerButton.setTooltip ("Bypass");
    powerButton.onClick = [this]
    {
        if (auto* b = proc.apvts.getParameter ("bypass"))
            b->setValueNotifyingHost (proc.isBypassed() ? 0.0f : 1.0f);
        updateState();
    };
    addAndMakeVisible (powerButton);

    gearButton.getProperties().set ("link", true);
    gearButton.getProperties().set ("icon", "gear");
    gearButton.getProperties().set ("iconSize", 20.0f);
    gearButton.setTooltip ("Settings");
    gearButton.onClick = [this] { showSettingsMenu(); };
    addAndMakeVisible (gearButton);

    bpmLabel.setFont (VoxLookAndFeel::mono (12.0f));
    bpmLabel.setJustificationType (juce::Justification::centredRight);
    bpmLabel.setColour (juce::Label::textColourId, theme.inkSoft);
    bpmLabel.setTooltip ("Tempo used for the synced lengths (follows the DAW). Double-click to type your own.");
    bpmLabel.setEditable (false, true, false);
    bpmLabel.onEditorShow = [this]
    {
        if (auto* ed = bpmLabel.getCurrentTextEditor())
        {
            ed->setText (juce::String (proc.getBpm(), 1), false);
            ed->selectAll();
        }
    };
    bpmLabel.onTextChange = [this]
    {
        const double v = bpmLabel.getText().getDoubleValue();
        if (v >= 30.0 && v <= 300.0) proc.setManualBpm (v);
        updateState();
    };
    addAndMakeVisible (bpmLabel);

    // ---- transport row ----
    captureButton.getProperties().set ("primary", true);
    captureButton.getProperties().set ("corner", 8.0f);
    captureButton.setTooltip ("Record the audio playing through this track. Press, then play your DAW. "
                              "Capture stops by itself when the DAW stops (or press again).");
    captureButton.onClick = [this]
    {
        if (proc.isCapturing()) proc.stopCapture();
        else { wave.setMode (WaveformView::Mode::source); proc.startCapture(); }
        updateState();
    };
    addAndMakeVisible (captureButton);

    playButton.getProperties().set ("icon", "play");
    playButton.getProperties().set ("iconSize", 13.0f);
    playButton.getProperties().set ("corner", 8.0f);
    playButton.setTooltip ("Listen to the selected word");
    playButton.onClick = [this]
    {
        if (proc.getPlayKind() == VoxProcessorBase::PlayKind::selection) proc.stopPlayback();
        else { wave.setMode (WaveformView::Mode::source); proc.playSelection(); }
        updateState();
    };
    addAndMakeVisible (playButton);

    previewButton.getProperties().set ("corner", 8.0f);
    previewButton.setTooltip ("Listen to the processed result");
    previewButton.onClick = [this]
    {
        if (proc.getPlayKind() == VoxProcessorBase::PlayKind::preview) proc.stopPlayback();
        else { wave.setMode (WaveformView::Mode::result); proc.playPreview(); }
        updateState();
    };
    addAndMakeVisible (previewButton);

    dragButton.getProperties().set ("link", true);
    dragButton.getProperties().set ("icon", "download");
    dragButton.getProperties().set ("iconSize", 16.0f);
    dragButton.setTooltip ("Drag into your DAW playlist to drop the rendered audio. "
                           "Click to save the WAV into Music/Aeth Renders.");
    dragButton.onDragExport = [this] { return proc.exportResult(); };
    dragButton.onClick = [this]
    {
        const auto f = proc.exportResult();
        if (f.existsAsFile())
            f.revealToUser();
    };
    addAndMakeVisible (dragButton);

    statusLabel.setFont (VoxLookAndFeel::font (12.0f));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setColour (juce::Label::textColourId, theme.inkSoft);
    addAndMakeVisible (statusLabel);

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
    g.fillAll (theme.bg);

    // soft clouds behind the title
    VoxUI::drawMist (g, headerArea.toFloat().withWidth (b.getWidth() * 0.62f).expanded (0, 20), theme.panel);

    // title + subtitle
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::font (38.0f, true, 0.04f));
    g.drawText (title, 28, headerArea.getY() + 18, 360, 44, juce::Justification::left);
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (11.0f, true, 0.42f));
    g.drawText (subtitle, 30, headerArea.getY() + 62, 400, 16, juce::Justification::left);

    // control band
    g.setColour (theme.band);
    g.fillRect (bodyArea);
    g.setColour (theme.line);
    g.drawHorizontalLine (bodyArea.getY(), 0.0f, b.getWidth());
    g.drawHorizontalLine (bodyArea.getBottom(), 0.0f, b.getWidth());

    // separator in the transport row
    if (transportSeparatorX > 0)
        drawVerticalRule (g, transportSeparatorX, captureButton.getY() + 8, captureButton.getBottom() - 8);

    // status dot
    const auto sb = statusLabel.getBounds().toFloat();
    g.setColour (proc.isCapturing() ? juce::Colour (0xffb3261e) : (proc.isBypassed() ? theme.line : theme.ink.withAlpha (0.65f)));
    g.fillEllipse (sb.getX() - 14.0f, sb.getCentreY() - 3.5f, 7.0f, 7.0f);

    paintBody (g);
}

void VoxEditorBase::drawSectionLabel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text) const
{
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::font (12.5f, true, 0.3f));
    g.drawText (text, r, juce::Justification::centredLeft);
}

void VoxEditorBase::drawVerticalRule (juce::Graphics& g, int x, int y0, int y1) const
{
    g.setColour (theme.line);
    g.drawVerticalLine (x, (float) y0, (float) y1);
}

void VoxEditorBase::resized()
{
    auto r = getLocalBounds();
    headerArea = r.removeFromTop (96);

    auto h = headerArea.reduced (24, 0).withTrimmedTop (26).withHeight (36);
    gearButton.setBounds (h.removeFromRight (36));
    h.removeFromRight (2);
    powerButton.setBounds (h.removeFromRight (36));
    h.removeFromRight (12);
    presetBox.setBounds (h.removeFromRight (190));
    h.removeFromRight (12);
    bpmLabel.setBounds (h.removeFromRight (110));

    r.removeFromTop (4);
    wave.setBounds (r.removeFromTop (244).reduced (24, 0));

    r.removeFromTop (16);
    auto row = r.removeFromTop (46).reduced (24, 0);
    captureButton.setBounds (row.removeFromLeft (170));
    row.removeFromLeft (12);
    playButton.setBounds (row.removeFromLeft (120));
    row.removeFromLeft (12);
    previewButton.setBounds (row.removeFromLeft (140));
    row.removeFromLeft (14);
    transportSeparatorX = row.getX();
    row.removeFromLeft (14);
    dragButton.setBounds (row.withSizeKeepingCentre (juce::jmin (row.getWidth(), 190), row.getHeight()));

    r.removeFromTop (18);
    auto footer = r.removeFromBottom (36);
    statusLabel.setBounds (footer.reduced (40, 0));
    bodyArea = r;
    layoutBody (bodyArea);
}

//==============================================================================
bool VoxEditorBase::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (isAudioFile (juce::File (f)))
            return true;
    return false;
}

void VoxEditorBase::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
    {
        juce::File file (f);
        if (isAudioFile (file))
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
    const bool cap = proc.isCapturing();
    if ((bool) captureButton.getProperties().getWithDefault ("recording", false) != cap)
    {
        captureButton.getProperties().set ("recording", cap);
        captureButton.setButtonText (cap ? "STOP" : "CAPTURE");
        captureButton.repaint();
    }

    const bool has = proc.hasSource();
    const auto kind = proc.getPlayKind();
    const bool playingSel = kind == VoxProcessorBase::PlayKind::selection;
    const bool playingOut = kind == VoxProcessorBase::PlayKind::preview;
    if (playButton.getButtonText() != (playingSel ? "STOP" : "PLAY"))
    {
        playButton.getProperties().set ("icon", playingSel ? "stop" : "play");
        playButton.setButtonText (playingSel ? "STOP" : "PLAY");
    }
    previewButton.setButtonText (playingOut ? "STOP" : "PREVIEW");
    playButton.setEnabled (has && ! cap);
    previewButton.setEnabled (has && ! cap);
    dragButton.setEnabled (has && ! cap);

    const bool bypassed = proc.isBypassed();
    if ((bool) powerButton.getProperties().getWithDefault ("off", false) != bypassed)
    {
        powerButton.getProperties().set ("off", bypassed);
        powerButton.repaint();
    }

    const int presetId = proc.getCurrentPresetIndex() + 1;
    if (presetBox.getSelectedId() != presetId)
        presetBox.setSelectedId (presetId, juce::dontSendNotification);

    if (! bpmLabel.isBeingEdited())
    {
        const double bpm = proc.getBpm();
        const bool whole = std::abs (bpm - std::round (bpm)) < 0.01;
        bpmLabel.setText ((proc.isBpmManual() ? "* " : "")
                              + (whole ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 1)) + " BPM  "
                              + juce::String (proc.getTimeSigNumerator()) + "/" + juce::String (proc.getTimeSigDenominator()),
                          juce::dontSendNotification);
    }

    const auto st = bypassed ? juce::String ("Bypassed") : proc.getStatus();
    if (statusLabel.getText() != st || bypassed != (bool) statusLabel.getProperties().getWithDefault ("bypassed", false))
    {
        statusLabel.getProperties().set ("bypassed", bypassed);
        statusLabel.setText (st, juce::dontSendNotification);
        repaint (statusLabel.getBounds().expanded (20, 0));
    }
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
    m.addItem (6, "Set tempo manually...");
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
                             case 6: self.bpmLabel.showEditor(); break;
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
