#include "AethUI.h"
#include "BinaryData.h"

using namespace AethColours;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");

    juce::String formatBytes (juce::int64 b)
    {
        if (b >= 1024 * 1024)
            return juce::String ((double) b / (1024.0 * 1024.0), 1).replaceCharacter ('.', ',') + RU (" МБ");
        return juce::String (juce::jmax ((juce::int64) 1, b / 1024)) + RU (" КБ");
    }

    juce::String formatDate (const juce::String& iso)
    {
        static const char* months[] = { "января", "февраля", "марта", "апреля", "мая", "июня", "июля",
                                        "августа", "сентября", "октября", "ноября", "декабря" };
        const auto parts = juce::StringArray::fromTokens (iso.upToFirstOccurrenceOf ("T", false, false), "-", {});
        if (parts.size() != 3) return {};
        const int m = parts[1].getIntValue();
        if (m < 1 || m > 12) return {};
        return juce::String (parts[2].getIntValue()) + " " + RU (months[m - 1]) + " " + parts[0];
    }

    bool isRecent (const juce::String& isoDate, int days)
    {
        if (isoDate.isEmpty()) return false;
        const auto t = juce::Time::fromISO8601 (isoDate);
        return t.toMilliseconds() > 0 && (juce::Time::getCurrentTime() - t).inDays() < days;
    }

    juce::String inFileManager()
    {
       #if JUCE_MAC
        return RU ("Показать в Finder");
       #elif JUCE_WINDOWS
        return RU ("Показать в Проводнике");
       #else
        return RU ("Показать в папке");
       #endif
    }

    void drawProgress (juce::Graphics& g, juce::Rectangle<float> bar, float p, double phase)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (bar, bar.getHeight() * 0.5f);
        auto fill = bar.withWidth (juce::jmax (bar.getHeight(), bar.getWidth() * juce::jlimit (0.0f, 1.0f, p)));
        g.setColour (text);
        g.fillRoundedRectangle (fill, bar.getHeight() * 0.5f);
        // light sweeping along the filled part
        const float sweepW = 60.0f;
        const float x = fill.getX() - sweepW + (float) std::fmod (phase * 220.0, (double) fill.getWidth() + sweepW * 2.0);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (fill.toNearestInt());
        juce::ColourGradient sg (juce::Colours::black.withAlpha (0.0f), x, 0.0f, juce::Colours::black.withAlpha (0.0f), x + sweepW, 0.0f, false);
        sg.addColour (0.5, juce::Colours::black.withAlpha (0.25f));
        g.setGradientFill (sg);
        g.fillRect (fill);
    }

    double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    // toUpperCase() depends on the system locale for Cyrillic; do it ourselves
    juce::String upper (const juce::String& s)
    {
        juce::String out;
        for (auto p = s.getCharPointer(); ! p.isEmpty(); ++p)
        {
            auto c = *p;
            if (c >= 0x430 && c <= 0x44f) c -= 0x20;
            else if (c == 0x451) c = 0x401;
            else c = juce::CharacterFunctions::toUpperCase (c);
            out += juce::String::charToString (c);
        }
        return out;
    }
}

//==============================================================================
PluginCard::PluginCard (MainComponent& o, const AethPlugin& p)
    : Animated (static_cast<juce::Component&> (*this)), plugin (p), owner (o)
{
    mainButton.onClick = [this] { mainClicked(); };
    folderButton.onClick = [this]
    {
        if (owner.installer.isInstalled (plugin.id))
            owner.installer.getMainInstalledFile (plugin.id).revealToUser();
        else
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, plugin.name,
                                                    plugin.description + (plugin.changelog.isNotEmpty() ? "\n\n" + RU ("Новое: ") + plugin.changelog : juce::String()));
    };
    moreButton.onClick = [this] { showMoreMenu(); };
    moreButton.setTooltip (RU ("Ещё"));
    for (auto* b : { &mainButton, &folderButton, &moreButton })
        addAndMakeVisible (b);

    int size = 0;
    if (auto* data = BinaryData::getNamedResource ((p.id + "_art_jpg").toRawUTF8(), size))
        image = juce::ImageFileFormat::loadFrom (data, (size_t) size);

    hover.snap (0.0f);
    enter.snap (1.0f);
    owner.requestImage (*this);
    refresh();
}

void PluginCard::update (const AethPlugin& p)
{
    const bool artChanged = p.art.sha256 != plugin.art.sha256;
    plugin = p;
    if (artChanged)
        owner.requestImage (*this);
    refresh();
}

void PluginCard::appear (double delay)
{
    if (Animated::instantMode) { enter.snap (1.0f); setAlpha (1.0f); setTransform ({}); return; }
    enter.snap (0.0f);
    enter.target = 1.0f;
    enterDelay = delay;
    setAlpha (0.0f);
    setTransform (juce::AffineTransform::translation (0.0f, 16.0f));
    kick();
}

void PluginCard::refresh()
{
    state = owner.installer.getState (plugin);
    installedVersion = owner.installer.getInstalledVersion (plugin.id);
    job = owner.downloads.getActiveJobFor (plugin.id);

    juce::String text, icon;
    auto style = AethButton::Style::primary;
    bool enabled = true, showFolder = true;
    if (job != nullptr)
    {
        text = RU ("Отменить");
        style = AethButton::Style::secondary;
        showFolder = false;
    }
    else switch (state)
    {
        case Installer::State::notInstalled:       text = RU ("Установить"); icon = "download"; break;
        case Installer::State::updateAvailable:    text = RU ("Обновить до ") + plugin.version; icon = "refresh"; break;
        case Installer::State::needsNewerLauncher: text = RU ("Обновить Aeth"); icon = "refresh"; break;
        case Installer::State::unavailable:        text = RU ("Нет для этой системы"); style = AethButton::Style::secondary; enabled = false; break;
        case Installer::State::installed:
        {
            const auto f = owner.installer.getMainInstalledFile (plugin.id);
            const bool app = f.isAChildOf (Installer::getAppsFolder());
            text = app ? RU ("Запустить") : RU ("Установлен");
            icon = app ? "play" : "check";
            if (! app) { style = AethButton::Style::secondary; enabled = false; }
            break;
        }
    }
    mainButton.setButtonText (text);
    mainButton.setIcon (icon);
    mainButton.setStyle (style);
    mainButton.setEnabled (enabled);
    mainButton.setTooltip (state == Installer::State::installed && enabled ? RU ("Открыть отдельное приложение. Плагин уже есть и в твоей DAW.") : juce::String());

    const bool installed = owner.installer.isInstalled (plugin.id);
    folderButton.setButtonText (installed ? RU ("Открыть папку") : RU ("Подробнее"));
    folderButton.setIcon (installed ? "folder" : juce::String());
    folderButton.setVisible (showFolder);

    progress.target = job == nullptr ? 0.0f
                    : job->phase.load() == AethJob::Phase::installing ? 1.0f : juce::jlimit (0.0f, 1.0f, job->progress.load());
    if (job == nullptr) progress.snap (0.0f);
    resized();
    kick();
    repaint();
}

