#pragma once

#include "Downloads.h"
#include "AethStyle.h"
#include "Splash.h"

class MainComponent;

// UTF-8 text in the source (the interface is in Russian)
inline juce::String RU (const char* utf8) { return juce::String::fromUTF8 (utf8); }

//==============================================================================
// Large plug-in card: text and buttons on the left, artwork on the right.
class PluginCard : public juce::Component, private Animated
{
public:
    PluginCard (MainComponent&, const AethPlugin&);

    void update (const AethPlugin&);
    void refresh();
    void setImage (const juce::Image& img) { image = img; repaint(); }
    void appear (double delay);   // fade/rise in

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { hover.target = 1.0f; kick(); }
    void mouseExit (const juce::MouseEvent&) override  { hover.target = 0.0f; kick(); }

    AethPlugin plugin;
    static constexpr int height = 300;

private:
    bool animate (double dt) override;
    void mainClicked();
    void showMoreMenu();
    juce::Rectangle<int> textColumn() const;

    MainComponent& owner;
    juce::Image image;
    AethButton mainButton { {}, AethButton::Style::primary }, folderButton { {}, AethButton::Style::secondary },
               moreButton { {}, AethButton::Style::icon, "more" };
    Installer::State state = Installer::State::notInstalled;
    std::shared_ptr<AethJob> job;
    juce::String installedVersion;
    Smooth hover, enter, progress;
    double enterDelay = 0.0;
};

//==============================================================================
struct SoonCard : public juce::Component, private Animated
{
    SoonCard (juce::String title, juce::String text);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover.target = 1.0f; kick(); }
    void mouseExit (const juce::MouseEvent&) override  { hover.target = 0.0f; kick(); }
    bool animate (double dt) override { const bool r = hover.tick (dt); repaint(); return r; }

    juce::String title, text;
    Smooth hover;
};

//==============================================================================
struct PaintBox : public juce::Component
{
    std::function<void (juce::Graphics&)> onPaint;
    void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
};

//==============================================================================
class PluginsPage : public juce::Component
{
public:
    PluginsPage (MainComponent&, bool updatesOnly);

    void rebuild();
    void refreshCards();
    void playEntrance();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void layoutCards();

    MainComponent& owner;
    const bool updatesOnly;
    juce::Viewport viewport;
    PaintBox holder;
    juce::OwnedArray<PluginCard> cards;
    SoonCard soon1, soon2;
    bool showSoon = false;
    AethButton retryButton { {}, AethButton::Style::primary, "refresh" };
    juce::String emptyTitle, emptyText;
    int soonLabelY = -1;
};

//==============================================================================
class DownloadsPage : public juce::Component, private Animated
{
public:
    explicit DownloadsPage (MainComponent&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();

private:
    bool animate (double dt) override;
    MainComponent& owner;
    AethButton clearButton { {}, AethButton::Style::ghost };
    std::vector<std::pair<juce::Rectangle<int>, std::shared_ptr<AethJob>>> cancelAreas;
    std::map<const AethJob*, Smooth> bars;
};

//==============================================================================
class SettingsPage : public juce::Component
{
public:
    explicit SettingsPage (MainComponent&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { repaint(); }

private:
    struct Row { juce::String title, detail; bool mono = false; };
    std::vector<Row> rows() const;

    MainComponent& owner;
    AethSwitch autoCheck, autoUpdate, splash;
    AethButton checkNow { {}, AethButton::Style::secondary, "refresh" },
               openVst3 { {}, AethButton::Style::secondary, "folder" },
               openAu { {}, AethButton::Style::secondary, "folder" },
               openApps { {}, AethButton::Style::secondary, "folder" };
};

//==============================================================================
class MainComponent : public juce::Component,
                      private juce::ChangeListener,
                      private juce::Timer,
                      private Animated
{
public:
    explicit MainComponent (bool forSnapshot = false);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    enum class Page { plugins, updates, downloads, settings };
    void showPage (Page);
    void playSplash();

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
    void requestImage (PluginCard&);
    void startLauncherUpdate();
    juce::String getSearchText() const { return search.getText().trim(); }

    bool snapshotMode = false;
    SplashComponent* getSplash() { return splash.get(); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    bool animate (double dt) override;
    void catalogChanged();
    void updateChrome();
    juce::String footerText() const;
    juce::Component* pageComponent (Page) ;

    AethButton navPlugins { {}, AethButton::Style::nav, "plugins" }, navUpdates { {}, AethButton::Style::nav, "refresh" },
               navDownloads { {}, AethButton::Style::nav, "download" }, navSettings { {}, AethButton::Style::nav, "gear" };
    juce::TextEditor search;
    AethButton launcherUpdateButton { {}, AethButton::Style::primary }, updateAllButton { {}, AethButton::Style::primary, "refresh" },
               installAllButton { {}, AethButton::Style::primary, "download" }, manageDownloads { {}, AethButton::Style::ghost, "download" };

    PluginsPage pluginsPage { *this, false }, updatesPage { *this, true };
    DownloadsPage downloadsPage { *this };
    SettingsPage settingsPage { *this };
    Page page = Page::plugins;
    Smooth pageIn, uiIn, spin;

    std::unique_ptr<SplashComponent> splash;
    juce::Rectangle<int> sidebar, header, banner, footer, content;
    juce::ThreadPool imagePool { 2 };
    std::map<juce::String, juce::Image> imageCache;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::int64 lastSequence = -1;
    int lastActive = -1;
    juce::TooltipWindow tooltips { this, 600 };
};
