#include "VoxComponents.h"

//==============================================================================
VoxKnob::VoxKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                  const juce::String& cap, Formatter formatter, bool dark, float capSize)
    : caption (cap), format (std::move (formatter)), captionSize (capSize)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (220.0f), juce::degreesToRadians (500.0f), true);
    slider.getProperties().set ("dark", dark);
    slider.setMouseDragSensitivity (200);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
    slider.onValueChange = [this] { repaint(); };

    if (format == nullptr)
    {
        auto* param = state.getParameter (paramID);
        format = [param] (float) { return param != nullptr ? param->getCurrentValueAsText() : juce::String(); };
    }
}

void VoxKnob::paint (juce::Graphics& g)
{
    auto& lf = dynamic_cast<VoxLookAndFeel&> (getLookAndFeel());
    auto r = getLocalBounds();
    g.setColour (lf.theme.ink.withAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (VoxLookAndFeel::font (captionSize, true, 0.1f));
    g.drawText (caption, r.removeFromTop ((int) (captionSize * 1.5f)), juce::Justification::centred);
    g.setFont (VoxLookAndFeel::font (captionSize + 2.0f, true));
    g.drawText (format ((float) slider.getValue()), r.removeFromBottom ((int) (captionSize * 1.6f)), juce::Justification::centred);
}

void VoxKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop ((int) (captionSize * 1.5f));
    r.removeFromBottom ((int) (captionSize * 1.6f));
    slider.setBounds (r.reduced (0, 2));
}

//==============================================================================
VoxCombo::VoxCombo (juce::AudioProcessorValueTreeState& state, const juce::String& paramID)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        addItemList (p->choices, 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, *this);
}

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
        setState (juce::Button::buttonNormal);
        return;
    }
    juce::TextButton::mouseUp (e);
}

//==============================================================================
WaveformView::WaveformView (VoxProcessorBase& p, const VoxTheme& t) : proc (p), theme (t)
{
    startTimerHz (30);
}

void WaveformView::setMode (Mode m)
{
    if (mode != m) { mode = m; refresh(); }
}

const juce::AudioBuffer<float>& WaveformView::buffer() const
{
    return mode == Mode::source ? proc.getSource() : proc.getResult();
}

juce::Rectangle<float> WaveformView::waveArea() const
{
    auto r = getLocalBounds().toFloat().reduced (12.0f, 0.0f);
    r.removeFromTop (40.0f);
    r.removeFromBottom (38.0f);
    return r;
}

void WaveformView::layoutChips()
{
    auto b = getLocalBounds().toFloat().reduced (12.0f, 0.0f);
    auto strip = b.removeFromBottom (32.0f).withTrimmedBottom (6.0f);
    auto right = strip.removeFromRight (108.0f);
    outChip = right.removeFromRight (52.0f);
    srcChip = right.removeFromRight (52.0f);
    auto left = strip.removeFromLeft (150.0f);
    prevChip = left.removeFromLeft (24.0f);
    nextChip = left.removeFromRight (24.0f);
    wordChip = left;
}

void WaveformView::refresh()
{
    layoutChips();
    const auto& b = buffer();
    const auto area = waveArea();
    const int cols = juce::jmax (1, (int) area.getWidth());
    peaks.assign ((size_t) cols, { 0.0f, 0.0f });
    peaksNumSamples = b.getNumSamples();

    if (peaksNumSamples > 0)
    {
        for (int c = 0; c < cols; ++c)
        {
            const int s0 = (int) ((juce::int64) c * peaksNumSamples / cols);
            const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (c + 1) * peaksNumSamples / cols));
            float mn = 0.0f, mx = 0.0f;
            for (int ch = 0; ch < b.getNumChannels(); ++ch)
            {
                auto range = juce::FloatVectorOperations::findMinAndMax (b.getReadPointer (ch, s0), juce::jmin (s1, peaksNumSamples) - s0);
                mn = juce::jmin (mn, range.getStart());
                mx = juce::jmax (mx, range.getEnd());
            }
            peaks[(size_t) c] = { mn, mx };
        }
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
    return (int) (juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()) * peaksNumSamples);
}

