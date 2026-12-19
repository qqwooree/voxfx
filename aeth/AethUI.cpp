#include "AethUI.h"
#include "BinaryData.h"

namespace
{
    constexpr int cardW = 292, cardH = 338, gap = 22;

    juce::String formatBytes (juce::int64 b)
    {
        if (b >= 1024 * 1024) return juce::String ((double) b / (1024.0 * 1024.0), 1) + " MB";
        return juce::String (juce::jmax ((juce::int64) 1, b / 1024)) + " KB";
    }

    void styleButton (juce::TextButton& b, const char* prop, const juce::String& icon = {}, float fontSize = 14.0f)
    {
        if (prop != nullptr) b.getProperties().set (prop, true);
        if (icon.isNotEmpty()) b.getProperties().set ("icon", icon);
        b.getProperties().set ("fontSize", fontSize);
        b.getProperties().set ("corner", 8.0f);
    }

    bool isRecent (const juce::String& isoDate, int days)
    {
        if (isoDate.isEmpty()) return false;
        const auto t = juce::Time::fromISO8601 (isoDate);
        return t.toMilliseconds() > 0 && (juce::Time::getCurrentTime() - t).inDays() < days;
    }

    juce::String platformFiles()
    {
       #if JUCE_MAC
        return "Finder";
       #elif JUCE_WINDOWS
        return "Explorer";
       #else
        return "file manager";
       #endif
    }
}

//==============================================================================
PluginCard::PluginCard (MainComponent& o, const AethPlugin& p) : plugin (p), owner (o)
{
    styleButton (mainButton, "primary", {}, 13.5f);
    mainButton.onClick = [this] { mainClicked(); };
    addAndMakeVisible (mainButton);

    styleButton (moreButton, "link", "more");
    moreButton.getProperties().set ("iconSize", 18.0f);
    moreButton.setTooltip ("More");
    moreButton.onClick = [this] { showMoreMenu(); };
    addAndMakeVisible (moreButton);

    int size = 0;
    if (auto* data = BinaryData::getNamedResource ((p.id + "_thumb_jpg").toRawUTF8(), size))
        image = juce::ImageFileFormat::loadFrom (data, (size_t) size);

    owner.requestImage (*this);
    refresh();
}

void PluginCard::update (const AethPlugin& p)
{
    const bool thumbChanged = p.thumb.sha256 != plugin.thumb.sha256;
    plugin = p;
    if (thumbChanged)
        owner.requestImage (*this);
    refresh();
}

void PluginCard::refresh()
{
    state = owner.installer.getState (plugin);
    installedVersion = owner.installer.getInstalledVersion (plugin.id);
    job = owner.downloads.getActiveJobFor (plugin.id);

    juce::String text;
    bool primary = true, enabled = true;
    if (job != nullptr)
    {
        text = "Cancel";
        primary = false;
    }
    else switch (state)
    {
        case Installer::State::notInstalled:       text = "Install"; break;
        case Installer::State::updateAvailable:    text = "Update"; break;
        case Installer::State::needsNewerLauncher: text = "Update Aeth"; break;
        case Installer::State::unavailable:        text = "Not for this OS"; primary = false; enabled = false; break;
        case Installer::State::installed:
        {
            const auto f = owner.installer.getMainInstalledFile (plugin.id);
            text = f.isAChildOf (Installer::getAppsFolder()) ? "Open" : "Installed";
            primary = false;
            enabled = text == "Open";
            break;
        }
    }
    mainButton.setButtonText (text);
    mainButton.getProperties().set ("primary", primary);
    mainButton.setEnabled (enabled);
    mainButton.setTooltip (state == Installer::State::installed ? "Open the standalone app (the plug-in is in your DAW too)" : juce::String());
    repaint();
}

void PluginCard::mainClicked()
{
    if (job != nullptr)
    {
        job->cancelRequested = true;
        return;
    }
    switch (state)
    {
        case Installer::State::notInstalled:
        case Installer::State::updateAvailable:    owner.installOrUpdate (plugin); break;
        case Installer::State::needsNewerLauncher: owner.startLauncherUpdate(); break;
        case Installer::State::installed:
        {
            auto r = owner.installer.openStandalone (plugin.id);
            if (r.failed())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, plugin.name, r.getErrorMessage());
            break;
        }
        case Installer::State::unavailable: break;
    }
    refresh();
}

void PluginCard::showMoreMenu()
{
    const bool installed = owner.installer.isInstalled (plugin.id);
    juce::PopupMenu m;
    m.addItem (1, "What's new in " + plugin.version);
    m.addItem (2, "Show in " + platformFiles(), installed);
    m.addSeparator();
    m.addItem (3, "Reinstall", installed && plugin.packageForThisPlatform() != nullptr && job == nullptr);
    m.addItem (4, "Uninstall", installed && job == nullptr);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreButton),
                     [safe = juce::Component::SafePointer<PluginCard> (this)] (int id)
                     {
                         if (safe == nullptr) return;
                         auto& self = *safe;
                         if (id == 1)
                             juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, self.plugin.name + " " + self.plugin.version,
                                                                     self.plugin.changelog.isNotEmpty() ? self.plugin.changelog : self.plugin.description);
                         else if (id == 2)
                             self.owner.installer.getMainInstalledFile (self.plugin.id).revealToUser();
                         else if (id == 3)
                             self.owner.downloads.install (self.plugin, true);
                         else if (id == 4)
                         {
                             juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Uninstall " + self.plugin.name + "?",
                                 "The plug-in will be removed from your plug-in folders. Projects that use it will open without it.",
                                 "Uninstall", "Cancel", nullptr,
                                 juce::ModalCallbackFunction::create ([safe] (int result)
                                 {
                                     if (safe != nullptr && result == 1)
                                         safe->owner.downloads.uninstall (safe->plugin);
                                 }));
                         }
                         self.refresh();
                     });
}

