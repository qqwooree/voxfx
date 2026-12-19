#pragma once

#include "Downloads.h"
#include "VoxLookAndFeel.h"

class MainComponent;

//==============================================================================
class PluginCard : public juce::Component
{
public:
    PluginCard (MainComponent&, const AethPlugin&);

    void update (const AethPlugin&);
    void refresh();
    void setImage (const juce::Image& img) { image = img; repaint(); }

    void paint (juce::Graphics&) override;
    void resized() override;

    AethPlugin plugin;

private:
    void mainClicked();
    void showMoreMenu();

    MainComponent& owner;
    juce::Image image;
    juce::TextButton mainButton, moreButton;
    Installer::State state = Installer::State::notInstalled;
    std::shared_ptr<AethJob> job;
    juce::String installedVersion;
};

//==============================================================================
struct ComingSoonCard : public juce::Component
{
    void paint (juce::Graphics&) override;
};

//==============================================================================
class GridPage : public juce::Component
{
public:
    enum class Filter { all, installed, updates, discover };

    explicit GridPage (MainComponent&, bool withTabs);

    void rebuild();
    void refreshCards();
    void setFilter (Filter f);
    void paint (juce::Graphics&) override;
    void resized() override;

    juce::String searchText;

private:
    void layoutCards();

    MainComponent& owner;
    bool withTabs;
    Filter filter;
    juce::TextButton tabAll { "All" }, tabInstalled { "Installed" }, tabUpdates { "Updates" };
    juce::TextButton retryButton { "Try again" };
    juce::Viewport viewport;
    juce::Component holder;
    juce::OwnedArray<PluginCard> cards;
    juce::String emptyText;
    bool showComingSoon = false;
    ComingSoonCard comingSoon;
};

//==============================================================================
class DownloadsPage : public juce::Component
{
public:
    explicit DownloadsPage (MainComponent&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh() { repaint(); }

private:
    MainComponent& owner;
    juce::TextButton clearButton { "Clear finished" };
    std::vector<std::pair<juce::Rectangle<int>, std::shared_ptr<AethJob>>> cancelAreas;
};

//==============================================================================
class SettingsPage : public juce::Component
{
public:
    explicit SettingsPage (MainComponent&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    MainComponent& owner;
    juce::ToggleButton autoCheck, autoUpdate;
    juce::TextButton checkNow { "Check now" }, openVst3 { "Open" }, openAu { "Open" }, openApps { "Open" };
    juce::Rectangle<int> rowsArea;
};

//==============================================================================
class MainComponent : public juce::Component,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    MainComponent (bool forSnapshot = false);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    enum class Page { library, discover, downloads, settings };
    void showPage (Page);

    // shared state for the pages
    CatalogService catalogService;
    Installer installer;
    DownloadManager downloads { installer };
    VoxLookAndFeel lnf { VoxTheme::mist() };
    const VoxTheme& theme { lnf.theme };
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

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void catalogChanged();
    void updateChrome();
    juce::String footerText() const;

    juce::Image icon;
    juce::TextButton navLibrary { "Library" }, navDiscover { "Discover" }, navDownloads { "Downloads" }, navSettings { "Settings" };
    juce::TextEditor search;
    juce::TextButton launcherUpdateButton { "Update Aeth" }, updateAllButton { "Update all" }, installAllButton { "Install all" },
                     manageDownloads { "Manage downloads" };

    GridPage library { *this, true }, discover { *this, false };
    DownloadsPage downloadsPage { *this };
    SettingsPage settingsPage { *this };
    Page page = Page::library;

    juce::Rectangle<int> sidebar, header, banner, footer, content;
    juce::ThreadPool imagePool { 2 };
    std::map<juce::String, juce::Image> imageCache;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::int64 lastSequence = -1;
    juce::TooltipWindow tooltips { this, 600 };
};
