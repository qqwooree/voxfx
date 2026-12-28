#include "Catalog.h"
#include "Security.h"
#include "Retry.h"

#ifndef AETH_LAUNCHER_VERSION
 #define AETH_LAUNCHER_VERSION "0.0.0"
#endif

juce::String aethLauncherVersion() { return AETH_LAUNCHER_VERSION; }

juce::String aethPlatformKey()
{
   #if JUCE_MAC
    return "mac";
   #elif JUCE_WINDOWS
    return "win";
   #else
    return "linux";
   #endif
}

int aethCompareVersions (const juce::String& a, const juce::String& b)
{
    juce::StringArray x, y;
    x.addTokens (a, ".", {});
    y.addTokens (b, ".", {});
    for (int i = 0; i < juce::jmax (x.size(), y.size()); ++i)
    {
        const int xi = x[i].getIntValue(), yi = y[i].getIntValue();
        if (xi != yi) return xi < yi ? -1 : 1;
    }
    return 0;
}

juce::File aethDataDir()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Aeth");
}

//==============================================================================
static AethPackage parsePackage (const juce::var& v)
{
    AethPackage p;
    p.url = v.getProperty ("url", {}).toString();
    p.sha256 = v.getProperty ("sha256", {}).toString().toLowerCase();
    p.size = (juce::int64) v.getProperty ("size", 0);
    return p;
}

static std::map<juce::String, AethPackage> parsePackages (const juce::var& v)
{
    std::map<juce::String, AethPackage> m;
    if (auto* o = v.getDynamicObject())
        for (auto& prop : o->getProperties())
        {
            auto p = parsePackage (prop.value);
            if (p.isValid() && AethSecurity::isTrustedUrl (juce::URL (p.url)))
                m[prop.name.toString()] = p;
        }
    return m;
}

static bool isSafeId (const juce::String& s)
{
    return s.isNotEmpty() && s.length() <= 40 && s.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-");
}

static bool isSafeName (const juce::String& s)
{
    return s.isNotEmpty() && s.length() <= 40
           && s.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_");
}

juce::Result AethCatalog::parse (const juce::String& json, AethCatalog& out)
{
    const auto root = juce::JSON::parse (json);
    if (! root.isObject())
        return juce::Result::fail ("Catalog is not valid JSON");

    out = {};
    out.schema = (int) root.getProperty ("schema", 0);
    out.sequence = (juce::int64) root.getProperty ("sequence", 0);
    out.generated = root.getProperty ("generated", {}).toString();
    if (out.schema < 1 || out.sequence <= 0)
        return juce::Result::fail ("Catalog has no schema / sequence");

    const auto launcher = root.getProperty ("launcher", {});
    out.launcherVersion = launcher.getProperty ("version", {}).toString();
    out.launcherNotes = launcher.getProperty ("notes_ru", {}).toString();
    if (out.launcherNotes.isEmpty())
        out.launcherNotes = launcher.getProperty ("notes", {}).toString();
    out.homepage = launcher.getProperty ("homepage", {}).toString();
    if (const auto name = launcher.getProperty ("author", {}).toString(); isSafeName (name))
        out.author = name;
    if (const juce::URL link (launcher.getProperty ("author_url", {}).toString()); AethSecurity::isSocialUrl (link))
        out.authorUrl = link;
    out.launcherPackages = parsePackages (launcher.getProperty ("packages", {}));

    if (auto* arr = root.getProperty ("plugins", {}).getArray())
    {
        for (auto& v : *arr)
        {
            AethPlugin p;
            p.id = v.getProperty ("id", {}).toString();
            p.name = v.getProperty ("name", {}).toString();
            // ids and names end up in file names: only allow plain characters
            if (! isSafeId (p.id) || ! isSafeName (p.name))
                continue;
            // the launcher speaks Russian: prefer the "_ru" texts when the catalog has them
            auto text = [&v] (const char* key)
            {
                const auto ru = v.getProperty (juce::Identifier (juce::String (key) + "_ru"), {}).toString();
                return ru.isNotEmpty() ? ru : v.getProperty (key, {}).toString();
            };
            p.tagline = text ("tagline");
            p.description = text ("description");
            p.version = v.getProperty ("version", {}).toString();
            p.category = text ("category");
            p.changelog = text ("changelog");
            p.released = v.getProperty ("released", {}).toString();
            p.minLauncher = v.getProperty ("minLauncher", {}).toString();
            if (auto* f = v.getProperty ("formats", {}).getArray())
                for (auto& x : *f)
                    p.formats.add (x.toString());
            p.thumb = parsePackage (v.getProperty ("thumb", {}));
            p.art = parsePackage (v.getProperty ("art", {}));
            if (! AethSecurity::isTrustedUrl (juce::URL (p.thumb.url))) p.thumb = {};
            if (! AethSecurity::isTrustedUrl (juce::URL (p.art.url)))   p.art = {};
            p.packages = parsePackages (v.getProperty ("packages", {}));
            out.plugins.push_back (std::move (p));
        }
    }

    const auto russian = [] (const juce::var& v, const char* key, int longest)
    {
        const auto ru = v.getProperty (juce::Identifier (juce::String (key) + "_ru"), {}).toString();
        return (ru.isNotEmpty() ? ru : v.getProperty (key, {}).toString()).trim().substring (0, longest);
    };
    if (auto* arr = root.getProperty ("news", {}).getArray())
        for (auto& v : *arr)
        {
            AethNews n;
            n.id = v.getProperty ("id", {}).toString();
            n.date = v.getProperty ("date", {}).toString().substring (0, 10);
            n.title = russian (v, "title", 80);
            n.text = russian (v, "text", 400);
            n.button = russian (v, "button", 24);
            n.plugin = v.getProperty ("plugin", {}).toString();
            if (const juce::URL link (v.getProperty ("url", {}).toString()); AethSecurity::isSocialUrl (link) || AethSecurity::isTrustedUrl (link))
                n.url = link;
            if (out.find (n.plugin) == nullptr) n.plugin = {};
            if (n.plugin.isEmpty() && n.url.isEmpty()) n.button = {};
            if (isSafeId (n.id) && n.title.isNotEmpty() && out.news.size() < 10)
                out.news.push_back (std::move (n));
        }
    if (auto* arr = root.getProperty ("soon", {}).getArray())
        for (auto& v : *arr)
            if (auto title = russian (v, "title", 40); title.isNotEmpty() && out.soon.size() < 2)
                out.soon.push_back ({ title, russian (v, "text", 90) });
    return juce::Result::ok();
}

