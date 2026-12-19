#include "VoxComponents.h"

//==============================================================================
VoxKnob::VoxKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                  const juce::String& cap, Formatter formatter, bool bipolar)
    : caption (cap), format (std::move (formatter))
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setMouseDragSensitivity (180);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
    slider.onValueChange = [this] { repaint(); };
    if (format == nullptr)
        format = [] (float v) { return juce::String (v, 2); };
}

void VoxKnob::paint (juce::Graphics& g)
{
    auto& lf = dynamic_cast<VoxLookAndFeel&> (getLookAndFeel());
    auto r = getLocalBounds();
    g.setFont (VoxLookAndFeel::font (11.0f, true, 0.12f));
    g.setColour (lf.theme.text.withAlpha (0.85f));
    g.drawText (caption, r.removeFromTop (16), juce::Justification::centred);
    g.setFont (VoxLookAndFeel::font (11.5f, true));
    g.setColour (lf.theme.accent.withAlpha (isEnabled() ? 0.95f : 0.4f));
    g.drawText (format ((float) slider.getValue()), r.removeFromBottom (16), juce::Justification::centred);
}

void VoxKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (16);
    r.removeFromBottom (16);
    slider.setBounds (r);
}

//==============================================================================
VoxCombo::VoxCombo (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& cap)
    : caption (cap)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        box.addItemList (p->choices, 1);
    box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, box);
}

void VoxCombo::paint (juce::Graphics& g)
{
    auto& lf = dynamic_cast<VoxLookAndFeel&> (getLookAndFeel());
    g.setFont (VoxLookAndFeel::font (11.0f, true, 0.12f));
    g.setColour (lf.theme.text.withAlpha (0.85f));
    g.drawText (caption, getLocalBounds().removeFromTop (16), juce::Justification::centred);
}

void VoxCombo::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (20);
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 28)));
}

//==============================================================================
VoxSwitch::VoxSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramID)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramID, *this);
}

//==============================================================================
void DragToDawButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 6 || onDragExport == nullptr)
        return;

    dragStarted = true;
    const auto file = onDragExport();
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

void DragToDawButton::mouseUp (const juce::MouseEvent& e)
{
    const bool wasDrag = dragStarted;
    dragStarted = false;
    if (wasDrag)
    {
        // don't treat the end of a drag as a click
        setState (juce::Button::buttonNormal);
        return;
    }
    juce::TextButton::mouseUp (e);
}

//==============================================================================
void GearButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const auto c = r.getCentre();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto col = highlighted ? theme.accent : theme.text.withAlpha (0.8f);

    juce::Path gear;
    const int teeth = 8;
    for (int i = 0; i < teeth * 2; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (teeth * 2);
        const float rad = (i % 2 == 0) ? R : R * 0.74f;
        const float a1 = a - 0.17f, a2 = a + 0.17f;
        const auto p1 = c.getPointOnCircumference (rad, a1);
        const auto p2 = c.getPointOnCircumference (rad, a2);
        if (i == 0) gear.startNewSubPath (p1); else gear.lineTo (p1);
        gear.lineTo (p2);
    }
    gear.closeSubPath();
    gear.addEllipse (c.x - R * 0.32f, c.y - R * 0.32f, R * 0.64f, R * 0.64f);
    gear.setUsingNonZeroWinding (false);
    g.setColour (col);
    g.fillPath (gear);
}

//==============================================================================
WaveformView::WaveformView (VoxProcessorBase& p, const VoxTheme& t) : proc (p), theme (t)
{
    startTimerHz (30);
}

void WaveformView::setMode (Mode m)
{
    if (mode != m)
    {
        mode = m;
        refresh();
    }
}

const juce::AudioBuffer<float>& WaveformView::buffer() const
{
    return mode == Mode::source ? proc.getSource() : proc.getResult();
}

juce::Rectangle<float> WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 22.0f);
}

void WaveformView::refresh()
{
    const auto& b = buffer();
    const auto area = waveArea();
    const int cols = juce::jmax (1, (int) area.getWidth());
    peaks.assign ((size_t) cols, { 0.0f, 0.0f });
    peaksNumSamples = b.getNumSamples();

    if (peaksNumSamples > 0)
    {
        const int nch = b.getNumChannels();
        for (int c = 0; c < cols; ++c)
        {
            const int s0 = (int) ((juce::int64) c * peaksNumSamples / cols);
            const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (c + 1) * peaksNumSamples / cols));
            float mn = 0.0f, mx = 0.0f;
            for (int ch = 0; ch < nch; ++ch)
            {
                auto range = juce::FloatVectorOperations::findMinAndMax (b.getReadPointer (ch, s0), juce::jmin (s1, peaksNumSamples) - s0);
                mn = juce::jmin (mn, range.getStart());
                mx = juce::jmax (mx, range.getEnd());
            }
            peaks[(size_t) c] = { mn, mx };
        }

        // normalise the display so quiet vocals are still visible
        float maxAbs = 0.0f;
        for (auto& pk : peaks) maxAbs = juce::jmax (maxAbs, -pk.first, pk.second);
        if (maxAbs > 1.0e-5f)
            for (auto& pk : peaks) { pk.first /= maxAbs; pk.second /= maxAbs; }
    }
    repaint();
}

