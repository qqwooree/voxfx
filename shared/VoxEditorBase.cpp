#include "VoxEditorBase.h"
#include "VoxBinary.h"

static bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"); }

//==============================================================================
GuideLine::GuideLine() { addChildComponent (action); }

void GuideLine::setTexts (const juce::String& a, const juce::String& b)
{
    if (title == a && text == b) return;
    const bool fresh = title != a;
    title = a;
    text = b;
    if (fresh)
    {
        shown.snap (0.0f);
        shown.to (1.0f);
    }
    repaint();
}

void GuideLine::resized()
{
    const int w = action.getIdealWidth();
    action.setBounds (getWidth() - w, (getHeight() - 38) / 2, w, 38);
}

void GuideLine::paint (juce::Graphics& g)
{
    auto& lf = dynamic_cast<VoxLookAndFeel&> (getLookAndFeel());
    const float a = juce::jlimit (0.0f, 1.0f, (float) shown);
    auto r = getLocalBounds().toFloat().translated (0.0f, (1.0f - a) * 7.0f);
    if (action.isVisible()) r.removeFromRight ((float) action.getWidth() + 16.0f);
    g.setColour (lf.theme.ink.withAlpha (a));
    g.setFont (VoxLookAndFeel::display (24.0f));
    g.drawFittedText (title, r.removeFromTop (32.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (lf.theme.inkSoft.withAlpha (a));
    g.setFont (VoxLookAndFeel::font (14.5f));
    g.drawFittedText (text, r.toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
}

//==============================================================================
VoxEditorBase::VoxEditorBase (VoxProcessorBase& p, const VoxCopy& c)
    : AudioProcessorEditor (p), proc (p), lnf (VoxTheme::aeth()), theme (lnf.theme), copy (c),
      mist (juce::ImageCache::getFromMemory (VoxBinary::mist_a_jpg, VoxBinary::mist_a_jpgSize)),
      languageButton (VoxButton::Style::quiet, { "RU", "EN" }, {}, 13.0f),
      helpButton (VoxButton::Style::quiet, { "?", "?" }, {}, 17.0f),
      gearButton (VoxButton::Style::quiet, {}, "gear"),
      steps ({ { "Vocal", "Вокал" }, { "Word", "Слово" }, { "Sound", "Звучание" }, { "Into the song", "В песню" } }),
      vocal (p),
      recordButton (VoxButton::Style::light, { "Record", "Записать" }, "record", 17.0f),
      fileButton (VoxButton::Style::outlineOnDark, { "Open a file", "Открыть файл" }),
      demoButton (VoxButton::Style::quietOnDark, { "Try with an example", "Попробовать на примере" }, "play", 14.0f),
      doneButton (VoxButton::Style::light, { "Done", "Готово" }),
      cancelButton (VoxButton::Style::quietOnDark, { "Cancel", "Отмена" }),
      replaceButton (VoxButton::Style::quietOnDark, { "Change vocal", "Другой вокал" }, {}, 13.0f),
      listenButton (VoxButton::Style::primary, { "Listen", "Слушать" }, "play", 16.0f),
      dryButton (VoxButton::Style::quiet, { "Word only", "Только слово" }, {}, 13.0f),
      clip (p),
      help (c.help)
{
    setLookAndFeel (&lnf);

    // ---- header ----
    bpmLabel.setFont (VoxLookAndFeel::font (13.0f, true));
    bpmLabel.setJustificationType (juce::Justification::centredRight);
    bpmLabel.setColour (juce::Label::textColourId, theme.inkSoft);
    bpmLabel.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    bpmLabel.setEditable (true, true, false);
    bpmLabel.onEditorShow = [this]
    {
        if (auto* ed = bpmLabel.getCurrentTextEditor())
        {
            ed->setJustification (juce::Justification::centredRight);
            ed->setText (juce::String (proc.getBpm(), 1), false);
            ed->selectAll();
        }
    };
    bpmLabel.onTextChange = [this]
    {
        const double v = bpmLabel.getText().replaceCharacter (',', '.').getDoubleValue();
        if (v >= 30.0 && v <= 300.0 && std::abs (v - proc.getBpm()) > 0.05) proc.setManualBpm (v);
        updateState();
    };
    setHint (bpmLabel, { "Song tempo. Taken from your DAW by itself; click to type your own",
                         "Темп песни. Берётся из программы сам; нажми, чтобы вписать свой" });
    setHint (languageButton, { "Перейти на русский", "Switch to English" });
    setHint (helpButton, { "How the plug-in works, in four steps", "Как пользоваться плагином, за четыре шага" });
    setHint (gearButton, { "Settings: tempo, saving, language, switching the plug-in off", "Настройки: темп, сохранение, язык, выключение плагина" });
    languageButton.onClick = [this] { setLanguage (! VoxSettings::russian()); };
    helpButton.onClick = [this] { help.setVisible (true); help.toFront (false); };
    gearButton.onClick = [this] { showSettingsMenu(); };

    // ---- vocal ----
    setHint (recordButton, { "Records what plays on this track. Press it, then Play in %HOST",
                             "Записывает то, что играет на этой дорожке. Нажми, потом включи Play в %HOST" });
    setHint (fileButton, { "WAV, MP3, FLAC, AIFF or OGG. You can also drop a file onto the window",
                           "WAV, MP3, FLAC, AIFF или OGG. Файл можно и просто перетащить в окно" });
    setHint (demoButton, { "Loads a short sung phrase, so you can see how everything works",
                           "Загрузит короткую фразу, чтобы сразу посмотреть, как всё работает" });
    setHint (doneButton, { "Finish recording. It also ends by itself when the song stops",
                           "Закончить запись. Она закончится и сама, когда остановишь песню" });
    setHint (cancelButton, { "Leave without recording", "Выйти без записи" });
    setHint (replaceButton, { "Record again or open another file", "Записать заново или открыть другой файл" });
    setHint (vocal, { "Click a word to choose it. Drag its edges to adjust. Mouse wheel scrolls",
                      "Нажми на слово, чтобы выбрать. Края можно подвинуть. Колёсико листает запись" });
    recordButton.onClick = [this] { startRecording(); };
    fileButton.onClick = [this] { chooseFileToLoad(); };
    demoButton.onClick = [this] { loadExample(); };
    doneButton.onClick = [this] { proc.stopCapture(); updateState(); };
    cancelButton.onClick = [this] { proc.cancelCapture(); updateState(); };
    replaceButton.onClick = [this] { showVocalMenu(); };
    vocal.onWordPicked = [this] { proc.wordPicked = true; audition(); updateState(); };

    // ---- result ----
    setHint (listenButton, { "Plays the finished clip", "Проиграть готовый клип" });
    setHint (dryButton, { "Plays the chosen word without the effect, to compare", "Проиграть выбранное слово без эффекта, для сравнения" });
    setHint (clip, { "Hold and drag into the playlist. A click plays it", "Зажми и тащи в плейлист. Обычный клик проиграет клип" });
    auto listen = [this]
    {
        if (proc.getPlayKind() == VoxProcessorBase::PlayKind::preview) proc.stopPlayback();
        else { proc.wordPicked = proc.soundPicked = true; proc.playPreview(); }
        updateState();
    };
    listenButton.onClick = listen;
    clip.onClick = listen;
    dryButton.onClick = [this]
    {
        if (proc.getPlayKind() == VoxProcessorBase::PlayKind::selection) proc.stopPlayback();
        else proc.playSelection();
        updateState();
    };

    for (auto* b : std::initializer_list<juce::Component*> { &bpmLabel, &languageButton, &helpButton, &gearButton, &steps, &guide, &vocal, &listenButton, &dryButton, &clip })
        addAndMakeVisible (b);
    for (auto* b : { &recordButton, &fileButton, &demoButton, &doneButton, &cancelButton, &replaceButton })
        vocal.addChildComponent (b);

    // ---- styles ----
    const auto& presets = proc.getPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        auto card = std::make_unique<StyleCard>();
        const auto& preset = presets[(size_t) i];
        card->setTexts ({ preset.name.toRawUTF8(), preset.nameRu }, { preset.hintEn, preset.hintRu });
        card->drawPicture = [this, i] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) { drawStylePicture (g, i, r, col); };
        card->onClick = [this, i] { proc.applyPreset (i); soundChanged(); };
        card->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setHint (*card, { "One click: this style is applied and played", "Один клик: стиль включится и сразу прозвучит" });
        stylePage.addAndMakeVisible (*card);
        cards.push_back (std::move (card));
    }
    addPage ({ "Ready-made styles", "Готовые стили" }, stylePage);
}

VoxEditorBase::~VoxEditorBase()
{
    removeMouseListener (this);
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void VoxEditorBase::addPage (const VoxText& tab, juce::Component& c)
{
    tabNames.push_back (tab);
    pages.push_back (&c);
    addChildComponent (c);
}

void VoxEditorBase::finishSetup()
{
    tabs = std::make_unique<VoxSegments> (tabNames);
    tabs->onSelect = [this] (int i) { showPage (i); };
    setHint (*tabs, { "Take a ready-made style or set everything up yourself", "Возьми готовый стиль или настрой всё сам" });
    addAndMakeVisible (*tabs);
    addChildComponent (help);
    addMouseListener (this, true);

    setSize (defaultWidth, defaultHeight);
    showPage (0);
    proc.addChangeListener (this);
    startTimerHz (15);
    refreshNow();
}

void VoxEditorBase::showPage (int index)
{
    page = index;
    tabs->setSelected (index);
    for (int i = 0; i < (int) pages.size(); ++i)
        pages[(size_t) i]->setVisible (i == index);
}

float VoxEditorBase::presetValue (int index, const char* id) const
{
    for (auto& [name, value] : proc.getPresets()[(size_t) index].values)
        if (name == id) return value;
    return 0.0f;
}

//==============================================================================
void VoxEditorBase::paint (juce::Graphics& g)
{
    g.fillAll (theme.bg);
    if (mist.isValid())
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (0, 0, getWidth(), 190);
        g.setOpacity (0.55f);
        g.drawImage (mist, juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth(), 190.0f), juce::RectanglePlacement::fillDestination);
        g.setGradientFill ({ theme.bg.withAlpha (0.0f), 0.0f, 40.0f, theme.bg, 0.0f, 190.0f, false });
        g.fillRect (0, 0, getWidth(), 190);
    }

    drawLogo (g, { 45.0f, 38.0f }, 20.0f, theme.ink);
    g.setColour (theme.ink);
    const auto nameFont = VoxLookAndFeel::display (27.0f);
    g.setFont (nameFont);
    g.drawText (copy.name, 76, 20, 200, 36, juce::Justification::centredLeft);
    const int x = 76 + juce::GlyphArrangement::getStringWidthInt (nameFont, copy.name) + 14;
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (14.0f));
    g.drawFittedText (copy.tagline.get(), x, 22, bpmLabel.getX() - x - 8, 36, juce::Justification::centredLeft, 1, 0.85f);

    // footer
    auto f = footerArea.reduced (26, 0);
    const auto dot = f.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f);
    g.setColour (theme.inkSoft.withAlpha (hint.isEmpty() ? 0.45f : 0.9f));
    g.drawEllipse (dot.reduced (0.7f), 1.2f);
    g.setFont (VoxLookAndFeel::font (11.5f, true));
    g.drawText ("i", dot, juce::Justification::centred, false);
    static const VoxText idle { "Point at any button or knob: its explanation appears here", "Наведи мышку на любую кнопку или ручку: здесь появится объяснение" };
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText (hint.isEmpty() ? idle.get() : hint, f.withTrimmedLeft (9), juce::Justification::centredLeft, 1, 0.85f);
}