const AethPlugin* AethCatalog::find (const juce::String& id) const
{
    for (auto& p : plugins)
        if (p.id == id)
            return &p;
    return nullptr;
}

const AethPackage* AethPlugin::packageForThisPlatform() const
{
    auto it = packages.find (aethPlatformKey());
    return it != packages.end() ? &it->second : nullptr;
}

const AethPackage* AethCatalog::launcherPackageForThisPlatform() const
{
    auto it = launcherPackages.find (aethPlatformKey());
    return it != launcherPackages.end() ? &it->second : nullptr;
}

//==============================================================================
static juce::File cacheDir() { return aethDataDir().getChildFile ("cache"); }

CatalogService::CatalogService() : juce::Thread ("Aeth catalog")
{
    loadCache();
}

CatalogService::~CatalogService()
{
    stopTimer();
    stopThread (8000);
}

juce::StringArray CatalogService::getCatalogUrls()
{
   #if AETH_DEV
    const auto dev = juce::SystemStats::getEnvironmentVariable ("AETH_CATALOG_URL", {});
    if (dev.isNotEmpty())
        return juce::StringArray::fromTokens (dev, " ", {});
   #endif
    // The site first: it is made for many visitors. GitHub limits the other two by address, and a whole
    // mobile network can share one. The signature is checked whatever the source.
    return { "https://qqwooree.github.io/aeth/catalog.json",
             "https://raw.githubusercontent.com/qqwooree/aeth/main/catalog.json",
             "https://github.com/qqwooree/aeth/releases/latest/download/catalog.json" };
}

void CatalogService::refresh()
{
    if (isThreadRunning())
        return;
    {
        const juce::ScopedLock sl (lock);
        // a button pressed again and again asks the server once
        if (status == Status::online && juce::Time::getCurrentTime() - lastChecked < juce::RelativeTime::seconds (10))
            return;
        status = Status::checking;
    }
    sendChangeMessage();
    startThread();
}

bool CatalogService::refreshNow()
{
    return fetchAndVerify();
}

void CatalogService::setAutoRefreshHours (double hours)
{
    if (hours > 0.0) startTimer ((int) (hours * 3600.0 * 1000.0));
    else stopTimer();
}

void CatalogService::run()
{
    fetchAndVerify();
    sendChangeMessage();
}

static bool download (const juce::String& url, juce::MemoryBlock& out, juce::String& error, size_t maxBytes, bool& busy)
{
    busy = false;
    const juce::URL u (url);
    if (! AethSecurity::isTrustedUrl (u))
    {
        error = "Untrusted address: " + url;
        return false;
    }
    int statusCode = 0;
    auto stream = u.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                           .withConnectionTimeoutMs (15000)
                                           .withNumRedirectsToFollow (5)
                                           .withStatusCode (&statusCode));
    if (stream == nullptr || (statusCode != 0 && statusCode != 200))
    {
        busy = stream != nullptr && AethRetry::isTemporary (statusCode);
        error = stream == nullptr ? juce::String ("No connection") : "Server answered " + juce::String (statusCode);
        return false;
    }
    out.reset();
    juce::MemoryOutputStream mo (out, false);
    char buf[16384];
    while (! stream->isExhausted())
    {
        const int n = stream->read (buf, sizeof (buf));
        if (n <= 0) break;
        mo.write (buf, (size_t) n);
        if (mo.getDataSize() > maxBytes)
        {
            error = "Response too large";
            return false;
        }
    }
    mo.flush();
    return out.getSize() > 0;
}

