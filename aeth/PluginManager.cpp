#include "PluginManager.h"
#include "BinaryData.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shellapi.h>
#endif

#ifndef AETH_PLUGIN_VERSION
 #define AETH_PLUGIN_VERSION "1.0.0"
#endif

static juce::String ru (const char* s) { return juce::String::fromUTF8 (s); }

//==============================================================================
PluginManager::PluginManager()
{
    plugins.push_back ({ "VoxStutter",
                         ru ("Вокальный статтер"),
                         ru ("Повторяет начало слова в темп (I-I-I-I'm), Fade In, Pan, эффекты Chorus, Phone и Backverb. "
                             "CAPTURE прямо из DAW и Drag to DAW."),
                         juce::Colour (0xff4fd2ff), juce::Colour (0xff1f7bff),
                         BinaryData::voxstutter_thumb_jpg, BinaryData::voxstutter_thumb_jpgSize });

    plugins.push_back ({ "VoxRiser",
                         ru ("Reverse reverb райзер"),
                         ru ("Перевёрнутый реверб, нарастающий ровно до начала слова. "
                             "Length, Size, Tone, Width, Tremolo, Low Cut."),
                         juce::Colour (0xfff09cff), juce::Colour (0xff9b5cff),
                         BinaryData::voxriser_thumb_jpg, BinaryData::voxriser_thumb_jpgSize });

    const auto env = juce::SystemStats::getEnvironmentVariable ("AETH_PAYLOAD_DIR", {});
    if (env.isNotEmpty())
        payloadDir = juce::File (env);
    else
    {
       #if JUCE_MAC
        payloadDir = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources/Plugins");
       #else
        payloadDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile ("Plugins");
       #endif
    }
}

juce::String PluginManager::getBundledVersion() { return AETH_PLUGIN_VERSION; }

juce::Array<PluginManager::Format> PluginManager::getSupportedFormats()
{
   #if JUCE_MAC
    return { formatAU, formatVST3 };
   #else
    return { formatVST3 };
   #endif
}

//==============================================================================
juce::File PluginManager::getSource (const PluginInfo& p, Format f) const
{
    return payloadDir.getChildFile (p.name + (f == formatAU ? ".component" : ".vst3"));
}

juce::File PluginManager::getPluginFolder (Format f) const
{
   #if JUCE_MAC
    const auto lib = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Plug-Ins");
    return lib.getChildFile (f == formatAU ? "Components" : "VST3");
   #elif JUCE_WINDOWS
    juce::ignoreUnused (f);
    auto common = juce::SystemStats::getEnvironmentVariable ("CommonProgramW6432", {});
    if (common.isEmpty()) common = juce::SystemStats::getEnvironmentVariable ("CommonProgramFiles", "C:\\Program Files\\Common Files");
    return juce::File (common).getChildFile ("VST3");
   #else
    juce::ignoreUnused (f);
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".vst3");
   #endif
}

juce::Array<juce::File> PluginManager::getAllDestinations (const PluginInfo& p, Format f) const
{
    const auto file = p.name + (f == formatAU ? ".component" : ".vst3");
    juce::Array<juce::File> list { getPluginFolder (f).getChildFile (file) };
   #if JUCE_MAC
    list.add (juce::File ("/Library/Audio/Plug-Ins").getChildFile (f == formatAU ? "Components" : "VST3").getChildFile (file));
   #endif
    return list;
}

juce::File PluginManager::getUserDestination (const PluginInfo& p, Format f) const
{
    // if the plug-in is already installed somewhere (e.g. system-wide by the .pkg), update it in place
    // so the DAW never sees two copies
    for (auto& d : getAllDestinations (p, f))
        if (d.exists())
            return d;
    return getAllDestinations (p, f).getFirst();
}

bool PluginManager::isBundled (const PluginInfo& p) const
{
    for (auto f : getSupportedFormats())
        if (getSource (p, f).exists())
            return true;
    return false;
}

bool PluginManager::isInstalled (const PluginInfo& p, Format f) const
{
    for (auto& d : getAllDestinations (p, f))
        if (d.exists())
            return true;
    return false;
}

int PluginManager::getInstalledFormats (const PluginInfo& p) const
{
    int mask = 0;
    for (auto f : getSupportedFormats())
        if (isInstalled (p, f))
            mask |= f;
    return mask;
}

juce::String PluginManager::getInstalledVersion (const PluginInfo& p) const
{
    auto m = loadManifest();
    return m.getProperty (p.name, {}).getProperty ("version", {}).toString();
}

