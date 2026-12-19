#include "Installer.h"
#include "Security.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shellapi.h>
#endif

Installer::Installer() = default;

// createDirectory() can fail when another download creates the same parent at the same moment
static bool ensureDirectory (const juce::File& dir)
{
    for (int attempt = 0; attempt < 5 && ! dir.isDirectory(); ++attempt)
        if (dir.createDirectory().failed())
            juce::Thread::sleep (20);
    return dir.isDirectory();
}

//==============================================================================
juce::File Installer::getVst3Folder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Plug-Ins/VST3");
   #elif JUCE_WINDOWS
    auto common = juce::SystemStats::getEnvironmentVariable ("CommonProgramW6432", {});
    if (common.isEmpty()) common = juce::SystemStats::getEnvironmentVariable ("CommonProgramFiles", "C:\\Program Files\\Common Files");
    return juce::File (common).getChildFile ("VST3").getChildFile ("Aeth");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".vst3");
   #endif
}

juce::File Installer::getAuFolder()
{
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Plug-Ins/Components");
}

juce::File Installer::getAppsFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications/Aeth");
   #elif JUCE_WINDOWS
    return juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {})).getChildFile ("Programs").getChildFile ("Aeth");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".local/share/Aeth/apps");
   #endif
}

//==============================================================================
juce::File Installer::getManifestFile() const { return aethDataDir().getChildFile ("installed.json"); }

juce::var Installer::loadManifest() const
{
    auto v = juce::JSON::parse (getManifestFile());
    if (! v.isObject())
        v = juce::var (new juce::DynamicObject());
    return v;
}

void Installer::saveManifest (const juce::var& v) const
{
    const auto f = getManifestFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (juce::JSON::toString (v));
}

juce::String Installer::getInstalledVersion (const juce::String& id) const
{
    const juce::ScopedLock sl (manifestLock);
    return loadManifest().getProperty (id, {}).getProperty ("version", {}).toString();
}

bool Installer::isInstalled (const juce::String& id) const
{
    const juce::ScopedLock sl (manifestLock);
    const auto entry = loadManifest().getProperty (id, {});
    if (auto* files = entry.getProperty ("files", {}).getArray())
        for (auto& f : *files)
            if (juce::File (f.toString()).exists())
                return true;
    return false;
}

juce::StringArray Installer::getInstalledIds() const
{
    juce::StringArray ids;
    const auto m = [this] { const juce::ScopedLock sl (manifestLock); return loadManifest(); }();
    if (auto* o = m.getDynamicObject())
        for (auto& p : o->getProperties())
            if (isInstalled (p.name.toString()))
                ids.add (p.name.toString());
    return ids;
}

Installer::State Installer::getState (const AethPlugin& p) const
{
    if (isInstalled (p.id))
    {
        const auto v = getInstalledVersion (p.id);
        if (p.packageForThisPlatform() != nullptr && aethCompareVersions (v, p.version) < 0)
            return p.minLauncher.isNotEmpty() && aethCompareVersions (aethLauncherVersion(), p.minLauncher) < 0
                       ? State::needsNewerLauncher : State::updateAvailable;
        return State::installed;
    }
    if (p.packageForThisPlatform() == nullptr)
        return State::unavailable;
    if (p.minLauncher.isNotEmpty() && aethCompareVersions (aethLauncherVersion(), p.minLauncher) < 0)
        return State::needsNewerLauncher;
    return State::notInstalled;
}

