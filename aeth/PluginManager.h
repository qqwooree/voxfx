#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Knows which plug-ins are bundled inside the launcher, where they get installed,
// and installs / updates / removes them.
//
// Payload (the plug-ins shipped with the launcher):
//   macOS:   Aeth.app/Contents/Resources/Plugins/<Name>.{vst3,component,app}
//   Windows: <folder of Aeth.exe>/Plugins/<Name>.vst3, <Name>.exe
//   Linux:   <folder of Aeth>/Plugins/<Name>.vst3, <Name>
//   (the AETH_PAYLOAD_DIR environment variable overrides this, for development)
class PluginManager
{
public:
    enum Format { formatAU = 1, formatVST3 = 2 };

    struct PluginInfo
    {
        juce::String name, tagline, description;
        juce::Colour accent, accent2;
        const char* imageData = nullptr;
        int imageSize = 0;
    };

    enum class State { notBundled, notInstalled, installed, updateAvailable, unknownVersion };

    PluginManager();

    const std::vector<PluginInfo>& getPlugins() const { return plugins; }
    static juce::String getBundledVersion();
    static juce::Array<Format> getSupportedFormats();
    static juce::String getFormatName (Format f) { return f == formatAU ? "AU" : "VST3"; }

    juce::File getPayloadDir() const { return payloadDir; }
    juce::File getSource (const PluginInfo&, Format) const;
    juce::File getUserDestination (const PluginInfo&, Format) const;        // where we install
    juce::Array<juce::File> getAllDestinations (const PluginInfo&, Format) const; // incl. system-wide copies
    juce::File getPluginFolder (Format) const;

    bool isBundled (const PluginInfo&) const;
    bool isInstalled (const PluginInfo&, Format) const;
    int getInstalledFormats (const PluginInfo&) const;   // bitmask
    juce::String getInstalledVersion (const PluginInfo&) const;
    State getState (const PluginInfo&) const;

    juce::Result install (const PluginInfo&, int formats);
    juce::Result uninstall (const PluginInfo&);

    juce::File getStandalone (const PluginInfo&) const;
    juce::Result launchStandalone (const PluginInfo&) const;

    // Low-level file operations (also used by the elevated helper on Windows)
    static juce::Result copyBundle (const juce::File& src, const juce::File& dst);
    static juce::Result removeBundle (const juce::File& dst);

    // Returns true if the arguments were a helper command (then the app must quit with `exitCode`)
    static bool handleHelperCommand (const juce::String& commandLine, int& exitCode);

    static int compareVersions (const juce::String& a, const juce::String& b);

private:
    juce::Result copyWithElevationIfNeeded (const juce::File& src, const juce::File& dst);
    juce::Result removeWithElevationIfNeeded (const juce::File& dst);

    juce::File getManifestFile() const;
    juce::var loadManifest() const;
    void saveManifest (const juce::var&) const;

    std::vector<PluginInfo> plugins;
    juce::File payloadDir;
};
