#include "InviteEditor.h"
#include "InviteLogo.h"
#include "VoxBinary.h"

using Stage = InviteProcessor::Stage;
static const juce::Colour paper { 0xfff4f5f5 };

//==============================================================================
ShowCard::ShowCard (InviteProcessor& p)
    : inviteButton (VoxButton::Style::light, { "Invite", "Пригласить" }, {}, 17.0f),
      watchButton (VoxButton::Style::outlineOnDark, { "Watch a friend", "Смотреть у друга" }, {}, 16.0f),
      copyButton (VoxButton::Style::light, { "Copy the link", "Скопировать ссылку" }, {}, 16.0f),
      pageButton (VoxButton::Style::light, { "Open the page", "Открыть страницу" }, {}, 15.0f),
      stopButton (VoxButton::Style::quietOnDark, { "End the show", "Закончить показ" }, {}, 14.0f),
      goButton (VoxButton::Style::light, { "Watch", "Смотреть" }, {}, 15.0f),
      backButton (VoxButton::Style::quietOnDark, { "Back", "Назад" }, {}, 14.0f),
      handsButton (VoxButton::Style::light, {}, {}, 16.0f),
      proc (p)
{
    field.setFont (VoxLookAndFeel::font (15.0f));
    field.setColour (juce::TextEditor::textColourId, paper);
    field.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    field.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    field.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    field.setColour (juce::CaretComponent::caretColourId, paper);
    field.setColour (juce::TextEditor::highlightColourId, paper.withAlpha (0.25f));
    field.setColour (juce::TextEditor::highlightedTextColourId, paper);
    field.setIndents (0, 0);
    field.setBorder ({ 0, 0, 0, 0 });
    field.setJustification (juce::Justification::centredLeft);
    field.setInputRestrictions (300);
    const auto go = [this]
    {
        if (onWatch == nullptr || ! onWatch (field.getText()))
            setProblem ({ "That is not a link from Invite. Ask your friend to copy it once more", "Это не ссылка из Invite. Попроси друга скопировать её ещё раз" });
    };
    field.onReturnKey = go;
    field.onTextChange = [this] { problem = {}; repaint(); };
    goButton.onClick = go;
    backButton.onClick = [this] { askForLink (false); };
    watchButton.onClick = [this]
    {
        // the link is usually in the clipboard already
        const auto text = juce::SystemClipboard::getTextFromClipboard();
        if (InviteProcessor::findSecret (text).isNotEmpty() && onWatch != nullptr && onWatch (text)) return;
        askForLink (true);
    };
    for (auto* c : std::initializer_list<juce::Component*> { &watchButton, &goButton, &backButton, &field }) addChildComponent (c);
    copyButton.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (proc.getLink());
        copiedTicks = 45;
        refresh();
    };
    pageButton.onClick = [this] { proc.openPage(); };
    stopButton.onClick = [this] { proc.finish(); };
    handsButton.onClick = [this] { if (proc.hands.getState() == RemoteHands::State::asked) proc.hands.allow(); else proc.hands.stop(); };
    addChildComponent (handsButton);
    for (auto* b : { &inviteButton, &copyButton, &pageButton, &stopButton }) addChildComponent (b);
    startTimerHz (30);
}

void ShowCard::askForLink (bool on)
{
    asking = on;
    problem = {};
    field.clear();
    refresh();
    if (on && isShowing()) field.grabKeyboardFocus();
}