//==============================================================================
juce::Result Installer::downloadVerified (const AethPackage& pkg, const juce::File& target,
                                          std::function<void (float, juce::int64, juce::int64)> progress,
                                          std::function<bool()> keepGoing)
{
    const juce::URL url (pkg.url);
    if (! pkg.isValid() || ! AethSecurity::isTrustedUrl (url))
        return juce::Result::fail ("Refusing to download from an untrusted address");

    int statusCode = 0;
    auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                             .withConnectionTimeoutMs (20000)
                                             .withNumRedirectsToFollow (8)
                                             .withStatusCode (&statusCode));
    if (stream == nullptr)
        return juce::Result::fail ("No connection - check your internet and try again");
    if (statusCode != 0 && statusCode != 200)
        return juce::Result::fail ("Download failed (server answered " + juce::String (statusCode) + ")");

    if (! ensureDirectory (target.getParentDirectory()))
        return juce::Result::fail ("Can't create " + target.getParentDirectory().getFullPathName());
    target.deleteFile();
    {
        juce::FileOutputStream out (target);
        if (! out.openedOk())
            return juce::Result::fail ("Can't write " + target.getFullPathName());

        juce::HeapBlock<char> buf (65536);
        juce::int64 done = 0;
        while (! stream->isExhausted())
        {
            if (keepGoing != nullptr && ! keepGoing())
                return juce::Result::fail ("Cancelled");
            const int n = stream->read (buf.get(), 65536);
            if (n < 0) return juce::Result::fail ("Connection lost");
            if (n == 0) break;
            out.write (buf.get(), (size_t) n);
            done += n;
            if (done > pkg.size)
                return juce::Result::fail ("Download is bigger than announced - rejected");
            if (progress != nullptr)
                progress ((float) done / (float) pkg.size, done, pkg.size);
        }
        out.flush();
        if (done != pkg.size)
            return juce::Result::fail ("Download incomplete - try again");
    }

    if (AethSecurity::sha256 (target) != pkg.sha256)
    {
        target.deleteFile();
        return juce::Result::fail ("Checksum mismatch - the file was damaged or altered, nothing was installed");
    }
    return juce::Result::ok();
}

//==============================================================================
juce::Result Installer::copyItem (const juce::File& src, const juce::File& dst)
{
    if (! src.exists())
        return juce::Result::fail ("Source missing: " + src.getFullPathName());
    if (dst.exists() && ! (dst.isDirectory() ? dst.deleteRecursively() : dst.deleteFile()))
        return juce::Result::fail ("Can't replace " + dst.getFullPathName() + " (is a DAW using it? Close it and retry)");
    if (! ensureDirectory (dst.getParentDirectory()))
        return juce::Result::fail ("Can't create " + dst.getParentDirectory().getFullPathName());

   #if JUCE_MAC
    juce::ChildProcess cp;
    if (! cp.start (juce::StringArray { "/usr/bin/ditto", src.getFullPathName(), dst.getFullPathName() })
        || ! cp.waitForProcessToFinish (180000) || cp.getExitCode() != 0)
        return juce::Result::fail ("Copy failed: " + dst.getFullPathName());
    juce::ChildProcess xa;
    if (xa.start (juce::StringArray { "/usr/bin/xattr", "-dr", "com.apple.quarantine", dst.getFullPathName() }))
        xa.waitForProcessToFinish (10000);
   #else
    const bool ok = src.isDirectory() ? src.copyDirectoryTo (dst) : src.copyFileTo (dst);
    if (! ok)
        return juce::Result::fail ("Copy failed: " + dst.getFullPathName());
   #if JUCE_LINUX
    if (! src.isDirectory())
        dst.setExecutePermission (true);   // standalone binary
   #endif
   #endif
    return dst.exists() ? juce::Result::ok() : juce::Result::fail ("Copy failed: " + dst.getFullPathName());
}

juce::Result Installer::removeItem (const juce::File& dst)
{
    if (! dst.exists())
        return juce::Result::ok();
    const bool ok = dst.isDirectory() ? dst.deleteRecursively() : dst.deleteFile();
    return ok && ! dst.exists() ? juce::Result::ok()
                                : juce::Result::fail ("Can't remove " + dst.getFullPathName() + " (is a DAW using it?)");
}

#if JUCE_WINDOWS
static bool runElevatedHelper (const juce::String& params, DWORD& exitCode)
{
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = exe.toWideCharPointer();
    sei.lpParameters = params.toWideCharPointer();
    sei.nShow = SW_HIDE;
    if (! ShellExecuteExW (&sei) || sei.hProcess == nullptr)
        return false;
    WaitForSingleObject (sei.hProcess, 180000);
    exitCode = 1;
    GetExitCodeProcess (sei.hProcess, &exitCode);
    CloseHandle (sei.hProcess);
    return true;
}
#endif

