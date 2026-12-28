#include "AethUI.h"
#include "BinaryData.h"

using namespace AethColours;

namespace
{
    const juce::String dot = juce::String::fromUTF8 (" \xe2\x80\xa2 ");

    juce::String megabytes (juce::int64 b)
    {
        return juce::String ((double) b / (1024.0 * 1024.0), 1).replaceCharacter ('.', ',');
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

    juce::String percent (float p) { return juce::String (juce::roundToInt (juce::jlimit (0.0f, 1.0f, p) * 100.0f)) + "%"; }

    void hairline (juce::Graphics& g, float x, float y, float w)
    {
        g.setColour (juce::Colour (0xffb0b4b2));
        g.fillRect (x, y, w, 1.0f);
    }

    void drawSpinner (juce::Graphics& g, juce::Point<float> c, float r, double turn, juce::Colour col)
    {
        g.setColour (col.withMultipliedAlpha (0.18f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.8f);
        juce::Path arc;
        const float a = (float) std::fmod (turn * 5.2, juce::MathConstants<double>::twoPi);
        const float len = 1.7f + 1.0f * std::sin ((float) turn * 3.1f);
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, a, a + len, true);
        g.setColour (col);
        g.strokePath (arc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
PluginTile::PluginTile (MainComponent& o, const AethPlugin& p, ArtView::Kind kind)
    : Animated (static_cast<juce::Component&> (*this)), plugin (p), art (p.id, kind), owner (o)
{
    mainButton.setFontSize (17.0f);
    mainButton.onClick = [this] { mainClicked(); };
    moreButton.onClick = [this] { showMoreMenu(); };
    moreButton.setTooltip (RU ("Ещё"));
    for (auto* c : std::initializer_list<juce::Component*> { &art, &status, &mainButton, &moreButton })
        addAndMakeVisible (c);
    for (auto* b : { &mainButton, &moreButton })
        b->addMouseListener (this, false);
}

void PluginTile::update (const AethPlugin& p)
{
    const bool artChanged = p.art.sha256 != plugin.art.sha256;
    plugin = p;
    if (artChanged) owner.requestImage (*this);
    refresh();
    repaint();
}

void PluginTile::track()
{
    const auto m = getMouseXYRelative();
    const bool in = isMouseOver (true) && body().contains (m);
    hover.target = in ? 1.0f : 0.0f;
    art.setActive (in);
    if (in)
        art.setPointer ({ ((float) m.x - (float) body().getCentreX()) / ((float) body().getWidth() * 0.5f),
                          ((float) m.y - (float) body().getCentreY()) / ((float) body().getHeight() * 0.5f) });
    // a running job can be cancelled from its own progress button
    if (job != nullptr) tickJob();
    if (hover.value != hover.target) kick();
}

bool PluginTile::animate (double dt)
{
    const float h = hover.value;
    bool busy = hover.tick (dt);
    if (h != hover.value) repaint();
    const float w = mainWidth.value;
    busy = mainWidth.tick (dt) || busy;
    if (w != mainWidth.value) layoutButtons();
    return busy;
}

juce::String PluginTile::statusText() const
{
    if (job != nullptr)
        switch (job->phase.load())
        {
            case AethJob::Phase::downloading: return RU ("Загружаю") + dot + megabytes (job->bytesDone.load()) + RU (" из ") + megabytes (job->bytesTotal.load()) + RU (" МБ");
            case AethJob::Phase::installing:  return job->kind == AethJob::Kind::uninstall ? RU ("Удаляю…") : RU ("Проверено, устанавливаю…");
            default:                          return RU ("В очереди…");
        }
    if (owner.downloads.getFailure (plugin.id) != nullptr) return RU ("Не получилось, смотри «Загрузки»");
    switch (state)
    {
        case Installer::State::installed:          return RU ("Установлен") + dot + "v" + installedVersion;
        case Installer::State::updateAvailable:    return "v" + installedVersion + RU (" → ") + "v" + plugin.version;
        case Installer::State::needsNewerLauncher: return RU ("Нужна новая версия Aeth");
        case Installer::State::unavailable:        return RU ("Нет для этой системы");
        case Installer::State::notInstalled:       break;
    }
    return RU ("Готов к установке");
}

void PluginTile::refresh()
{
    const bool hadJob = job != nullptr;
    const auto before = state;
    state = owner.installer.getState (plugin);
    installedVersion = owner.installer.getInstalledVersion (plugin.id);
    job = owner.downloads.getActiveJobFor (plugin.id);

    if (job != nullptr)
    {
        if (! hadJob) mainButton.setEnabled (true);
        tickJob();
    }
    else
    {
        juce::String label;
        auto style = AethButton::Style::primary;
        bool enabled = true;
        switch (state)
        {
            case Installer::State::notInstalled:       label = RU ("Установить"); style = AethButton::Style::outline; break;
            case Installer::State::updateAvailable:    label = RU ("Обновить"); break;
            case Installer::State::needsNewerLauncher: label = RU ("Обновить Aeth"); break;
            case Installer::State::unavailable:        label = RU ("Недоступен"); style = AethButton::Style::outline; enabled = false; break;
            case Installer::State::installed:
            {
                const bool app = owner.installer.getMainInstalledFile (plugin.id).isAChildOf (Installer::getAppsFolder());
                label = app ? RU ("Открыть") : RU ("Показать");
                break;
            }
        }
        mainButton.setStyle (style);
        mainButton.setProgress (-1.0f);
        mainButton.setLabel (label, {}, built);
        mainButton.setEnabled (enabled);
        mainButton.setTooltip (state == Installer::State::installed ? RU ("Отдельное приложение. В DAW плагин уже есть.") : juce::String());
        status.setText (statusText(), built);
    }

    if (built && hadJob && job == nullptr && state == Installer::State::installed && before != state)
        art.playIntro (0.0);      // the mark snaps together: done

    const float w = (float) juce::jmax (112, mainButton.idealWidth());
    if (job == nullptr) mainWidth.target = w;
    if (! built) { mainWidth.snap (w); built = true; layoutButtons(); }
    kick();
}

void PluginTile::tickJob()
{
    if (job == nullptr || ! job->isActive()) return;
    const auto ph = job->phase.load();
    const float p = ph == AethJob::Phase::installing ? 1.0f : job->progress.load();
    const bool cancellable = ph != AethJob::Phase::installing && job->kind != AethJob::Kind::uninstall;
    const bool started = mainButton.getButtonText().endsWithChar ('%') || mainButton.getButtonText() == RU ("Отменить");
    mainButton.setProgress (job->kind == AethJob::Kind::uninstall ? 0.0f : p);
    mainButton.setLabel (cancellable && mainButton.isOver() ? RU ("Отменить") : percent (p), {}, ! started);
    mainButton.setTooltip ({});
    const auto s = statusText();
    status.setText (s, status.getText().upToFirstOccurrenceOf (" ", false, false) != s.upToFirstOccurrenceOf (" ", false, false));
}

void PluginTile::mainClicked()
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
            const auto f = owner.installer.getMainInstalledFile (plugin.id);
            if (! f.isAChildOf (Installer::getAppsFolder())) { f.revealToUser(); break; }
            auto r = owner.installer.openStandalone (plugin.id);
            if (r.failed()) owner.showMessage (plugin.name, r.getErrorMessage());
            break;
        }
        case Installer::State::unavailable: break;
    }
    refresh();
}

void PluginTile::showMoreMenu()
{
    const bool installed = owner.installer.isInstalled (plugin.id);
    juce::PopupMenu m;
    m.addItem (5, RU ("О плагине"));
    m.addItem (1, RU ("Что нового в ") + plugin.version);
    m.addSeparator();
    m.addItem (2, inFileManager(), installed);
    m.addItem (3, RU ("Переустановить"), installed && plugin.packageForThisPlatform() != nullptr && job == nullptr);
    m.addItem (4, RU ("Удалить"), installed && job == nullptr);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreButton).withMinimumWidth (230),
                     [safe = juce::Component::SafePointer<PluginTile> (this)] (int id)
                     {
                         if (safe == nullptr) return;
                         auto& self = *safe;
                         if (id == 1)
                             self.owner.showMessage (self.plugin.name + " " + self.plugin.version,
                                                     self.plugin.changelog.isNotEmpty() ? self.plugin.changelog : self.plugin.description);
                         else if (id == 5)
                             self.owner.showMessage (self.plugin.name, self.plugin.description.isNotEmpty() ? self.plugin.description : self.plugin.tagline);
                         else if (id == 2)
                             self.owner.installer.getMainInstalledFile (self.plugin.id).revealToUser();
                         else if (id == 3)
                             self.owner.downloads.install (self.plugin, true);
                         else if (id == 4)
                             Sheet::show (self.owner, RU ("Удалить ") + self.plugin.name + "?",
                                          RU ("Плагин уберётся из папок плагинов. Проекты, где он стоит, откроются без него."),
                                          RU ("Удалить"), RU ("Отмена"),
                                          [safe] (bool ok) { if (safe != nullptr && ok) safe->owner.downloads.uninstall (safe->plugin); });
                         self.refresh();
                     });
}