void PluginCard::paint (juce::Graphics& g)
{
    const auto& t = owner.theme;
    auto b = getLocalBounds().toFloat().reduced (1.0f);

    // soft shadow + white card
    juce::DropShadow (juce::Colours::black.withAlpha (0.08f), 18, { 0, 6 }).drawForRectangle (g, getLocalBounds().reduced (6));
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.fillRoundedRectangle (b, 14.0f);
    g.setColour (t.line.withAlpha (0.6f));
    g.drawRoundedRectangle (b, 14.0f, 1.0f);

    // thumbnail
    auto imgArea = b.reduced (10.0f).removeFromTop (164.0f);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (imgArea, 10.0f);
        g.reduceClipRegion (clip);
        g.setOpacity (1.0f);
        if (image.isValid())
            g.drawImage (image, imgArea, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
        else
        {
            g.setColour (t.band);
            g.fillRect (imgArea);
            g.setColour (t.inkSoft);
            g.setFont (VoxLookAndFeel::font (30.0f, true, 0.1f));
            g.drawText (plugin.name.toUpperCase(), imgArea, juce::Justification::centred);
        }
    }

    // badge
    juce::String badge;
    if (state == Installer::State::updateAvailable) badge = "UPDATE";
    else if (state == Installer::State::notInstalled && isRecent (plugin.released, 45)) badge = "NEW";
    if (badge.isNotEmpty())
    {
        const auto f = VoxLookAndFeel::font (10.5f, true, 0.15f);
        const float w = (float) juce::GlyphArrangement::getStringWidthInt (f, badge) + 18.0f;
        auto pill = juce::Rectangle<float> (imgArea.getRight() - 10.0f - w, imgArea.getBottom() - 32.0f, w, 22.0f);
        g.setColour (t.ink);
        g.fillRoundedRectangle (pill, 11.0f);
        g.setColour (juce::Colours::white);
        g.setFont (f);
        g.drawText (badge, pill, juce::Justification::centred);
    }

    // text
    auto text = b.reduced (20.0f, 0.0f).withTop (imgArea.getBottom() + 14.0f);
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (20.0f, true));
    g.drawText (plugin.name, text.removeFromTop (26.0f), juce::Justification::centredLeft);
    g.setColour (t.inkSoft);
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText (plugin.tagline, text.removeFromTop (38.0f).toNearestInt(), juce::Justification::topLeft, 2);

    juce::String meta;
    if (state == Installer::State::updateAvailable && installedVersion.isNotEmpty())
        meta = "v" + installedVersion + "  >  v" + plugin.version;
    else
        meta = "v" + (installedVersion.isNotEmpty() ? installedVersion : plugin.version);
    for (auto& f : plugin.formats)
       #if ! JUCE_MAC
        if (f != "AU")
       #endif
        meta << "  " << juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) << "  " << f;
    g.setFont (VoxLookAndFeel::mono (11.5f));
    g.drawText (meta, text.removeFromTop (18.0f), juce::Justification::centredLeft);

    // progress
    if (job != nullptr)
    {
        auto bar = juce::Rectangle<float> (b.getX() + 20.0f, (float) mainButton.getY() - 16.0f, b.getWidth() - 40.0f, 5.0f);
        g.setColour (t.band);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (t.ink);
        const float p = job->phase.load() == AethJob::Phase::installing ? 1.0f : juce::jlimit (0.0f, 1.0f, job->progress.load());
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (5.0f, bar.getWidth() * p)), 2.5f);

        g.setColour (t.inkSoft);
        g.setFont (VoxLookAndFeel::font (12.0f));
        const auto label = job->phase.load() == AethJob::Phase::installing ? juce::String ("Installing...")
                         : job->phase.load() == AethJob::Phase::queued ? juce::String ("Waiting...")
                         : juce::String (juce::roundToInt (p * 100.0f)) + "%  " + formatBytes (job->bytesDone.load()) + " of " + formatBytes (job->bytesTotal.load());
        g.drawText (label, (int) bar.getX() + mainButton.getWidth() + 10, mainButton.getY(), 200, mainButton.getHeight(), juce::Justification::centredLeft);
    }
}

void PluginCard::resized()
{
    auto r = getLocalBounds().reduced (20, 0).withTrimmedBottom (20);
    auto row = r.removeFromBottom (38);
    moreButton.setBounds (row.removeFromRight (38));
    mainButton.setBounds (row.removeFromLeft (job != nullptr ? 96 : 128));
}