void WaveformView::timerCallback()
{
    if (proc.getPlayKind() != VoxProcessorBase::PlayKind::none || proc.isCapturing())
        repaint();
}

//==============================================================================
static void drawChip (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool active, bool hovered, bool enabled = true)
{
    const auto light = juce::Colour (0xffe9e6e0);
    if (active)
    {
        g.setColour (light.withAlpha (0.92f));
        g.fillRoundedRectangle (r.reduced (1.0f), 4.0f);
    }
    else if (hovered && enabled)
    {
        g.setColour (light.withAlpha (0.12f));
        g.fillRoundedRectangle (r.reduced (1.0f), 4.0f);
    }
    g.setColour ((active ? juce::Colour (0xff1d1d1b) : light).withAlpha (enabled ? (active ? 1.0f : 0.75f) : 0.3f));
    g.setFont (VoxLookAndFeel::font (11.0f, true, 0.08f));
    g.drawText (text, r, juce::Justification::centred);
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme.waveBg);
    g.fillRoundedRectangle (bounds, 12.0f);

    const auto area = waveArea();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;
    const auto light = juce::Colour (0xffe9e6e0);
    const double rate = proc.getResultRate();

    if (proc.isCapturing())
    {
        const float pulse = 0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.006f);
        g.setColour (juce::Colour (0xffe5483f).withAlpha (0.5f + 0.5f * pulse));
        g.fillEllipse (area.getCentreX() - 92.0f, midY - 7.0f, 14.0f, 14.0f);
        g.setColour (light);
        g.setFont (VoxLookAndFeel::font (17.0f, true, 0.12f));
        g.drawText ("CAPTURING  " + juce::String (proc.getCapturedSeconds(), 1) + " s",
                    juce::Rectangle<float> (area.getCentreX() - 70.0f, midY - 12.0f, 260.0f, 24.0f), juce::Justification::centredLeft);
        g.setFont (VoxLookAndFeel::font (12.5f));
        g.setColour (light.withAlpha (0.6f));
        g.drawText ("Play your DAW. Capture stops when playback stops.", area.withTop (midY + 20.0f).withHeight (20.0f), juce::Justification::centred);
        return;
    }

    // ruler
    const double total = peaksNumSamples > 0 ? peaksNumSamples / rate : 3.0;
    {
        static const double steps[] = { 0.05, 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0 };
        double step = 60.0;
        for (auto s : steps)
            if (area.getWidth() * s / total >= 100.0) { step = s; break; }
        g.setFont (VoxLookAndFeel::mono (11.5f));
        for (double t = 0.0; t <= total + 1e-6; t += step)
        {
            const float x = area.getX() + (float) (t / total) * area.getWidth();
            g.setColour (light.withAlpha (0.55f));
            g.drawLine (x, 26.0f, x, 33.0f, 1.0f);
            g.setColour (light.withAlpha (0.85f));
            if (x + 30.0f < bounds.getRight())
            {
                auto label = juce::Rectangle<float> (x - 40.0f, 8.0f, 80.0f, 16.0f);
                if (label.getX() < bounds.getX() + 8.0f)
                    label.setX (bounds.getX() + 8.0f);
                g.drawText (VoxUI::formatRuler (t), label, juce::Justification::centred);
            }
        }
    }

    if (peaksNumSamples == 0)
    {
        g.setColour (light.withAlpha (0.25f));
        g.drawHorizontalLine ((int) midY, area.getX(), area.getRight());
        g.setColour (light.withAlpha (0.7f));
        g.setFont (VoxLookAndFeel::font (14.0f, true, 0.03f));
        g.drawFittedText (mode == Mode::source ? emptyText : juce::String ("No result yet"),
                          area.toNearestInt().withSizeKeepingCentre ((int) area.getWidth() - 40, 44), juce::Justification::centred, 2);
    }
    else
    {
        const auto sel = isDraggingSel ? dragSel : proc.getSelection();
        const bool showSel = mode == Mode::source && ! sel.isEmpty();
        const float selX0 = showSel ? sampleToX (sel.getStart()) : 0.0f;
        const float selX1 = showSel ? sampleToX (sel.getEnd()) : 0.0f;

        if (showSel)
        {
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (juce::Rectangle<float> (selX0, area.getY() - 4.0f, selX1 - selX0, area.getHeight() + 8.0f));
        }

        // waveform (mirrored bars)
        g.setColour (theme.waveFg);
        for (size_t c = 0; c < peaks.size(); ++c)
        {
            const float x = area.getX() + (float) c;
            const float amp = juce::jmax (-peaks[c].first, peaks[c].second);
            const float hh = juce::jmax (0.7f, amp * halfH * 0.92f);
            const bool inSel = showSel && x >= selX0 && x <= selX1;
            g.setColour (inSel ? juce::Colour (0xffe4e2dd) : theme.waveFg.withAlpha (0.85f));
            g.fillRect (x, midY - hh, 1.0f, hh * 2.0f);
        }

        // envelope curve over the result (Inhale)
        if (showEnvelope && mode == Mode::result && peaks.size() > 4)
        {
            std::vector<float> env (peaks.size());
            const int win = juce::jmax (2, (int) peaks.size() / 40);
            for (size_t c = 0; c < peaks.size(); ++c)
            {
                float m = 0.0f;
                for (int k = -win; k <= win; ++k)
                {
                    const int idx = juce::jlimit (0, (int) peaks.size() - 1, (int) c + k);
                    m = juce::jmax (m, peaks[(size_t) idx].second, -peaks[(size_t) idx].first);
                }
                env[c] = m;
            }
            // running smoothing
            for (int pass = 0; pass < 3; ++pass)
                for (size_t c = 1; c + 1 < env.size(); ++c)
                    env[c] = (env[c - 1] + env[c] * 2.0f + env[c + 1]) * 0.25f;

            juce::Path p;
            for (size_t c = 0; c < env.size(); ++c)
            {
                const float x = area.getX() + (float) c;
                const float y = midY - env[c] * halfH * 0.98f - 4.0f;
                if (c == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (light.withAlpha (0.9f));
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        }

        // where the word starts in the result
        if (mode == Mode::result && proc.getResultPreRoll() > 0 && proc.getResultPreRoll() < peaksNumSamples - 10)
        {
            const float x = sampleToX (proc.getResultPreRoll());
            const float dashes[] = { 3.0f, 3.0f };
            g.setColour (light.withAlpha (0.5f));
            g.drawDashedLine ({ x, area.getY(), x, area.getBottom() }, dashes, 2, 1.0f);
        }

        // selection edges
        if (showSel)
        {
            g.setColour (light.withAlpha (0.8f));
            for (float hx : { selX0, selX1 })
            {
                g.fillRect (hx - 0.5f, area.getY() - 4.0f, 1.0f, area.getHeight() + 8.0f);
                g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, 16.0f).withCentre ({ hx, midY }), 2.0f);
            }
        }

        // playhead
        double ph = -1.0;
        const auto kind = proc.getPlayKind();
        if (kind == VoxProcessorBase::PlayKind::selection && mode == Mode::source)
            ph = sel.getStart() + proc.getPlayPositionSeconds() * rate;
        else if (kind == VoxProcessorBase::PlayKind::preview && mode == Mode::result)
            ph = proc.getPlayPositionSeconds() * rate;
        if (ph >= 0.0 && ph <= peaksNumSamples)
        {
            g.setColour (juce::Colours::white);
            g.fillRect (sampleToX (ph) - 1.0f, area.getY() - 6.0f, 2.0f, area.getHeight() + 12.0f);
        }
    }

    // ---- bottom strip ----
    const bool has = proc.hasSource();
    if (getStepCount != nullptr && mode == Mode::source && has)
    {
        const int n = getStepCount();
        const int slots = juce::jmax (8, n);
        const float pw = juce::jmin (52.0f, (area.getWidth() - 340.0f) / (float) slots - 8.0f);
        const float pillsW = slots * (pw + 8.0f) - 8.0f;
        float x = area.getCentreX() - pillsW * 0.5f;
        const float y = getHeight() - 24.0f;
        for (int i = 0; i < slots; ++i)
        {
            g.setColour (i < n ? juce::Colours::white : light.withAlpha (0.28f));
            g.fillRoundedRectangle (x, y, pw, 10.0f, 2.0f);
            x += pw + 8.0f;
        }
    }

    if (has)
    {
        const auto& ws = proc.getWords();
        const int idx = proc.getCurrentWordIndex();
        const bool src = mode == Mode::source;
        drawChip (g, prevChip, "<", false, prevChip.contains (hover), src && ! ws.empty());
        drawChip (g, nextChip, ">", false, nextChip.contains (hover), src && ! ws.empty());
        drawChip (g, wordChip, "WORD " + (idx >= 0 ? juce::String (idx + 1) : juce::String ("-")) + "/" + juce::String ((int) ws.size()),
                  false, false, src);
        drawChip (g, srcChip, "SRC", src, srcChip.contains (hover));
        drawChip (g, outChip, "OUT", ! src, outChip.contains (hover), proc.getResult().getNumSamples() > 0);
    }
}

