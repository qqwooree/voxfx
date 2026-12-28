#pragma once

#include "Downloads.h"
#include "Widgets.h"
#include "Splash.h"

class MainComponent;

// Common part of the library card and the Discover row: state of one plug-in and its buttons.
class PluginTile : public juce::Component, protected Animated
{
public:
    PluginTile (MainComponent&, const AethPlugin&, ArtView::Kind);

    void update (const AethPlugin&);
    void refresh();                     // state may have changed
    void tickJob();                     // only progress numbers moved
    void setImage (const juce::Image& img) { if (! AethLogos::has (plugin.id)) art.setPicture (img); }

    void mouseEnter (const juce::MouseEvent&) override { track(); }
    void mouseExit (const juce::MouseEvent&) override  { track(); }
    void mouseMove (const juce::MouseEvent&) override  { track(); }
    void mouseDrag (const juce::MouseEvent&) override  { track(); }
    bool hitTest (int x, int y) override { return body().contains (x, y); }

    AethPlugin plugin;
    Mover mover { *this };
    ArtView art;
    static constexpr int pad = 18;      // room for the shadow around the visible body

protected:
    juce::Rectangle<int> body() const { return getLocalBounds().reduced (pad); }
    void drawBody (juce::Graphics&);
    virtual void layoutButtons() = 0;
    void track();
    void mainClicked();
    void showMoreMenu();
    juce::String statusText() const;
    bool animate (double dt) override;

    MainComponent& owner;
    AethButton mainButton, moreButton { {}, AethButton::Style::soft, "more" };
    RollText status { AethFonts::body (15.5f), AethColours::text2 };
    Installer::State state = Installer::State::notInstalled;
    std::shared_ptr<AethJob> job;
    juce::String installedVersion;
    Spring hover { 10.0f }, mainWidth { 15.0f, 1.0f, 0.05f };
    juce::Image shadow;
    float shadowScale = 0.0f;
    bool built = false;
};