float WaveformView::sampleToX (double sample) const
{
    const auto a = waveArea();
    if (peaksNumSamples <= 0) return a.getX();
    return a.getX() + (float) (sample / peaksNumSamples) * a.getWidth();
}

int WaveformView::xToSample (float x) const
{
    const auto a = waveArea();
    const float norm = juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth());
    return (int) (norm * peaksNumSamples);
}

void WaveformView::timerCallback()
{
    if (proc.getPlayKind() != VoxProcessorBase::PlayKind::none || proc.isCapturing())
        repaint();
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    // panel
    juce::ColourGradient bg (theme.bgBottom.withAlpha (0.92f), bounds.getX(), bounds.getY(),
                             theme.panel.withAlpha (0.85f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (theme.accent.withAlpha (0.10f));
    g.drawRoundedRectangle (bounds.reduced (2.0f), 11.0f, 4.0f);
    g.setColour (theme.panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (bounds, 12.0f, 1.2f);

    const auto area = waveArea();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;

    // capture in progress
    if (proc.isCapturing())
    {
        const float pulse = 0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.006f);
        g.setColour (juce::Colour (0xffff4d6d).withAlpha (0.5f + 0.5f * pulse));
        g.fillEllipse (area.getCentreX() - 70.0f, midY - 6.0f, 12.0f, 12.0f);
        g.setColour (theme.text);
        g.setFont (VoxLookAndFeel::font (15.0f, true, 0.1f));
        g.drawText ("CAPTURING  " + juce::String (proc.getCapturedSeconds(), 1) + " s",
                    area.withTrimmedLeft (area.getWidth() * 0.5f - 50.0f).withWidth (220.0f), juce::Justification::centredLeft);
        g.setFont (VoxLookAndFeel::font (11.5f));
        g.setColour (theme.textDim);
        g.drawText ("play the DAW - stops when playback stops or when you press CAPTURE again",
                    area.withTop (midY + 14.0f).withHeight (20.0f), juce::Justification::centred);
        return;
    }

    if (peaksNumSamples == 0)
    {
        g.setColour (theme.accent.withAlpha (0.25f));
        g.drawHorizontalLine ((int) midY, area.getX(), area.getRight());
        g.setColour (theme.textDim);
        g.setFont (VoxLookAndFeel::font (13.0f, true, 0.05f));
        g.drawFittedText (mode == Mode::source ? emptyText : juce::String ("No result yet"),
                          area.toNearestInt().withTrimmedTop ((int) halfH - 30).withHeight (24), juce::Justification::centred, 2);
        return;
    }

    const double rate = proc.getResultRate();
    const auto sel = isDraggingSel ? dragSel : proc.getSelection();
    const bool showSel = mode == Mode::source && ! sel.isEmpty();

    // beat grid, aligned to the selected word (source) or the word onset (result)
    {
        const double beat = 60.0 / juce::jmax (20.0, proc.getBpm()) * rate;
        const double anchor = mode == Mode::source ? (double) sel.getStart() : (double) proc.getResultPreRoll();
        const double pxPerBeat = beat / juce::jmax (1, peaksNumSamples) * area.getWidth();
        if (pxPerBeat > 3.0)
        {
            const int beatsPerBar = juce::jmax (1, juce::roundToInt (proc.getBeatsPerBar()));
            const int first = (int) std::floor (-anchor / beat);
            const int last = (int) std::ceil ((peaksNumSamples - anchor) / beat);
            for (int k = first; k <= last; ++k)
            {
                const float x = sampleToX (anchor + k * beat);
                if (x < area.getX() || x > area.getRight()) continue;
                const bool bar = (k % beatsPerBar) == 0;
                const float len = bar ? 7.0f : 4.0f;
                g.setColour (theme.text.withAlpha (bar ? 0.45f : 0.22f));
                g.drawLine (x, area.getY() - 12.0f, x, area.getY() - 12.0f + len, 1.0f);
                g.drawLine (x, area.getBottom() + 12.0f - len, x, area.getBottom() + 12.0f, 1.0f);
            }
        }
    }

    // center line
    g.setColour (theme.accent.withAlpha (0.2f));
    g.drawHorizontalLine ((int) midY, area.getX(), area.getRight());

    // waveform
    const float selX0 = showSel ? sampleToX (sel.getStart()) : 0.0f;
    const float selX1 = showSel ? sampleToX (sel.getEnd()) : 0.0f;
    for (size_t c = 0; c < peaks.size(); ++c)
    {
        const float x = area.getX() + (float) c;
        const auto pk = peaks[c];
        const float y0 = midY - pk.second * halfH * 0.95f;
        const float y1 = midY - pk.first * halfH * 0.95f;
        const bool inSel = ! showSel || (x >= selX0 && x <= selX1);
        juce::Colour col;
        if (mode == Mode::result)
        {
            const float t = (float) c / (float) juce::jmax<size_t> (1, peaks.size());
            col = theme.accent2.interpolatedWith (theme.accent, t).withAlpha (0.95f);
        }
        else
        {
            col = inSel ? theme.accent : theme.accent2.withAlpha (0.45f);
        }
        g.setColour (col);
        g.fillRect (x, y0, 1.0f, juce::jmax (1.0f, y1 - y0));
    }

    // word markers (source mode)
    if (mode == Mode::source)
    {
        const int cur = proc.getCurrentWordIndex();
        const auto& ws = proc.getWords();
        for (int i = 0; i < (int) ws.size(); ++i)
        {
            const float x = sampleToX (ws[(size_t) i].getStart());
            g.setColour (i == cur ? theme.accent : theme.textDim.withAlpha (0.6f));
            g.fillEllipse (x - 2.0f, area.getBottom() + 3.0f, 4.0f, 4.0f);
        }
    }

    // selection box
    if (showSel)
    {
        auto box = juce::Rectangle<float> (selX0, area.getY() - 6.0f, juce::jmax (2.0f, selX1 - selX0), area.getHeight() + 12.0f);
        g.setColour (theme.accent.withAlpha (0.10f));
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (theme.accent.withAlpha (0.9f));
        g.drawRoundedRectangle (box, 5.0f, 1.4f);
        for (float hx : { selX0, selX1 })
        {
            auto handle = juce::Rectangle<float> (6.0f, 18.0f).withCentre ({ hx, midY });
            g.setColour (theme.accent);
            g.fillRoundedRectangle (handle, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawRoundedRectangle (handle, 3.0f, 1.0f);
        }
    }

    // pre-roll marker in result mode (where the word starts)
    if (mode == Mode::result && proc.getResultPreRoll() > 0)
    {
        const float x = sampleToX (proc.getResultPreRoll());
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        const float dashes[] = { 3.0f, 3.0f };
        g.drawDashedLine ({ x, area.getY() - 8.0f, x, area.getBottom() + 8.0f }, dashes, 2, 1.0f);
        g.setFont (VoxLookAndFeel::font (10.0f, true, 0.1f));
        g.drawText ("WORD", juce::Rectangle<float> (x + 3.0f, area.getY() - 10.0f, 40.0f, 12.0f), juce::Justification::left);
    }

    // playhead
    double playheadSample = -1.0;
    double posSec = 0.0;
    const auto kind = proc.getPlayKind();
    if (kind == VoxProcessorBase::PlayKind::selection && mode == Mode::source)
    {
        posSec = proc.getPlayPositionSeconds();
        playheadSample = sel.getStart() + posSec * rate;
    }
    else if (kind == VoxProcessorBase::PlayKind::preview && mode == Mode::result)
    {
        posSec = proc.getPlayPositionSeconds();
        playheadSample = posSec * rate;
    }
    if (playheadSample >= 0.0 && playheadSample <= peaksNumSamples)
    {
        const float x = sampleToX (playheadSample);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillRect (x - 2.0f, area.getY() - 8.0f, 5.0f, area.getHeight() + 16.0f);
        g.setColour (juce::Colours::white);
        g.fillRect (x, area.getY() - 8.0f, 1.2f, area.getHeight() + 16.0f);
    }

    // time readout
    const double total = mode == Mode::source ? sel.getLength() / rate : peaksNumSamples / rate;
    g.setFont (VoxLookAndFeel::font (11.0f, true));
    g.setColour (theme.text.withAlpha (0.8f));
    g.drawText (VoxUI::formatTime (posSec) + " / " + VoxUI::formatTime (total),
                getLocalBounds().reduced (14, 4).removeFromTop (14), juce::Justification::topRight);
    if (showSel)
    {
        g.setColour (theme.accent.withAlpha (0.9f));
        g.setFont (VoxLookAndFeel::font (9.5f, true, 0.12f));
        g.drawText ("SELECTED", juce::Rectangle<float> (selX0 + 4.0f, area.getY() - 4.0f, 70.0f, 12.0f), juce::Justification::left);
    }
}

//==============================================================================
void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    if (mode != Mode::source || peaksNumSamples == 0) { setMouseCursor (juce::MouseCursor::NormalCursor); return; }
    const auto sel = proc.getSelection();
    const float x0 = sampleToX (sel.getStart()), x1 = sampleToX (sel.getEnd());
    if (std::abs (e.position.x - x0) < 6.0f || std::abs (e.position.x - x1) < 6.0f)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (e.position.x > x0 && e.position.x < x1)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (mode != Mode::source || peaksNumSamples == 0) return;

    const auto sel = proc.getSelection();
    dragSel = sel;
    const float x0 = sampleToX (sel.getStart()), x1 = sampleToX (sel.getEnd());
    const int s = xToSample (e.position.x);

    if (std::abs (e.position.x - x0) < 6.0f)      dragMode = DragMode::startEdge;
    else if (std::abs (e.position.x - x1) < 6.0f) dragMode = DragMode::endEdge;
    else if (e.position.x > x0 && e.position.x < x1) { dragMode = DragMode::move; dragOffset = s - sel.getStart(); }
    else { dragMode = DragMode::create; dragAnchor = s; dragSel = { s, s }; }
    isDraggingSel = true;
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (! isDraggingSel) return;
    const int s = xToSample (e.position.x);
    const int minLen = (int) (0.02 * proc.getSourceRate());
    switch (dragMode)
    {
        case DragMode::startEdge: dragSel.setStart (juce::jmin (s, dragSel.getEnd() - minLen)); break;
        case DragMode::endEdge:   dragSel.setEnd (juce::jmax (s, dragSel.getStart() + minLen)); break;
        case DragMode::move:
        {
            const int len = dragSel.getLength();
            const int start = juce::jlimit (0, peaksNumSamples - len, s - dragOffset);
            dragSel = { start, start + len };
            break;
        }
        case DragMode::create:    dragSel = { juce::jmin (s, dragAnchor), juce::jmax (s, dragAnchor) }; break;
        case DragMode::none: break;
    }
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (! isDraggingSel) return;
    isDraggingSel = false;

    if (dragMode == DragMode::create && e.getDistanceFromDragStart() < 3)
    {
        // simple click outside the selection: select the word under the mouse
        const int s = xToSample (e.position.x);
        const auto& ws = proc.getWords();
        for (int i = 0; i < (int) ws.size(); ++i)
            if (ws[(size_t) i].contains (s)) { proc.selectWord (i); break; }
    }
    else if (dragSel.getLength() > 0)
    {
        proc.setSelection (dragSel);
    }
    dragMode = DragMode::none;
    repaint();
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (mode != Mode::source) return;
    const int s = xToSample (e.position.x);
    const auto& ws = proc.getWords();
    for (int i = 0; i < (int) ws.size(); ++i)
        if (ws[(size_t) i].contains (s)) { proc.selectWord (i); proc.playSelection(); return; }
}

//==============================================================================
namespace VoxUI
{
void drawSectionTitle (juce::Graphics& g, const VoxTheme& t, juce::Rectangle<int> area, const juce::String& text)
{
    g.setFont (VoxLookAndFeel::font (11.5f, true, 0.18f));
    g.setColour (t.text.withAlpha (0.9f));
    const int tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 12;
    g.drawText (text, area.removeFromLeft (tw), juce::Justification::centredLeft);
    const auto line = area.toFloat().withSizeKeepingCentre (area.getWidth(), 2.0f);
    juce::ColourGradient grad (t.accent.withAlpha (0.8f), line.getX(), 0, t.accent.withAlpha (0.0f), line.getRight(), 0, false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (line, 1.0f);
}

void drawCard (juce::Graphics& g, const VoxTheme& t, juce::Rectangle<float> r, bool active)
{
    juce::ColourGradient bg (t.panel.withAlpha (0.9f), r.getX(), r.getY(), t.bgBottom.withAlpha (0.9f), r.getX(), r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (r, 10.0f);
    if (active)
    {
        g.setColour (t.accent.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (1.5f), 9.0f, 4.0f);
    }
    g.setColour ((active ? t.accent : t.panelEdge.brighter (0.2f)).withAlpha (active ? 0.8f : 0.8f));
    g.drawRoundedRectangle (r, 10.0f, 1.2f);
}

juce::String formatTime (double seconds)
{
    seconds = juce::jmax (0.0, seconds);
    const int mins = (int) (seconds / 60.0);
    const double secs = seconds - mins * 60.0;
    return juce::String (mins) + ":" + juce::String (secs, 2).paddedLeft ('0', 5);
}
}