static juce::Result copyWithElevationIfNeeded (const juce::File& src, const juce::File& dst)
{
    auto r = Installer::copyItem (src, dst);
   #if JUCE_WINDOWS
    if (r.failed() && dst.isAChildOf (juce::File (juce::SystemStats::getEnvironmentVariable ("CommonProgramW6432", "C:\\Program Files\\Common Files"))))
    {
        // older setups did not make the VST3\Aeth folder writable: ask once via UAC
        DWORD code = 1;
        if (! runElevatedHelper ("--aeth-copy " + src.getFullPathName().quoted() + " " + dst.getFullPathName().quoted(), code))
            return juce::Result::fail ("Administrator permission is needed to write to the VST3 folder");
        return code == 0 && dst.exists() ? juce::Result::ok() : juce::Result::fail ("Could not copy to " + dst.getFullPathName());
    }
   #endif
    return r;
}

static juce::Result removeWithElevationIfNeeded (const juce::File& dst)
{
    auto r = Installer::removeItem (dst);
   #if JUCE_WINDOWS
    if (r.failed())
    {
        DWORD code = 1;
        if (! runElevatedHelper ("--aeth-remove " + dst.getFullPathName().quoted(), code))
            return juce::Result::fail ("Administrator permission is needed to remove " + dst.getFileName());
        return code == 0 && ! dst.exists() ? juce::Result::ok() : juce::Result::fail ("Could not remove " + dst.getFullPathName());
    }
   #endif
    return r;
}

bool Installer::handleHelperCommand (const juce::String& commandLine, int& exitCode)
{
    juce::StringArray args;
    args.addTokens (commandLine, true);
    args.removeEmptyStrings();
    for (auto& a : args) a = a.unquoted();

    // the helper only ever writes plug-in files into the VST3 folder
    const auto allowed = getVst3Folder().getParentDirectory();
    if (args.size() >= 3 && args[0] == "--aeth-copy")
    {
        const juce::File dst (args[2]);
        exitCode = dst.isAChildOf (allowed) && dst.hasFileExtension ("vst3") ? (copyItem (juce::File (args[1]), dst).wasOk() ? 0 : 1) : 2;
        return true;
    }
    if (args.size() >= 2 && args[0] == "--aeth-remove")
    {
        const juce::File dst (args[1]);
        exitCode = dst.isAChildOf (allowed) && dst.hasFileExtension ("vst3") ? (removeItem (dst).wasOk() ? 0 : 1) : 2;
        return true;
    }
    return false;
}

//==============================================================================
static juce::File destinationFor (const juce::File& item, const juce::String& name)
{
    const auto fileName = item.getFileName();
    if (fileName == name + ".vst3")      return Installer::getVst3Folder().getChildFile (fileName);
   #if JUCE_MAC
    if (fileName == name + ".component") return Installer::getAuFolder().getChildFile (fileName);
    if (fileName == name + ".app")       return Installer::getAppsFolder().getChildFile (fileName);
   #elif JUCE_WINDOWS
    if (fileName == name + ".exe")       return Installer::getAppsFolder().getChildFile (fileName);
   #else
    if (fileName == name)                return Installer::getAppsFolder().getChildFile (fileName);
   #endif
    return {};
}