// Body with its shadow; the shadow is a stored picture that only changes strength.
void PluginTile::drawBody (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto size = getLocalBounds() * scale;
    const auto b = body().toFloat();
    if (shadow.isNull() || shadow.getBounds() != size || shadowScale != scale)
    {
        shadowScale = scale;
        shadow = juce::Image (juce::Image::ARGB, juce::jmax (1, size.getWidth()), juce::jmax (1, size.getHeight()), true);
        juce::Graphics sg (shadow);
        sg.addTransform (juce::AffineTransform::scale (scale));
        juce::Path p;
        p.addRoundedRectangle (b.reduced (2.0f), 9.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.30f), 15, { 0, 4 }).drawForPath (sg, p);
    }
    const float h = Ease::clamp01 (hover.value);
    if (h > 0.003f && ! body().contains (g.getClipBounds()))
    {
        g.setOpacity (h);
        g.drawImageTransformed (shadow, juce::AffineTransform::scale (1.0f / scale));
        g.setOpacity (1.0f);
    }
    g.setColour (card.interpolatedWith (juce::Colour (0xfff1f2f2), h));
    g.fillRoundedRectangle (b, 8.0f);
}

static void outlineBody (juce::Graphics& g, juce::Rectangle<int> body, float h)
{
    g.setColour (juce::Colour (0xffadb1af).interpolatedWith (juce::Colour (0xff868b88), Ease::clamp01 (h)));
    g.drawRoundedRectangle (body.toFloat().reduced (0.5f), 8.0f, 1.0f);
}

//==============================================================================
void PluginCard::init()
{
    art.shape = [] (juce::Path& p, juce::Rectangle<float> r)
    {
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 7.5f, 7.5f, true, true, false, false);
    };
    owner.requestImage (*this);
    refresh();
}

void PluginCard::paint (juce::Graphics& g)
{
    drawBody (g);
    outlineBody (g, body(), hover.value);
    auto foot = body().toFloat().removeFromBottom ((float) footHeight);
    g.setColour (lineSoft);
    g.fillRect (foot.withHeight (1.0f).reduced (1.0f, 0.0f));
    foot = foot.withTrimmedLeft (20.0f);
    g.setColour (ink);
    g.setFont (AethFonts::display (35.0f));
    g.drawText (plugin.name.toUpperCase(), foot.withTrimmedTop (15.0f).withHeight (36.0f), juce::Justification::centredLeft, true);
    g.setColour (text2);
    g.setFont (AethFonts::body (16.5f));
    const float room = compact ? foot.getWidth() - 20.0f : (float) mainButton.getX() - 14.0f - foot.getX();
    g.drawText (plugin.tagline, juce::Rectangle<float> (foot.getX() + 1.0f, foot.getY() + (compact ? 50.0f : 57.0f), room, 23.0f), juce::Justification::centredLeft, true);
}

void PluginCard::resized()
{
    auto b = body();
    auto foot = b.removeFromBottom (footHeight);
    art.setBounds (b.reduced (1, 0).withTrimmedTop (1));
    status.setBounds (foot.getX() + 21, foot.getY() + 87, foot.getWidth() - 200, 24);
    layoutButtons();
}

void PluginCard::layoutButtons()
{
    // on a narrow card the tagline takes the whole line and the buttons step down
    const float need = juce::GlyphArrangement::getStringWidth (AethFonts::body (16.5f), plugin.tagline);
    const bool tight = need > (float) body().getWidth() - 20.0f - 14.0f - 14.0f - 52.0f - mainWidth.target;
    if (tight != compact) { compact = tight; repaint(); }
    auto row = body().removeFromBottom (footHeight).withTrimmedRight (14).withY (body().getBottom() - footHeight + (compact ? 76 : 63)).withHeight (44);
    moreButton.setBounds (row.removeFromRight (42).reduced (0, 1));
    row.removeFromRight (10);
    mainButton.setBounds (row.removeFromRight (juce::roundToInt (mainWidth.value)));
}

//==============================================================================
void DiscoverRow::init()
{
    art.shape = [] (juce::Path& p, juce::Rectangle<float> r)
    {
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 7.5f, 7.5f, true, false, true, false);
    };
    owner.requestImage (*this);
    refresh();
}

void DiscoverRow::paint (juce::Graphics& g)
{
    drawBody (g);
    outlineBody (g, body(), hover.value);
    auto r = body().toFloat().withTrimmedLeft ((float) art.getWidth() + 30.0f).withTrimmedRight (26.0f).withTrimmedTop (22.0f);

    juce::StringArray bits { plugin.category.isNotEmpty() ? plugin.category : RU ("Плагин") };
    if (auto d = formatDate (plugin.released); d.isNotEmpty()) bits.add (d);
    g.setColour (text3);
    g.setFont (AethFonts::body (14.0f, 500));
    g.drawText (bits.joinIntoString (dot), r.removeFromTop (20.0f), juce::Justification::centredLeft, true);
    r.removeFromTop (3.0f);
    g.setColour (ink);
    g.setFont (AethFonts::display (42.0f));
    g.drawText (plugin.name.toUpperCase(), r.removeFromTop (44.0f), juce::Justification::centredLeft, true);
    r.removeFromTop (6.0f);
    g.setColour (text2);

    juce::AttributedString s;
    s.append (plugin.description.isNotEmpty() ? plugin.description : plugin.tagline, AethFonts::body (16.0f), text2);
    s.setLineSpacing (3.5f);
    s.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout l;
    l.createLayout (s, juce::jmin (r.getWidth(), 620.0f));
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.withHeight (71.0f).getSmallestIntegerContainer());
        l.draw (g, r.withHeight (l.getHeight() + 2.0f));
    }
    r.removeFromTop (juce::jmin (71.0f, l.getHeight()) + 8.0f);
    if (plugin.changelog.isNotEmpty() && r.getY() + 20.0f < (float) mainButton.getY() - 8.0f)
    {
        drawAethIcon (g, "news", r.withSize (17.0f, 17.0f).translated (0.0f, 1.0f), text3, Ease::clamp01 (hover.value), 1.8f);
        g.setColour (text3);
        g.setFont (AethFonts::body (14.5f, 500));
        g.drawText (plugin.changelog, r.withHeight (20.0f).withTrimmedLeft (25.0f), juce::Justification::centredLeft, true);
    }
}

void DiscoverRow::resized()
{
    auto b = body();
    art.setBounds (b.reduced (1).withWidth (juce::jlimit (240, 420, (int) ((float) b.getWidth() * 0.34f))));
    layoutButtons();
}

void DiscoverRow::layoutButtons()
{
    auto row = body().withTrimmedLeft (art.getWidth() + 30).removeFromBottom (44 + 22).removeFromTop (44);
    mainButton.setBounds (row.removeFromLeft (juce::roundToInt (mainWidth.value)));
    row.removeFromLeft (10);
    moreButton.setBounds (row.removeFromLeft (42).reduced (0, 1));
    row.removeFromLeft (18);
    status.setBounds (row.withTrimmedRight (20));
}

//==============================================================================
SoonCard::SoonCard() : Animated (static_cast<juce::Component&> (*this)) {}

