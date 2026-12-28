#include "VoxText.h"

static juce::File settingsFile()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    dir = dir.getChildFile ("Application Support");
   #endif
    return dir.getChildFile ("Aeth").getChildFile ("plugins.xml");
}

namespace
{
    struct Settings
    {
        bool russian = true, autoPlay = true;

        Settings()
        {
            if (auto xml = juce::parseXMLIfTagMatches (settingsFile(), "AETHPLUGINS"))
            {
                russian = xml->getStringAttribute ("language", "ru") != "en";
                autoPlay = xml->getBoolAttribute ("autoPlay", true);
            }
        }

        void save() const
        {
            juce::XmlElement xml ("AETHPLUGINS");
            xml.setAttribute ("language", russian ? "ru" : "en");
            xml.setAttribute ("autoPlay", autoPlay);
            auto file = settingsFile();
            if (file.getParentDirectory().createDirectory())
                xml.writeTo (file);
        }
    };

    Settings& settings() { static Settings s; return s; }
}

namespace VoxSettings
{
    bool russian()                  { return settings().russian; }
    void setRussian (bool b)        { settings().russian = b; settings().save(); }
    bool autoPlay()                 { return settings().autoPlay; }
    void setAutoPlay (bool b)       { settings().autoPlay = b; settings().save(); }
}

juce::String VoxText::get() const
{
    return juce::String::fromUTF8 (VoxSettings::russian() ? ru : en);
}

juce::String VoxText::host() const
{
   #if VOXFX_TESTS
    static const bool fl = juce::SystemStats::getEnvironmentVariable ("AETH_IN_FL", {}).isNotEmpty();       // pictures as they look there
   #else
    static const bool fl = juce::PluginHostType().isFruityLoops();
   #endif
    static const VoxText daw { "your DAW", "программе" };
    static const VoxText into { "your DAW", "программу" }, with { "your DAW", "программой" };      // Russian needs other endings
    return get().replace ("%INTO", fl ? juce::String ("FL Studio") : into.get()).replace ("%WITH", fl ? juce::String ("FL Studio") : with.get()).replace ("%HOST", fl ? juce::String ("FL Studio") : daw.get());
}