//==============================================================================
void ComingSoonCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float dashes[] = { 6.0f, 5.0f };
    juce::Path p;
    p.addRoundedRectangle (b, 14.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.2f).createDashedStroke (dashed, p, dashes, 2);
    g.setColour (juce::Colour (0xffb9b9b6));
    g.fillPath (dashed);
    g.setColour (juce::Colour (0xff1b1b1b));
    g.setFont (VoxLookAndFeel::font (18.0f, true));
    const float top = b.getCentreY() - 36.0f;
    g.drawText ("More on the way", b.withTop (top).removeFromTop (26.0f), juce::Justification::centred);
    g.setColour (juce::Colour (0xff5f5f5d));
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText ("New Aeth plug-ins appear here by themselves -\nno need to reinstall anything.",
                      b.reduced (24.0f, 0.0f).withTop (top + 32.0f).removeFromTop (44.0f).toNearestInt(),
                      juce::Justification::centredTop, 2);
}

//==============================================================================
GridPage::GridPage (MainComponent& o, bool tabs) : owner (o), withTabs (tabs), filter (tabs ? Filter::all : Filter::discover)
{
    for (auto* b : { &tabAll, &tabInstalled, &tabUpdates })
    {
        styleButton (*b, "tab", {}, 13.5f);
        b->getProperties().set ("corner", 18.0f);
        b->setVisible (withTabs);
        addChildComponent (b);
    }
    tabAll.onClick = [this] { setFilter (Filter::all); };
    tabInstalled.onClick = [this] { setFilter (Filter::installed); };
    tabUpdates.onClick = [this] { setFilter (Filter::updates); };

    styleButton (retryButton, "primary");
    retryButton.onClick = [this] { owner.catalogService.refresh(); };
    addChildComponent (retryButton);

    holder.addChildComponent (comingSoon);
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
    setFilter (filter);
}

void GridPage::setFilter (Filter f)
{
    filter = f;
    tabAll.setToggleState (f == Filter::all, juce::dontSendNotification);
    tabInstalled.setToggleState (f == Filter::installed, juce::dontSendNotification);
    tabUpdates.setToggleState (f == Filter::updates, juce::dontSendNotification);
    rebuild();
}

void GridPage::rebuild()
{
    const int updates = owner.countUpdates();
    tabUpdates.setButtonText (updates > 0 ? "Updates  " + juce::String (updates) : juce::String ("Updates"));

    auto all = owner.listPlugins();
    std::vector<AethPlugin> shown;
    const auto q = owner.getSearchText().toLowerCase();
    for (auto& p : all)
    {
        const auto st = owner.installer.getState (p);
        const bool installed = owner.installer.isInstalled (p.id);
        if (filter == Filter::installed && ! installed) continue;
        if (filter == Filter::updates && st != Installer::State::updateAvailable && st != Installer::State::needsNewerLauncher) continue;
        if (filter == Filter::discover && installed) continue;
        if (q.isNotEmpty() && ! (p.name.toLowerCase().contains (q) || p.tagline.toLowerCase().contains (q)
                                 || p.category.toLowerCase().contains (q) || p.description.toLowerCase().contains (q)))
            continue;
        shown.push_back (p);
    }
    if (filter == Filter::discover)
        std::stable_sort (shown.begin(), shown.end(), [] (auto& a, auto& b) { return a.released > b.released; });

    // reuse existing cards where possible (keeps images and avoids flicker)
    juce::OwnedArray<PluginCard> old;
    old.swapWith (cards);
    for (auto& p : shown)
    {
        PluginCard* card = nullptr;
        for (int i = 0; i < old.size(); ++i)
            if (old[i]->plugin.id == p.id) { card = old.removeAndReturn (i); break; }
        if (card == nullptr) card = new PluginCard (owner, p);
        else card->update (p);
        holder.addAndMakeVisible (card);
        cards.add (card);
    }

    const auto status = owner.catalogService.getStatus();
    emptyText = {};
    retryButton.setVisible (false);
    if (cards.isEmpty())
    {
        if (! owner.catalogService.hasCatalog())
        {
            if (status == CatalogService::Status::checking || status == CatalogService::Status::idle)
                emptyText = "Loading the Aeth catalog...";
            else
            {
                emptyText = "Can't reach Aeth right now. Check your internet connection.";
                retryButton.setVisible (true);
            }
        }
        else if (q.isNotEmpty())                 emptyText = "Nothing found for \"" + owner.getSearchText() + "\"";
        else if (filter == Filter::installed)    emptyText = "Nothing installed yet - pick a plug-in under All.";
        else if (filter == Filter::updates)      emptyText = "Everything is up to date.";
        else if (filter == Filter::discover)     emptyText = "You have everything Aeth makes. New plug-ins will show up here.";
    }
    showComingSoon = filter == Filter::discover && q.isEmpty() && owner.catalogService.hasCatalog();
    layoutCards();
    repaint();
}

void GridPage::refreshCards()
{
    for (auto* c : cards)
        c->refresh();
    const int updates = owner.countUpdates();
    tabUpdates.setButtonText (updates > 0 ? "Updates  " + juce::String (updates) : juce::String ("Updates"));
}

void GridPage::paint (juce::Graphics& g)
{
    if (emptyText.isNotEmpty())
    {
        g.setColour (owner.theme.inkSoft);
        g.setFont (VoxLookAndFeel::font (15.0f));
        g.drawFittedText (emptyText, viewport.getBounds().withHeight (120).reduced (20, 0), juce::Justification::centred, 2);
    }
}