void SoonCard::paint (juce::Graphics& g)
{
    const float h = Ease::clamp01 (hover.value);
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.16f + 0.25f * h));
    g.fillRoundedRectangle (b, 8.0f);
    juce::Path outline, dashed;
    outline.addRoundedRectangle (b, 8.0f);
    const float dashes[] = { 5.0f, 5.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (juce::Colour (0xffa4a8a6).interpolatedWith (dark, h));
    g.fillPath (dashed);

    drawAethIcon (g, "plus", juce::Rectangle<float> (26.0f, 26.0f).withCentre ({ b.getX() + 40.0f, b.getCentreY() }), text2.interpolatedWith (ink, h), h);
    auto r = b.withTrimmedLeft (74.0f).withSizeKeepingCentre (b.getWidth() - 90.0f, 52.0f).withX (b.getX() + 74.0f);
    g.setColour (ink);
    g.setFont (AethFonts::body (18.0f, 600));
    g.drawText (title, r.removeFromTop (27.0f), juce::Justification::centredLeft, true);
    g.setColour (text2);
    g.setFont (AethFonts::body (15.0f));
    g.drawText (text, r, juce::Justification::centredLeft, true);
}

//==============================================================================
NewsCard::NewsCard (MainComponent& o) : Animated (static_cast<juce::Component&> (*this)), owner (o)
{
    pour.snap (1.0f);
    button.setFontSize (15.5f);
    button.onClick = [this] { owner.openNews (news); };
    close.setTooltip (RU ("Закрыть"));
    close.onClick = [this] { owner.setNewsClosed (true); };
    addChildComponent (button);
    addAndMakeVisible (close);
}

void NewsCard::set (const AethNews& n)
{
    if (n.id == news.id && n.title == news.title && n.text == news.text && n.button == news.button) { news = n; return; }
    news = n;
    layoutWidth = 0;
    button.setLabel (n.button, {}, false);
    button.setVisible (n.button.isNotEmpty());
    resized();
    repaint();
}

void NewsCard::mouseEnter (const juce::MouseEvent&) { pour.value = pour.velocity = 0.0f; pour.target = 1.0f; kick(); }

juce::Rectangle<int> NewsCard::textArea (int width) const
{
    return { artWidth + 26, 0, width - artWidth - 26 - (news.button.isNotEmpty() ? button.idealWidth() + 24 + 30 : 56), 0 };
}

int NewsCard::heightFor (int width)
{
    if (width != layoutWidth)
    {
        layoutWidth = width;
        juce::AttributedString s;
        s.append (news.text, AethFonts::body (15.5f), text2);
        s.setLineSpacing (3.0f);
        s.setWordWrap (juce::AttributedString::byWord);
        layout.createLayout (s, (float) textArea (width).getWidth());
    }
    return juce::jmax (132, 20 + 19 + 4 + 32 + 7 + juce::roundToInt (layout.getHeight()) + 20);
}

void NewsCard::resized()
{
    const int w = button.idealWidth();
    button.setBounds (getWidth() - 24 - w, getHeight() - 20 - 42, w, 42);
    close.setBounds (getWidth() - 14 - 26, 12, 26, 26);
}

void NewsCard::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card);
    g.fillRoundedRectangle (b, 8.0f);

    static const auto mist = juce::ImageCache::getFromMemory (BinaryData::mist_b_jpg, BinaryData::mist_b_jpgSize);
    const auto art = b.withWidth ((float) artWidth);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path p;
        p.addRoundedRectangle (art.getX(), art.getY(), art.getWidth(), art.getHeight(), 7.5f, 7.5f, true, false, true, false);
        g.reduceClipRegion (p);
        g.drawImage (mist, art, juce::RectanglePlacement::fillDestination);
    }
    const float r = 34.0f;
    if (news.plugin == "retake")      AethLogos::drawRetake (g, art.getCentre(), r * 1.15f, logoInk, 0.0f, 0);
    else if (news.plugin == "inhale") AethLogos::drawInhale (g, art.getCentre(), r * 1.15f, logoInk, 0.0f);
    else
    {
        AethLockup mark;
        mark.fill = Ease::clamp01 (pour.value);
        for (auto& l : mark.letters) l = 0.0f;
        mark.draw (g, art.getCentre(), r, logoInk);
    }

    heightFor (getWidth());
    auto t = textArea (getWidth()).toFloat().withY (19.0f);
    juce::StringArray head { RU ("Новости") };
    if (const auto d = formatDate (news.date); d.isNotEmpty()) head.add (d);
    g.setColour (text3);
    g.setFont (AethFonts::body (14.0f, 500));
    g.drawText (head.joinIntoString (dot), t.withHeight (19.0f), juce::Justification::centredLeft, true);
    g.setColour (ink);
    g.setFont (AethFonts::display (26.0f));
    g.drawText (news.title, t.withY (42.0f).withHeight (32.0f).withRight ((float) getWidth() - 56.0f), juce::Justification::centredLeft, true);
    layout.draw (g, t.withY (81.0f).withHeight (layout.getHeight() + 2.0f));

    g.setColour (juce::Colour (0xffadb1af));
    g.drawRoundedRectangle (b, 8.0f, 1.0f);
}

//==============================================================================
Page::Page (MainComponent& o, const juce::String& h) : owner (o), heading (h)
{
    viewport.setViewedComponent (&holder, false);
    addAndMakeVisible (viewport);
    addAndMakeVisible (head);
    addChildComponent (empty);
}

int Page::headingEnd() const
{
    return margin + juce::roundToInt (juce::GlyphArrangement::getStringWidth (AethFonts::display (37.0f), heading)
                                      + (count.isEmpty() ? 0.0f : 14.0f + juce::GlyphArrangement::getStringWidth (AethFonts::body (22.0f), count)));
}

void Page::paintHead (juce::Graphics& g)
{
    const auto f = AethFonts::display (37.0f);
    g.setColour (ink);
    g.setFont (f);
    g.drawText (heading, juce::Rectangle<float> ((float) margin, 8.0f, 420.0f, 44.0f), juce::Justification::centredLeft, false);
    if (count.isNotEmpty())
    {
        g.setColour (text3);
        g.setFont (AethFonts::body (22.0f));
        g.drawText (count, juce::Rectangle<float> ((float) margin + 14.0f + juce::GlyphArrangement::getStringWidth (f, heading), 9.0f, 80.0f, 44.0f),
                    juce::Justification::centredLeft, false);
    }
    hairline (g, (float) margin, (float) headHeight - 1.0f, (float) getWidth() - (float) margin * 2.0f);
}

void Page::resized()
{
    head.setBounds (getLocalBounds().removeFromTop (headHeight));
    layoutHead (getLocalBounds().removeFromTop (headHeight - 1).reduced (margin, 0));
    viewport.setBounds (getLocalBounds().withTrimmedTop (headHeight));
    empty.setBounds (viewport.getBounds());
    relayout (false);
}

void Page::relayout (bool glide)
{
    if (viewport.getWidth() <= 0) return;
    const int h = layoutContent (viewport.getWidth(), glide);
    holder.setSize (viewport.getWidth(), juce::jmax (1, h));
}

//==============================================================================
LibraryPage::LibraryPage (MainComponent& o) : Page (o, RU ("Библиотека")), news (o)
{
    holder.addChildComponent (news);
    tabs.addItem (RU ("Все"));
    tabs.addItem (RU ("Установленные"));
    tabs.addItem (RU ("Обновления"));
    tabs.onSelect = [this] (int i) { setFilter (i); };
    head.addAndMakeVisible (tabs);
    empty.button.onClick = [this] { owner.catalogService.refresh(); };
}

void LibraryPage::layoutHead (juce::Rectangle<int> r)
{
    tabs.setBounds (r.withLeft (juce::jmax (headingEnd() + 34, r.getX() + 210)).withHeight (r.getHeight()));
    int x = 0;
    for (int i = 0; i < 3; ++i)
    {
        const int w = tabs.idealWidth (i);
        tabs.setItemBounds (i, { x, 14, w, 34 });
        x += w + 6;
    }
}

void LibraryPage::setFilter (int i)
{
    if (i == tabs.getSelected()) return;
    tabs.setSelected (i);
    viewport.setViewPosition (0, 0);
    applyFilter (true);
}

