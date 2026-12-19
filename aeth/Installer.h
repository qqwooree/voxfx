#pragma once

#include "Catalog.h"

// Installs plug-in packages from the catalog and keeps a manifest of what it put where.
//
// A package is a zip whose top level holds the plug-in files:
//   macOS:   <Name>.vst3, <Name>.component, <Name>.app (standalone)
//   Windows: <Name>.vst3, <Name>.exe (standalone)
// They go to:
//   macOS:   ~/Library/Audio/Plug-Ins/{VST3,Components}, ~/Applications/Aeth
//   Windows: C:\Program Files\Common Files\VST3\Aeth (made writable by the Aeth setup),
//            %LOCALAPPDATA%\Programs\Aeth
class Installer
{
public:
    enum class State { notInstalled, installed, updateAvailable, needsNewerLauncher, unavailable };

    Installer();

    State getState (const AethPlugin&) const;
    juce::String getInstalledVersion (const juce::String& id) const;
    bool isInstalled (const juce::String& id) const;
    juce::StringArray getInstalledIds() const;

    // download -> verify -> unpack -> install. Runs on a worker thread.
    // `progress` gets 0..1 while downloading; return false from `keepGoing` to cancel.
    juce::Result installPackage (const AethPlugin&, const AethPackage&,
                                 std::function<void (float, juce::int64, juce::int64)> progress,
                                 std::function<bool()> keepGoing);
    juce::Result uninstall (const juce::String& id);

    juce::Result openStandalone (const juce::String& id) const;
    juce::File getMainInstalledFile (const juce::String& id) const;

    static juce::File getVst3Folder();
    static juce::File getAuFolder();
    static juce::File getAppsFolder();

    // downloads a file listed in the catalog to `target`, checking size and SHA-256
    static juce::Result downloadVerified (const AethPackage&, const juce::File& target,
                                          std::function<void (float, juce::int64, juce::int64)> progress,
                                          std::function<bool()> keepGoing);

    // elevated helper commands on Windows (--aeth-copy / --aeth-remove)
    static bool handleHelperCommand (const juce::String& commandLine, int& exitCode);

    static juce::Result copyItem (const juce::File& src, const juce::File& dst);
    static juce::Result removeItem (const juce::File& dst);

private:
    juce::File getManifestFile() const;
    juce::var loadManifest() const;
    void saveManifest (const juce::var&) const;
    juce::CriticalSection manifestLock;
};