void VoxEditorBase::paintOverChildren (juce::Graphics& g)
{
    if (! fileOver) return;
    g.fillAll (theme.bg.withAlpha (0.86f));
    const auto r = getLocalBounds().toFloat().reduced (22.0f);
    juce::Path outline, dashed;
    outline.addRoundedRectangle (r, 20.0f);
    const float dashes[] = { 9.0f, 8.0f };
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (theme.ink.withAlpha (0.6f));
    g.fillPath (dashed);
    static const VoxText drop { "Let go to load the vocal", "Отпусти, и я загружу вокал" };
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::display (28.0f));
    g.drawText (drop.get(), r, juce::Justification::centred);
}

void VoxEditorBase::resized()
{
    if (tabs == nullptr) return;
    auto r = getLocalBounds();
    help.setBounds (r);

    auto h = r.removeFromTop (72).withTrimmedTop (20).withHeight (36).reduced (22, 0);
    gearButton.setBounds (h.removeFromRight (38));
    helpButton.setBounds (h.removeFromRight (36));
    languageButton.setBounds (h.removeFromRight (42));
    bpmLabel.setBounds (h.removeFromRight (84));

    footerArea = r.removeFromBottom (40);
    r.reduce (24, 0);
    steps.setBounds (r.removeFromTop (32));
    r.removeFromTop (14);
    guide.setBounds (r.removeFromTop (68));
    r.removeFromTop (8);
    vocal.setBounds (r.removeFromTop (156));
    r.removeFromTop (12);

    auto row = r.removeFromTop (92);
    auto left = row.removeFromLeft (146);
    listenButton.setBounds (left.removeFromTop (54));
    dryButton.setBounds (left.removeFromBottom (32));
    row.removeFromLeft (12);
    clip.setBounds (row);

    r.removeFromTop (16);
    tabs->setBounds (r.removeFromTop (36));
    r.removeFromTop (10);
    pageArea = r;
    for (auto* p : pages) p->setBounds (pageArea);

    auto s = stylePage.getLocalBounds();
    const int gap = 10, w = s.getWidth() + gap, ch = (s.getHeight() - gap) / 2;
    for (int i = 0; i < (int) cards.size(); ++i)
        cards[(size_t) i]->setBounds (w * (i % 3) / 3, (i / 3) * (ch + gap), w * (i % 3 + 1) / 3 - w * (i % 3) / 3 - gap, ch);

    layoutVocalButtons();
}