void LibraryPage::rebuild()
{
    // keep existing cards: nothing flickers when the catalog is refreshed
    juce::OwnedArray<PluginCard> old;
    old.swapWith (cards);
    for (auto& p : owner.listPlugins())
    {
        PluginCard* c = nullptr;
        for (int i = 0; i < old.size(); ++i)
            if (old[i]->plugin.id == p.id) { c = old.removeAndReturn (i); break; }
        if (c == nullptr)
        {
            c = new PluginCard (owner, p);
            holder.addChildComponent (c);
        }
        else c->update (p);
        cards.add (c);
    }
    shown.erase (std::remove_if (shown.begin(), shown.end(), [this] (auto* c) { return ! cards.contains (c); }), shown.end());
    applyFilter (isShowing());
}

void LibraryPage::refresh()
{
    for (auto* c : cards) c->refresh();
    applyFilter (isShowing());
}

void LibraryPage::applyFilter (bool animated)
{
    const auto q = owner.getSearchText().toLowerCase();
    const int filter = tabs.getSelected();
    std::vector<PluginCard*> next;
    for (auto* c : cards)
    {
        auto& p = c->plugin;
        const auto st = owner.installer.getState (p);
        const bool installed = owner.installer.isInstalled (p.id);
        const bool update = st == Installer::State::updateAvailable || (st == Installer::State::needsNewerLauncher && installed);
        if ((filter == 1 && ! installed) || (filter == 2 && ! update)) continue;
        if (q.isNotEmpty() && ! (p.name.toLowerCase().contains (q) || p.tagline.toLowerCase().contains (q)
                                 || p.category.toLowerCase().contains (q) || p.description.toLowerCase().contains (q)))
            continue;
        next.push_back (c);
    }

    const auto status = owner.catalogService.getStatus();
    if (! next.empty())
        empty.set ({}, {}, false);
    else if (! owner.catalogService.hasCatalog() && cards.isEmpty())
    {
        if (status == CatalogService::Status::checking || status == CatalogService::Status::idle)
            empty.set (RU ("Загружаю каталог"), RU ("Это пара секунд."), true);
        else
            empty.set (RU ("Нет связи с Aeth"), RU ("Проверь интернет и попробуй ещё раз."), false, RU ("Повторить"));
    }
    else if (q.isNotEmpty()) empty.set (RU ("Ничего не нашлось"), RU ("По запросу «") + owner.getSearchText() + RU ("» плагинов нет."), false);
    else if (filter == 2)    empty.set (RU ("Всё обновлено"), RU ("Когда выйдут новые версии, они появятся здесь."), false);
    else                     empty.set (RU ("Пока ничего не установлено"), RU ("Открой вкладку «Все» и выбери первый плагин."), false);

    count = cards.isEmpty() ? juce::String() : juce::String ((int) next.size()).paddedLeft ('0', 2);
    tabs.setBadge (2, owner.countUpdates());
    layoutHead (getLocalBounds().removeFromTop (headHeight - 1).reduced (margin, 0));
    head.repaint();

    shown = next;
    const auto* item = filter == 0 && q.isEmpty() && ! next.empty() ? owner.getNews() : nullptr;
    if (item != nullptr) news.set (*item);
    newsOpen = item != nullptr;
    for (auto* c : cards)
        if (std::find (next.begin(), next.end(), c) == next.end() && c->isVisible())
        {
            if (animated) c->mover.leave ({ 0.0f, 12.0f });
            else c->setVisible (false);
        }
    relayout (animated);
    if (const bool there = news.isVisible() && ! news.mover.isLeaving(); there != newsOpen)
    {
        if (! animated) news.setVisible (newsOpen);
        else if (newsOpen) news.mover.enter ({ 0.0f, -18.0f });
        else news.mover.leave ({ 0.0f, -14.0f });
    }
    int fresh = 0;
    for (auto* c : next)
        if (! c->isVisible() || c->mover.isLeaving())
        {
            if (animated) c->mover.enter ({ 0.0f, 18.0f }, 0.045 * fresh++);
            else c->setVisible (true);
        }
}

int LibraryPage::layoutContent (int width, bool glide)
{
    const int gap = 17, inner = width - margin * 2;
    // two columns as long as they fit; more only when there is something to fill them with
    const int roomy = juce::jmin ((inner + gap) / (450 + gap), cards.size());
    const int cols = juce::jmax (roomy, inner >= 2 * 350 + gap ? 2 : 1);
    int i = 0, y = 0, h = 0, top = 22;
    if (newsOpen)
    {
        const int nh = news.heightFor (inner);
        news.mover.place ({ margin, top, inner, nh }, glide && news.isVisible() && ! news.mover.isLeaving());
        top += nh + gap;
    }
    for (auto* c : shown)
    {
        const int col = i % cols, row = i / cols;
        const int x0 = margin + (inner + gap) * col / cols, x1 = margin + (inner + gap) * (col + 1) / cols - gap;
        h = juce::roundToInt ((float) (x1 - x0) * 0.585f) + PluginCard::footHeight;
        y = top + row * (h + gap);
        const auto cell = juce::Rectangle<int> (x0, y, x1 - x0, h).expanded (PluginTile::pad);
        c->mover.place (cell, glide && c->isVisible() && ! c->mover.isLeaving());
        ++i;
    }
    return shown.empty() ? 1 : y + h + 22;
}

void LibraryPage::playEntrance()
{
    int i = 0;
    head.setVisible (false);
    headMover.enter ({ 0.0f, 18.0f }, 0.40);
    if (newsOpen)
    {
        news.setVisible (false);
        news.mover.enter ({ 0.0f, 26.0f }, 0.42);
    }
    for (auto* c : shown)
    {
        c->setVisible (false);
        c->mover.enter ({ 0.0f, 34.0f }, 0.44 + 0.10 * i);
        c->art.playIntro (0.66 + 0.14 * i);
        ++i;
    }
}

void LibraryPage::showNews()
{
    setFilter (0);
    owner.clearSearch();
    viewport.setViewPosition (0, 0);
    owner.setNewsClosed (false);
}

//==============================================================================
DiscoverPage::DiscoverPage (MainComponent& o)
    : Page (o, RU ("Обзор"))
{
    for (auto* c : std::initializer_list<juce::Component*> { &soonLabel, &soon1, &soon2 })
        holder.addAndMakeVisible (c);
}

void DiscoverPage::Label::paint (juce::Graphics& g)
{
    g.setColour (ink);
    g.setFont (AethFonts::display (25.0f));
    g.drawText (RU ("Скоро в Aeth"), getLocalBounds(), juce::Justification::centredLeft, false);
}

void DiscoverPage::rebuild()
{
    juce::OwnedArray<DiscoverRow> old;
    old.swapWith (rows);
    for (auto& p : owner.catalog.plugins)
    {
        DiscoverRow* r = nullptr;
        for (int i = 0; i < old.size(); ++i)
            if (old[i]->plugin.id == p.id) { r = old.removeAndReturn (i); break; }
        if (r == nullptr) { r = new DiscoverRow (owner, p); holder.addAndMakeVisible (r); }
        else r->update (p);
        rows.add (r);
    }
    const auto& soon = owner.catalog.soon;
    soon1.set (soon.size() > 0 ? soon[0].first : RU ("Новый плагин"), soon.size() > 0 ? soon[0].second : RU ("Уже в работе. Анонс будет в Telegram."));
    soon2.set (soon.size() > 1 ? soon[1].first : RU ("Ещё один"), soon.size() > 1 ? soon[1].second : RU ("Место для следующего плагина."));
    for (auto* c : std::initializer_list<juce::Component*> { &soonLabel, &soon1, &soon2 })
        c->setVisible (! rows.isEmpty());
    if (rows.isEmpty()) empty.set (RU ("Каталог пока недоступен"), RU ("Как только появится связь, здесь будут все плагины Aeth."), false);
    else empty.set ({}, {}, false);
    relayout (false);
}

void DiscoverPage::scrollTo (const juce::String& id)
{
    for (auto* r : rows)
        if (r->plugin.id == id) viewport.setViewPosition (0, juce::jmax (0, r->getY() + PluginTile::pad - 22));
}

int DiscoverPage::layoutContent (int width, bool)
{
    int y = 22;
    const int w = width - margin * 2;
    for (auto* r : rows)
    {
        r->setBounds (juce::Rectangle<int> (margin, y, w, DiscoverRow::rowHeight).expanded (PluginTile::pad));
        y += DiscoverRow::rowHeight + 17;
    }
    if (rows.isEmpty()) return 1;
    soonLabel.setBounds (margin, y + 8, w, 34);
    y += 54;
    const int half = (w - 17) / 2;
    soon1.setBounds (margin, y, half, 96);
    soon2.setBounds (margin + w - half, y, half, 96);
    return y + 96 + 22;
}