void ShowCard::refresh()
{
    const auto s = proc.getStatus().stage;
    const bool on = s != Stage::off;
    if (on) asking = false;
    inviteButton.setVisible (! on && ! asking);
    watchButton.setVisible (! on && ! asking);
    for (auto* c : std::initializer_list<juce::Component*> { &field, &goButton, &backButton }) c->setVisible (asking);
    static const VoxText hint { "Paste the link from your friend", "Вставь ссылку от друга" };
    field.setTextToShowWhenEmpty (hint.get(), paper.withAlpha (0.45f));
    copyButton.setVisible (s == Stage::live);                       // before that there is nothing to see yet
    copyButton.setText (copiedTicks > 0 ? VoxText { "Copied", "Скопировано" } : VoxText { "Copy the link", "Скопировать ссылку" }, copiedTicks > 0 ? "check" : "");
    pageButton.setVisible (on && s != Stage::live);
    const auto h = s == Stage::live ? proc.hands.getState() : RemoteHands::State::none;
    handsButton.setVisible (h != RemoteHands::State::none);
    handsButton.setText (h == RemoteHands::State::asked ? VoxText { "Allow control", "Разрешить управление" } : VoxText { "Take control back", "Забрать управление" });
    copyButton.setStyle (h == RemoteHands::State::none ? VoxButton::Style::light : VoxButton::Style::outlineOnDark);
    stopButton.setVisible (on);
    resized();
    repaint();
}

void ShowCard::timerCallback()
{
    std::rotate (history.begin(), history.begin() + 1, history.end());
    const float peak = juce::jmax (proc.getLevel (0), proc.getLevel (1));
    history.back() = peak < 0.0005f ? 0.0f : juce::jlimit (0.03f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (peak) / 48.0f);
    if (copiedTicks > 0 && --copiedTicks == 0) refresh();
    if (isShowing()) repaint();
}

void ShowCard::resized()
{
    auto r = getLocalBounds();
    const auto centre = [] (juce::Rectangle<int> area, std::initializer_list<VoxButton*> all, int height)
    {
        int w = -10;
        for (auto* b : all) if (b->isVisible()) w += b->getIdealWidth() + 14 + 10;
        int x = area.getCentreX() - w / 2;
        for (auto* b : all)
            if (b->isVisible())
            {
                b->setBounds (x, area.getCentreY() - height / 2, b->getIdealWidth() + 14, height);
                x += b->getWidth() + 10;
            }
    };
    centre (r.withTrimmedTop (88).withHeight (64), { &inviteButton, &watchButton, &handsButton, &copyButton, &pageButton }, 54);
    auto line = r.withTrimmedTop (93).withHeight (54).reduced (26, 0);
    goButton.setBounds (line.removeFromRight (goButton.getIdealWidth() + 14));
    line.removeFromRight (10);
    fieldArea = line;
    field.setBounds (line.reduced (18, 16));
    backButton.setBounds (r.withTop (r.getBottom() - 43).withHeight (32).withSizeKeepingCentre (backButton.getIdealWidth() + 14, 32));
    centre (r.removeFromBottom (54), { &stopButton }, 32);
}

void ShowCard::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff232524));
    g.fillRoundedRectangle (r, 18.0f);
    const auto stage = proc.getStatus().stage;
    const bool live = stage == Stage::live;

    // what the friend hears
    auto wave = r.reduced (26.0f, 0.0f).withTop (20.0f).withHeight (58.0f);
    const float step = wave.getWidth() / (float) history.size();
    g.setColour (paper.withAlpha (live ? 0.9f : 0.34f));
    for (size_t i = 0; i < history.size(); ++i)
    {
        const float h = juce::jmax (2.0f, history[i] * wave.getHeight());
        g.fillRoundedRectangle (wave.getX() + (float) i * step, wave.getCentreY() - h * 0.5f, juce::jmax (1.5f, step - 1.8f), h, 1.0f);
    }
    if (asking)
    {
        g.setColour (paper.withAlpha (0.10f));
        g.fillRoundedRectangle (fieldArea.toFloat(), 12.0f);
        g.setColour (paper.withAlpha (0.35f));
        g.drawRoundedRectangle (fieldArea.toFloat().reduced (0.5f), 12.0f, 1.0f);
        g.setColour (juce::Colour (0xfff0a49c));
        g.setFont (VoxLookAndFeel::font (13.5f));
        g.drawFittedText (problem.get(), fieldArea.withY (fieldArea.getBottom() + 3).withHeight (20).withRight (goButton.getRight()), juce::Justification::centredLeft, 1, 0.8f);
    }
    if (live)
    {
        static const VoxText text { "LIVE", "В ЭФИРЕ" };
        g.setColour (juce::Colour (0xffd9382c));
        g.fillEllipse (r.getX() + 26.0f, r.getBottom() - 32.0f, 9.0f, 9.0f);
        g.setColour (paper.withAlpha (0.85f));
        g.setFont (VoxLookAndFeel::font (13.0f, true));
        g.drawText (text.get(), juce::Rectangle<float> (r.getX() + 42.0f, r.getBottom() - 40.0f, 120.0f, 25.0f), juce::Justification::centredLeft);
        static const VoxText watching { "Watching: ", "Смотрят: " };
        g.drawText (watching.get() + juce::String (proc.getStatus().watching), juce::Rectangle<float> (r.getRight() - 166.0f, r.getBottom() - 40.0f, 140.0f, 25.0f), juce::Justification::centredRight);
    }
}