void VoxEditorBase::layoutVocalButtons()
{
    const auto v = vocal.getLocalBounds();
    auto row = v.withSizeKeepingCentre (v.getWidth(), 50).translated (0, -16);
    const int rw = recordButton.getIdealWidth() + 14, fw = fileButton.getIdealWidth();
    row = row.withSizeKeepingCentre (rw + 12 + fw, 50);
    recordButton.setBounds (row.removeFromLeft (rw));
    row.removeFromLeft (12);
    fileButton.setBounds (row);
    demoButton.setBounds (v.withSizeKeepingCentre (demoButton.getIdealWidth(), 34).withY (row.getBottom() + 12));

    const bool recorded = proc.getCapturedSeconds() > 0.0;
    const int dw = doneButton.getIdealWidth(), cw = cancelButton.getIdealWidth();
    auto bottom = v.withTop (v.getBottom() - 48).withHeight (36).withSizeKeepingCentre (recorded ? dw + 8 + cw : cw, 36);
    if (recorded)
    {
        doneButton.setBounds (bottom.removeFromLeft (dw));
        bottom.removeFromLeft (8);
    }
    cancelButton.setBounds (bottom);

    const int xw = replaceButton.getIdealWidth();
    replaceButton.setBounds (v.getRight() - xw - 8, 6, xw, 28);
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
    fileOver = false;
    repaint();
    for (auto& f : files)
        if (isAudioFile (juce::File (f)))
        {
            // our own clip let go over our own window
            if (juce::File (f) != proc.getLastExport())
                proc.loadFile (juce::File (f));
            break;
        }
}