//==============================================================================
DownloadsPage::Row::Row (std::shared_ptr<AethJob> j)
    : Animated (static_cast<juce::Component&> (*this)), job (std::move (j)), phase (job->phase.load())
{
    cancel.setFontSize (15.0f);
    cancel.setLabel (RU ("Отменить"), {}, false);
    cancel.onClick = [this]
    {
        if (job->isActive()) job->cancelRequested = true;
        else if (retry != nullptr) { cancel.setVisible (false); std::exchange (retry, nullptr)(); }
    };
    addAndMakeVisible (status);
    addChildComponent (cancel);
    finished.snap (job->isActive() ? 0.0f : 1.0f);
    refresh();
}

void DownloadsPage::Row::refresh()
{
    const auto now = job->phase.load();
    const bool changed = now != phase;
    phase = now;
    juce::String s;
    switch (now)
    {
        case AethJob::Phase::queued:      s = RU ("В очереди"); break;
        case AethJob::Phase::downloading: s = percent (job->progress.load()) + dot + megabytes (job->bytesDone.load()) + RU (" из ") + megabytes (job->bytesTotal.load()) + RU (" МБ"); break;
        case AethJob::Phase::installing:  s = job->kind == AethJob::Kind::uninstall ? RU ("Удаляю…") : RU ("Проверено, устанавливаю…"); break;
        case AethJob::Phase::done:        s = job->kind == AethJob::Kind::uninstall ? RU ("Удалён") : job->kind == AethJob::Kind::launcher ? RU ("Скачано и проверено")
                                              : RU ("Готово: подпись и контрольная сумма сошлись"); break;
        case AethJob::Phase::failed:      s = job->getError(); break;
        case AethJob::Phase::cancelled:   s = RU ("Отменено"); break;
    }
    status.setText (s, changed);
    bar.target = now == AethJob::Phase::downloading || now == AethJob::Phase::queued ? job->progress.load() : 1.0f;
    finished.target = job->isActive() ? 0.0f : 1.0f;
    const bool again = now == AethJob::Phase::failed && retry != nullptr;
    cancel.setLabel (again ? RU ("Ещё раз") : RU ("Отменить"), {}, false);
    cancel.setVisible (again || (job->isActive() && now != AethJob::Phase::installing));
    if (changed) repaint();
    kick();
}

bool DownloadsPage::Row::animate (double dt)
{
    bool b = bar.tick (dt);
    b = finished.tick (dt) || b;
    if (job->isActive()) { spin += dt; b = ! instantMode; }
    repaint();
    return b;
}

void DownloadsPage::Row::resized()
{
    status.setBounds (72, 42, getWidth() - 72 - 130, 22);
    cancel.setBounds (getWidth() - 16 - 104, (getHeight() - 38) / 2, 104, 38);
}

void DownloadsPage::Row::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colour (0xffb6bab8));
    g.drawRoundedRectangle (b, 8.0f, 1.0f);

    const juce::Point<float> c (40.0f, b.getCentreY());
    const float f = Ease::clamp01 (finished.value);
    if (f < 1.0f) drawSpinner (g, c, 12.0f, spin, ink.withMultipliedAlpha (1.0f - f));
    if (f > 0.0f)
    {
        const bool bad = phase == AethJob::Phase::failed;
        const float s = 28.0f * (0.6f + 0.4f * f);
        const char* icon = bad ? "alert" : phase == AethJob::Phase::cancelled ? "close" : job->kind == AethJob::Kind::uninstall ? "trash" : "ok";
        drawAethIcon (g, icon, juce::Rectangle<float> (s, s).withCentre (c), (bad ? danger : ink).withMultipliedAlpha (f));
    }
    const juce::String what = job->kind == AethJob::Kind::uninstall ? RU ("Удаление ") : job->kind == AethJob::Kind::update ? RU ("Обновление ")
                            : job->kind == AethJob::Kind::launcher ? juce::String() : RU ("Установка ");
    g.setColour (ink);
    g.setFont (AethFonts::body (17.0f, 600));
    g.drawText (what + job->title, juce::Rectangle<float> (72.0f, 17.0f, b.getWidth() - 210.0f, 24.0f), juce::Justification::centredLeft, true);

    if (f < 1.0f)
    {
        auto r = juce::Rectangle<float> (72.0f, b.getBottom() - 13.0f, b.getWidth() - 72.0f - 18.0f, 4.0f);
        g.setColour (juce::Colour (0xffcbcecd).withMultipliedAlpha (1.0f - f));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (dark.withMultipliedAlpha (1.0f - f));
        g.fillRoundedRectangle (r.withWidth (juce::jmax (4.0f, r.getWidth() * Ease::clamp01 (bar.value))), 2.0f);
    }
}

DownloadsPage::DownloadsPage (MainComponent& o) : Page (o, RU ("Загрузки"))
{
    clearButton.setLabel (RU ("Очистить список"), {}, false);
    clearButton.setFontSize (15.5f);
    clearButton.onClick = [this] { owner.downloads.clearFinished(); };
    head.addChildComponent (clearButton);
}

void DownloadsPage::layoutHead (juce::Rectangle<int> r)
{
    const int w = clearButton.idealWidth();
    clearButton.setBounds (r.getRight() - w, 14, w, 34);
}

void DownloadsPage::refresh()
{
    auto jobs = owner.downloads.getJobs();
    std::reverse (jobs.begin(), jobs.end());        // newest first
    const bool animated = isShowing();
    juce::OwnedArray<Row> old;
    old.swapWith (rows);
    bool anyFinished = false;
    juce::Array<Row*> fresh;
    for (auto& j : jobs)
    {
        Row* r = nullptr;
        for (int i = 0; i < old.size(); ++i)
            if (old[i]->job == j) { r = old.removeAndReturn (i); break; }
        if (r == nullptr)
        {
            r = new Row (j);
            r->retry = [this, j] { owner.retry (*j); };
            r->refresh();
            holder.addChildComponent (r);
            fresh.add (r);
        }
        else r->refresh();
        anyFinished = anyFinished || ! j->isActive();
        rows.add (r);
    }
    clearButton.setVisible (anyFinished);
    count = rows.isEmpty() ? juce::String() : juce::String (rows.size()).paddedLeft ('0', 2);
    empty.set (rows.isEmpty() ? RU ("Пока пусто") : juce::String(), RU ("Установки и обновления будут видны здесь."), false);
    relayout (animated);
    for (auto* r : fresh)
        if (animated) r->mover.enter ({ 0.0f, -16.0f }); else r->setVisible (true);
    head.repaint();
}

int DownloadsPage::layoutContent (int width, bool glide)
{
    int y = 22;
    for (auto* r : rows)
    {
        r->mover.place ({ margin, y, width - margin * 2, 82 }, glide);
        y += 92;
    }
    return y + 12;
}

//==============================================================================
SettingsPage::SettingsPage (MainComponent& o) : Page (o, RU ("Настройки"))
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

    checkNow.setLabel (RU ("Проверить"), "refresh", false);
    checkNow.onClick = [this] { owner.catalogService.refresh(); };
    openAuthor.setLabel ("Telegram", "telegram", false);
    openAuthor.onClick = [this] { owner.openAuthorPage(); };
    for (auto* b : { &openVst3, &openAu, &openApps })
        b->setLabel (RU ("Открыть"), "folder", false);
    openVst3.onClick = [] { auto f = Installer::getVst3Folder(); f.createDirectory(); f.startAsProcess(); };
    openAu.onClick = [] { auto f = Installer::getAuFolder(); f.createDirectory(); f.startAsProcess(); };
    openApps.onClick = [] { auto f = Installer::getAppsFolder(); f.createDirectory(); f.startAsProcess(); };

    holder.addAndMakeVisible (panel);
    holder.addAndMakeVisible (note);
    refresh();
}

