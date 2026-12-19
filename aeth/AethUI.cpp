#include "AethUI.h"
#include "BinaryData.h"

static juce::String ru (const char* s) { return juce::String::fromUTF8 (s); }

static VoxTheme aethTheme()
{
    return { juce::Colour (0xff17122e), juce::Colour (0xff06050b), juce::Colour (0xff16132b),
             juce::Colour (0xff302a55), juce::Colour (0xffc9b6ff), juce::Colour (0xff6e8bff),
             juce::Colour (0xfff2efff), juce::Colour (0xff8f89b0) };
}

static VoxTheme cardTheme (const PluginManager::PluginInfo& p)
{
    auto t = aethTheme();
    t.accent = p.accent;
    t.accent2 = p.accent2;
    return t;
}

//==============================================================================
PluginCard::PluginCard (PluginManager& m, const PluginManager::PluginInfo& p)
    : info (p), manager (m), lnf (cardTheme (p))
{
    setLookAndFeel (&lnf);
    if (p.imageData != nullptr)
        image = juce::ImageCache::getFromMemory (p.imageData, p.imageSize);

    mainButton.getProperties().set ("primary", true);
    for (auto* b : { &mainButton, &openButton, &removeButton })
        addAndMakeVisible (b);

    openButton.setButtonText (ru ("ОТКРЫТЬ"));
    openButton.setTooltip (ru ("Запустить отдельное приложение (без DAW)"));
    removeButton.setButtonText (ru ("УДАЛИТЬ"));

    mainButton.onClick = [this]
    {
        const int formats = getSelectedFormats != nullptr ? getSelectedFormats() : PluginManager::formatVST3;
        if (formats == 0) { if (onStatus) onStatus (ru ("Выбери хотя бы один формат вверху")); return; }

        if (onStatus) onStatus (ru ("Устанавливаю ") + info.name + "...");
        const auto r = manager.install (info, formats);
        if (onStatus)
            onStatus (r.wasOk() ? info.name + " " + PluginManager::getBundledVersion() + ru (" установлен. В FL Studio: Options → Manage plugins → Find installed plugins")
                                : r.getErrorMessage());
        if (onChanged) onChanged();
    };

    openButton.onClick = [this]
    {
        const auto r = manager.launchStandalone (info);
        if (onStatus) onStatus (r.wasOk() ? ru ("Запускаю ") + info.name + "..." : r.getErrorMessage());
    };

    removeButton.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, ru ("Удалить ") + info.name + "?",
            ru ("Плагин будет удалён из папок плагинов. Его всегда можно установить заново."),
            ru ("Удалить"), ru ("Отмена"), this,
            juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PluginCard> (this)] (int result)
            {
                if (safe == nullptr || result == 0) return;
                const auto r = safe->manager.uninstall (safe->info);
                if (safe->onStatus) safe->onStatus (r.wasOk() ? safe->info.name + ru (" удалён") : r.getErrorMessage());
                if (safe->onChanged) safe->onChanged();
            }));
    };

    refresh();
}

PluginCard::~PluginCard() { setLookAndFeel (nullptr); }

void PluginCard::refresh()
{
    using S = PluginManager::State;
    state = manager.getState (info);

    switch (state)
    {
        case S::notInstalled:   mainButton.setButtonText (ru ("УСТАНОВИТЬ")); break;
        case S::updateAvailable:
        case S::unknownVersion: mainButton.setButtonText (ru ("ОБНОВИТЬ")); break;
        case S::installed:      mainButton.setButtonText (ru ("ПЕРЕУСТАНОВИТЬ")); break;
        case S::notBundled:     mainButton.setButtonText (ru ("НЕДОСТУПЕН")); break;
    }
    mainButton.setEnabled (state != S::notBundled);
    mainButton.getProperties().set ("primary", state != S::installed);
    removeButton.setEnabled (manager.getInstalledFormats (info) != 0);
    openButton.setEnabled (manager.getStandalone (info).exists());
    repaint();
}