void VoxEditorBase::mouseMove (const juce::MouseEvent& e)
{
    juce::String found;
    for (auto* c = e.originalComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (c->getProperties().contains ("hintRu"))
        {
            found = c->getProperties()[VoxSettings::russian() ? "hintRu" : "hintEn"].toString();
            const auto utf8 = found.toStdString();
            found = VoxText { utf8.c_str(), utf8.c_str() }.host();
            break;
        }
    if (hint != found)
    {
        hint = found;
        repaint (footerArea);
    }
}

//==============================================================================
void VoxEditorBase::changeListenerCallback (juce::ChangeBroadcaster*) { refreshNow(); }
void VoxEditorBase::timerCallback() { updateState(); }

void VoxEditorBase::audition()
{
    // over a running song the clip would only get in the way
    if (VoxSettings::autoPlay() && proc.hasSource() && ! proc.isHostPlaying())
        proc.playPreview();
}

void VoxEditorBase::soundChanged()
{
    if (! proc.hasSource() || proc.isCapturing()) return;
    proc.wordPicked = proc.soundPicked = true;
    audition();
    updateState();
}

void VoxEditorBase::startRecording()
{
    proc.startCapture();   // the old vocal stays until the new one is there
    updateState();
}

void VoxEditorBase::loadExample()
{
    proc.loadDemo();
    updateState();
}

void VoxEditorBase::setLanguage (bool ru)
{
    VoxSettings::setRussian (ru);
    hint.clear();
    guide.resized();
    layoutVocalButtons();
    clip.refresh();
    updateState();
    repaint();
    std::function<void (juce::Component&)> all = [&all] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
}

void VoxEditorBase::updateState()
{
    const bool cap = proc.isCapturing(), has = proc.hasSource() && ! cap;
    const auto kind = proc.getPlayKind();

    // where are we?
    const int step = ! has ? 0 : ! proc.wordPicked ? 1 : ! proc.soundPicked ? 2 : ! proc.resultExported ? 3 : 4;
    steps.setCurrent (step);

    // is the host running the plug-in at all?
    const auto block = proc.getBlockCounter();
    stillTicks = kind != VoxProcessorBase::PlayKind::none && block == lastBlock ? stillTicks + 1 : 0;
    lastBlock = block;

    updateGuide (step);

    const bool recorded = cap && proc.getCapturedSeconds() > 0.0;
    const bool layoutChanged = doneButton.isVisible() != recorded || recordButton.isVisible() != (! has && ! cap) || cancelButton.isVisible() != cap;
    for (auto* b : { &recordButton, &fileButton, &demoButton }) b->setVisible (! has && ! cap);
    doneButton.setVisible (recorded);
    cancelButton.setVisible (cap);
    replaceButton.setVisible (has);
    if (layoutChanged) layoutVocalButtons();

    if (vocal.highlightWords != (step == 1)) { vocal.highlightWords = step == 1; vocal.repaint(); }
    clip.setReady (has && proc.wordPicked, step == 3);

    static const VoxText listen { "Listen", "Слушать" }, stop { "Stop", "Стоп" }, dry { "Word only", "Только слово" }, stopDry { "Stop ", "Стоп" };
    const bool playing = kind == VoxProcessorBase::PlayKind::preview;
    listenButton.setText (playing ? stop : listen, playing ? "stop" : "play");
    dryButton.setText (kind == VoxProcessorBase::PlayKind::selection ? stopDry : dry);
    const bool canPlay = has && proc.wordPicked;
    listenButton.setEnabled (canPlay);
    dryButton.setEnabled (canPlay);
    listenButton.setAlpha (canPlay ? 1.0f : 0.35f);
    dryButton.setAlpha (canPlay ? 1.0f : 0.35f);

    // the sound controls wake up together with the vocal
    for (auto* p : pages)
    {
        p->setEnabled (has);
        p->setAlpha (has ? 1.0f : 0.4f);
    }
    tabs->setEnabled (has);
    tabs->setAlpha (has ? 1.0f : 0.4f);
    const bool modified = proc.isPresetModified();
    for (int i = 0; i < (int) cards.size(); ++i)
        cards[(size_t) i]->setState (has && i == proc.getCurrentPresetIndex(), modified);

    if (! bpmLabel.isBeingEdited())
    {
        const double bpm = proc.getBpm();
        const bool whole = std::abs (bpm - std::round (bpm)) < 0.05;
        bpmLabel.setText ((whole ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 1)) + " BPM", juce::dontSendNotification);
    }
}