void SettingsPage::refresh()
{
    const auto checked = owner.catalogService.getLastChecked();
    juce::String about = RU ("Версия ") + aethLauncherVersion();
    if (checked.toMilliseconds() > 0)
        about << dot << RU ("обновления проверены в ") << checked.formatted ("%H:%M");

    panel.rows = {
        { RU ("Проверять обновления"), RU ("При запуске Aeth и каждые несколько часов"), &autoCheck, 50 },
        { RU ("Ставить обновления сами"), RU ("Новые версии скачиваются и устанавливаются в фоне"), &autoUpdate, 50 },
        { RU ("Заставка при запуске"), RU ("Анимация знака при открытии Aeth"), &splash, 50 },
        { RU ("О программе"), about, &checkNow, checkNow.idealWidth() },
        { RU ("Автор: ") + owner.catalog.author, RU ("Новые плагины и примеры, как их использовать"), &openAuthor, openAuthor.idealWidth() },
        { RU ("Папка VST3"), Installer::getVst3Folder().getFullPathName(), &openVst3, openVst3.idealWidth() },
       #if JUCE_MAC
        { RU ("Папка Audio Unit"), Installer::getAuFolder().getFullPathName(), &openAu, openAu.idealWidth() },
       #endif
        { RU ("Приложения"), Installer::getAppsFolder().getFullPathName(), &openApps, openApps.idealWidth() },
    };
    for (auto& r : panel.rows)
        panel.addAndMakeVisible (r.control);
    panel.repaint();
    relayout (false);
}

int SettingsPage::layoutContent (int width, bool)
{
    const int w = width - margin * 2;
    panel.setBounds (margin, 22, w, (int) panel.rows.size() * rowHeight);
    for (size_t i = 0; i < panel.rows.size(); ++i)
        panel.rows[i].control->setBounds (w - 20 - panel.rows[i].width, (int) i * rowHeight + (rowHeight - 40) / 2, panel.rows[i].width, 40);
    note.setBounds (margin, panel.getBottom() + 16, w, 76);
    return note.getBottom() + 22;
}

void SettingsPage::Panel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colour (0xffb6bab8));
    g.drawRoundedRectangle (b, 8.0f, 1.0f);
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const float y = (float) ((int) i * rowHeight);
        if (i > 0)
        {
            g.setColour (lineSoft);
            g.fillRect (20.0f, y, b.getWidth() - 40.0f, 1.0f);
        }
        g.setColour (ink);
        g.setFont (AethFonts::body (17.0f, 600));
        g.drawText (rows[i].title, juce::Rectangle<float> (20.0f, y + 12.0f, b.getWidth() - 220.0f, 24.0f), juce::Justification::centredLeft, true);
        g.setColour (text2);
        g.setFont (AethFonts::body (14.5f));
        g.drawText (rows[i].detail, juce::Rectangle<float> (20.0f, y + 35.0f, b.getWidth() - 220.0f, 22.0f), juce::Justification::centredLeft, true);
    }
}

void SettingsPage::Note::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawAethIcon (g, "shield", b.removeFromLeft (56.0f).withSizeKeepingCentre (28.0f, 28.0f), ink);
    g.setColour (text2);
    g.setFont (AethFonts::body (14.5f));
    g.drawFittedText (RU ("Список плагинов подписан цифровой подписью, каждый файл перед установкой сверяется с отпечатком SHA-256. "
                         "Aeth скачивает их только со своей страницы релизов по HTTPS."),
                      b.withTrimmedRight (20.0f).toNearestInt(), juce::Justification::centredLeft, 3, 1.0f);
}

//==============================================================================
SideBar::Logo::Logo() : juce::Button ("Aeth"), Animated (static_cast<juce::Component&> (*this))
{
    pour.snap (1.0f);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);
}

void SideBar::Logo::buttonStateChanged()
{
    const bool over = isOver();
    if (over && ! wasOver) { pour.value = 0.0f; pour.velocity = 0.0f; pour.target = 1.0f; kick(); }   // pours in again
    wasOver = over;
}

bool SideBar::Logo::animate (double dt) { const bool b = pour.tick (dt); repaint(); return b; }

void SideBar::Logo::paintButton (juce::Graphics& g, bool, bool)
{
    AethLockup sign;
    sign.fill = Ease::clamp01 (pour.value);
    sign.draw (g, { 22.0f, (float) getHeight() * 0.5f }, 18.0f, ink);
}

SideBar::News::News()
{
    button.setLabel (RU ("Обновить"), {}, false);
    button.setFontSize (15.5f);
    addAndMakeVisible (button);
}

void SideBar::News::resized() { button.setBounds (getLocalBounds().reduced (14).removeFromBottom (38)); }

void SideBar::News::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colours::white.withAlpha (0.42f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colour (0xffa9aeab));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    r = r.reduced (14.0f, 12.0f);
    g.setColour (ink);
    g.setFont (AethFonts::body (16.0f, 600));
    g.drawText (title, r.removeFromTop (22.0f), juce::Justification::centredLeft, false);
    r.removeFromTop (3.0f);
    g.setColour (text2);
    g.setFont (AethFonts::body (13.5f));
    g.drawFittedText (notes, r.withTrimmedBottom (46.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
}

SideBar::Author::Author() : juce::Button ("author"), Animated (static_cast<juce::Component&> (*this))
{
    setTooltip (RU ("Telegram-канал: новые плагины и примеры"));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);
}

void SideBar::Author::paintButton (juce::Graphics& g, bool, bool)
{
    const float o = Ease::clamp01 (over.value);
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.30f * o));
    g.fillRoundedRectangle (r, 8.0f);
    drawAethIcon (g, "telegram", r.removeFromLeft (56.0f).withSizeKeepingCentre (20.0f, 20.0f), text2.interpolatedWith (ink, o), o);
    r = r.withTrimmedLeft (4.0f).withSizeKeepingCentre (r.getWidth() - 4.0f, 38.0f);
    g.setColour (text2);
    g.setFont (AethFonts::body (13.0f));
    g.drawText (RU ("Плагины делает"), r.removeFromTop (17.0f), juce::Justification::centredLeft, false);
    g.setColour (text2.interpolatedWith (ink, 0.35f + 0.65f * o));
    g.setFont (AethFonts::body (15.5f, 600));
    g.drawText (name, r, juce::Justification::centredLeft, true);
}

SideBar::SideBar (MainComponent& m)
{
    menu.addItem (RU ("Библиотека"), "library");
    menu.addItem (RU ("Обзор"), "discover");
    menu.addItem (RU ("Загрузки"), "download");
    menu.addItem (RU ("Настройки"), "gear");
    menu.setTrailing (3, "v" + aethLauncherVersion().upToLastOccurrenceOf (".0", false, false));
    menu.onSelect = [&m] (int i) { m.showPage ((MainComponent::PageId) i); };
    logo.onClick = [&m] { m.showPage (MainComponent::PageId::library); };
    news.button.onClick = [&m] { m.startLauncherUpdate(); };
    author.onClick = [&m] { m.openAuthorPage(); };
    addAndMakeVisible (author);
    addAndMakeVisible (menu);
    addAndMakeVisible (logo);
    addChildComponent (news);
}

void SideBar::showLauncherUpdate (const juce::String& version, const juce::String& notes, bool busy)
{
    news.title = RU ("Вышла Aeth ") + version;
    news.notes = notes;
    news.button.setEnabled (! busy);
    news.repaint();
    if (! std::exchange (newsShown, true)) newsMover.enter ({ 0.0f, 24.0f }, 0.5);
}

void SideBar::hideLauncherUpdate()
{
    if (std::exchange (newsShown, false)) newsMover.leave ({ 0.0f, 16.0f });
}

void SideBar::resized()
{
    logo.setBounds (18, 32, width - 24, 50);
    menu.setBounds (getLocalBounds());
    for (int i = 0; i < 3; ++i)
        menu.setItemBounds (i, { 13, 126 + i * 55, width - 25, 48 });
    menu.setItemBounds (3, { 13, getHeight() - 65, width - 25, 48 });
    author.setBounds (13, getHeight() - 65 - 6 - 50, width - 25, 50);
    news.setBounds (13, author.getY() - 12 - 156, width - 25, 156);
}

void SideBar::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (sideTop, 0.0f, 0.0f, sideEnd, 0.0f, (float) getHeight(), false));
    g.fillAll();
}