//==============================================================================
InviteEditor::InviteEditor (InviteProcessor& p)
    : AudioProcessorEditor (p), proc (p), lnf (VoxTheme::aeth()), theme (lnf.theme),
      mist (juce::ImageCache::getFromMemory (VoxBinary::mist_a_jpg, VoxBinary::mist_a_jpgSize)),
      languageButton (VoxButton::Style::quiet, { "RU", "EN" }, {}, 13.0f),
      helpButton (VoxButton::Style::quiet, { "?", "?" }, {}, 17.0f),
      steps ({ { "Invite", "Приглашение" }, { "Window", "Окно" }, { "Friend", "Друг" } }),
      card (p),
      help ({ { { "Put Invite on the master", "Поставь Invite на мастер" }, { "In the last slot, so your friend hears everything exactly as you do.", "В самый нижний слот: тогда друг услышит всё точно так же, как ты." } },
              { { "Press \"Invite\"", "Нажми «Пригласить»" }, { "A page opens in your browser. Press the button there and choose the FL Studio window.", "В браузере откроется страница. Нажми там кнопку и выбери окно FL Studio." } },
              { { "Send the link", "Отправь ссылку" }, { "With Invite your friend watches in the plug-in: \"Watch a friend\". Without it, in any browser.", "Если у друга есть Invite, он нажмёт «Смотреть у друга» и увидит всё в плагине. Если нет, откроет в браузере." } },
              { { "Give control if you like", "Дай управление, если хочешь" }, { "Your friend presses \"Take control\", you press \"Allow\". After that your friend works in your FL with mouse and keyboard.", "Друг нажмёт «Взять управление», а ты нажмёшь «Разрешить». После этого он работает в твоём FL мышкой и клавишами." } },
              { { "End the show", "Закончи показ" }, { "Press \"End the show\" or close the browser page. After that nobody can see or hear anything.", "Нажми «Закончить показ» или закрой страницу в браузере. После этого никто ничего не видит и не слышит." } } }),
      browserButton (VoxButton::Style::quiet, { "Open in browser", "Открыть в браузере" }, {}, 14.0f),
      leaveButton (VoxButton::Style::secondary, { "Stop watching", "Закончить просмотр" }, {}, 14.0f)
{
    setLookAndFeel (&lnf);
    setHint (languageButton, { "Перейти на русский", "Switch to English" });
    setHint (helpButton, { "How the plug-in works, in four steps", "Как пользоваться плагином, за четыре шага" });
    setHint (card.inviteButton, { "Makes a new link and opens the page where you choose the window", "Создаст новую ссылку и откроет страницу, где выбирают окно" });
    setHint (card.copyButton, { "Anyone with this link can watch until you end the show. Send it only to your friend", "Смотреть сможет любой, у кого есть ссылка, пока идёт показ. Отправь её только другу" });
    setHint (card.pageButton, { "If the page did not open or you closed it. The link stays the same", "Если страница не открылась или ты её закрыл. Ссылка останется прежней" });
    setHint (card.stopButton, { "The link stops working at once", "Ссылка сразу перестанет работать" });
    languageButton.onClick = [this]
    {
        VoxSettings::setRussian (! VoxSettings::russian());
        hint.clear();
        refreshNow();
        std::function<void (juce::Component&)> all = [&all] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
        all (*this);
    };
    helpButton.onClick = [this] { help.setVisible (true); help.toFront (false); };
    setHint (card.watchButton, { "Your friend sent you a link? Copy it and press here: the window and the sound open in the plug-in", "Друг прислал ссылку? Скопируй её и нажми сюда: окно и звук откроются прямо в плагине" });
    card.onWatch = [this] (const juce::String& link) { return proc.watch (link); };
    leaveButton.onClick = [this] { proc.stopWatching(); };
    browserButton.onClick = [this]
    {
        const auto link = proc.getWatchedLink();
        proc.stopWatching();
        if (proc.openBrowser != nullptr) proc.openBrowser (link); else juce::Process::openDocument (link, {});
    };
    card.inviteButton.onClick = [this] { noPort = ! proc.invite(); refreshNow(); };

    for (auto* c : std::initializer_list<juce::Component*> { &languageButton, &helpButton, &steps, &guide, &card }) addAndMakeVisible (c);
    addChildComponent (help);
    addChildComponent (browserButton);
    addChildComponent (leaveButton);
    addMouseListener (this, true);
    setSize (760, 590);
    proc.addChangeListener (this);
    startTimerHz (5);
    refreshNow();
}

