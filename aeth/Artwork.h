#pragma once

#include "AethStyle.h"

// The plug-in marks.
namespace AethLogos
{
    bool has (const juce::String& pluginId);

    // Retake: kick 0..1 throws the six shards apart (0 = whole mark), beat picks which of them lead.
    void drawRetake (juce::Graphics&, juce::Point<float> centre, float r, juce::Colour, float kick, int beat);
    // Inhale: the wave turned by `angle` and drawn in by `pull` 0..1.
    void drawInhale (juce::Graphics&, juce::Point<float> centre, float r, juce::Colour, float angle, float pull);
}

// Living cover of a plug-in: mist with depth, a miniature of the plug-in (or its big mark).
// At rest it costs nothing; under the pointer the mist drifts, the playhead runs and the mark plays along.
class ArtView : public juce::Component, private Animated
{
public:
    enum class Kind { panel, mark };

    ArtView (const juce::String& pluginId, Kind);

    void setPicture (const juce::Image& img) { picture = img; repaint(); }   // for plug-ins without a built-in cover
    void setActive (bool);
    void setPointer (juce::Point<float> relative);        // -1..1 in both directions
    void playIntro (double delay);
    std::function<void (juce::Path&, juce::Rectangle<float>)> shape;    // rounded corners of the owner

    void paint (juce::Graphics&) override;
    void resized() override { mist = {}; panel = {}; }

private:
    bool animate (double dt) override;
    void prepare (float scale);
    void drawPanelStatic (juce::Graphics&) const;
    void drawPanelLive (juce::Graphics&, juce::Point<float> offset) const;
    void drawMark (juce::Graphics&, juce::Point<float> centre, float r) const;
    float hitEnergy (float& amp, int& index) const;

    const juce::String id;
    const Kind kind;
    juce::Image picture, mist, fog, panel;
    float cachedScale = 0.0f;
    juce::Rectangle<float> panelArea;

    Spring energy { 5.0f }, px { 7.0f }, py { 7.0f }, intro { 6.0f, 0.72f };
    Spring turnRest { 5.5f, 1.0f, 0.004f };     // what is left of an interrupted turn
    bool active = false;
    float markAngle() const;
    double introDelay = 0.0, phase = 0.0, drift = 0.0;
};
