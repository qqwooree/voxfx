#pragma once

#include <juce_events/juce_events.h>

// The online catalog: a signed JSON file in the public "aeth" repository.
// New plug-ins and updates are published by adding them to the catalog –
// the launcher itself never has to be reinstalled for that.
struct AethPackage
{
    juce::String url, sha256;
    juce::int64 size = 0;
    bool isValid() const { return url.isNotEmpty() && sha256.length() == 64 && size > 0; }
};

struct AethPlugin
{
    juce::String id, name, tagline, description, version, category, changelog, released, minLauncher;
    juce::StringArray formats;
    AethPackage thumb;   // small card image (Aeth 1.1)
    AethPackage art;     // large card artwork (Aeth 1.2+)
    std::map<juce::String, AethPackage> packages;   // "mac", "win", "linux"

    const AethPackage* packageForThisPlatform() const;
};

// A piece of news on top of the library. It lives in the catalog: a new one needs no new launcher.
struct AethNews
{
    juce::String id, date, title, text, button;
    juce::String plugin;        // the button leads to this plug-in ...
    juce::URL url;              // ... or to this page
};

struct AethCatalog
{
    int schema = 0;
    juce::int64 sequence = 0;    // grows with every publish (anti-rollback)
    juce::String generated;
    juce::String launcherVersion, launcherNotes, homepage;
    // who makes Aeth and where to follow them; the catalog can change it without a new launcher
    juce::String author { "qqwooree" };
    juce::URL authorUrl { "https://t.me/qqwooree" };
    std::map<juce::String, AethPackage> launcherPackages;
    std::vector<AethPlugin> plugins;
    std::vector<AethNews> news;                                  // newest first
    std::vector<std::pair<juce::String, juce::String>> soon;     // what comes next: title, text

    static constexpr int supportedSchema = 1;

    static juce::Result parse (const juce::String& json, AethCatalog& out);
    const AethPlugin* find (const juce::String& id) const;
    const AethPackage* launcherPackageForThisPlatform() const;
};

juce::String aethPlatformKey();
juce::String aethLauncherVersion();
int aethCompareVersions (const juce::String& a, const juce::String& b);
juce::File aethDataDir();     // ~/Library/Application Support/Aeth, %APPDATA%\Aeth, ~/.config/Aeth

// Downloads, verifies and caches the catalog on a background thread.
class CatalogService : public juce::ChangeBroadcaster, private juce::Thread, private juce::Timer
{
public:
    enum class Status { idle, checking, online, offlineCached, failed };

    CatalogService();
    ~CatalogService() override;

    void refresh();                       // async
    bool refreshNow();                    // blocking (used by command line tools / tests)
    void setAutoRefreshHours (double hours);

    AethCatalog getCatalog() const;
    bool hasCatalog() const;
    Status getStatus() const;
    juce::String getLastError() const;
    juce::Time getLastChecked() const;

    // fetches and verifies a small file listed in the catalog (thumbnails), cached by hash
    juce::File getCachedAsset (const AethPackage&);

    static juce::StringArray getCatalogUrls();

private:
    void run() override;
    void timerCallback() override { refresh(); }
    bool fetchAndVerify();
    bool askSources (juce::String& error, bool& anyBusy);
    bool isCurrent (const juce::String& signature) const;
    bool loadCache();
    juce::Result acceptCatalog (const juce::MemoryBlock& json, const juce::String& signature, bool fromCache);

    mutable juce::CriticalSection lock;
    juce::CriticalSection assetLock;
    juce::String currentSignature;
    AethCatalog catalog;
    bool haveCatalog = false;
    Status status = Status::idle;
    juce::String lastError;
    juce::Time lastChecked;
};