void GridPage::resized()
{
    auto r = getLocalBounds();
    if (withTabs)
    {
        auto tabs = r.removeFromTop (40);
        tabAll.setBounds (tabs.removeFromLeft (70).reduced (0, 2));
        tabs.removeFromLeft (6);
        tabInstalled.setBounds (tabs.removeFromLeft (108).reduced (0, 2));
        tabs.removeFromLeft (6);
        tabUpdates.setBounds (tabs.removeFromLeft (118).reduced (0, 2));
        r.removeFromTop (10);
    }
    viewport.setBounds (r);
    retryButton.setBounds (r.getCentreX() - 70, r.getY() + 110, 140, 40);
    layoutCards();
}

void GridPage::layoutCards()
{
    const int w = juce::jmax (cardW, viewport.getWidth() - viewport.getScrollBarThickness());
    const int cols = juce::jmax (1, (w + gap) / (cardW + gap));
    const int n = cards.size() + (showComingSoon ? 1 : 0);
    const int rows = (n + cols - 1) / cols;
    holder.setSize (w, juce::jmax (1, rows * (cardH + gap) + 12));
    for (int i = 0; i < cards.size(); ++i)
        cards[i]->setBounds ((i % cols) * (cardW + gap), 6 + (i / cols) * (cardH + gap), cardW, cardH);

    if (showComingSoon)
    {
        const int i = cards.size();
        comingSoon.setBounds ((i % cols) * (cardW + gap), 6 + (i / cols) * (cardH + gap), cardW, i % cols == 0 ? 150 : cardH);
    }
    comingSoon.setVisible (showComingSoon);
    holder.repaint();
}

//==============================================================================
DownloadsPage::DownloadsPage (MainComponent& o) : owner (o)
{
    styleButton (clearButton, nullptr, {}, 13.0f);
    clearButton.onClick = [this] { owner.downloads.clearFinished(); };
    addAndMakeVisible (clearButton);
}

void DownloadsPage::resized()
{
    clearButton.setBounds (getWidth() - 140, 0, 140, 36);
}

void DownloadsPage::paint (juce::Graphics& g)
{
    const auto& t = owner.theme;
    cancelAreas.clear();
    auto jobs = owner.downloads.getJobs();
    std::reverse (jobs.begin(), jobs.end());

    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (13.0f, true, 0.25f));
    g.drawText ("ACTIVITY", 0, 0, 300, 36, juce::Justification::centredLeft);

    if (jobs.empty())
    {
        g.setColour (t.inkSoft);
        g.setFont (VoxLookAndFeel::font (15.0f));
        g.drawText ("No downloads yet. Installs and updates will show up here.", 0, 70, getWidth(), 30, juce::Justification::centredLeft);
        return;
    }

    int y = 52;
    for (auto& job : jobs)
    {
        if (y > getHeight() - 70) break;
        auto row = juce::Rectangle<int> (0, y, getWidth(), 64);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRoundedRectangle (row.toFloat(), 10.0f);
        g.setColour (t.line.withAlpha (0.6f));
        g.drawRoundedRectangle (row.toFloat().reduced (0.5f), 10.0f, 1.0f);

        auto inner = row.reduced (18, 10);
        const auto phase = job->phase.load();
        juce::String what = job->kind == AethJob::Kind::uninstall ? "Remove " : job->kind == AethJob::Kind::update ? "Update " : "";
        g.setColour (t.ink);
        g.setFont (VoxLookAndFeel::font (15.0f, true));
        g.drawText (what + job->title, inner.removeFromTop (22), juce::Justification::centredLeft);

        juce::String st;
        switch (phase)
        {
            case AethJob::Phase::queued:      st = "Waiting"; break;
            case AethJob::Phase::downloading: st = juce::String (juce::roundToInt (job->progress.load() * 100.0f)) + "%  -  "
                                                   + formatBytes (job->bytesDone.load()) + " of " + formatBytes (job->bytesTotal.load()); break;
            case AethJob::Phase::installing:  st = job->kind == AethJob::Kind::uninstall ? "Removing..." : "Verified, installing..."; break;
            case AethJob::Phase::done:        st = job->kind == AethJob::Kind::uninstall ? "Removed" : job->kind == AethJob::Kind::launcher
                                                       ? "Downloaded and verified" : "Installed - signature and checksum verified"; break;
            case AethJob::Phase::failed:      st = "Failed: " + job->getError(); break;
            case AethJob::Phase::cancelled:   st = "Cancelled"; break;
        }
        g.setColour (phase == AethJob::Phase::failed ? juce::Colour (0xffb3261e) : t.inkSoft);
        g.setFont (VoxLookAndFeel::font (13.0f));
        g.drawText (st, inner.removeFromTop (20).withTrimmedRight (140), juce::Justification::centredLeft);

        if (job->isActive())
        {
            auto bar = juce::Rectangle<float> ((float) row.getRight() - 300.0f, (float) row.getCentreY() - 2.5f, 180.0f, 5.0f);
            g.setColour (t.band);
            g.fillRoundedRectangle (bar, 2.5f);
            g.setColour (t.ink);
            const float p = phase == AethJob::Phase::installing ? 1.0f : job->progress.load();
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (5.0f, bar.getWidth() * p)), 2.5f);

            auto cancel = juce::Rectangle<int> (row.getRight() - 100, row.getCentreY() - 16, 84, 32);
            g.setColour (t.line);
            g.drawRoundedRectangle (cancel.toFloat(), 8.0f, 1.0f);
            g.setColour (t.ink);
            g.drawText ("Cancel", cancel, juce::Justification::centred);
            cancelAreas.push_back ({ cancel, job });
        }
        y += 76;
    }
}