// how far before the word the clip begins, in words
juce::String VoxEditorBase::distanceText() const
{
    const bool ru = VoxSettings::russian();
    const double beats = std::round (proc.getWordOffsetBeats() * 100.0) / 100.0, bar = proc.getBeatsPerBar();
    const double bars = beats / bar;
    const auto text = [&] (double v, VoxText one, VoxText few)
    {
        const bool whole = std::abs (v - std::round (v)) < 0.005;
        auto n = whole ? juce::String (juce::roundToInt (v)) : juce::String (v, 2).trimCharactersAtEnd ("0");
        if (ru) n = n.replaceCharacter ('.', ',');
        return n + " " + (whole && juce::roundToInt (v) == 1 ? one : few).get();
    };
    if (bars >= 0.999 && std::abs (bars - std::round (bars)) < 0.005)
        return text (bars, { "bar", "такт" }, { "bars", "такта" });      // 1, 2 or 4
    return text (beats, { "beat", "долю" }, { "beats", "доли" });
}

void VoxEditorBase::updateGuide (int step)
{
    VoxText title, text;
    juce::String titleArg, textArg;
    enum class Action { none, enable, save, reveal } act = Action::none;
    using Issue = VoxProcessorBase::Issue;
    const auto place = proc.getClipPlace();

    if (proc.isBypassed())
    {
        title = { "The plug-in is off", "Плагин выключен" };
        text = { "It neither records nor plays until you switch it on.", "Пока он выключен, он не записывает и не звучит." };
        act = Action::enable;
    }
    else if (stillTicks > 9)
    {
        title = { "No sound? Press Play in %HOST", "Нет звука? Нажми Play в %HOST" };
        text = { "Without music the plug-in falls asleep. If that doesn't help, check that the plug-in sits on a mixer track and is on.",
                 "Без музыки плагин засыпает. Если не помогло, проверь, что он стоит на дорожке микшера и включён." };
        if (isStandalone())
        {
            title = { "No sound? Choose a sound device", "Нет звука? Выбери звуковую карту" };
            text = { "Options at the top left, then Audio Settings.", "Кнопка Options слева вверху, затем Audio Settings." };
        }
    }
    else if (proc.isCapturing())
    {
        const bool started = proc.getCapturedSeconds() > 0.0;
        if (isStandalone())
        {
            title = { "Sing or say something", "Спой или скажи что-нибудь" };
            text = { "The microphone is being recorded. Press Done when you have enough.", "Идёт запись с микрофона. Хватит? Нажми «Готово»." };
        }
        else if (! started)
        {
            title = { "Now press Play in %HOST", "Теперь нажми Play в %HOST" };
            text = { "Recording starts together with the song. Begin a little before the word you need.",
                     "Запись начнётся вместе с песней. Включи чуть раньше нужного слова." };
        }
        else
        {
            title = { "Recording. Stop the song after your word", "Пишу. Останови песню после нужного слова" };
            text = { "Recording ends by itself when the song stops.", "Когда песня остановится, запись закончится сама." };
        }
    }
    else if (step == 0 || proc.getIssue() == Issue::nothingCaptured || proc.getIssue() == Issue::silence || proc.getIssue() == Issue::cantRead)
    {
        switch (proc.getIssue())
        {
            case Issue::nothingCaptured:
                title = { "Nothing was recorded", "Ничего не записалось" };
                text = { "Press Record first, then Play in %HOST. Recording ends when you stop the song.",
                         "Сначала нажми «Записать», потом Play в %HOST. Остановишь песню, и запись закончится." };
                break;
            case Issue::silence:
                title = { "Only silence was recorded", "Записалась тишина" };
                text = { "The plug-in has to sit on the mixer track where the vocal plays. Check that and record again.",
                         "Плагин должен стоять на той дорожке микшера, где звучит вокал. Проверь и запиши ещё раз." };
                break;
            case Issue::cantRead:
                title = { "This file didn't open", "Этот файл не открылся" };
                text = { "WAV, MP3, FLAC, AIFF and OGG will do.", "Подойдут WAV, MP3, FLAC, AIFF и OGG." };
                break;
            case Issue::none:
            case Issue::cantWrite:
                title = { "First, a vocal", "Сначала нужен вокал" };
                if (isStandalone())
                    text = { "Record yourself with the microphone, open a file or drop it here.", "Запиши себя в микрофон, открой файл или перетащи его сюда." };
                else
                    text = { "Press Record, then Play in %HOST: the plug-in takes the vocal from its track. A file works too, just drop it here.",
                             "Нажми «Записать», потом Play в %HOST: плагин возьмёт вокал со своей дорожки. Можно и файл, просто перетащи его сюда." };
                break;
        }
    }
    else if (proc.getIssue() == Issue::cantWrite)
    {
        title = { "The clip could not be saved", "Не получилось сохранить клип" };
        text = { "Check that the disk has space and the Music folder can be written to.", "Проверь место на диске и доступ к папке «Музыка»." };
        act = Action::save;
    }
    else if (step == 1)
    {
        title = copy.pickWord;
        text = { "The light blocks are the words I found. Click one and hear the result.", "Светлые блоки: слова, которые я нашёл. Нажми на любой и услышишь результат." };
    }
    else if (step == 2)
    {
        title = { "Choose how it should sound", "Выбери, как это будет звучать" };
        text = { "Click the styles below, each one plays right away. Another word? Click it above.", "Нажимай на стили внизу, каждый сразу прозвучит. Другое слово? Нажми на него сверху." };
    }
    else if (step == 3)
    {
        title = { "Like it? Drag the clip into the playlist", "Нравится? Тащи клип в плейлист" };
        text = { "Hold “Finished clip” and drag it onto an empty track in %HOST. Or keep trying styles.", "Зажми «Готовый клип» и перетащи на пустую дорожку в %HOST. Или пробуй стили дальше." };
        if (isStandalone())
            text = { "Hold “Finished clip” and drag it into your music program. Or keep trying styles.", "Зажми «Готовый клип» и перетащи в свою музыкальную программу. Или пробуй стили дальше." };
        act = Action::save;
    }
    else
    {
        act = Action::reveal;
        if (place.known)
        {
            if (proc.alignToBar)
                title = { "Done! Put the clip at the start of bar %N", "Готово! Положи клип в начало такта %N" };
            else
                title = { "Done! Put the clip at bar %N, beat %B", "Готово! Положи клип на такт %N, долю %B" };
            text = copy.placeKnown;
            titleArg = juce::String (place.bar);
        }
        else
        {
            title = { "Done! The clip starts %D before the word", "Готово! Начало клипа: за %D до слова" };
            text = copy.placeUnknown;
        }
    }

    auto t = title.host().replace ("%N", titleArg).replace ("%B", juce::String (place.beat, 2)).replace ("%D", distanceText());
    guide.setTexts (t, text.host());

    static const VoxText none, on { "Switch on", "Включить" }, save { "Save as a file", "Сохранить файлом" }, show { "Show the file", "Показать файл" };
    guide.action.setText (act == Action::enable ? on : act == Action::save ? save : act == Action::reveal ? show : none);
    guide.action.setVisible (act != Action::none);
    guide.resized();
    switch (act)
    {
        case Action::enable: guide.action.onClick = [this] { if (auto* b = proc.getBypassParameter()) b->setValueNotifyingHost (0.0f); updateState(); }; break;
        case Action::save:   guide.action.onClick = [this] { chooseExportFile(); }; break;
        case Action::reveal: guide.action.onClick = [this] { proc.getLastExport().revealToUser(); }; break;
        case Action::none:   guide.action.onClick = nullptr; break;
    }
}