class PluginCard : public PluginTile
{
public:
    PluginCard (MainComponent& m, const AethPlugin& p) : PluginTile (m, p, ArtView::Kind::panel) { init(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int footHeight = 133;

private:
    bool compact = false;
    void init();
    void layoutButtons() override;
};

class DiscoverRow : public PluginTile
{
public:
    DiscoverRow (MainComponent& m, const AethPlugin& p) : PluginTile (m, p, ArtView::Kind::mark) { init(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int rowHeight = 264;

private:
    void init();
    void layoutButtons() override;
};

struct SoonCard : public juce::Component, private Animated
{
    SoonCard();
    void set (const juce::String& t, const juce::String& x) { title = t; text = x; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover.target = 1.0f; kick(); }
    void mouseExit (const juce::MouseEvent&) override  { hover.target = 0.0f; kick(); }
    bool animate (double dt) override { const bool r = hover.tick (dt); repaint(); return r; }
    juce::String title, text;
    Spring hover { 11.0f };
};

// The news on top of the library: closed once, it stays closed until there is a newer one.
class NewsCard : public juce::Component, private Animated
{
public:
    explicit NewsCard (MainComponent&);
    void set (const AethNews&);
    int heightFor (int width);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    Mover mover { *this };

private:
    bool animate (double dt) override { const bool b = pour.tick (dt); repaint (0, 0, artWidth, getHeight()); return b; }
    juce::Rectangle<int> textArea (int width) const;
    static constexpr int artWidth = 172;
    MainComponent& owner;
    AethNews news;
    juce::TextLayout layout;
    int layoutWidth = 0;
    AethButton button { {}, AethButton::Style::primary }, close { {}, AethButton::Style::link, "close" };
    Spring pour { 7.0f };
};

//==============================================================================
// Every page: heading, optional controls on the right of it, a line, and scrolling content below.
class Page : public juce::Component
{
public:
    Page (MainComponent&, const juce::String& heading);
    void resized() override;
    virtual void refresh() = 0;             // jobs or installed plug-ins changed
    virtual void rebuild() { refresh(); }   // catalog changed
    virtual void tickJobs() {}

    static constexpr int margin = 24, headHeight = 64;
    Mover mover { *this, 13.5f };

protected:
    virtual void layoutHead (juce::Rectangle<int>) {}
    virtual int layoutContent (int width, bool glide) = 0;    // returns the height
    void relayout (bool glide);
    int headingEnd() const;

    struct Head : public juce::Component
    {
        explicit Head (Page& p) : page (p) { setInterceptsMouseClicks (false, true); }
        void paint (juce::Graphics& g) override { page.paintHead (g); }
        Page& page;
    };
    void paintHead (juce::Graphics&);

    MainComponent& owner;
    juce::String heading, count;
    Head head { *this };
    Mover headMover { head, 9.0f };
    SmoothViewport viewport;
    juce::Component holder;
    EmptyState empty;
};

class LibraryPage : public Page
{
public:
    explicit LibraryPage (MainComponent&);
    void refresh() override;
    void rebuild() override;
    void tickJobs() override { for (auto* c : cards) c->tickJob(); }
    void setFilter (int);
    void playEntrance();
    void refreshNews() { applyFilter (isShowing()); }
    void showNews();

private:
    void layoutHead (juce::Rectangle<int>) override;
    int layoutContent (int width, bool glide) override;
    void applyFilter (bool animated);

    NewsCard news;
    bool newsOpen = false;

    PillMenu tabs { 16.0f, 500, 6.0f };
    juce::OwnedArray<PluginCard> cards;      // every known plug-in
    std::vector<PluginCard*> shown;
};

class DiscoverPage : public Page
{
public:
    explicit DiscoverPage (MainComponent&);
    void refresh() override { for (auto* r : rows) r->refresh(); }
    void rebuild() override;
    void tickJobs() override { for (auto* r : rows) r->tickJob(); }
    void scrollTo (const juce::String& pluginId);

private:
    int layoutContent (int width, bool glide) override;
    juce::OwnedArray<DiscoverRow> rows;
    struct Label : public juce::Component { void paint (juce::Graphics&) override; } soonLabel;
    SoonCard soon1, soon2;
};

class DownloadsPage : public Page
{
public:
    explicit DownloadsPage (MainComponent&);
    void refresh() override;
    void tickJobs() override { for (auto* r : rows) r->refresh(); }

private:
    struct Row : public juce::Component, private Animated
    {
        Row (std::shared_ptr<AethJob>);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;
        bool animate (double dt) override;
        std::shared_ptr<AethJob> job;
        std::function<void()> retry;
        AethJob::Phase phase;
        RollText status { AethFonts::body (14.5f), AethColours::text2 };
        AethButton cancel { {}, AethButton::Style::soft };
        Spring bar { 7.0f }, finished { 9.0f };
        double spin = 0.0;
        Mover mover { *this };
    };
    void layoutHead (juce::Rectangle<int>) override;
    int layoutContent (int width, bool glide) override;
    juce::OwnedArray<Row> rows;
    AethButton clearButton { {}, AethButton::Style::link };
};

class SettingsPage : public Page
{
public:
    explicit SettingsPage (MainComponent&);
    void refresh() override;

private:
    struct Row { juce::String title, detail; juce::Component* control; int width; };
    struct Panel : public juce::Component { std::vector<Row> rows; void paint (juce::Graphics&) override; } panel;
    struct Note : public juce::Component { void paint (juce::Graphics&) override; } note;
    int layoutContent (int width, bool glide) override;
    static constexpr int rowHeight = 70;

    AethSwitch autoCheck, autoUpdate, splash;
    AethButton checkNow { {}, AethButton::Style::soft, "refresh" }, openVst3 { {}, AethButton::Style::soft, "folder" },
               openAu { {}, AethButton::Style::soft, "folder" }, openApps { {}, AethButton::Style::soft, "folder" }, openAuthor { {}, AethButton::Style::soft, "telegram" };
};

//==============================================================================
class SideBar : public juce::Component
{
public:
    explicit SideBar (MainComponent&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showLauncherUpdate (const juce::String& version, const juce::String& notes, bool busy);
    void hideLauncherUpdate();

    static constexpr int width = 221;
    struct Logo : public juce::Button, private Animated
    {
        Logo();
        void paintButton (juce::Graphics&, bool, bool) override;
        void buttonStateChanged() override;
        bool animate (double dt) override;
        Spring pour { 9.0f };
        bool wasOver = false;
    } logo;
    PillMenu menu { 18.0f, 500, 8.0f };

    // a quiet line above the settings: who makes this and where to follow them
    struct Author : public juce::Button, private Animated
    {
        Author();
        void paintButton (juce::Graphics&, bool, bool) override;
        void buttonStateChanged() override { over.target = isOver() ? 1.0f : 0.0f; kick(); }
        bool animate (double dt) override { const bool b = over.tick (dt); repaint(); return b; }
        juce::String name;
        Spring over { 14.0f };
    } author;

private:
    struct News : public juce::Component
    {
        News();
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::String title, notes;
        AethButton button { {}, AethButton::Style::primary };
    } news;
    Mover newsMover { news };
    bool newsShown = false;
};

class HeaderBar : public juce::Component
{
public:
    HeaderBar();
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int height = 126;
    SearchBox search;
    NewsButton news;
    RefreshButton refresh;
};

class StatusBar : public juce::Component, private Animated
{
public:
    StatusBar();
    enum class Icon { ok, busy, alert };
    void set (Icon, const juce::String& text, bool roll);
    void setAction (const juce::String& label, const juce::String& icon);     // empty = no button
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int height = 65;
    AethButton link { {}, AethButton::Style::link }, action { {}, AethButton::Style::primary };

private:
    bool animate (double dt) override;
    Icon icon = Icon::ok;
    RollText text { AethFonts::body (16.0f, 600), AethColours::ink };
    Spring change { 12.0f }, textWidth { 13.0f, 1.0f, 0.05f };
    double spin = 0.0;
    Mover actionMover { action };
};

//==============================================================================
class MainComponent : public juce::Component,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    explicit MainComponent (bool forSnapshot = false);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
   #if AETH_DEV
    void paintOverChildren (juce::Graphics&) override;
    double frameStart = 0.0;
   #endif

    enum class PageId { library, discover, downloads, settings };
    void showPage (PageId);
    void showUpdates() { library.setFilter (2); showPage (PageId::library); }
    void playSplash();
    void showMessage (const juce::String& title, const juce::String& text);

    // shared state for the pages
    CatalogService catalogService;
    Installer installer;
    DownloadManager downloads { installer };
    AethLookAndFeel lnf;
    std::unique_ptr<juce::PropertiesFile> settings = makeSettings();
    static std::unique_ptr<juce::PropertiesFile> makeSettings();

    AethCatalog catalog;
    std::vector<AethPlugin> listPlugins() const;   // catalog + installed plug-ins that left the catalog
    int countUpdates() const;
    bool launcherUpdateAvailable() const;
    void installOrUpdate (const AethPlugin&);
    void updateAll();
    void openAuthorPage() const { catalog.authorUrl.launchInDefaultBrowser(); }
    void requestImage (PluginTile&);
    const AethNews* getNews (bool evenIfClosed = false) const;
    void setNewsClosed (bool);
    void openNews (const AethNews&);
    void retry (const AethJob&);
    void startLauncherUpdate();
    juce::String getSearchText() const { return header.search.editor.getText().trim(); }
    void clearSearch() { header.search.editor.clear(); }

    bool snapshotMode = false;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void catalogChanged();
    void prewarm();
    void updateChrome (bool roll = true);
    Page& pageFor (PageId);

    SideBar side { *this };
    HeaderBar header;
    StatusBar statusBar;
    LibraryPage library { *this };
    DiscoverPage discover { *this };
    DownloadsPage downloadsPage { *this };
    SettingsPage settingsPage { *this };
    PageId page = PageId::library;
    Mover sideMover { side, 9.0f }, headerMover { header, 9.0f }, statusMover { statusBar, 9.0f };

    std::unique_ptr<SplashComponent> splash;
    bool catalogPending = false;
    // whoever starts Aeth for the first time comes for the plug-ins: the news waits behind its button until the next start
    bool newcomer = installer.getInstalledIds().isEmpty();
    juce::ThreadPool imagePool { 2 };
    std::map<juce::String, juce::Image> imageCache;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::int64 lastSequence = -1;
    int lastActive = 0;
    juce::TooltipWindow tooltips { this, 700 };
};