bool PluginCard::animate (double dt)
{
    bool busy = hover.tick (dt, 12.0f);
    if (enterDelay > 0.0)
    {
        enterDelay -= dt;
        busy = true;
    }
    else if (enter.tick (dt, 9.0f))
        busy = true;
    setAlpha (enter.value);
    setTransform (enter.value >= 0.999f ? juce::AffineTransform() : juce::AffineTransform::translation (0.0f, (1.0f - enter.value) * 16.0f));

    busy = progress.tick (dt, 6.0f) || busy;
    repaint();
    return busy || job != nullptr;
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
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, plugin.name, r.getErrorMessage());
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
    m.addItem (1, RU ("Что нового в ") + plugin.version);
    m.addItem (2, inFileManager(), installed);
    m.addSeparator();
    m.addItem (3, RU ("Переустановить"), installed && plugin.packageForThisPlatform() != nullptr && job == nullptr);
    m.addItem (4, RU ("Удалить"), installed && job == nullptr);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreButton).withMinimumWidth (230),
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
                             juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, RU ("Удалить ") + self.plugin.name + "?",
                                 RU ("Плагин уберётся из папок плагинов. Проекты, где он стоит, откроются без него."),
                                 RU ("Удалить"), RU ("Отмена"), nullptr,
                                 juce::ModalCallbackFunction::create ([safe] (int result)
                                 {
                                     if (safe != nullptr && result == 1)
                                         safe->owner.downloads.uninstall (safe->plugin);
                                 }));
                         }
                         self.refresh();
                     });
}

juce::Rectangle<int> PluginCard::textColumn() const
{
    return getLocalBounds().reduced (38, 0).withWidth (juce::jmax (360, (int) ((float) getWidth() * 0.58f) - 38));
}

void PluginCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float radius = 18.0f, h = hover.value;

    juce::Path shape;
    shape.addRoundedRectangle (b, radius);

    // body (flat, so the artwork can melt into exactly this colour)
    const auto body = card.interpolatedWith (cardHi, 0.6f * h);
    g.setColour (body);
    g.fillPath (shape);

    // artwork on the right, melting into the card
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (shape);
        auto art = b.withTrimmedLeft (b.getWidth() * 0.40f);
        if (image.isValid())
        {
            const float zoom = 1.0f + 0.035f * h;
            auto dest = art.withSizeKeepingCentre (art.getWidth() * zoom, art.getHeight() * zoom);
            g.setOpacity (1.0f);
            g.drawImage (image, dest, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
        }
        else
        {
            drawAethMark (g, art.getCentre(), 54.0f, text.withAlpha (0.18f));
        }
        juce::ColourGradient fade (body, art.getX(), 0.0f, body.withAlpha (0.0f), art.getX() + art.getWidth() * 0.42f, 0.0f, false);
        g.setGradientFill (fade);
        g.fillRect (art.withWidth (art.getWidth() * 0.45f));

        // soft light from the top-left corner over the whole card
        juce::ColourGradient lightGrad (juce::Colours::white.withAlpha (0.035f + 0.02f * h), b.getX(), b.getY(),
                                        juce::Colours::white.withAlpha (0.0f), b.getX() + b.getWidth() * 0.6f, b.getY(), true);
        g.setGradientFill (lightGrad);
        g.fillPath (shape);
    }

    g.setColour (line.interpolatedWith (lineHi, h));
    g.strokePath (shape, juce::PathStrokeType (1.0f));

    auto col = textColumn().toFloat();
    float y = 34.0f;

    // overline + status chip
    {
        const auto cat = upper (plugin.category.isNotEmpty() ? plugin.category : RU ("Плагин"));
        const auto f = AethFonts::body (11.0f, 700, 0.22f);
        g.setFont (f);
        g.setColour (text3);
        const float cw = juce::GlyphArrangement::getStringWidth (f, cat);
        g.drawText (cat, juce::Rectangle<float> (col.getX(), y, cw + 4.0f, 24.0f), juce::Justification::centredLeft, false);

        juce::String chip;
        bool bright = false;
        if (job != nullptr)                                  chip = job->phase.load() == AethJob::Phase::installing ? RU ("Устанавливается") : RU ("Загружается");
        else if (state == Installer::State::updateAvailable) { chip = RU ("Обновление ") + dot.trim() + " " + plugin.version; bright = true; }
        else if (state == Installer::State::installed)       chip = RU ("Установлен ") + dot.trim() + " " + installedVersion;
        else if (state == Installer::State::notInstalled && isRecent (plugin.released, 45)) { chip = RU ("Новинка"); bright = true; }
        if (chip.isNotEmpty())
        {
            const auto cf = AethFonts::body (11.5f, 600);
            const float w = juce::GlyphArrangement::getStringWidth (cf, chip) + 20.0f;
            auto r = juce::Rectangle<float> (col.getX() + cw + 14.0f, y, w, 24.0f);
            g.setColour (bright ? text.withAlpha (0.92f) : juce::Colours::white.withAlpha (0.04f));
            g.fillRoundedRectangle (r, 7.0f);
            if (! bright)
            {
                g.setColour (lineHi);
                g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
            }
            g.setColour (bright ? juce::Colour (0xff0b0b0d) : text2);
            g.setFont (cf);
            g.drawText (chip, r, juce::Justification::centred, false);
        }
    }
    y += 38.0f;

    g.setColour (text);
    g.setFont (AethFonts::display (34.0f, 0.06f, 700));
    g.drawText (plugin.name.toUpperCase(), juce::Rectangle<float> (col.getX(), y, col.getWidth(), 44.0f), juce::Justification::centredLeft, false);
    y += 44.0f;

    g.setColour (text3);
    g.setFont (AethFonts::body (13.0f, 500));
    g.drawText ("by Aeth", juce::Rectangle<float> (col.getX(), y, 200.0f, 18.0f), juce::Justification::centredLeft, false);
    y += 28.0f;

    g.setColour (text2);
    g.setFont (AethFonts::body (14.5f, 500));
    const auto desc = plugin.description.isNotEmpty() ? plugin.description : plugin.tagline;
    g.drawFittedText (desc, juce::Rectangle<float> (col.getX(), y, juce::jmin (col.getWidth(), 520.0f), 42.0f).toNearestInt(),
                      juce::Justification::topLeft, 2, 1.0f);
    y += 50.0f;

    // meta line
    {
        juce::StringArray bits;
        bits.add (RU ("Версия ") + (installedVersion.isNotEmpty() && state != Installer::State::updateAvailable ? installedVersion : plugin.version));
        if (auto d = formatDate (plugin.released); d.isNotEmpty()) bits.add (d);
        if (auto* pkg = plugin.packageForThisPlatform()) bits.add (formatBytes (pkg->size));
        for (auto& f : plugin.formats)
           #if ! JUCE_MAC
            if (f != "AU")
           #endif
            bits.add (f == "App" ? RU ("Приложение") : f);
        g.setColour (text3);
        g.setFont (AethFonts::body (12.5f, 500));
        g.drawText (bits.joinIntoString (dot), juce::Rectangle<float> (col.getX(), y, col.getWidth(), 18.0f), juce::Justification::centredLeft, false);
    }

    // progress while downloading / installing
    if (job != nullptr || progress.value > 0.002f)
    {
        const float bx = (float) moreButton.getRight() + 18.0f;
        const float bw = juce::jmax (80.0f, col.getRight() - bx);
        drawProgress (g, { bx, (float) mainButton.getBottom() - 10.0f, bw, 4.0f }, progress.value, nowSeconds());

        juce::String label;
        if (job != nullptr)
        {
            const auto ph = job->phase.load();
            label = ph == AethJob::Phase::installing ? RU ("Проверено, устанавливаю...")
                  : ph == AethJob::Phase::queued ? RU ("В очереди...")
                  : juce::String (juce::roundToInt (progress.value * 100.0f)) + "%" + dot + formatBytes (job->bytesDone.load())
                    + RU (" из ") + formatBytes (job->bytesTotal.load());
        }
        g.setColour (text2);
        g.setFont (AethFonts::body (12.5f, 600));
        g.drawText (label, juce::Rectangle<float> (bx, (float) mainButton.getY(), bw, 22.0f), juce::Justification::centredLeft, false);
    }
}