InviteEditor::~InviteEditor()
{
    removeMouseListener (this);
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void InviteEditor::updateMode()
{
    const bool on = proc.isWatching();
    if (on == (view != nullptr)) return;
    for (auto* c : std::initializer_list<juce::Component*> { &languageButton, &helpButton, &steps, &guide, &card }) c->setVisible (! on);
    browserButton.setVisible (on);
    leaveButton.setVisible (on);
    help.setVisible (false);
    if (on)
    {
        view = std::make_unique<WatchView> (proc.getWatchAddress());
        addAndMakeVisible (*view);
        setResizable (true, true);
        setResizeLimits (640, 420, 3840, 2400);
        setSize (viewSize.x, viewSize.y);
    }
    else
    {
        viewSize = { getWidth(), getHeight() };
        view.reset();
        card.askForLink (false);
        setResizable (false, false);
        setResizeLimits (760, 590, 760, 590);
        setSize (760, 590);
    }
    resized();
}

void InviteEditor::refreshNow()
{
    updateMode();
    card.refresh();
    updateState();
    repaint();
}

void InviteEditor::timerCallback()
{
    const int b = proc.getBlockCounter();
    stillTicks = b == lastBlock ? stillTicks + 1 : 0;
    lastBlock = b;
    card.refresh();
    updateState();
}

void InviteEditor::updateState()
{
    struct Say { VoxText title, text; };
    static const Say off { { "Show your FL or watch a friend's", "Покажи свой FL или посмотри у друга" }, { "The window and the master go straight to the other one, by link", "Окно и мастер идут напрямую от одного к другому, по ссылке" } },
        opening { { "Look at your browser", "Загляни в браузер" }, { "A page is opening there. Choose the FL Studio window on it", "Там открывается страница. Выбери на ней окно FL Studio" } },
        choosing { { "Choose the FL Studio window", "Выбери окно FL Studio" }, { "On the page in your browser. Your friend sees only that window", "На странице в браузере. Друг увидит только это окно" } },
        waiting { { "Send the link to your friend", "Отправь ссылку другу" }, { "Press \"Copy the link\" and send it, for example on Telegram", "Нажми «Скопировать ссылку» и отправь, например в Telegram" } },
        watched { { "Your friend is watching", "Друг смотрит" }, { "Keep the browser page open, and don't minimise the window you show", "Страницу в браузере не закрывай, а окно, которое показываешь, не сворачивай" } },
        asked { { "Your friend asks for control", "Друг просит управление" }, { "If you allow it, your friend can click and turn knobs in your %HOST. You can end it at any moment", "Разрешишь, и друг сможет работать у тебя в %HOST. Забрать управление можно в любой момент" } },
        given { { "Your friend is in control", "Друг управляет" }, { "Only inside %HOST. When you move the mouse yourself, your friend waits", "Только в %HOST. Когда ты сам двигаешь мышкой, друг ждёт" } },
        lost { { "The page in the browser is closed", "Страница в браузере закрыта" }, { "The show has stopped. Open the page again: the link stays the same", "Показ остановлен. Открой страницу снова: ссылка останется прежней" } },
        port { { "That did not work", "Не получилось" }, { "Something blocks the connection to the browser. An antivirus may be in the way", "Что-то мешает связаться с браузером. Проверь антивирус" } },
        relay { { "No connection to your friend", "Нет связи с другом" }, { "The invitation server cannot be reached. Check the internet or switch off the VPN", "Сервер приглашений недоступен. Проверь интернет или выключи VPN" } },
        silent { { "No sound from FL", "Звук из FL не идёт" }, { "Press Play in %HOST and check that the plug-in is on the master", "Нажми Play в %HOST и проверь, что плагин стоит на мастере" } };
    const auto s = proc.getStatus();
    const Say* say = &off;
    switch (s.stage)
    {
        case Stage::off:      say = noPort ? &port : &off; break;
        case Stage::opening:  say = &opening; break;
        case Stage::choosing: say = &choosing; break;
        case Stage::live:     say = s.problem == "relay" ? &relay : stillTicks > 15 ? &silent : proc.hands.getState() == RemoteHands::State::asked ? &asked : proc.hands.getState() == RemoteHands::State::given ? &given : s.watching > 0 ? &watched : &waiting; break;
        case Stage::lost:     say = &lost; break;
    }
    steps.setCurrent (s.stage == Stage::off ? 0 : s.stage != Stage::live ? 1 : s.watching > 0 ? 3 : 2);
    guide.setTexts (say->title.host(), say->text.host());
    guide.action.setVisible (false);
}

//==============================================================================
void InviteEditor::paint (juce::Graphics& g)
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
    if (view != nullptr)
    {
        g.setColour (theme.ink);
        for (auto* d : inviteLogo) g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (0.11f).translated (27.0f, 24.0f));
        static const VoxText title { "Your friend's FL", "FL друга" };
        g.setFont (VoxLookAndFeel::display (19.0f));
        g.drawText (title.get(), 48, 6, 200, 36, juce::Justification::centredLeft);
        static const VoxText sound { "The sound comes out of this plug-in", "Звук идёт из этого плагина" };
        g.setColour (theme.inkSoft);
        g.setFont (VoxLookAndFeel::font (13.5f));
        const int from = 48 + (int) juce::GlyphArrangement::getStringWidth (VoxLookAndFeel::display (19.0f), title.get()) + 14;
        if (browserButton.getX() - from > 150) g.drawFittedText (sound.get(), from, 7, browserButton.getX() - from - 10, 36, juce::Justification::centredLeft, 1, 0.8f);
        return;
    }
    g.setColour (theme.ink);
    for (auto* d : inviteLogo) g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (0.19f).translated (45.0f, 38.0f));
    const auto nameFont = VoxLookAndFeel::display (27.0f);
    g.setFont (nameFont);
    g.drawText ("Invite", 76, 20, 200, 36, juce::Justification::centredLeft);
    static const VoxText tagline { "FL Studio for two, picture and sound", "FL Studio на двоих, с картинкой и звуком" };
    const int x = 76 + (int) juce::GlyphArrangement::getStringWidth (nameFont, "Invite") + 14;
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (14.0f));
    g.drawFittedText (tagline.get(), x, 22, languageButton.getX() - x - 8, 36, juce::Justification::centredLeft, 1, 0.85f);

    static const VoxText facts[3][2] = { { { "Only the chosen window", "Только выбранное окно" }, { "Chats and other programs stay hidden", "Переписка и другие программы не видны" } },
                                         { { "Control only if you allow it", "Управляет, если разрешишь" }, { "Your friend asks, you say yes or no", "Друг просит управление, а ты решаешь" } },
                                         { { "The link is for one show", "Ссылка на один показ" }, { "End the show and it stops working", "Закончишь показ, и она перестанет работать" } } };
    auto row = factsArea;
    const int w = (row.getWidth() - 24) / 3;
    for (auto& f : facts)
    {
        auto c = row.removeFromLeft (w);
        row.removeFromLeft (12);
        g.setColour (theme.panel);
        g.fillRoundedRectangle (c.toFloat(), 14.0f);
        g.setColour (theme.line);
        g.drawRoundedRectangle (c.toFloat().reduced (0.5f), 14.0f, 1.0f);
        c.reduce (16, 13);
        g.setColour (theme.ink);
        g.setFont (VoxLookAndFeel::font (14.5f, true));
        g.drawFittedText (f[0].get(), c.removeFromTop (22), juce::Justification::centredLeft, 1, 0.8f);
        c.removeFromTop (4);
        g.setColour (theme.inkSoft);
        g.setFont (VoxLookAndFeel::font (13.0f));
        g.drawFittedText (f[1].get(), c, juce::Justification::topLeft, 2, 0.9f);
    }

    auto f = footerArea.reduced (26, 0);
    const auto dot = f.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f);
    g.setColour (theme.inkSoft.withAlpha (hint.isEmpty() ? 0.45f : 0.9f));
    g.drawEllipse (dot.reduced (0.7f), 1.2f);
    g.setFont (VoxLookAndFeel::font (11.5f, true));
    g.drawText ("i", dot, juce::Justification::centred, false);
    static const VoxText idle { "Point at anything: its explanation appears here", "Наведи мышку на что угодно: здесь появится объяснение" };
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText (hint.isEmpty() ? idle.get() : hint, f.withTrimmedLeft (9), juce::Justification::centredLeft, 1, 0.8f);
}