PluginManager::State PluginManager::getState (const PluginInfo& p) const
{
    if (getInstalledFormats (p) == 0)
        return isBundled (p) ? State::notInstalled : State::notBundled;

    const auto v = getInstalledVersion (p);
    if (v.isEmpty())
        return State::unknownVersion;
    return compareVersions (v, getBundledVersion()) < 0 ? State::updateAvailable : State::installed;
}

int PluginManager::compareVersions (const juce::String& a, const juce::String& b)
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

//==============================================================================
juce::Result PluginManager::install (const PluginInfo& p, int formats)
{
    int installed = 0;
    for (auto f : getSupportedFormats())
    {
        if ((formats & f) == 0) continue;

        const auto src = getSource (p, f);
        if (! src.exists())
            return juce::Result::fail (p.name + " " + getFormatName (f) + ru (": нет в составе лаунчера"));

        const auto dst = getUserDestination (p, f);
        auto r = copyWithElevationIfNeeded (src, dst);
        if (r.failed())
            return r;
        installed |= f;
    }

    // formats the user unticked but are still installed stay installed
    installed |= getInstalledFormats (p);

   #if JUCE_MAC
    if ((formats & formatAU) != 0)
    {
        // make macOS rescan Audio Units right away
        juce::ChildProcess cp;
        if (cp.start (juce::StringArray { "/usr/bin/killall", "-9", "AudioComponentRegistrar" }))
            cp.waitForProcessToFinish (5000);
    }
   #endif

    auto m = loadManifest();
    auto* obj = m.getDynamicObject();
    auto* entry = new juce::DynamicObject();
    entry->setProperty ("version", getBundledVersion());
    entry->setProperty ("formats", installed);
    entry->setProperty ("date", juce::Time::getCurrentTime().toISO8601 (true));
    obj->setProperty (p.name, juce::var (entry));
    saveManifest (m);
    return juce::Result::ok();
}

juce::Result PluginManager::uninstall (const PluginInfo& p)
{
    for (auto f : getSupportedFormats())
        for (auto& d : getAllDestinations (p, f))
            if (d.exists())
            {
                auto r = removeWithElevationIfNeeded (d);
                if (r.failed())
                    return r;
            }

    auto m = loadManifest();
    m.getDynamicObject()->removeProperty (p.name);
    saveManifest (m);
    return juce::Result::ok();
}

//==============================================================================
juce::File PluginManager::getStandalone (const PluginInfo& p) const
{
   #if JUCE_MAC
    return payloadDir.getChildFile (p.name + ".app");
   #elif JUCE_WINDOWS
    return payloadDir.getChildFile (p.name + ".exe");
   #else
    return payloadDir.getChildFile (p.name);
   #endif
}

juce::Result PluginManager::launchStandalone (const PluginInfo& p) const
{
    const auto app = getStandalone (p);
    if (! app.exists())
        return juce::Result::fail (ru ("Standalone-версия ") + p.name + ru (" не найдена"));
    return app.startAsProcess() ? juce::Result::ok() : juce::Result::fail (ru ("Не удалось запустить ") + p.name);
}

//==============================================================================
juce::Result PluginManager::copyBundle (const juce::File& src, const juce::File& dst)
{
    if (! src.exists())
        return juce::Result::fail ("Source missing: " + src.getFullPathName());

    if (dst.exists() && ! (dst.isDirectory() ? dst.deleteRecursively() : dst.deleteFile()))
        return juce::Result::fail ("Can't replace " + dst.getFullPathName());

    if (! dst.getParentDirectory().createDirectory())
        return juce::Result::fail ("Can't create " + dst.getParentDirectory().getFullPathName());

   #if JUCE_MAC
    // ditto keeps permissions, symlinks and the code signature intact
    juce::ChildProcess cp;
    if (! cp.start (juce::StringArray { "/usr/bin/ditto", src.getFullPathName(), dst.getFullPathName() })
        || ! cp.waitForProcessToFinish (120000) || cp.getExitCode() != 0)
        return juce::Result::fail ("Copy failed: " + dst.getFullPathName());

    juce::ChildProcess xa;   // files copied out of a downloaded app may carry the quarantine flag
    if (xa.start (juce::StringArray { "/usr/bin/xattr", "-dr", "com.apple.quarantine", dst.getFullPathName() }))
        xa.waitForProcessToFinish (10000);
   #else
    const bool ok = src.isDirectory() ? src.copyDirectoryTo (dst) : src.copyFileTo (dst);
    if (! ok)
        return juce::Result::fail ("Copy failed: " + dst.getFullPathName());
   #endif

    return dst.exists() ? juce::Result::ok() : juce::Result::fail ("Copy failed: " + dst.getFullPathName());
}

