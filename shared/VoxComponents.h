#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VoxLookAndFeel.h"
#include "VoxProcessorBase.h"

//==============================================================================
// Rotary knob: caption above, value below, attached to a parameter.
class VoxKnob : public juce::Component
{
public:
    using Formatter = std::function<juce::String (float)>;

    VoxKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
             const juce::String& caption, Formatter formatter = nullptr, bool dark = false, float captionSize = 15.0f);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

private:
    juce::String caption;
    Formatter format;
    float captionSize;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// Combo box attached to a choice parameter (caption drawn by the editor).
class VoxCombo : public juce::ComboBox
{
public:
    VoxCombo (juce::AudioProcessorValueTreeState& state, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
class VoxSwitch : public juce::ToggleButton
{
public:
    VoxSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
// Text button that can be dragged into the DAW (exports a WAV on the fly).
class DragToDawButton : public juce::TextButton
{
public:
    DragToDawButton() : juce::TextButton ("DRAG AUDIO") {}

    std::function<juce::File()> onDragExport;

    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    bool dragStarted = false;
};

//==============================================================================
// Dark waveform display: time ruler, selection, playhead, word navigator,
// SRC/OUT switch, optional stutter step indicators and envelope curve.
class WaveformView : public juce::Component, private juce::Timer
{
public:
    enum class Mode { source, result };

    WaveformView (VoxProcessorBase& p, const VoxTheme& t);

    void setMode (Mode m);
    Mode getMode() const { return mode; }
    void refresh();

    std::function<int()> getStepCount;   // Retake: number of repeats to show as pills
    bool showEnvelope = false;           // Inhale: draw the envelope curve over the result
    juce::String emptyText = "Drop a vocal here or press CAPTURE and play your DAW";

    void paint (juce::Graphics&) override;
    void resized() override { refresh(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }

private:
    void timerCallback() override;
    const juce::AudioBuffer<float>& buffer() const;
    juce::Rectangle<float> waveArea() const;
    float sampleToX (double sample) const;
    int xToSample (float x) const;
    void layoutChips();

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

    juce::Rectangle<float> prevChip, nextChip, wordChip, srcChip, outChip;
    juce::Point<float> hover;
};

//==============================================================================
namespace VoxUI
{
    juce::String formatTime (double seconds);
    juce::String formatRuler (double seconds);
    // misty clouds in a corner (header decoration)
    void drawMist (juce::Graphics&, juce::Rectangle<float> area, juce::Colour tint);
    void drawCaption (juce::Graphics&, const VoxTheme&, juce::Rectangle<int>, const juce::String&, float size = 15.0f,
                      juce::Justification j = juce::Justification::centred);
}