//==============================================================================
HeaderBar::HeaderBar()
{
    addAndMakeVisible (search);
    addChildComponent (news);
    addAndMakeVisible (refresh);
    setInterceptsMouseClicks (false, true);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced (Page::margin, 0).withTrimmedTop (41).withHeight (42);
    refresh.setBounds (r.removeFromRight (42));
    r.removeFromRight (8);
    if (news.isVisible())
    {
        news.setBounds (r.removeFromRight (42));
        r.removeFromRight (8);
    }
    r.removeFromRight (6);
    search.setBounds (r.removeFromRight (juce::jlimit (190, 240, getWidth() / 4)));
}

void HeaderBar::paint (juce::Graphics& g)
{
    const auto line1 = RU ("Твой звук. Твоё пространство.");
    const float room = (float) search.getX() - 26.0f - (float) Page::margin;
    float size = 49.0f;
    const float w = juce::GlyphArrangement::getStringWidth (AethFonts::display (size), line1);
    size = juce::jmin (size, size * room / w);
    g.setColour (ink);
    g.setFont (AethFonts::display (size));
    g.drawText (line1, juce::Rectangle<float> ((float) Page::margin, 28.0f, room + 10.0f, 50.0f), juce::Justification::centredLeft, false);
    g.setColour (text2);
    g.setFont (AethFonts::body (19.0f));
    g.drawText (RU ("Плагины готовы, когда готов ты."), juce::Rectangle<float> ((float) Page::margin + 1.0f, 78.0f, room, 26.0f),
                juce::Justification::centredLeft, true);
}

//==============================================================================
StatusBar::StatusBar() : Animated (static_cast<juce::Component&> (*this))
{
    link.setLabel (RU ("Открыть загрузки"), {}, false);
    link.setFontSize (16.0f);
    action.setFontSize (16.0f);
    change.snap (1.0f);
    addAndMakeVisible (text);
    addAndMakeVisible (link);
    addChildComponent (action);
}

void StatusBar::set (Icon i, const juce::String& s, bool roll)
{
    if (i != icon) { icon = i; change.value = change.velocity = 0.0f; change.target = 1.0f; }
    text.setText (s, roll);
    const float w = juce::jmin ((float) getWidth() - 480.0f, juce::GlyphArrangement::getStringWidth (AethFonts::body (16.0f, 600), s) + 6.0f);
    textWidth.target = w;
    if (! isShowing()) { textWidth.snap (w); change.snap (1.0f); }
    resized();
    kick();
}

void StatusBar::setAction (const juce::String& label, const juce::String& icn)
{
    if (label.isEmpty()) { actionMover.leave ({ 0.0f, 10.0f }); return; }
    action.setLabel (label, icn, action.isVisible());
    resized();
    if (! action.isVisible() || actionMover.isLeaving()) actionMover.enter ({ 0.0f, 12.0f });
}

bool StatusBar::animate (double dt)
{
    bool b = change.tick (dt);
    const float w = textWidth.value;
    b = textWidth.tick (dt) || b;
    if (w != textWidth.value) { resized(); repaint(); }
    if (icon == Icon::busy) { spin += dt; b = ! instantMode; }
    repaint (0, 0, Page::margin + 50, getHeight());
    return b;
}

void StatusBar::resized()
{
    const int x = Page::margin + 50, w = juce::roundToInt (textWidth.value);
    text.setBounds (x, 1, juce::jmax (10, juce::roundToInt (textWidth.target)), getHeight() - 1);
    link.setBounds (x + w + 48, 14, link.idealWidth(), 38);
    const int aw = action.idealWidth();
    action.setBounds (getWidth() - Page::margin - aw, 12, aw, 42);
}

void StatusBar::paint (juce::Graphics& g)
{
    hairline (g, (float) Page::margin, 0.0f, (float) getWidth() - (float) Page::margin * 2.0f);
    g.setColour (juce::Colour (0xffa9aeab));
    g.fillRect ((float) link.getX() - 24.0f, 19.0f, 1.0f, 28.0f);
    const float v = Ease::clamp01 (change.value), s = 27.0f * (0.6f + 0.4f * v);
    const juce::Point<float> c ((float) Page::margin + 26.0f, 33.0f);
    if (icon == Icon::busy) drawSpinner (g, c, 10.5f, spin, ink.withAlpha (v));
    else drawAethIcon (g, icon == Icon::ok ? "ok" : "alert", juce::Rectangle<float> (s, s).withCentre (c), (icon == Icon::ok ? ink : danger).withAlpha (v));
}