juce::Result PluginManager::removeBundle (const juce::File& dst)
{
    if (! dst.exists())
        return juce::Result::ok();
    const bool ok = dst.isDirectory() ? dst.deleteRecursively() : dst.deleteFile();
    return ok && ! dst.exists() ? juce::Result::ok() : juce::Result::fail ("Can't remove " + dst.getFullPathName());
}

//==============================================================================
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
        return false;   // user pressed "No" in the UAC prompt
    WaitForSingleObject (sei.hProcess, 180000);
    exitCode = 1;
    GetExitCodeProcess (sei.hProcess, &exitCode);
    CloseHandle (sei.hProcess);
    return true;
}
#endif

#if JUCE_MAC
static juce::Result runAsAdmin (const juce::String& shellCommand)
{
    // standard macOS password prompt
    const auto script = "do shell script " + shellCommand.replace ("\\", "\\\\").replace ("\"", "\\\"").quoted()
                        + " with administrator privileges";
    juce::ChildProcess cp;
    if (! cp.start (juce::StringArray { "/usr/bin/osascript", "-e", script }) || ! cp.waitForProcessToFinish (180000))
        return juce::Result::fail ("Admin command failed");
    return cp.getExitCode() == 0 ? juce::Result::ok() : juce::Result::fail (ru ("Нужны права администратора (отменено)"));
}

static juce::String shQuote (const juce::String& s) { return "'" + s.replace ("'", "'\\''") + "'"; }
#endif

juce::Result PluginManager::copyWithElevationIfNeeded (const juce::File& src, const juce::File& dst)
{
    auto r = copyBundle (src, dst);
    if (r.wasOk())
        return r;

   #if JUCE_WINDOWS
    DWORD code = 1;
    if (! runElevatedHelper ("--aeth-copy " + src.getFullPathName().quoted() + " " + dst.getFullPathName().quoted(), code))
        return juce::Result::fail (ru ("Для установки в Common Files\\VST3 нужны права администратора"));
    return code == 0 && dst.exists() ? juce::Result::ok() : juce::Result::fail (ru ("Не удалось скопировать в ") + dst.getFullPathName());
   #elif JUCE_MAC
    return runAsAdmin ("rm -rf " + shQuote (dst.getFullPathName()) + " && mkdir -p " + shQuote (dst.getParentDirectory().getFullPathName())
                       + " && /usr/bin/ditto " + shQuote (src.getFullPathName()) + " " + shQuote (dst.getFullPathName())
                       + " && /usr/bin/xattr -dr com.apple.quarantine " + shQuote (dst.getFullPathName()) + "; test -e " + shQuote (dst.getFullPathName()));
   #else
    return r;
   #endif
}

juce::Result PluginManager::removeWithElevationIfNeeded (const juce::File& dst)
{
    auto r = removeBundle (dst);
    if (r.wasOk())
        return r;

   #if JUCE_WINDOWS
    DWORD code = 1;
    if (! runElevatedHelper ("--aeth-remove " + dst.getFullPathName().quoted(), code))
        return juce::Result::fail (ru ("Для удаления нужны права администратора"));
    return code == 0 && ! dst.exists() ? juce::Result::ok() : juce::Result::fail (ru ("Не удалось удалить ") + dst.getFullPathName());
   #elif JUCE_MAC
    return runAsAdmin ("rm -rf " + shQuote (dst.getFullPathName()));
   #else
    return r;
   #endif
}

bool PluginManager::handleHelperCommand (const juce::String& commandLine, int& exitCode)
{
    juce::StringArray args;
    args.addTokens (commandLine, true);
    args.removeEmptyStrings();
    for (auto& a : args) a = a.unquoted();

    if (args.size() >= 3 && args[0] == "--aeth-copy")
    {
        exitCode = copyBundle (juce::File (args[1]), juce::File (args[2])).wasOk() ? 0 : 1;
        return true;
    }
    if (args.size() >= 2 && args[0] == "--aeth-remove")
    {
        exitCode = removeBundle (juce::File (args[1])).wasOk() ? 0 : 1;
        return true;
    }
    return false;
}

//==============================================================================
juce::File PluginManager::getManifestFile() const
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Aeth").getChildFile ("installed.json");
}

juce::var PluginManager::loadManifest() const
{
    auto v = juce::JSON::parse (getManifestFile());
    if (! v.isObject())
        v = juce::var (new juce::DynamicObject());
    return v;
}

void PluginManager::saveManifest (const juce::var& v) const
{
    const auto f = getManifestFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (juce::JSON::toString (v));
}