juce::Result Installer::installPackage (const AethPlugin& plugin, const AethPackage& pkg,
                                        std::function<void (float, juce::int64, juce::int64)> progress,
                                        std::function<bool()> keepGoing)
{
    const auto work = aethDataDir().getChildFile ("staging").getChildFile (plugin.id + "-" + juce::String::toHexString (juce::Random().nextInt64()));
    const auto zip = work.getChildFile ("package.zip");
    const auto unpacked = work.getChildFile ("files");
    const juce::ScopeGuard cleanUp { [work] { work.deleteRecursively(); } };

    auto r = downloadVerified (pkg, zip, progress, keepGoing);
    if (r.failed())
        return r;

    r = AethSecurity::extractZip (zip, unpacked);
    if (r.failed())
        return r;

    // pick the known items from the package, ignore anything else
    std::vector<std::pair<juce::File, juce::File>> items;
    for (const auto& entry : juce::RangedDirectoryIterator (unpacked, false, "*", juce::File::findFilesAndDirectories))
    {
        const auto dst = destinationFor (entry.getFile(), plugin.name);
        if (dst != juce::File())
            items.push_back ({ entry.getFile(), dst });
    }
    if (items.empty())
        return juce::Result::fail ("The package has no plug-in for this computer");

    if (keepGoing != nullptr && ! keepGoing())
        return juce::Result::fail ("Cancelled");

    // remove files of the previous version that the new one no longer has
    juce::StringArray previous;
    {
        const juce::ScopedLock sl (manifestLock);
        const auto fileList = loadManifest().getProperty (plugin.id, {}).getProperty ("files", {});
        if (auto* files = fileList.getArray())
            for (auto& f : *files)
                previous.add (f.toString());
    }

    juce::Array<juce::var> installed;
    for (auto& [src, dst] : items)
    {
        r = copyWithElevationIfNeeded (src, dst);
        if (r.failed())
            return r;
        installed.add (dst.getFullPathName());
        previous.removeString (dst.getFullPathName());
    }
    for (auto& old : previous)
        removeWithElevationIfNeeded (juce::File (old));

   #if JUCE_MAC
    // let macOS pick up new Audio Units without a reboot
    juce::ChildProcess cp;
    if (cp.start (juce::StringArray { "/usr/bin/killall", "-9", "AudioComponentRegistrar" }))
        cp.waitForProcessToFinish (5000);
   #endif

    const juce::ScopedLock sl (manifestLock);
    auto manifest = loadManifest();
    auto* entry = new juce::DynamicObject();
    entry->setProperty ("version", plugin.version);
    entry->setProperty ("name", plugin.name);
    entry->setProperty ("files", installed);
    entry->setProperty ("date", juce::Time::getCurrentTime().toISO8601 (true));
    manifest.getDynamicObject()->setProperty (plugin.id, juce::var (entry));
    saveManifest (manifest);
    return juce::Result::ok();
}

juce::Result Installer::uninstall (const juce::String& id)
{
    const juce::ScopedLock sl (manifestLock);
    auto manifest = loadManifest();
    if (auto* files = manifest.getProperty (id, {}).getProperty ("files", {}).getArray())
        for (auto& f : *files)
        {
            const juce::File file (f.toString());
            // only ever delete things inside our own install folders
            if (! (file.isAChildOf (getVst3Folder()) || file.isAChildOf (getAuFolder()) || file.isAChildOf (getAppsFolder())))
                continue;
            auto r = removeWithElevationIfNeeded (file);
            if (r.failed())
                return r;
        }
    manifest.getDynamicObject()->removeProperty (id);
    saveManifest (manifest);
    return juce::Result::ok();
}

juce::File Installer::getMainInstalledFile (const juce::String& id) const
{
    const juce::ScopedLock sl (manifestLock);
    juce::File first;
    const auto fileList = loadManifest().getProperty (id, {}).getProperty ("files", {});
    if (auto* files = fileList.getArray())
        for (auto& f : *files)
        {
            const juce::File file (f.toString());
            if (! file.exists()) continue;
            if (file.isAChildOf (getAppsFolder())) return file;   // prefer the standalone app
            if (first == juce::File()) first = file;
        }
    return first;
}

juce::Result Installer::openStandalone (const juce::String& id) const
{
    const auto f = getMainInstalledFile (id);
    if (! f.isAChildOf (getAppsFolder()))
        return juce::Result::fail ("This plug-in has no standalone app - open it from your DAW");
    return f.startAsProcess() ? juce::Result::ok() : juce::Result::fail ("Could not start " + f.getFileName());
}