void InviteEditor::resized()
{
    auto r = getLocalBounds();
    if (view != nullptr)
    {
        auto top = r.removeFromTop (48).reduced (10, 7);
        leaveButton.setBounds (top.removeFromRight (leaveButton.getIdealWidth() + 14));
        top.removeFromRight (6);
        browserButton.setBounds (top.removeFromRight (browserButton.getIdealWidth() + 14));
        view->setBounds (r.withTrimmedBottom (16));                // the web view lies above everything: leave the corner for resizing free
        return;
    }
    help.setBounds (r);
    auto h = r.removeFromTop (72).withTrimmedTop (20).withHeight (36).reduced (22, 0);
    helpButton.setBounds (h.removeFromRight (36));
    languageButton.setBounds (h.removeFromRight (42));
    footerArea = r.removeFromBottom (40);
    r.reduce (24, 0);
    steps.setBounds (r.removeFromTop (32));
    r.removeFromTop (14);
    guide.setBounds (r.removeFromTop (68));
    r.removeFromTop (8);
    card.setBounds (r.removeFromTop (214));
    r.removeFromTop (14);
    factsArea = r.removeFromTop (102);
}

void InviteEditor::mouseMove (const juce::MouseEvent& e)
{
    juce::String found;
    for (auto* c = e.originalComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (c->getProperties().contains ("hintRu"))
        {
            found = c->getProperties()[VoxSettings::russian() ? "hintRu" : "hintEn"].toString();
            break;
        }
    if (hint != found)
    {
        hint = found;
        repaint (footerArea);
    }
}