void PluginCard::paint (juce::Graphics& g)
{
    const auto& t = lnf.theme;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = 16.0f;

    // card body
    juce::ColourGradient bg (t.panel, r.getX(), r.getY(), t.bgBottom, r.getX(), r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (r, corner);

    // preview image (top part, rounded)
    auto imgArea = r.withHeight (r.getWidth() * 0.5f);
    if (image.isValid())
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (imgArea.getX(), imgArea.getY(), imgArea.getWidth(), imgArea.getHeight(), corner, corner, true, true, false, false);
        g.reduceClipRegion (clip);
        g.drawImage (image, imgArea, juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::yTop);
        // fade into the exact card colour at the bottom of the image (no visible seam)
        const auto under = t.panel.interpolatedWith (t.bgBottom, (imgArea.getBottom() - r.getY()) / r.getHeight());
        juce::ColourGradient fade (under.withAlpha (0.0f), 0, imgArea.getY() + imgArea.getHeight() * 0.45f,
                                   under, 0, imgArea.getBottom(), false);
        g.setGradientFill (fade);
        g.fillRect (imgArea);
    }

    // glow border in the plug-in colour
    g.setColour (t.accent.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (2.0f), corner - 1.0f, 5.0f);
    g.setColour (t.accent.withAlpha (isMouseOver (true) ? 0.85f : 0.45f));
    g.drawRoundedRectangle (r, corner, 1.3f);

    auto text = r.withTop (imgArea.getBottom() - 6.0f).reduced (22.0f, 0.0f);

    g.setColour (t.text);
    g.setFont (VoxLookAndFeel::font (25.0f, true, 0.12f));
    g.drawText (info.name.toUpperCase(), text.removeFromTop (32.0f), juce::Justification::centredLeft);
    g.setColour (t.accent);
    g.setFont (VoxLookAndFeel::font (13.5f, true));
    g.drawText (info.tagline, text.removeFromTop (20.0f), juce::Justification::centredLeft);
    text.removeFromTop (12.0f);

    // status pill
    using S = PluginManager::State;
    juce::String st;
    juce::Colour sc;
    const auto bundled = PluginManager::getBundledVersion();
    switch (state)
    {
        case S::installed:       st = ru ("УСТАНОВЛЕН  ·  v") + manager.getInstalledVersion (info); sc = juce::Colour (0xff3ddc97); break;
        case S::updateAvailable: st = ru ("ЕСТЬ ОБНОВЛЕНИЕ  ·  v") + manager.getInstalledVersion (info) + "  >  v" + bundled; sc = juce::Colour (0xffffc14d); break;
        case S::unknownVersion:  st = ru ("УСТАНОВЛЕН  ·  обновить до v") + bundled; sc = juce::Colour (0xffffc14d); break;
        case S::notInstalled:    st = ru ("НЕ УСТАНОВЛЕН  ·  v") + bundled; sc = t.textDim; break;
        case S::notBundled:      st = ru ("НЕТ В СОСТАВЕ ЛАУНЧЕРА"); sc = juce::Colour (0xffff5c7a); break;
    }
    g.setFont (VoxLookAndFeel::font (11.5f, true, 0.08f));
    const float pw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), st) + 34.0f;
    auto pill = text.removeFromTop (26.0f).withWidth (pw);
    g.setColour (sc.withAlpha (0.14f));
    g.fillRoundedRectangle (pill, 13.0f);
    g.setColour (sc.withAlpha (0.7f));
    g.drawRoundedRectangle (pill, 13.0f, 1.0f);
    g.setColour (sc);
    g.fillEllipse (pill.getX() + 11.0f, pill.getCentreY() - 3.5f, 7.0f, 7.0f);
    g.drawText (st, pill.withTrimmedLeft (24.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft);

    // installed formats
    juce::StringArray fm;
    for (auto f : PluginManager::getSupportedFormats())
        if (manager.isInstalled (info, f))
            fm.add (PluginManager::getFormatName (f));
    g.setFont (VoxLookAndFeel::font (12.0f));
    g.setColour (t.textDim);
    g.drawText (fm.isEmpty() ? juce::String() : ru ("Форматы: ") + fm.joinIntoString (", "),
                pill.withX (pill.getRight() + 12.0f).withWidth (text.getRight() - pill.getRight() - 12.0f), juce::Justification::centredLeft);

    text.removeFromTop (12.0f);
    g.setColour (t.text.withAlpha (0.75f));
    g.setFont (VoxLookAndFeel::font (13.0f));
    g.drawFittedText (info.description, text.removeFromTop (54.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
}

void PluginCard::resized()
{
    auto r = getLocalBounds().reduced (22, 20);
    auto row = r.removeFromBottom (42);
    mainButton.setBounds (row.removeFromLeft (row.getWidth() * 44 / 100));
    row.removeFromLeft (10);
    const int w = (row.getWidth() - 10) / 2;
    openButton.setBounds (row.removeFromLeft (w));
    row.removeFromLeft (10);
    removeButton.setBounds (row);
}

//==============================================================================
MainComponent::MainComponent() : lnf (aethTheme())
{
    setLookAndFeel (&lnf);
    icon = juce::ImageCache::getFromMemory (BinaryData::aeth_icon_png, BinaryData::aeth_icon_pngSize);

    for (auto& p : manager.getPlugins())
    {
        auto* c = cards.add (new PluginCard (manager, p));
        c->onStatus = [this] (const juce::String& s) { setStatus (s); };
        c->onChanged = [this] { refreshAll(); };
        c->getSelectedFormats = [this] { return getSelectedFormats(); };
        cardHolder.addAndMakeVisible (c);
    }
    viewport.setViewedComponent (&cardHolder, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);

    formatOrder = PluginManager::getSupportedFormats();
    for (auto f : formatOrder)
    {
        auto* t = formatToggles.add (new juce::ToggleButton());
        t->setToggleState (true, juce::dontSendNotification);
        t->setTooltip (PluginManager::getFormatName (f) + ru (" → ") + manager.getPluginFolder (f).getFullPathName());
        addAndMakeVisible (t);
    }

    installAllButton.setButtonText (ru ("УСТАНОВИТЬ ВСЁ"));
    installAllButton.getProperties().set ("primary", true);
    installAllButton.onClick = [this]
    {
        juce::StringArray done, errors;
        for (auto* c : cards)
        {
            if (manager.getState (c->info) == PluginManager::State::notBundled) continue;
            auto r = manager.install (c->info, getSelectedFormats());
            if (r.wasOk()) done.add (c->info.name); else errors.add (r.getErrorMessage());
        }
        refreshAll();
        setStatus (errors.isEmpty() ? ru ("Установлено: ") + done.joinIntoString (", ") + ru (". В FL Studio: Options → Manage plugins → Find installed plugins")
                                    : errors.joinIntoString ("; "));
    };

    folderButton.setButtonText (ru ("ПАПКА ПЛАГИНОВ"));
    folderButton.onClick = [this]
    {
        auto folder = manager.getPluginFolder (PluginManager::formatVST3);
        folder.createDirectory();
        folder.startAsProcess();
    };

    rescanButton.setButtonText (ru ("ОБНОВИТЬ СПИСОК"));
    rescanButton.onClick = [this] { refreshAll(); setStatus (ru ("Список обновлён")); };

    for (auto* b : { &installAllButton, &folderButton, &rescanButton })
        addAndMakeVisible (b);

    statusLabel.setFont (VoxLookAndFeel::font (12.5f));
    statusLabel.setColour (juce::Label::textColourId, lnf.theme.textDim);
    addAndMakeVisible (statusLabel);

    hint = ru ("После установки в FL Studio: Options → Manage plugins → Find installed plugins. Плагины будут у производителя VoxFX.");

    if (manager.getState (manager.getPlugins().front()) == PluginManager::State::notBundled)
        setStatus (ru ("Плагины не найдены в ") + manager.getPayloadDir().getFullPathName());
    else
        setStatus (ru ("Готово. Плагинов в лаунчере: ") + juce::String ((int) manager.getPlugins().size()));

    setSize (940, 650);
}

MainComponent::~MainComponent() { setLookAndFeel (nullptr); }

int MainComponent::getSelectedFormats() const
{
    int mask = 0;
    for (int i = 0; i < formatOrder.size(); ++i)
        if (formatToggles[i]->getToggleState())
            mask |= formatOrder[i];
    return mask;
}

void MainComponent::setStatus (const juce::String& s) { statusLabel.setText (s, juce::dontSendNotification); }

void MainComponent::refreshAll()
{
    for (auto* c : cards)
        c->refresh();
}

void MainComponent::paint (juce::Graphics& g)
{
    const auto& t = lnf.theme;
    const auto b = getLocalBounds().toFloat();
    juce::ColourGradient bg (t.bgTop, 0, 0, t.bgBottom, 0, b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();
    juce::ColourGradient glow (t.accent2.withAlpha (0.25f), b.getWidth() * 0.8f, -40.0f, t.accent2.withAlpha (0.0f), b.getWidth() * 0.8f, 380.0f, true);
    g.setGradientFill (glow);
    g.fillRect (b);
    juce::ColourGradient glow2 (t.accent.withAlpha (0.10f), 0.0f, b.getBottom(), t.accent.withAlpha (0.0f), 0.0f, b.getBottom() - 300.0f, true);
    g.setGradientFill (glow2);
    g.fillRect (b);

    // header
    if (icon.isValid())
        g.drawImage (icon, juce::Rectangle<float> (26.0f, 22.0f, 56.0f, 56.0f));
    g.setColour (t.text);
    g.setFont (VoxLookAndFeel::font (30.0f, true, 0.35f));
    g.drawText ("AETH", 96, 24, 300, 34, juce::Justification::centredLeft);
    g.setColour (t.accent);
    g.setFont (VoxLookAndFeel::font (11.0f, true, 0.35f));
    g.drawText ("PLUGIN LAUNCHER", 98, 58, 300, 16, juce::Justification::centredLeft);

    // format switches
    g.setFont (VoxLookAndFeel::font (10.0f, true, 0.2f));
    g.setColour (t.textDim);
    g.drawText (ru ("ФОРМАТЫ"), formatArea.withHeight (14).withWidth (200).translated (0, -18), juce::Justification::centredLeft);
    for (int i = 0; i < formatToggles.size(); ++i)
    {
        auto tb = formatToggles[i]->getBounds();
        g.setColour (t.text);
        g.setFont (VoxLookAndFeel::font (13.0f, true, 0.1f));
        g.drawText (PluginManager::getFormatName (formatOrder[i]), tb.getRight() + 2, tb.getY(), 44, tb.getHeight(), juce::Justification::centredLeft);
    }

    // separator lines
    g.setColour (t.panelEdge.withAlpha (0.8f));
    g.fillRect (24, 98, getWidth() - 48, 1);
    g.fillRect (24, getHeight() - 70, getWidth() - 48, 1);

    // hint
    g.setColour (t.textDim);
    g.setFont (VoxLookAndFeel::font (12.0f));
    g.drawText (hint, 24, getHeight() - 96, getWidth() - 48, 20, juce::Justification::centredLeft);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (98).reduced (24, 0);
    rescanButton.setBounds (header.removeFromRight (150).withSizeKeepingCentre (150, 34).translated (0, 4));
    header.removeFromRight (24);
    formatArea = header.removeFromRight (70 * formatToggles.size()).withSizeKeepingCentre (70 * formatToggles.size(), 26).translated (0, 10);
    auto fa = formatArea;
    for (auto* tb : formatToggles)
        tb->setBounds (fa.removeFromLeft (70).removeFromLeft (38));

    auto footer = r.removeFromBottom (70).reduced (24, 14);
    installAllButton.setBounds (footer.removeFromRight (190));
    footer.removeFromRight (12);
    folderButton.setBounds (footer.removeFromRight (170));
    footer.removeFromRight (12);
    statusLabel.setBounds (footer);

    r.removeFromBottom (30);
    viewport.setBounds (r.reduced (0, 18));

    const int cw = 430, ch = viewport.getHeight() - 4, gap = 26;
    const int total = cards.size() * cw + (cards.size() - 1) * gap;
    const int x0 = juce::jmax (24, (viewport.getWidth() - total) / 2);
    cardHolder.setSize (juce::jmax (viewport.getWidth(), x0 * 2 + total), viewport.getHeight());
    for (int i = 0; i < cards.size(); ++i)
        cards[i]->setBounds (x0 + i * (cw + gap), 2, cw, ch);
}