//==============================================================================
void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position;
    repaint();
    if (mode != Mode::source || peaksNumSamples == 0 || ! waveArea().expanded (0, 8).contains (e.position))
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }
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
    if (proc.hasSource())
    {
        if (srcChip.contains (e.position)) { setMode (Mode::source); return; }
        if (outChip.contains (e.position) && proc.getResult().getNumSamples() > 0) { setMode (Mode::result); return; }
        if (mode == Mode::source && prevChip.contains (e.position)) { proc.selectNextWord (-1); return; }
        if (mode == Mode::source && nextChip.contains (e.position)) { proc.selectNextWord (1); return; }
    }

    if (mode != Mode::source || peaksNumSamples == 0 || ! waveArea().expanded (0, 8).contains (e.position))
        return;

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
        case DragMode::create: dragSel = { juce::jmin (s, dragAnchor), juce::jmax (s, dragAnchor) }; break;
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
    if (mode != Mode::source || ! waveArea().contains (e.position)) return;
    const int s = xToSample (e.position.x);
    const auto& ws = proc.getWords();
    for (int i = 0; i < (int) ws.size(); ++i)
        if (ws[(size_t) i].contains (s)) { proc.selectWord (i); proc.playSelection(); return; }
}

//==============================================================================
namespace VoxUI
{
juce::String formatTime (double seconds)
{
    seconds = juce::jmax (0.0, seconds);
    const int mins = (int) (seconds / 60.0);
    const double secs = seconds - mins * 60.0;
    return juce::String (mins) + ":" + juce::String (secs, 2).paddedLeft ('0', 5);
}

juce::String formatRuler (double seconds)
{
    seconds = juce::jmax (0.0, seconds);
    const int mins = (int) (seconds / 60.0);
    const double secs = seconds - mins * 60.0;
    return juce::String (mins) + ":" + juce::String (secs, 3).paddedLeft ('0', 6);
}

void drawMist (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour tint)
{
    juce::Random rnd (7);
    for (int i = 0; i < 14; ++i)
    {
        const float cx = a.getX() + a.getWidth() * (0.35f + 0.65f * rnd.nextFloat());
        const float cy = a.getY() + a.getHeight() * rnd.nextFloat() * 0.9f;
        const float r = a.getHeight() * (0.25f + 0.45f * rnd.nextFloat());
        juce::ColourGradient cg (tint.withAlpha (0.10f + 0.10f * rnd.nextFloat()), cx, cy, tint.withAlpha (0.0f), cx + r, cy, true);
        g.setGradientFill (cg);
        g.fillEllipse (cx - r, cy - r * 0.6f, r * 2.0f, r * 1.2f);
    }
}

void drawCaption (juce::Graphics& g, const VoxTheme& t, juce::Rectangle<int> r, const juce::String& text, float size, juce::Justification j)
{
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (size, true, 0.1f));
    g.drawText (text, r, j);
}
}