//==============================================================================
MainComponent::MainComponent (bool forSnapshot) : snapshotMode (forSnapshot)
{
    Animated::instantMode = forSnapshot;
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    setLookAndFeel (&lnf);
    setOpaque (true);

    for (auto id : { PageId::library, PageId::discover, PageId::downloads, PageId::settings })
        addChildComponent (pageFor (id));
    for (auto* c : std::initializer_list<juce::Component*> { &header, &statusBar, &side })
        addAndMakeVisible (c);
    library.setVisible (true);

    header.search.onChange = [this] { if (page != PageId::library) showPage (PageId::library); library.refresh(); };
    header.refresh.onClick = [this] { catalogService.refresh(); };
    header.news.onClick = [this]
    {
        if (page == PageId::library && getNews() != nullptr && getSearchText().isEmpty()) { setNewsClosed (true); return; }
        showPage (PageId::library);
        library.showNews();
    };
    statusBar.link.onClick = [this] { showPage (PageId::downloads); };
    statusBar.action.onClick = [this]
    {
        if (countUpdates() > 0) { updateAll(); return; }
        for (auto& p : listPlugins())
            if (installer.getState (p) == Installer::State::notInstalled)
                downloads.install (p, false);
    };

    downloads.onLauncherReady = [this] (const juce::File& f)
    {
        Sheet::show (*this, RU ("Новая версия готова"), RU ("Она скачана и проверена. Aeth закроется, и откроется установщик."),
                     RU ("Установить"), RU ("Позже"), [f] (bool ok)
                     {
                         if (! ok) { f.revealToUser(); return; }
                        #if JUCE_WINDOWS
                         f.startAsProcess ("/SILENT /SP- /CLOSEAPPLICATIONS");
                        #else
                         f.startAsProcess();
                        #endif
                         juce::JUCEApplication::getInstance()->systemRequestedQuit();
                     });
    };

    catalogService.addChangeListener (this);
    downloads.addChangeListener (this);
    if (snapshotMode) catalogService.refreshNow();
    catalog = catalogService.getCatalog();
    lastSequence = catalog.sequence;

    setSize (1236, 720);
    library.rebuild();
    discover.rebuild();
    downloadsPage.rebuild();
    settingsPage.refresh();
    updateChrome (false);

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
    stopTimer();
    splash = nullptr;
    imagePool.removeAllJobs (true, 5000);
    catalogService.removeChangeListener (this);
    downloads.removeChangeListener (this);
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

// Draws the pages once, out of sight: every picture they need is ready before anything moves.
void MainComponent::prewarm()
{
    float scale = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        scale = (float) d->scale;
    for (auto* p : std::initializer_list<juce::Component*> { &library, &discover })
        p->createComponentSnapshot (p->getLocalBounds(), true, scale);
}

void MainComponent::playSplash()
{
    if (snapshotMode) return;
    prewarm();
    if (! settings->getBoolValue ("splash", true)) return;

    for (auto* c : std::initializer_list<juce::Component*> { &side, &header, &statusBar, &library })
        c->setVisible (false);
    side.logo.setVisible (false);

    splash = std::make_unique<SplashComponent>();
    addAndMakeVisible (*splash);
    splash->setBounds (getLocalBounds());
    splash->landing = { 40.0f, 57.0f };
    splash->onHold = [this] { if (std::exchange (catalogPending, false)) { catalogChanged(); prewarm(); } };
    splash->onExitStarted = [this]
    {
        sideMover.enter ({ (float) -SideBar::width, 0.0f }, 0.08, false);
        headerMover.enter ({ 0.0f, -26.0f }, 0.42);
        library.setVisible (true);
        library.playEntrance();
        statusMover.enter ({ 0.0f, 26.0f }, 0.55);
        splash->toFront (false);
    };
    splash->onFinished = [this]
    {
        side.logo.setVisible (true);
        splash = nullptr;
        if (std::exchange (catalogPending, false)) catalogChanged();
    };
    splash->start();
    splash->grabKeyboardFocus();
}

void MainComponent::showMessage (const juce::String& title, const juce::String& text)
{
    Sheet::show (*this, title, text, RU ("Понятно"));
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
            p.tagline = p.description = RU ("Больше не входит в каталог.");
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
    showPage (PageId::downloads);
}

// Artwork from the catalog, for plug-ins this version of Aeth has no built-in cover for.
void MainComponent::requestImage (PluginTile& tile)
{
    const auto art = tile.plugin.art;
    if (! art.isValid() || AethLogos::has (tile.plugin.id))
        return;
    auto it = imageCache.find (art.sha256);
    if (it != imageCache.end())
    {
        tile.setImage (it->second);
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
        if (img.isValid()) { imageCache[art.sha256] = img; tile.setImage (img); }
        return;
    }

    imagePool.addJob ([this, load, art, safe = juce::Component::SafePointer<PluginTile> (&tile), flag = alive]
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

const AethNews* MainComponent::getNews (bool evenIfClosed) const
{
    if (catalog.news.empty()) return nullptr;
    auto& n = catalog.news.front();
    return evenIfClosed || (! newcomer && settings->getValue ("newsClosed") != n.id) ? &n : nullptr;
}

void MainComponent::setNewsClosed (bool closed)
{
    newcomer = false;
    if (const auto* n = getNews (true)) settings->setValue ("newsClosed", closed ? n->id : juce::String());
    library.refreshNews();
    updateChrome();
}

void MainComponent::openNews (const AethNews& n)
{
    if (n.plugin.isEmpty()) { n.url.launchInDefaultBrowser(); return; }
    showPage (PageId::discover);
    discover.scrollTo (n.plugin);
}

void MainComponent::retry (const AethJob& job)
{
    if (job.kind == AethJob::Kind::launcher) { startLauncherUpdate(); return; }
    for (auto& p : listPlugins())
        if (p.id == job.pluginId)
        {
            if (job.kind == AethJob::Kind::uninstall) downloads.uninstall (p);
            else installOrUpdate (p);
            return;
        }
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &catalogService)
    {
        if (splash != nullptr) catalogPending = true;      // never rebuild pages in the middle of the splash
        else catalogChanged();
        return;
    }
    library.refresh();
    discover.refresh();
    downloadsPage.refresh();
    const int active = downloads.getNumActive();
    if (active != lastActive && active > 0) startTimerHz (20);
    if (active == 0) startTimerHz (4);
    updateChrome (active != lastActive);
    lastActive = active;
}

void MainComponent::catalogChanged()
{
    const auto fresh = catalogService.getCatalog();
    const bool newCatalog = fresh.sequence != lastSequence;
    catalog = fresh;
    lastSequence = catalog.sequence;

    if (newCatalog) { library.rebuild(); discover.rebuild(); }
    else library.refresh();
    settingsPage.refresh();
    updateChrome();

    if (newCatalog && catalogService.getStatus() == CatalogService::Status::online
        && settings->getBoolValue ("autoUpdate", false))
        updateAll();
}

void MainComponent::timerCallback()
{
    if (downloads.getNumActive() == 0) return;
    library.tickJobs();
    if (discover.isVisible()) discover.tickJobs();
    if (downloadsPage.isVisible()) downloadsPage.tickJobs();
    updateChrome (false);
}

Page& MainComponent::pageFor (PageId p)
{
    switch (p)
    {
        case PageId::discover:  return discover;
        case PageId::downloads: return downloadsPage;
        case PageId::settings:  return settingsPage;
        case PageId::library:   break;
    }
    return library;
}

void MainComponent::showPage (PageId p)
{
    if (p == page) return;
    const float dir = (int) p > (int) page ? 1.0f : -1.0f;
    auto& from = pageFor (page);
    auto& to = pageFor (p);
    page = p;
    side.menu.setSelected ((int) p);
    if (snapshotMode)
    {
        from.setVisible (false);
        to.setVisible (true);
        return;
    }
    from.mover.leave ({ 0.0f, -22.0f * dir });
    to.mover.enter ({ 0.0f, 40.0f * dir }, 0.03);
    to.toFront (false);
    side.toFront (false);
}

// Sidebar badges, status line and the button next to it.
void MainComponent::updateChrome (bool roll)
{
    const int updates = countUpdates(), active = downloads.getNumActive();
    const bool anyInstalled = ! installer.getInstalledIds().isEmpty();
    const auto cs = catalogService.getStatus();
    const bool checking = cs == CatalogService::Status::checking || cs == CatalogService::Status::idle;

    if (side.author.name != catalog.author) { side.author.name = catalog.author; side.author.repaint(); }
    side.menu.setBadge (0, updates);
    side.menu.setBadge (2, active);
    header.refresh.setBusy (checking);
    header.news.setOpen (getNews() != nullptr);
    if (const bool any = getNews (true) != nullptr; header.news.isVisible() != any)
    {
        header.news.setVisible (any);
        header.resized();
        header.repaint();
    }
    if (launcherUpdateAvailable())
        side.showLauncherUpdate (catalog.launcherVersion, catalog.launcherNotes, downloads.getActiveJobFor ("aeth") != nullptr);
    else
        side.hideLauncherUpdate();

    auto icon = StatusBar::Icon::ok;
    juce::String s = RU ("Всё обновлено");
    if (active > 0)
    {
        icon = StatusBar::Icon::busy;
        for (auto& j : downloads.getJobs())
            if (j->isActive())
            {
                s = (j->kind == AethJob::Kind::uninstall ? RU ("Удаляю ") : j->kind == AethJob::Kind::update ? RU ("Обновляю ") : RU ("Устанавливаю ")) + j->title;
                if (active > 1) s << RU (" и ещё ") << (active - 1);
                break;
            }
    }
    else if (auto bad = downloads.getFailure())           { icon = StatusBar::Icon::alert; s = RU ("Не получилось: ") + bad->title; }
    else if (cs == CatalogService::Status::failed)        { icon = StatusBar::Icon::alert; s = RU ("Нет связи с Aeth"); }
    else if (checking && catalog.plugins.empty())         { icon = StatusBar::Icon::busy; s = RU ("Загружаю каталог…"); }
    else if (updates > 0)                                 s = RU ("Доступно обновлений: ") + juce::String (updates);
    else if (cs == CatalogService::Status::offlineCached && ! snapshotMode) { icon = StatusBar::Icon::alert; s = RU ("Офлайн: показан прошлый каталог"); }
    else if (! anyInstalled && ! catalog.plugins.empty()) s = RU ("Плагины готовы к установке");
    statusBar.set (icon, s, roll);

    if (active > 0) statusBar.setAction ({}, {});
    else if (updates > 0) statusBar.setAction (RU ("Обновить всё"), "refresh");
    else if (! anyInstalled && ! catalog.plugins.empty()) statusBar.setAction (RU ("Установить всё"), "download");
    else statusBar.setAction ({}, {});
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
   #if AETH_DEV
    frameStart = juce::Time::getMillisecondCounterHiRes();
   #endif
    g.fillAll (bg);
}

#if AETH_DEV
// Developer builds can log how long every frame took: AETH_FRAME_LOG=<file>
void MainComponent::paintOverChildren (juce::Graphics& g)
{
    static const auto file = juce::SystemStats::getEnvironmentVariable ("AETH_FRAME_LOG", {});
    if (file.isEmpty()) return;
    static juce::FileOutputStream log { juce::File (file) };
    const auto c = g.getClipBounds();
    log << juce::String (frameStart, 2) << " " << juce::String (juce::Time::getMillisecondCounterHiRes() - frameStart, 2) << " "
        << c.getWidth() << "x" << c.getHeight() << "\n";
    log.flush();
}
#endif

void MainComponent::resized()
{
    auto r = getLocalBounds();
    side.setBounds (r.removeFromLeft (SideBar::width));
    header.setBounds (r.removeFromTop (HeaderBar::height));
    statusBar.setBounds (r.removeFromBottom (StatusBar::height));
    for (auto id : { PageId::library, PageId::discover, PageId::downloads, PageId::settings })
        pageFor (id).setBounds (r);
    if (splash != nullptr) splash->setBounds (getLocalBounds());
}