void DownloadsPage::mouseUp (const juce::MouseEvent& e)
{
    for (auto& [area, job] : cancelAreas)
        if (area.contains (e.getPosition()))
            job->cancelRequested = true;
}

//==============================================================================
SettingsPage::SettingsPage (MainComponent& o) : owner (o)
{
    auto* props = owner.settings.get();
    autoCheck.setToggleState (props->getBoolValue ("autoCheck", true), juce::dontSendNotification);
    autoUpdate.setToggleState (props->getBoolValue ("autoUpdate", false), juce::dontSendNotification);
    autoCheck.onClick = [this]
    {
        owner.settings->setValue ("autoCheck", autoCheck.getToggleState());
        owner.catalogService.setAutoRefreshHours (autoCheck.getToggleState() ? 4.0 : 0.0);
    };
    autoUpdate.onClick = [this] { owner.settings->setValue ("autoUpdate", autoUpdate.getToggleState()); };

    styleButton (checkNow, "primary", {}, 13.0f);
    checkNow.onClick = [this] { owner.catalogService.refresh(); };
    for (auto* b : { &openVst3, &openAu, &openApps })
        styleButton (*b, nullptr, {}, 13.0f);
    openVst3.onClick = [] { auto f = Installer::getVst3Folder(); f.createDirectory(); f.startAsProcess(); };
    openAu.onClick = [] { auto f = Installer::getAuFolder(); f.createDirectory(); f.startAsProcess(); };
    openApps.onClick = [] { auto f = Installer::getAppsFolder(); f.createDirectory(); f.startAsProcess(); };

    for (auto* c : std::initializer_list<juce::Component*> { &autoCheck, &autoUpdate, &checkNow, &openVst3, &openApps })
        addAndMakeVisible (c);
   #if JUCE_MAC
    addAndMakeVisible (openAu);
   #endif
}

void SettingsPage::refresh() { repaint(); }

static constexpr int settingsRowH = 62;
#if JUCE_MAC
 static constexpr int appsRow = 5;
#else
 static constexpr int appsRow = 4;
#endif

void SettingsPage::resized()
{
    const int right = getWidth();
    auto rowY = [] (int i) { return 4 + i * settingsRowH; };
    autoCheck.setBounds (right - 70, rowY (0) + 16, 60, 30);
    autoUpdate.setBounds (right - 70, rowY (1) + 16, 60, 30);
    checkNow.setBounds (right - 130, rowY (2) + 13, 120, 36);
    openVst3.setBounds (right - 100, rowY (3) + 13, 90, 36);
    openAu.setBounds (right - 100, rowY (4) + 13, 90, 36);
    openApps.setBounds (right - 100, rowY (appsRow) + 13, 90, 36);
}

void SettingsPage::paint (juce::Graphics& g)
{
    const auto& t = owner.theme;
    const auto cat = owner.catalog;
    const auto checked = owner.catalogService.getLastChecked();
    juce::String about = "Aeth " + aethLauncherVersion();
    if (owner.catalogService.hasCatalog())
        about << "  -  catalog #" << juce::String (cat.sequence) << (checked.toMilliseconds() > 0 ? ", checked " + checked.toString (false, true, false) : juce::String());

    struct Row { juce::String title, detail; };
    std::vector<Row> rows {
        { "Check for updates automatically", "Looks for new plug-ins and updates when Aeth starts and every few hours" },
        { "Install updates automatically", "Updates download and install in the background" },
        { "About", about },
        { "VST3 folder", Installer::getVst3Folder().getFullPathName() },
       #if JUCE_MAC
        { "Audio Unit folder", Installer::getAuFolder().getFullPathName() },
       #endif
        { "Standalone apps", Installer::getAppsFolder().getFullPathName() },
    };

    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto r = juce::Rectangle<int> (0, 4 + (int) i * settingsRowH, getWidth(), settingsRowH);
        g.setColour (t.line.withAlpha (0.7f));
        g.drawHorizontalLine (r.getBottom() - 1, 0.0f, (float) getWidth());
        auto text = r.withTrimmedRight (150).reduced (0, 10);
        g.setColour (t.ink);
        g.setFont (VoxLookAndFeel::font (15.0f, true));
        g.drawText (rows[i].title, text.removeFromTop (22), juce::Justification::centredLeft);
        g.setColour (t.inkSoft);
        g.setFont (rows[i].title.endsWith ("folder") || rows[i].title == "Standalone apps" ? VoxLookAndFeel::mono (12.0f) : VoxLookAndFeel::font (13.0f));
        g.drawText (rows[i].detail, text, juce::Justification::centredLeft);
    }

    auto sec = juce::Rectangle<int> (0, 4 + (int) rows.size() * settingsRowH + 24, getWidth(), 70);
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillRoundedRectangle (sec.toFloat(), 10.0f);
    VoxLookAndFeel::drawIcon (g, "check", sec.removeFromLeft (56).toFloat().withSizeKeepingCentre (22, 22), t.ink);
    g.setColour (t.inkSoft);
    g.setFont (VoxLookAndFeel::font (13.0f));
    g.drawFittedText ("Safe by design: the plug-in list is digitally signed (Ed25519), every download is checked against its SHA-256 "
                      "fingerprint before anything is installed, and Aeth only talks to its own GitHub release server over HTTPS.",
                      sec.reduced (0, 8).withTrimmedRight (16), juce::Justification::centredLeft, 3);
}