bool CatalogService::isCurrent (const juce::String& signature) const
{
    const juce::ScopedLock sl (lock);
    return haveCatalog && signature.trim() == currentSignature;
}

bool CatalogService::askSources (juce::String& error, bool& anyBusy)
{
    anyBusy = false;
    for (auto& url : getCatalogUrls())
    {
        juce::MemoryBlock json, sig;
        bool busy = false;
        // the signature first: when it is the one we have, nothing is new and the list itself stays on the server
        auto r = juce::Result::ok();
        const bool gotSignature = download (url + ".sig", sig, error, 4096, busy);
        const bool known = gotSignature && isCurrent (sig.toString());
        if (! gotSignature || (! known && ! download (url, json, error, 2 * 1024 * 1024, busy)))
        {
            anyBusy = anyBusy || busy;
            continue;
        }

        if (! known)
            r = acceptCatalog (json, sig.toString(), false);
        if (r.wasOk())
        {
            const juce::ScopedLock sl (lock);
            status = Status::online;
            lastChecked = juce::Time::getCurrentTime();
            lastError = {};
            return true;
        }
        error = r.getErrorMessage();
    }
    return false;
}

bool CatalogService::fetchAndVerify()
{
    juce::String error;
    bool anyBusy = false;
    for (int round = 1; round <= 5; ++round)
    {
        if (askSources (error, anyBusy))
            return true;
        // without a connection there is nothing to wait for
        if (! anyBusy || round == 5 || ! AethRetry::wait (AethRetry::waitMs (round + 1)))
            break;
    }

    const juce::ScopedLock sl (lock);
    lastError = error;
    lastChecked = juce::Time::getCurrentTime();
    status = haveCatalog ? Status::offlineCached : Status::failed;
    return false;
}

juce::Result CatalogService::acceptCatalog (const juce::MemoryBlock& json, const juce::String& signature, bool fromCache)
{
    if (! AethSecurity::verifySignature (json, signature))
        return juce::Result::fail ("Catalog signature is not valid - ignored");

    AethCatalog parsed;
    auto r = AethCatalog::parse (json.toString(), parsed);
    if (r.failed())
        return r;

    {
        const juce::ScopedLock sl (lock);
        // never go back to an older catalog (replay of an old, vulnerable version)
        if (haveCatalog && parsed.sequence < catalog.sequence)
            return juce::Result::fail ("Server sent an older catalog - ignored");
        catalog = std::move (parsed);
        haveCatalog = true;
        currentSignature = signature.trim();
    }

    if (! fromCache)
    {
        cacheDir().createDirectory();
        cacheDir().getChildFile ("catalog.json").replaceWithData (json.getData(), json.getSize());
        cacheDir().getChildFile ("catalog.json.sig").replaceWithText (signature);
    }
    return juce::Result::ok();
}

bool CatalogService::loadCache()
{
    juce::MemoryBlock json;
    if (! cacheDir().getChildFile ("catalog.json").loadFileAsData (json))
        return false;
    // the cache is verified again: a file edited on disk is not trusted either
    if (acceptCatalog (json, cacheDir().getChildFile ("catalog.json.sig").loadFileAsString(), true).failed())
        return false;
    const juce::ScopedLock sl (lock);
    status = Status::offlineCached;
    return true;
}

AethCatalog CatalogService::getCatalog() const          { const juce::ScopedLock sl (lock); return catalog; }
bool CatalogService::hasCatalog() const                 { const juce::ScopedLock sl (lock); return haveCatalog; }
CatalogService::Status CatalogService::getStatus() const { const juce::ScopedLock sl (lock); return status; }
juce::String CatalogService::getLastError() const       { const juce::ScopedLock sl (lock); return lastError; }
juce::Time CatalogService::getLastChecked() const       { const juce::ScopedLock sl (lock); return lastChecked; }

juce::File CatalogService::getCachedAsset (const AethPackage& p)
{
    if (! p.isValid() || p.size > 8 * 1024 * 1024)
        return {};
    const juce::ScopedLock sl (assetLock);      // two pages ask for the same picture: download it once
    const auto f = cacheDir().getChildFile ("assets").getChildFile (p.sha256);
    if (f.existsAsFile() && AethSecurity::sha256 (f) == p.sha256)
        return f;

    juce::MemoryBlock data;
    juce::String error;
    bool busy = false;
    for (int failures = 1; ! download (p.url, data, error, (size_t) p.size + 1024, busy); ++failures)
        if (! busy || failures == 3 || ! AethRetry::wait (AethRetry::waitMs (failures)))
            return {};
    if (AethSecurity::sha256 (data) != p.sha256)
        return {};
    f.getParentDirectory().createDirectory();
    f.replaceWithData (data.getData(), data.getSize());
    return f;
}