//==============================================================================
void VoxEditorBase::showVocalMenu()
{
    static const VoxText rec { "Record again", "Записать заново" }, file { "Open a file...", "Открыть файл..." },
                         demo { "Example", "Пример" }, clear { "Remove the vocal", "Убрать вокал" };
    juce::PopupMenu m;
    m.addItem (1, rec.get());
    m.addItem (2, file.get());
    m.addItem (3, demo.get());
    m.addSeparator();
    m.addItem (4, clear.get());
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&replaceButton),
                     [safe = juce::Component::SafePointer<VoxEditorBase> (this)] (int id)
                     {
                         if (safe == nullptr) return;
                         if (id == 1) safe->startRecording();
                         if (id == 2) safe->chooseFileToLoad();
                         if (id == 3) safe->loadExample();
                         if (id == 4) { safe->proc.clearSource(); safe->updateState(); }
                     });
}

void VoxEditorBase::showSettingsMenu()
{
    static const VoxText file { "Open a vocal...", "Открыть вокал..." }, save { "Save the clip as...", "Сохранить клип как..." },
        folder { "Folder with my clips", "Папка с моими клипами" },
        play { "Play right after every change", "Сразу проигрывать после изменений" },
        align { "Start the clip on a bar line", "Подгонять начало клипа к такту" },
        tempo { "Type the tempo...", "Вписать темп..." }, sync { "Tempo from the DAW", "Темп из программы" },
        lang { "Русский язык", "English" }, off { "Switch the plug-in off", "Выключить плагин" };
    const bool has = proc.hasSource() && ! proc.isCapturing();
    juce::PopupMenu m;
    m.addItem (1, file.get());
    m.addItem (2, save.get(), has);
    m.addItem (3, folder.get());
    m.addSeparator();
    m.addItem (4, play.get(), true, VoxSettings::autoPlay());
    m.addItem (5, align.get(), true, proc.alignToBar);
    m.addSeparator();
    m.addItem (6, tempo.get());
    m.addItem (7, sync.get(), proc.isBpmManual(), ! proc.isBpmManual());
    m.addSeparator();
    m.addItem (8, lang.get());
    m.addItem (9, off.get(), true, proc.isBypassed());
    m.setLookAndFeel (&lnf);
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
                                 auto dir = self.proc.getRendersFolder();
                                 dir.createDirectory();
                                 dir.startAsProcess();
                                 break;
                             }
                             case 4: VoxSettings::setAutoPlay (! VoxSettings::autoPlay()); break;
                             case 5: self.proc.alignToBar = ! self.proc.alignToBar; self.proc.resultExported = false; break;
                             case 6: self.bpmLabel.showEditor(); break;
                             case 7: self.proc.clearManualBpm(); break;
                             case 8: self.setLanguage (! VoxSettings::russian()); break;
                             case 9:
                                 if (auto* b = self.proc.getBypassParameter())
                                     b->setValueNotifyingHost (self.proc.isBypassed() ? 0.0f : 1.0f);
                                 break;
                             default: break;
                         }
                         self.updateState();
                     });
}

void VoxEditorBase::chooseFileToLoad()
{
    static const VoxText title { "Open a vocal", "Открыть вокал" };
    chooser = std::make_unique<juce::FileChooser> (title.get(), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<VoxEditorBase> (this)] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr) return;
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                                  safe->proc.loadFile (f);
                          });
}

void VoxEditorBase::chooseExportFile()
{
    static const VoxText title { "Save the clip", "Сохранить клип" };
    auto folder = proc.getRendersFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (title.get(), folder.getNonexistentChildFile (copy.name, ".wav"), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<VoxEditorBase> (this)] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr) return;
                              auto f = fc.getResult();
                              if (f != juce::File())
                                  safe->proc.exportResult (f.withFileExtension ("wav"));
                          });
}