//==============================================================================
MainComponent::MainComponent (bool forSnapshot) : snapshotMode (forSnapshot)
{
    setLookAndFeel (&lnf);

    icon = juce::ImageFileFormat::loadFrom (BinaryData::aeth_icon_png, BinaryData::aeth_icon_pngSize);

    const std::pair<juce::TextButton*, const char*> nav[] = { { &navLibrary, "library" }, { &navDiscover, "discover" },
                                                              { &navDownloads, "download" }, { &navSettings, "gear" } };
    for (auto [b, ic] : nav)
    {
        styleButton (*b, "tab", ic, 15.0f);
        b->getProperties().set ("align", "left");
        b->getProperties().set ("plain", true);
        b->getProperties().set ("iconSize", 18.0f);
        addAndMakeVisible (b);
    }
    navLibrary.onClick = [this] { showPage (Page::library); };
    navDiscover.onClick = [this] { showPage (Page::discover); };
    navDownloads.onClick = [this] { showPage (Page::downloads); };
    navSettings.onClick = [this] { showPage (Page::settings); };

    search.setTextToShowWhenEmpty ("Search plug-ins", theme.inkSoft);
    search.setFont (VoxLookAndFeel::font (15.0f));
    search.setIndents (40, 11);
    search.onTextChange = [this]
    {
        if (page != Page::library && page != Page::discover) showPage (Page::library);
        library.rebuild();
        discover.rebuild();
    };
    addAndMakeVisible (search);

    styleButton (launcherUpdateButton, nullptr, {}, 13.0f);
    launcherUpdateButton.onClick = [this] { startLauncherUpdate(); };
    addChildComponent (launcherUpdateButton);

    styleButton (updateAllButton, "primary", {}, 13.0f);
    updateAllButton.onClick = [this] { updateAll(); };
    addChildComponent (updateAllButton);

    styleButton (installAllButton, "primary", {}, 13.0f);
    installAllButton.onClick = [this]
    {
        for (auto& p : listPlugins())
            if (installer.getState (p) == Installer::State::notInstalled)
                downloads.install (p, false);
        showPage (Page::downloads);
    };
    addChildComponent (installAllButton);

    styleButton (manageDownloads, "link", "download", 13.5f);
    manageDownloads.getProperties().set ("plain", true);
    manageDownloads.getProperties().set ("iconSize", 15.0f);
    manageDownloads.onClick = [this] { showPage (Page::downloads); };
    addAndMakeVisible (manageDownloads);

    addChildComponent (library);
    addChildComponent (discover);
    addChildComponent (downloadsPage);
    addChildComponent (settingsPage);

    downloads.onLauncherReady = [this] (const juce::File& f)
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, "Aeth update ready",
            "The new version was downloaded and verified. Aeth will close and the installer will open.",
            "Install now", "Later", nullptr,
            juce::ModalCallbackFunction::create ([f] (int result)
            {
                if (result != 1) { f.revealToUser(); return; }
               #if JUCE_WINDOWS
                f.startAsProcess ("/SILENT /SP- /CLOSEAPPLICATIONS");
               #else
                f.startAsProcess();
               #endif
                juce::JUCEApplication::getInstance()->systemRequestedQuit();
            }));
    };

    catalogService.addChangeListener (this);
    downloads.addChangeListener (this);
    catalog = catalogService.getCatalog();
    lastSequence = catalog.sequence;

    if (snapshotMode)
    {
        catalogService.refreshNow();
        catalog = catalogService.getCatalog();
        lastSequence = catalog.sequence;
    }

    setSize (1120, 740);
    library.rebuild();
    discover.rebuild();
    showPage (Page::library);

    if (! snapshotMode)
    {
        catalogService.refresh();
        catalogService.setAutoRefreshHours (settings->getBoolValue ("autoCheck", true) ? 4.0 : 0.0);
        startTimerHz (4);
    }
}

std::unique_ptr<juce::PropertiesFile> MainComponent::makeSettings()
{
    juce::PropertiesFile::Options opts;
    opts.storageFormat = juce::PropertiesFile::storeAsXML;
    opts.millisecondsBeforeSaving = 500;
    aethDataDir().createDirectory();
    return std::make_unique<juce::PropertiesFile> (aethDataDir().getChildFile ("settings.xml"), opts);
}