void PluginCard::resized()
{
    auto col = textColumn();
    auto row = juce::Rectangle<int> (col.getX(), getHeight() - 34 - 44, col.getWidth(), 44);
    mainButton.setBounds (row.removeFromLeft (juce::jmax (150, mainButton.idealWidth())));
    row.removeFromLeft (10);
    if (folderButton.isVisible())
    {
        folderButton.setBounds (row.removeFromLeft (folderButton.idealWidth()));
        row.removeFromLeft (6);
    }
    moreButton.setBounds (row.removeFromLeft (44));
}

//==============================================================================
SoonCard::SoonCard (juce::String t, juce::String x)
    : Animated (static_cast<juce::Component&> (*this)), title (std::move (t)), text (std::move (x)) {}

void SoonCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card.brighter (0.03f * hover.value));
    g.fillRoundedRectangle (b, 16.0f);
    g.setColour (line.interpolatedWith (lineHi, hover.value));
    g.drawRoundedRectangle (b, 16.0f, 1.0f);

    auto r = b.reduced (24.0f, 20.0f);
    g.setColour (text3);
    g.setFont (AethFonts::body (11.0f, 700, 0.22f));
    g.drawText (RU ("СКОРО"), r.removeFromTop (18.0f), juce::Justification::centredLeft, false);

    auto plus = juce::Rectangle<float> (b.getRight() - 24.0f - 30.0f, b.getY() + 18.0f, 30.0f, 30.0f);
    g.setColour (lineHi);
    g.drawEllipse (plus.reduced (0.5f), 1.0f);
    drawAethIcon (g, "plus", plus.reduced (8.0f), AethColours::text2.interpolatedWith (AethColours::text, hover.value));

    r.removeFromTop (14.0f);
    g.setColour (::AethColours::text);
    g.setFont (AethFonts::body (18.0f, 700));
    g.drawText (title, r.removeFromTop (26.0f), juce::Justification::centredLeft, false);
    g.setColour (text3);
    g.setFont (AethFonts::body (13.5f, 500));
    g.drawText (text, r.removeFromTop (22.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
PluginsPage::PluginsPage (MainComponent& o, bool updates)
    : owner (o), updatesOnly (updates),
      soon1 (RU ("Новый плагин"), RU ("Уже в работе. Анонс — в Telegram-канале.")),
      soon2 (RU ("Ещё один"), RU ("Место для следующего инструмента."))
{
    holder.onPaint = [this] (juce::Graphics& g)
    {
        if (soonLabelY >= 0)
        {
            g.setColour (text);
            g.setFont (AethFonts::body (17.0f, 700));
            g.drawText (RU ("Скоро в Aeth"), 2, soonLabelY, 400, 28, juce::Justification::centredLeft);
        }
    };
    holder.addChildComponent (soon1);
    holder.addChildComponent (soon2);

    retryButton.setButtonText (RU ("Повторить"));
    retryButton.onClick = [this] { owner.catalogService.refresh(); };
    addChildComponent (retryButton);

    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
}

void PluginsPage::rebuild()
{
    auto all = owner.listPlugins();
    std::vector<AethPlugin> shown;
    const auto q = owner.getSearchText().toLowerCase();
    for (auto& p : all)
    {
        const auto st = owner.installer.getState (p);
        if (updatesOnly && st != Installer::State::updateAvailable && st != Installer::State::needsNewerLauncher) continue;
        if (q.isNotEmpty() && ! (p.name.toLowerCase().contains (q) || p.tagline.toLowerCase().contains (q)
                                 || p.category.toLowerCase().contains (q) || p.description.toLowerCase().contains (q)))
            continue;
        shown.push_back (p);
    }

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
    emptyTitle = emptyText = {};
    retryButton.setVisible (false);
    if (cards.isEmpty())
    {
        if (! owner.catalogService.hasCatalog())
        {
            if (status == CatalogService::Status::checking || status == CatalogService::Status::idle)
            {
                emptyTitle = RU ("Загружаю каталог");
                emptyText = RU ("Это пара секунд.");
            }
            else
            {
                emptyTitle = RU ("Нет связи с Aeth");
                emptyText = RU ("Проверь интернет и попробуй ещё раз.");
                retryButton.setVisible (true);
            }
        }
        else if (q.isNotEmpty())  { emptyTitle = RU ("Ничего не нашлось"); emptyText = RU ("По запросу «") + owner.getSearchText() + RU ("» плагинов нет."); }
        else if (updatesOnly)     { emptyTitle = RU ("Всё обновлено"); emptyText = RU ("Когда выйдут новые версии, они появятся здесь."); }
    }
    showSoon = ! updatesOnly && q.isEmpty() && owner.catalogService.hasCatalog();
    layoutCards();
    repaint();
}

void PluginsPage::refreshCards()
{
    for (auto* c : cards)
        c->refresh();
}

void PluginsPage::playEntrance()
{
    for (int i = 0; i < cards.size(); ++i)
        cards[i]->appear (0.06 * i);
}

void PluginsPage::paint (juce::Graphics& g)
{
    if (emptyTitle.isEmpty())
        return;
    auto r = getLocalBounds().withHeight (juce::jmin (getHeight(), 340));
    const auto c = r.getCentre().toFloat();
    drawAethMark (g, { c.x, c.y - 56.0f }, 22.0f, text3);
    g.setColour (text);
    g.setFont (AethFonts::body (19.0f, 700));
    g.drawText (emptyTitle, juce::Rectangle<float> (0.0f, c.y - 12.0f, (float) getWidth(), 28.0f), juce::Justification::centred, false);
    g.setColour (text2);
    g.setFont (AethFonts::body (14.0f, 500));
    g.drawText (emptyText, juce::Rectangle<float> (0.0f, c.y + 18.0f, (float) getWidth(), 22.0f), juce::Justification::centred, false);
}

void PluginsPage::resized()
{
    viewport.setBounds (getLocalBounds());
    const int cy = juce::jmin (getHeight(), 340) / 2;
    retryButton.setBounds (getWidth() / 2 - 80, cy + 58, 160, 44);
    layoutCards();
}

void PluginsPage::layoutCards()
{
    const int w = juce::jmax (400, viewport.getWidth() - 14);
    int y = 2;
    for (auto* c : cards)
    {
        c->setBounds (0, y, w, PluginCard::height);
        y += PluginCard::height + 18;
    }

    soon1.setVisible (showSoon);
    soon2.setVisible (showSoon);
    soonLabelY = -1;
    if (showSoon)
    {
        y += 8;
        soonLabelY = y;
        y += 40;
        const int half = (w - 18) / 2;
        soon1.setBounds (0, y, half, 132);
        soon2.setBounds (half + 18, y, w - half - 18, 132);
        y += 132 + 10;
    }
    holder.setSize (w, juce::jmax (1, y + 8));
    holder.repaint();
}

//==============================================================================
DownloadsPage::DownloadsPage (MainComponent& o) : Animated (static_cast<juce::Component&> (*this)), owner (o)
{
    clearButton.setButtonText (RU ("Очистить список"));
    clearButton.onClick = [this] { owner.downloads.clearFinished(); };
    addAndMakeVisible (clearButton);
}

void DownloadsPage::resized()
{
    clearButton.setBounds (getWidth() - clearButton.idealWidth(), 0, clearButton.idealWidth(), 36);
}

void DownloadsPage::refresh()
{
    const auto jobs = owner.downloads.getJobs();
    for (auto it = bars.begin(); it != bars.end();)
        it = std::any_of (jobs.begin(), jobs.end(), [&] (auto& j) { return j.get() == it->first; }) ? std::next (it) : bars.erase (it);
    for (auto& job : jobs)
    {
        auto& s = bars[job.get()];
        s.target = job->phase.load() == AethJob::Phase::installing || job->phase.load() == AethJob::Phase::done ? 1.0f : job->progress.load();
    }
    kick();
    repaint();
}

bool DownloadsPage::animate (double dt)
{
    bool busy = false;
    for (auto& [k, s] : bars)
        busy = s.tick (dt, 6.0f) || busy;
    repaint();
    return busy || owner.downloads.getNumActive() > 0;
}

void DownloadsPage::paint (juce::Graphics& g)
{
    cancelAreas.clear();
    auto jobs = owner.downloads.getJobs();
    std::reverse (jobs.begin(), jobs.end());

    g.setColour (text3);
    g.setFont (AethFonts::body (11.0f, 700, 0.22f));
    g.drawText (RU ("АКТИВНОСТЬ"), 0, 0, 300, 36, juce::Justification::centredLeft);

    if (jobs.empty())
    {
        auto c = juce::Point<float> ((float) getWidth() * 0.5f, 150.0f);
        drawAethIcon (g, "download", juce::Rectangle<float> (34.0f, 34.0f).withCentre ({ c.x, c.y - 40.0f }), text3);
        g.setColour (text);
        g.setFont (AethFonts::body (19.0f, 700));
        g.drawText (RU ("Пока пусто"), juce::Rectangle<float> (0.0f, c.y, (float) getWidth(), 28.0f), juce::Justification::centred, false);
        g.setColour (text2);
        g.setFont (AethFonts::body (14.0f, 500));
        g.drawText (RU ("Установки и обновления будут видны здесь."), juce::Rectangle<float> (0.0f, c.y + 30.0f, (float) getWidth(), 22.0f),
                    juce::Justification::centred, false);
        return;
    }

    int y = 50;
    for (auto& job : jobs)
    {
        if (y > getHeight() - 80) break;
        auto row = juce::Rectangle<int> (0, y, getWidth(), 76);
        g.setColour (card);
        g.fillRoundedRectangle (row.toFloat(), 14.0f);
        g.setColour (line);
        g.drawRoundedRectangle (row.toFloat().reduced (0.5f), 14.0f, 1.0f);

        const auto phase = job->phase.load();
        auto inner = row.reduced (20, 0);
        auto iconArea = inner.removeFromLeft (40).withSizeKeepingCentre (40, 40).toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillEllipse (iconArea);
        const bool failed = phase == AethJob::Phase::failed;
        drawAethIcon (g, failed ? "close" : phase == AethJob::Phase::done ? "check" : job->kind == AethJob::Kind::uninstall ? "close" : "download",
                      iconArea.reduced (11.0f), failed ? danger : phase == AethJob::Phase::done ? ok : text);
        inner.removeFromLeft (16);

        juce::String what = job->kind == AethJob::Kind::uninstall ? RU ("Удаление ")
                          : job->kind == AethJob::Kind::update ? RU ("Обновление ")
                          : job->kind == AethJob::Kind::launcher ? juce::String() : RU ("Установка ");
        auto textArea = inner.withTrimmedRight (job->isActive() ? 330 : 0).reduced (0, 17);
        g.setColour (text);
        g.setFont (AethFonts::body (15.0f, 700));
        g.drawText (what + job->title, textArea.removeFromTop (22), juce::Justification::centredLeft);

        juce::String st;
        switch (phase)
        {
            case AethJob::Phase::queued:      st = RU ("В очереди"); break;
            case AethJob::Phase::downloading: st = juce::String (juce::roundToInt (job->progress.load() * 100.0f)) + "%" + dot
                                                   + formatBytes (job->bytesDone.load()) + RU (" из ") + formatBytes (job->bytesTotal.load()); break;
            case AethJob::Phase::installing:  st = job->kind == AethJob::Kind::uninstall ? RU ("Удаляю...") : RU ("Проверено, устанавливаю..."); break;
            case AethJob::Phase::done:        st = job->kind == AethJob::Kind::uninstall ? RU ("Удалено")
                                                   : job->kind == AethJob::Kind::launcher ? RU ("Скачано и проверено")
                                                   : RU ("Готово: подпись и контрольная сумма сошлись"); break;
            case AethJob::Phase::failed:      st = RU ("Ошибка: ") + job->getError(); break;
            case AethJob::Phase::cancelled:   st = RU ("Отменено"); break;
        }
        g.setColour (failed ? danger : text2);
        g.setFont (AethFonts::body (13.0f, 500));
        g.drawText (st, textArea.removeFromTop (20), juce::Justification::centredLeft);

        if (job->isActive())
        {
            auto& s = bars[job.get()];
            drawProgress (g, { (float) row.getRight() - 330.0f, (float) row.getCentreY() - 2.0f, 200.0f, 4.0f }, s.value, nowSeconds());
            auto cancel = juce::Rectangle<int> (row.getRight() - 112, row.getCentreY() - 18, 92, 36);
            g.setColour (lineHi);
            g.drawRoundedRectangle (cancel.toFloat().reduced (0.5f), 10.0f, 1.0f);
            g.setColour (text);
            g.setFont (AethFonts::body (13.5f, 600));
            g.drawText (RU ("Отменить"), cancel, juce::Justification::centred);
            cancelAreas.push_back ({ cancel, job });
        }
        y += 88;
    }
}

void DownloadsPage::mouseUp (const juce::MouseEvent& e)
{
    for (auto& [area, job] : cancelAreas)
        if (area.contains (e.getPosition()))
            job->cancelRequested = true;
}

//==============================================================================
static constexpr int settingsRowH = 68;

SettingsPage::SettingsPage (MainComponent& o) : owner (o)
{
    auto* props = owner.settings.get();
    autoCheck.setToggleState (props->getBoolValue ("autoCheck", true), juce::dontSendNotification);
    autoUpdate.setToggleState (props->getBoolValue ("autoUpdate", false), juce::dontSendNotification);
    splash.setToggleState (props->getBoolValue ("splash", true), juce::dontSendNotification);
    autoCheck.onClick = [this]
    {
        owner.settings->setValue ("autoCheck", autoCheck.getToggleState());
        owner.catalogService.setAutoRefreshHours (autoCheck.getToggleState() ? 4.0 : 0.0);
    };
    autoUpdate.onClick = [this] { owner.settings->setValue ("autoUpdate", autoUpdate.getToggleState()); };
    splash.onClick = [this] { owner.settings->setValue ("splash", splash.getToggleState()); };

    checkNow.setButtonText (RU ("Проверить"));
    checkNow.onClick = [this] { owner.catalogService.refresh(); };
    for (auto* b : { &openVst3, &openAu, &openApps })
        b->setButtonText (RU ("Открыть"));
    openVst3.onClick = [] { auto f = Installer::getVst3Folder(); f.createDirectory(); f.startAsProcess(); };
    openAu.onClick = [] { auto f = Installer::getAuFolder(); f.createDirectory(); f.startAsProcess(); };
    openApps.onClick = [] { auto f = Installer::getAppsFolder(); f.createDirectory(); f.startAsProcess(); };

    for (auto* c : std::initializer_list<juce::Component*> { &autoCheck, &autoUpdate, &splash, &checkNow, &openVst3, &openApps })
        addAndMakeVisible (c);
   #if JUCE_MAC
    addAndMakeVisible (openAu);
   #endif
}

std::vector<SettingsPage::Row> SettingsPage::rows() const
{
    const auto checked = owner.catalogService.getLastChecked();
    juce::String about = "Aeth " + aethLauncherVersion();
    if (owner.catalogService.hasCatalog())
        about << dot << RU ("каталог №") << juce::String (owner.catalog.sequence % 100000)
              << (checked.toMilliseconds() > 0 ? RU (", проверен в ") + checked.formatted ("%H:%M") : juce::String());

    return {
        { RU ("Проверять обновления автоматически"), RU ("При запуске Aeth и каждые несколько часов") },
        { RU ("Ставить обновления сами"), RU ("Новые версии скачиваются и устанавливаются в фоне") },
        { RU ("Заставка при запуске"), RU ("Анимация логотипа при открытии Aeth") },
        { RU ("О программе"), about },
        { RU ("Папка VST3"), Installer::getVst3Folder().getFullPathName(), true },
       #if JUCE_MAC
        { RU ("Папка Audio Unit"), Installer::getAuFolder().getFullPathName(), true },
       #endif
        { RU ("Приложения"), Installer::getAppsFolder().getFullPathName(), true },
    };
}

void SettingsPage::resized()
{
    const int right = getWidth() - 22;
    auto rowY = [] (int i) { return i * settingsRowH; };
    auto place = [&] (juce::Component& c, int i, int w) { c.setBounds (right - w, rowY (i) + (settingsRowH - 40) / 2, w, 40); };
    place (autoCheck, 0, 46);
    place (autoUpdate, 1, 46);
    place (splash, 2, 46);
    place (checkNow, 3, checkNow.idealWidth());
    place (openVst3, 4, openVst3.idealWidth());
   #if JUCE_MAC
    place (openAu, 5, openAu.idealWidth());
    place (openApps, 6, openApps.idealWidth());
   #else
    place (openApps, 5, openApps.idealWidth());
   #endif
}

void SettingsPage::paint (juce::Graphics& g)
{
    const auto list = rows();
    auto box = juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth(), (float) (list.size() * settingsRowH));
    g.setColour (card);
    g.fillRoundedRectangle (box, 16.0f);
    g.setColour (line);
    g.drawRoundedRectangle (box.reduced (0.5f), 16.0f, 1.0f);

    for (size_t i = 0; i < list.size(); ++i)
    {
        auto r = juce::Rectangle<int> (0, (int) i * settingsRowH, getWidth(), settingsRowH);
        if (i > 0)
        {
            g.setColour (line);
            g.fillRect (r.getX() + 22, r.getY(), r.getWidth() - 44, 1);
        }
        auto t = r.withTrimmedRight (200).reduced (22, 14);
        g.setColour (text);
        g.setFont (AethFonts::body (14.5f, 700));
        g.drawText (list[i].title, t.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (text3);
        g.setFont (AethFonts::body (13.0f, 500));
        g.drawText (list[i].detail, t, juce::Justification::centredLeft);
    }

    auto sec = juce::Rectangle<float> (0.0f, box.getBottom() + 20.0f, (float) getWidth(), 78.0f);
    g.setColour (juce::Colours::white.withAlpha (0.03f));
    g.fillRoundedRectangle (sec, 16.0f);
    g.setColour (line);
    g.drawRoundedRectangle (sec.reduced (0.5f), 16.0f, 1.0f);
    drawAethIcon (g, "shield", sec.removeFromLeft (64.0f).withSizeKeepingCentre (24.0f, 24.0f), ok);
    g.setColour (text2);
    g.setFont (AethFonts::body (13.5f, 500));
    g.drawFittedText (RU ("Безопасность: список плагинов подписан цифровой подписью (Ed25519), каждый файл перед установкой "
                         "сверяется с отпечатком SHA-256, а скачивает Aeth только со своего сервера релизов по HTTPS."),
                      sec.reduced (0.0f, 10.0f).withTrimmedRight (22.0f).toNearestInt(), juce::Justification::centredLeft, 3);
}

//==============================================================================
MainComponent::MainComponent (bool forSnapshot)
    : Animated (static_cast<juce::Component&> (*this)), snapshotMode (forSnapshot)
{
    Animated::instantMode = forSnapshot;
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    setLookAndFeel (&lnf);
    setOpaque (true);

    navPlugins.setButtonText (RU ("Плагины"));
    navUpdates.setButtonText (RU ("Обновления"));
    navDownloads.setButtonText (RU ("Загрузки"));
    navSettings.setButtonText (RU ("Настройки"));
    for (auto* b : { &navPlugins, &navUpdates, &navDownloads, &navSettings })
    {
        b->setFontSize (14.5f);
        addAndMakeVisible (b);
    }
    navPlugins.onClick = [this] { showPage (Page::plugins); };
    navUpdates.onClick = [this] { showPage (Page::updates); };
    navDownloads.onClick = [this] { showPage (Page::downloads); };
    navSettings.onClick = [this] { showPage (Page::settings); };

    search.setTextToShowWhenEmpty (RU ("Поиск плагинов"), text3);
    search.setFont (AethFonts::body (14.5f, 500));
    search.setIndents (44, 13);
    search.setColour (juce::TextEditor::textColourId, text);
    search.onTextChange = [this]
    {
        if (page != Page::plugins && page != Page::updates) showPage (Page::plugins);
        pluginsPage.rebuild();
        updatesPage.rebuild();
    };
    search.onEscapeKey = [this] { search.clear(); search.giveAwayKeyboardFocus(); };
    addAndMakeVisible (search);

    launcherUpdateButton.setButtonText (RU ("Обновить Aeth"));
    launcherUpdateButton.onClick = [this] { startLauncherUpdate(); };
    addChildComponent (launcherUpdateButton);

    updateAllButton.setButtonText (RU ("Обновить всё"));
    updateAllButton.onClick = [this] { updateAll(); };
    addChildComponent (updateAllButton);

    installAllButton.setButtonText (RU ("Установить всё"));
    installAllButton.onClick = [this]
    {
        for (auto& p : listPlugins())
            if (installer.getState (p) == Installer::State::notInstalled)
                downloads.install (p, false);
    };
    addChildComponent (installAllButton);

    addChildComponent (pluginsPage);
    addChildComponent (updatesPage);
    addChildComponent (downloadsPage);
    addChildComponent (settingsPage);

    downloads.onLauncherReady = [this] (const juce::File& f)
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, RU ("Новая версия Aeth готова"),
            RU ("Она скачана и проверена. Aeth закроется, и откроется установщик."),
            RU ("Установить"), RU ("Позже"), nullptr,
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

    uiIn.snap (1.0f);
    pageIn.snap (1.0f);
    setSize (1180, 780);
    pluginsPage.rebuild();
    updatesPage.rebuild();
    showPage (Page::plugins);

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
    splash = nullptr;
    imagePool.removeAllJobs (true, 5000);
    catalogService.removeChangeListener (this);
    downloads.removeChangeListener (this);
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainComponent::playSplash()
{
    if (snapshotMode || ! settings->getBoolValue ("splash", true))
        return;
    splash = std::make_unique<SplashComponent>();
    addAndMakeVisible (*splash);
    splash->setBounds (getLocalBounds());
    uiIn.snap (0.0f);
    animate (0.0);
    splash->onExitStarted = [this] { uiIn.target = 1.0f; pluginsPage.playEntrance(); kick(); };
    splash->onFinished = [this] { splash = nullptr; };
    splash->start();
    splash->grabKeyboardFocus();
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
            p.tagline = p.description = RU ("Больше не входит в каталог Aeth. Его можно удалить.");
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
    const auto art = card.plugin.art;
    if (! art.isValid())
        return;
    auto it = imageCache.find (art.sha256);
    if (it != imageCache.end())
    {
        card.setImage (it->second);
        return;
    }

    auto load = [this, art]
    {
        const auto f = catalogService.getCachedAsset (art);
        return f.existsAsFile() ? juce::ImageFileFormat::loadFrom (f) : juce::Image();
    };

    if (snapshotMode)
    {
        auto img = load();
        if (img.isValid()) { imageCache[art.sha256] = img; card.setImage (img); }
        return;
    }

    imagePool.addJob ([this, load, art, safe = juce::Component::SafePointer<PluginCard> (&card), flag = alive]
    {
        auto img = load();
        if (! img.isValid()) return;
        juce::MessageManager::callAsync ([this, img, art, safe, flag]
        {
            if (! flag->load()) return;
            imageCache[art.sha256] = img;
            if (safe != nullptr && safe->plugin.art.sha256 == art.sha256)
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
        pluginsPage.refreshCards();
        updatesPage.refreshCards();
        downloadsPage.refresh();

        const int active = downloads.getNumActive();
        if (active != lastActive)
        {
            lastActive = active;
            pluginsPage.rebuild();
            updatesPage.rebuild();
        }
        updateChrome();
    }
}

void MainComponent::catalogChanged()
{
    catalog = catalogService.getCatalog();
    const bool newCatalog = catalog.sequence != lastSequence;
    lastSequence = catalog.sequence;

    pluginsPage.rebuild();
    updatesPage.rebuild();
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
        pluginsPage.refreshCards();
        updatesPage.refreshCards();
        downloadsPage.refresh();
        repaint (footer);
    }
    if (catalogService.getStatus() == CatalogService::Status::checking)
        kick();
}

juce::Component* MainComponent::pageComponent (Page p)
{
    switch (p)
    {
        case Page::plugins:   return &pluginsPage;
        case Page::updates:   return &updatesPage;
        case Page::downloads: return &downloadsPage;
        case Page::settings:  return &settingsPage;
    }
    return &pluginsPage;
}

bool MainComponent::animate (double dt)
{
    const bool a = pageIn.tick (dt, 11.0f), b = uiIn.tick (dt, 6.5f);
    spin.value += (float) dt;

    auto* pc = pageComponent (page);
    const float alpha = pageIn.value * uiIn.value;
    pc->setAlpha (alpha);
    const float dy = (1.0f - pageIn.value) * 12.0f + (1.0f - uiIn.value) * 18.0f;
    pc->setTransform (dy < 0.05f ? juce::AffineTransform() : juce::AffineTransform::translation (0.0f, dy));
    for (auto* c : std::initializer_list<juce::Component*> { &navPlugins, &navUpdates, &navDownloads, &navSettings, &search,
                                                              &updateAllButton, &installAllButton, &launcherUpdateButton })
        c->setAlpha (uiIn.value);

    const bool busy = downloads.getNumActive() > 0 || catalogService.getStatus() == CatalogService::Status::checking;
    if (a || b) repaint();
    else if (busy) repaint (footer.expanded (4));
    return a || b || busy;
}

void MainComponent::showPage (Page p)
{
    const bool changed = p != page;
    page = p;
    for (auto pg : { Page::plugins, Page::updates, Page::downloads, Page::settings })
        pageComponent (pg)->setVisible (pg == p);
    navPlugins.setToggleState (p == Page::plugins, juce::dontSendNotification);
    navUpdates.setToggleState (p == Page::updates, juce::dontSendNotification);
    navDownloads.setToggleState (p == Page::downloads, juce::dontSendNotification);
    navSettings.setToggleState (p == Page::settings, juce::dontSendNotification);
    search.setVisible (p == Page::plugins || p == Page::updates);

    if (changed && ! snapshotMode)
    {
        pageIn.snap (0.0f);
        pageIn.target = 1.0f;
        if (p == Page::plugins) pluginsPage.playEntrance();
        if (p == Page::updates) updatesPage.playEntrance();
    }
    kick();
    updateChrome();
    resized();
    repaint();
}

juce::String MainComponent::footerText() const
{
    for (auto& j : downloads.getJobs())
        if (j->isActive())
            return (j->kind == AethJob::Kind::uninstall ? RU ("Удаляю ") : RU ("Устанавливаю ")) + j->title
                   + (j->phase.load() == AethJob::Phase::downloading ? dot + juce::String (juce::roundToInt (j->progress.load() * 100.0f)) + "%" : juce::String ("..."));

    switch (catalogService.getStatus())
    {
        case CatalogService::Status::idle:
        case CatalogService::Status::checking:      return RU ("Проверяю обновления...");
        case CatalogService::Status::failed:        return RU ("Нет связи с Aeth — ") + catalogService.getLastError();
        case CatalogService::Status::offlineCached: if (! snapshotMode) return RU ("Офлайн — показаны плагины с прошлого раза"); break;
        case CatalogService::Status::online:        break;
    }
    const int n = countUpdates();
    if (n > 0) return RU ("Доступно обновлений: ") + juce::String (n);
    if (installer.getInstalledIds().isEmpty() && ! catalog.plugins.empty()) return RU ("Выбери плагин и нажми «Установить» — это пара секунд");
    return RU ("Всё обновлено");
}

void MainComponent::updateChrome()
{
    const int n = countUpdates();
    updateAllButton.setVisible (n > 0);
    const bool anyInstalled = ! installer.getInstalledIds().isEmpty();
    installAllButton.setVisible (! anyInstalled && ! catalog.plugins.empty() && downloads.getNumActive() == 0);
    launcherUpdateButton.setVisible (launcherUpdateAvailable());
    navUpdates.setBadge (n);
    navDownloads.setBadge (downloads.getNumActive());
    resized();
    repaint();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    const float ui = uiIn.value;
    g.fillAll (bg);

    // faint light in the room
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        juce::ColourGradient a (juce::Colours::white.withAlpha (0.045f * ui), w * 0.78f, -60.0f, juce::Colours::white.withAlpha (0.0f), w * 0.78f + 640.0f, -60.0f, true);
        g.setGradientFill (a);
        g.fillRect (getLocalBounds());
        juce::ColourGradient b (juce::Colours::white.withAlpha (0.02f * ui), w * 0.35f, h + 80.0f, juce::Colours::white.withAlpha (0.0f), w * 0.35f + 520.0f, h + 80.0f, true);
        g.setGradientFill (b);
        g.fillRect (getLocalBounds());
    }

    // sidebar
    g.setColour (AethColours::sidebar.withAlpha (0.85f));
    g.fillRect (sidebar);
    g.setColour (line);
    g.fillRect (sidebar.getRight() - 1, 0, 1, getHeight());

    // logo: mark | AETH | LAUNCHER
    {
        const auto ink = text.withMultipliedAlpha (ui);
        drawAethMark (g, { 44.0f, 46.0f }, 14.0f, ink);
        g.setColour (ink);
        const auto lf = AethFonts::display (15.0f, 0.32f, 700);
        g.setFont (lf);
        g.drawText ("AETH", juce::Rectangle<float> (70.0f, 34.0f, 90.0f, 24.0f), juce::Justification::centredLeft, false);
        const float wx = 70.0f + juce::GlyphArrangement::getStringWidth (lf, "AETH") + 10.0f;
        g.setColour (lineHi.withMultipliedAlpha (ui));
        g.fillRect (wx, 38.0f, 1.0f, 16.0f);
        g.setColour (text3.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (9.5f, 700, 0.35f));
        g.drawText ("LAUNCHER", juce::Rectangle<float> (wx + 10.0f, 34.0f, 100.0f, 24.0f), juce::Justification::centredLeft, false);
    }

    // sidebar foot
    {
        auto foot = juce::Rectangle<float> ((float) sidebar.getX() + 18.0f, (float) getHeight() - 86.0f, (float) sidebar.getWidth() - 36.0f, 62.0f);
        g.setColour (juce::Colours::white.withAlpha (0.03f * ui));
        g.fillRoundedRectangle (foot, 12.0f);
        g.setColour (line.withMultipliedAlpha (ui));
        g.drawRoundedRectangle (foot.reduced (0.5f), 12.0f, 1.0f);
        const bool failed = catalogService.getStatus() == CatalogService::Status::failed && ! catalogService.hasCatalog();
        drawAethIcon (g, failed ? "close" : "shield", foot.removeFromLeft (46.0f).withSizeKeepingCentre (18.0f, 18.0f),
                      (failed ? danger : ok).withMultipliedAlpha (ui));
        g.setColour (text.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (13.0f, 700));
        g.drawText (failed ? RU ("Нет связи") : RU ("Каталог проверен"), foot.removeFromTop (34.0f).withTrimmedTop (12.0f), juce::Justification::centredLeft, false);
        g.setColour (text3.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (12.0f, 500));
        g.drawText ("Aeth " + aethLauncherVersion(), foot.withTrimmedBottom (10.0f), juce::Justification::topLeft, false);
    }

    // header
    {
        const juce::String titles[] = { RU ("Плагины"), RU ("Обновления"), RU ("Загрузки"), RU ("Настройки") };
        const juce::String subs[] = { RU ("Плагины Aeth для FL Studio и любой DAW — установка и обновления в один клик."),
                                      RU ("Новые версии твоих плагинов. Нажми «Обновить» — остальное Aeth сделает сам."),
                                      RU ("Всё, что Aeth скачал, проверил и установил."),
                                      RU ("Как Aeth следит за твоими плагинами.") };
        g.setColour (text.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (30.0f, 800, -0.01f));
        g.drawText (titles[(int) page], header.getX(), header.getY() + 32, 520, 40, juce::Justification::centredLeft);
        g.setColour (text2.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (14.5f, 500));
        g.drawText (subs[(int) page], header.getX(), header.getY() + 74, header.getWidth() - (search.isVisible() ? 330 : 0), 22,
                    juce::Justification::centredLeft);
    }

    // launcher update banner
    if (launcherUpdateAvailable() && ! banner.isEmpty())
    {
        auto bb = banner.toFloat();
        juce::ColourGradient bgGrad (juce::Colours::white.withAlpha (0.09f * ui), bb.getX(), bb.getY(), juce::Colours::white.withAlpha (0.03f * ui), bb.getRight(), bb.getY(), false);
        g.setGradientFill (bgGrad);
        g.fillRoundedRectangle (bb, 14.0f);
        g.setColour (lineHi.withMultipliedAlpha (ui));
        g.drawRoundedRectangle (bb.reduced (0.5f), 14.0f, 1.0f);
        drawAethIcon (g, "spark", bb.removeFromLeft (52.0f).withSizeKeepingCentre (18.0f, 18.0f), text.withMultipliedAlpha (ui));
        g.setColour (text.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (14.5f, 700));
        g.drawText (RU ("Доступна Aeth ") + catalog.launcherVersion, bb.removeFromLeft (190.0f), juce::Justification::centredLeft, false);
        g.setColour (text2.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (13.0f, 500));
        g.drawText (catalog.launcherNotes, bb.withTrimmedRight (180.0f), juce::Justification::centredLeft, true);
    }

    // footer status
    {
        const auto status = catalogService.getStatus();
        const bool problem = status == CatalogService::Status::failed;
        const bool busy = downloads.getNumActive() > 0 || status == CatalogService::Status::checking;
        const juce::Point<float> c ((float) footer.getX() + 6.0f, (float) footer.getCentreY());
        if (busy)
        {
            juce::Path arc;
            const float a0 = spin.value * 6.0f;
            arc.addCentredArc (c.x, c.y, 6.0f, 6.0f, 0.0f, a0, a0 + 4.2f, true);
            g.setColour (text2.withMultipliedAlpha (ui));
            g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            const auto col = problem ? danger : ok;
            g.setColour (col.withAlpha (0.18f * ui));
            g.fillEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f);
            g.setColour (col.withMultipliedAlpha (ui));
            g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
        }
        g.setColour (text2.withMultipliedAlpha (ui));
        g.setFont (AethFonts::body (13.0f, 500));
        g.drawText (footerText(), footer.getX() + 24, footer.getY(), footer.getWidth() - 360, footer.getHeight(), juce::Justification::centredLeft);
    }
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    if (search.isVisible() && (splash == nullptr || ! splash->isVisible()))
        drawAethIcon (g, "search", search.getBounds().toFloat().removeFromLeft (44.0f).withSizeKeepingCentre (16.0f, 16.0f),
                      text3.withMultipliedAlpha (uiIn.value));
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    sidebar = r.removeFromLeft (236);

    auto nav = sidebar.reduced (16, 0).withTrimmedTop (98);
    for (auto* b : { &navPlugins, &navUpdates, &navDownloads, &navSettings })
    {
        b->setBounds (nav.removeFromTop (44));
        nav.removeFromTop (4);
    }

    auto main = r.reduced (44, 0);
    footer = main.removeFromBottom (58);
    header = main.removeFromTop (122);
    search.setBounds (header.getRight() - 300, header.getY() + 34, 300, 44);

    if (launcherUpdateAvailable())
    {
        banner = main.removeFromTop (58);
        launcherUpdateButton.setBounds (banner.getRight() - 12 - launcherUpdateButton.idealWidth(), banner.getY() + 9,
                                        launcherUpdateButton.idealWidth(), 40);
        main.removeFromTop (18);
    }
    else
        banner = {};

    content = main.withTrimmedBottom (4);
    for (auto pg : { Page::plugins, Page::updates, Page::downloads, Page::settings })
        pageComponent (pg)->setBounds (content);

    auto f = footer;
    if (updateAllButton.isVisible())
    {
        updateAllButton.setBounds (f.removeFromRight (updateAllButton.idealWidth()).withSizeKeepingCentre (updateAllButton.idealWidth(), 38));
        f.removeFromRight (10);
    }
    if (installAllButton.isVisible())
        installAllButton.setBounds (f.removeFromRight (installAllButton.idealWidth()).withSizeKeepingCentre (installAllButton.idealWidth(), 38));

    if (splash != nullptr)
        splash->setBounds (getLocalBounds());
}
