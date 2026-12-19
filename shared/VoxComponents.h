#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VoxLookAndFeel.h"
#include "VoxProcessorBase.h"

//==============================================================================
// Rotary knob with caption above and value below, attached to a parameter.
class VoxKnob : public juce::Component
{
public:
    using Formatter = std::function<juce::String (float)>;

    VoxKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
             const juce::String& caption, Formatter formatter = nullptr, bool bipolar = false);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

private:
    juce::String caption;
    Formatter format;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// Combo box with a caption, attached to a choice parameter.
class VoxCombo : public juce::Component
{
public:
    VoxCombo (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& caption);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::ComboBox box;

private:
    juce::String caption;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
// On/off pill switch attached to a bool parameter.
class VoxSwitch : public juce::ToggleButton
{
public:
    VoxSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
// Button that can be dragged out of the plugin into the DAW (exports a WAV on the fly).
class DragToDawButton : public juce::TextButton
{
public:
    DragToDawButton() : juce::TextButton ("DRAG TO DAW") {}

    std::function<juce::File()> onDragExport;   // must return the file to drag

    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    bool dragStarted = false;
};

//==============================================================================
class GearButton : public juce::Button
{
public:
    explicit GearButton (const VoxTheme& t) : juce::Button ("settings"), theme (t) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    const VoxTheme theme;
};

//==============================================================================
// Waveform display with draggable selection, word markers, beat grid and playhead.
class WaveformView : public juce::Component, private juce::Timer
{
public:
    enum class Mode { source, result };

    WaveformView (VoxProcessorBase& p, const VoxTheme& t);

    void setMode (Mode m);
    Mode getMode() const { return mode; }
    void refresh();                  // call when source / result changed

    void paint (juce::Graphics&) override;
    void resized() override { refresh(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    juce::String emptyText = "Drop a vocal here or press CAPTURE and play your DAW";

private:
    void timerCallback() override;
    const juce::AudioBuffer<float>& buffer() const;
    juce::Rectangle<float> waveArea() const;
    float sampleToX (double sample) const;
    int xToSample (float x) const;

    enum class DragMode { none, startEdge, endEdge, move, create };

    VoxProcessorBase& proc;
    const VoxTheme theme;
    Mode mode = Mode::source;
    std::vector<std::pair<float, float>> peaks;
    int peaksNumSamples = 0;

    DragMode dragMode = DragMode::none;
    juce::Range<int> dragSel;
    int dragAnchor = 0, dragOffset = 0;
    bool isDraggingSel = false;
};

//==============================================================================
namespace VoxUI
{
    // Section title with a glowing line: "STUTTER ─────"
    void drawSectionTitle (juce::Graphics&, const VoxTheme&, juce::Rectangle<int> area, const juce::String& text);
    // Dark rounded card
    void drawCard (juce::Graphics&, const VoxTheme&, juce::Rectangle<float> r, bool active = false);
    juce::String formatTime (double seconds);
}