MainComponent::~MainComponent()
{
    *alive = false;
    imagePool.removeAllJobs (true, 5000);
    catalogService.removeChangeListener (this);
    downloads.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

std::vector<AethPlugin> MainComponent::listPlugins() const
{
    auto list = catalog.plugins;
    // plug-ins installed earlier that are no longer in the catalog stay visible (so they can be removed)
    for (auto& id : installer.getInstalledIds())
        if (catalog.find (id) == nullptr)
        {
            AethPlugin p;
            p.id = id;
            p.name = id.substring (0, 1).toUpperCase() + id.substring (1);
            p.version = installer.getInstalledVersion (id);
            p.tagline = "No longer offered";
            list.push_back (p);
        }
    return list;
}

int MainComponent::countUpdates() const
{
    int n = 0;
    for (auto& p : catalog.plugins)
        if (installer.getState (p) == Installer::State::updateAvailable)
            ++n;
    return n;
}

bool MainComponent::launcherUpdateAvailable() const
{
    return catalog.launcherVersion.isNotEmpty() && catalog.launcherPackageForThisPlatform() != nullptr
           && aethCompareVersions (aethLauncherVersion(), catalog.launcherVersion) < 0;
}

void MainComponent::installOrUpdate (const AethPlugin& p)
{
    downloads.install (p, installer.isInstalled (p.id));
}

void MainComponent::updateAll()
{
    for (auto& p : catalog.plugins)
        if (installer.getState (p) == Installer::State::updateAvailable)
            downloads.install (p, true);
}

void MainComponent::startLauncherUpdate()
{
    if (launcherUpdateAvailable())
        downloads.updateLauncher (catalog);
    showPage (Page::downloads);
}

void MainComponent::requestImage (PluginCard& card)
{
    const auto thumb = card.plugin.thumb;
    if (! thumb.isValid())
        return;
    auto it = imageCache.find (thumb.sha256);
    if (it != imageCache.end())
    {
        card.setImage (it->second);
        return;
    }

    auto load = [this, thumb]
    {
        const auto f = catalogService.getCachedAsset (thumb);
        return f.existsAsFile() ? juce::ImageFileFormat::loadFrom (f) : juce::Image();
    };

    if (snapshotMode)
    {
        auto img = load();
        if (img.isValid()) { imageCache[thumb.sha256] = img; card.setImage (img); }
        return;
    }

    imagePool.addJob ([this, load, thumb, safe = juce::Component::SafePointer<PluginCard> (&card), flag = alive]
    {
        auto img = load();
        if (! img.isValid()) return;
        juce::MessageManager::callAsync ([this, img, thumb, safe, flag]
        {
            if (! flag->load()) return;
            imageCache[thumb.sha256] = img;
            if (safe != nullptr && safe->plugin.thumb.sha256 == thumb.sha256)
                safe->setImage (img);
        });
    });
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &catalogService)
        catalogChanged();
    else
    {
        // a job progressed or finished
        library.refreshCards();
        discover.refreshCards();
        downloadsPage.refresh();

        static int lastActive = -1;
        const int active = downloads.getNumActive();
        if (active != lastActive)
        {
            lastActive = active;
            library.rebuild();
            discover.rebuild();
        }
        updateChrome();
    }
}

void MainComponent::catalogChanged()
{
    catalog = catalogService.getCatalog();
    const bool newCatalog = catalog.sequence != lastSequence;
    lastSequence = catalog.sequence;

    library.rebuild();
    discover.rebuild();
    settingsPage.refresh();
    updateChrome();

    if (newCatalog && catalogService.getStatus() == CatalogService::Status::online
        && settings->getBoolValue ("autoUpdate", false))
        updateAll();
}

void MainComponent::timerCallback()
{
    if (downloads.getNumActive() > 0)
    {
        library.refreshCards();
        discover.refreshCards();
        downloadsPage.refresh();
    }
}

void MainComponent::showPage (Page p)
{
    page = p;
    library.setVisible (p == Page::library);
    discover.setVisible (p == Page::discover);
    downloadsPage.setVisible (p == Page::downloads);
    settingsPage.setVisible (p == Page::settings);
    navLibrary.setToggleState (p == Page::library, juce::dontSendNotification);
    navDiscover.setToggleState (p == Page::discover, juce::dontSendNotification);
    navDownloads.setToggleState (p == Page::downloads, juce::dontSendNotification);
    navSettings.setToggleState (p == Page::settings, juce::dontSendNotification);
    updateChrome();
    resized();
    repaint();
}

juce::String MainComponent::footerText() const
{
    for (auto& j : downloads.getJobs())
        if (j->isActive())
            return (j->kind == AethJob::Kind::uninstall ? "Removing " : "Installing ") + j->title
                   + (j->phase.load() == AethJob::Phase::downloading ? "  " + juce::String (juce::roundToInt (j->progress.load() * 100.0f)) + "%" : juce::String ("..."));

    switch (catalogService.getStatus())
    {
        case CatalogService::Status::idle:
        case CatalogService::Status::checking:      return "Checking for updates...";
        case CatalogService::Status::failed:        return "Can't reach Aeth - " + catalogService.getLastError();
        case CatalogService::Status::offlineCached: if (! snapshotMode) return "Offline - showing the plug-ins from your last visit"; break;
        case CatalogService::Status::online:        break;
    }
    const int n = countUpdates();
    if (n > 0) return juce::String (n) + (n == 1 ? " update available" : " updates available");
    if (installer.getInstalledIds().isEmpty() && ! catalog.plugins.empty()) return "Pick a plug-in to install - it takes a few seconds";
    return "Everything is up to date";
}

