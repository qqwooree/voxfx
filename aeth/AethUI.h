#pragma once

#include "PluginManager.h"
#include "VoxLookAndFeel.h"

class PluginCard : public juce::Component
{
public:
    PluginCard (PluginManager&, const PluginManager::PluginInfo&);
    ~PluginCard() override;

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (const juce::String& status)> onStatus;
    std::function<void()> onChanged;
    std::function<int()> getSelectedFormats;

    const PluginManager::PluginInfo& info;

private:
    PluginManager& manager;
    VoxLookAndFeel lnf;
    juce::Image image;
    juce::TextButton mainButton, openButton, removeButton;
    PluginManager::State state = PluginManager::State::notInstalled;
};

//==============================================================================
class MainComponent : public juce::Component
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshAll();

private:
    void setStatus (const juce::String&);
    int getSelectedFormats() const;

    PluginManager manager;
    VoxLookAndFeel lnf;
    juce::Image icon;

    juce::OwnedArray<PluginCard> cards;
    juce::Component cardHolder;
    juce::Viewport viewport;

    juce::OwnedArray<juce::ToggleButton> formatToggles;
    juce::Array<PluginManager::Format> formatOrder;
    juce::Rectangle<int> formatArea;

    juce::TextButton installAllButton, folderButton, rescanButton;
    juce::Label statusLabel;
    juce::String hint;
};