void MainComponent::updateChrome()
{
    const int n = countUpdates();
    updateAllButton.setVisible (n > 0);
    bool anyInstalled = ! installer.getInstalledIds().isEmpty();
    installAllButton.setVisible (! anyInstalled && ! catalog.plugins.empty() && downloads.getNumActive() == 0);
    launcherUpdateButton.setVisible (launcherUpdateAvailable());

    const int active = downloads.getNumActive();
    navDownloads.setButtonText (active > 0 ? "Downloads  " + juce::String (active) : juce::String ("Downloads"));
    navLibrary.setButtonText (n > 0 ? "Library  " + juce::String (n) : juce::String ("Library"));
    resized();
    repaint (footer);
    repaint (banner);
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (theme.bg);

    // sidebar
    g.setColour (theme.panel);
    g.fillRect (sidebar);
    g.setColour (theme.line.withAlpha (0.7f));
    g.drawVerticalLine (sidebar.getRight() - 1, 0.0f, (float) getHeight());

    g.setOpacity (1.0f);
    if (icon.isValid())
        g.drawImage (icon, juce::Rectangle<float> (28.0f, 30.0f, 38.0f, 38.0f));
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::font (22.0f, true, 0.3f));
    g.drawText ("AETH", 78, 30, 140, 38, juce::Justification::centredLeft);

    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (12.0f));
    g.drawText ("Aeth " + aethLauncherVersion(), sidebar.getX() + 30, getHeight() - 74, 180, 18, juce::Justification::centredLeft);
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x9c\x93")) + " Verified catalog", sidebar.getX() + 30, getHeight() - 54, 180, 18,
                juce::Justification::centredLeft);

    // header
    {
        juce::ColourGradient cloud (juce::Colours::white.withAlpha (0.55f), (float) header.getRight() - 160.0f, (float) header.getY() + 20.0f,
                                    juce::Colours::white.withAlpha (0.0f), (float) header.getRight() - 420.0f, (float) header.getBottom(), true);
        g.setGradientFill (cloud);
        g.fillRect (header);
    }
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::font (40.0f, true, 0.0f));
    const juce::String titles[] = { "Your sound. Your space.", "Discover", "Downloads", "Settings" };
    g.drawText (titles[(int) page], header.getX(), header.getY() + 34, 560, 50, juce::Justification::centredLeft);
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (15.0f));
    const juce::String subs[] = { "Your plug-ins by Aeth. New tools and updates appear here by themselves.",
                                  "New from Aeth - one click to install, ready in your DAW.",
                                  "Everything Aeth downloaded, checked and installed.",
                                  "How Aeth keeps your plug-ins up to date." };
    g.drawText (subs[(int) page], header.getX(), header.getY() + 84, 640, 22, juce::Justification::centredLeft);


    // launcher update banner
    if (launcherUpdateAvailable())
    {
        g.setColour (theme.ink);
        g.fillRoundedRectangle (banner.toFloat(), 10.0f);
        g.setColour (juce::Colours::white);
        g.setFont (VoxLookAndFeel::font (14.0f, true));
        g.drawText ("Aeth " + catalog.launcherVersion + " is available", banner.reduced (18, 0), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (VoxLookAndFeel::font (13.0f));
        g.drawText (catalog.launcherNotes, banner.reduced (18, 0).withTrimmedLeft (230).withTrimmedRight (150), juce::Justification::centredLeft);
    }

    // footer
    g.setColour (theme.line.withAlpha (0.8f));
    g.drawHorizontalLine (footer.getY(), (float) sidebar.getRight(), (float) getWidth());
    const auto status = catalogService.getStatus();
    const bool problem = status == CatalogService::Status::failed;
    const bool busy = downloads.getNumActive() > 0 || status == CatalogService::Status::checking;
    auto dot = juce::Rectangle<float> ((float) footer.getX(), (float) footer.getCentreY() - 9.0f, 18.0f, 18.0f);
    if (busy)
    {
        g.setColour (theme.inkSoft);
        g.drawEllipse (dot.reduced (2.0f), 2.0f);
    }
    else
    {
        g.setColour (problem ? juce::Colour (0xffb3261e) : theme.ink);
        g.fillEllipse (dot);
        VoxLookAndFeel::drawIcon (g, "check", dot.reduced (3.5f), juce::Colours::white);
    }
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::font (14.0f));
    g.drawText (footerText(), footer.getX() + 30, footer.getY(), footer.getWidth() - 420, footer.getHeight(), juce::Justification::centredLeft);
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    VoxLookAndFeel::drawIcon (g, "search", search.getBounds().toFloat().removeFromLeft (40.0f).withSizeKeepingCentre (17.0f, 17.0f), theme.inkSoft);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    sidebar = r.removeFromLeft (232);

    auto nav = sidebar.reduced (18, 0).withTrimmedTop (104);
    for (auto* b : { &navLibrary, &navDiscover, &navDownloads, &navSettings })
    {
        b->setBounds (nav.removeFromTop (44));
        nav.removeFromTop (6);
    }

    auto main = r.reduced (40, 0);
    footer = main.removeFromBottom (62).withTrimmedTop (0);
    header = main.removeFromTop (124);
    search.setBounds (header.getRight() - 280, header.getY() + 40, 280, 42);

    if (launcherUpdateAvailable())
    {
        banner = main.removeFromTop (50);
        launcherUpdateButton.setBounds (banner.getRight() - 140, banner.getY() + 8, 124, 34);
        main.removeFromTop (14);
    }
    else
        banner = {};

    main.removeFromTop (8);
    content = main.withTrimmedBottom (10);
    for (auto* p : std::initializer_list<juce::Component*> { &library, &discover, &downloadsPage, &settingsPage })
        p->setBounds (content);

    auto f = footer;
    manageDownloads.setBounds (f.removeFromRight (190).withSizeKeepingCentre (190, 36));
    f.removeFromRight (10);
    if (updateAllButton.isVisible())
    {
        updateAllButton.setBounds (f.removeFromRight (120).withSizeKeepingCentre (120, 36));
        f.removeFromRight (10);
    }
    if (installAllButton.isVisible())
        installAllButton.setBounds (f.removeFromRight (120).withSizeKeepingCentre (120, 36));
}
