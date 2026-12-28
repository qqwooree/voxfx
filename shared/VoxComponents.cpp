#include "VoxComponents.h"

static const juce::Colour paper { 0xfff4f5f5 }, record { 0xffd6453b };

static const VoxTheme& themeOf (const juce::Component& c)
{
    static const auto fallback = VoxTheme::aeth();
    if (auto* lf = dynamic_cast<VoxLookAndFeel*> (&c.getLookAndFeel()))
        return lf->theme;
    return fallback;
}

static float breath() { return 0.5f + 0.5f * std::sin ((float) (juce::Time::getMillisecondCounter() % 100000) * 0.0038f); }

//==============================================================================
bool VoxFade::instant = false;

void VoxFade::to (float t)
{
    if (juce::approximatelyEqual (spring.target, t) && (running || juce::approximatelyEqual (spring.value, t)))
        return;
    spring.target = t;
    if (instant || ! comp.isShowing())
    {
        spring.snap (t);
        comp.repaint();
        return;
    }
    if (! running)
    {
        running = true;
        last = juce::Time::getMillisecondCounterHiRes();
    }
    if (vblank == nullptr)
        vblank = std::make_unique<juce::VBlankAttachment> (&comp, [this]
        {
            if (! running) return;
            const double now = juce::Time::getMillisecondCounterHiRes();
            running = spring.tick (juce::jlimit (0.001, 0.05, (now - last) * 0.001));
            last = now;
            comp.repaint();
        });
    comp.repaint();
}

void setHint (juce::Component& c, const VoxText& t)
{
    c.getProperties().set ("hintEn", juce::String::fromUTF8 (t.en));
    c.getProperties().set ("hintRu", juce::String::fromUTF8 (t.ru));
}

//==============================================================================
VoxButton::VoxButton (Style s, const VoxText& t, const juce::String& i, float textSize)
    : juce::Button ({}), style (s), text (t), icon (i), size (textSize)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTitle (t.get());
}

void VoxButton::setText (const VoxText& t, const juce::String& i)
{
    if (text.en == t.en && icon == i && label.isEmpty()) return;
    text = t;
    icon = i;
    label.clear();
    setTitle (t.get());
    repaint();
}

void VoxButton::setLabel (const juce::String& s)
{
    if (label == s) return;
    label = s;
    setTitle (s);
    repaint();
}

int VoxButton::getIdealWidth() const
{
    const auto t = (label.isNotEmpty() ? label : text.host());
    const bool quiet = style == Style::quiet || style == Style::quietOnDark;
    return juce::GlyphArrangement::getStringWidthInt (VoxLookAndFeel::font (size, true), t)
           + (icon.isNotEmpty() ? (int) size + (t.isEmpty() ? 0 : 9) : 0) + (quiet ? 22 : 40);
}

void VoxButton::paintButton (juce::Graphics& g, bool, bool down)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat().reduced (0.75f);
    const float corner = juce::jmin (12.0f, r.getHeight() * 0.5f);
    const float h = over;
    juce::Colour fg = t.ink;

    switch (style)
    {
        case Style::primary:
            g.setColour (t.ink.interpolatedWith (juce::Colour (0xff474a48), h));
            g.fillRoundedRectangle (r, corner);
            fg = paper;
            break;
        case Style::light:
            g.setColour (paper.interpolatedWith (juce::Colours::white, h));
            g.fillRoundedRectangle (r, corner);
            break;
        case Style::secondary:
            g.setColour (t.panel.interpolatedWith (juce::Colours::white, h));
            g.fillRoundedRectangle (r, corner);
            g.setColour (t.line.interpolatedWith (t.ink, h * 0.6f));
            g.drawRoundedRectangle (r, corner, 1.0f);
            break;
        case Style::quiet:
            g.setColour (t.ink.withAlpha (0.08f * h));
            g.fillRoundedRectangle (r, corner);
            fg = t.inkSoft.interpolatedWith (t.ink, h);
            break;
        case Style::outlineOnDark:
            g.setColour (paper.withAlpha (0.04f + 0.10f * h));
            g.fillRoundedRectangle (r, corner);
            g.setColour (paper.withAlpha (0.35f + 0.4f * h));
            g.drawRoundedRectangle (r, corner, 1.0f);
            fg = paper;
            break;
        case Style::quietOnDark:
            g.setColour (paper.withAlpha (0.10f * h));
            g.fillRoundedRectangle (r, corner);
            fg = paper.withAlpha (0.75f + 0.25f * h);
            break;
    }
    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.fillRoundedRectangle (r, corner);
    }
    if (! isEnabled())
        fg = fg.withMultipliedAlpha (0.45f);

    const auto str = (label.isNotEmpty() ? label : text.host());
    const auto f = VoxLookAndFeel::font (size, true);
    const float tw = str.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, str);
    const float iw = icon.isEmpty() ? 0.0f : (str.isEmpty() ? juce::jmin (20.0f, r.getHeight() * 0.5f) : size);
    const float gap = iw > 0.0f && tw > 0.0f ? 9.0f : 0.0f;
    const float x = r.getCentreX() - (iw + gap + tw) * 0.5f;
    if (iw > 0.0f)
    {
        const auto box = juce::Rectangle<float> (x, r.getCentreY() - iw * 0.5f, iw, iw);
        if (icon == "record")
        {
            g.setColour (record);
            g.fillEllipse (box.reduced (iw * 0.08f));
        }
        else
            VoxLookAndFeel::drawIcon (g, icon, box, fg);
    }
    g.setColour (fg);
    g.setFont (f);
    g.drawText (str, juce::Rectangle<float> (x + iw + gap, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
}

//==============================================================================
VoxSegments::VoxSegments (std::vector<VoxText> l, float s) : labels (std::move (l)), size (s)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

VoxSegments::VoxSegments (juce::AudioProcessorValueTreeState& state, const juce::String& id, std::vector<VoxText> l, float s)
    : VoxSegments (std::move (l), s)
{
    if (auto* p = state.getParameter (id))
    {
        attachment = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v) { setSelected (juce::roundToInt (v)); });
        attachment->sendInitialUpdate();
    }
}

void VoxSegments::setSelected (int i)
{
    selected = juce::jlimit (0, (int) labels.size() - 1, i);
    marker.to ((float) selected);
}

int VoxSegments::indexAt (float x) const
{
    return juce::jlimit (0, (int) labels.size() - 1, (int) (x / juce::jmax (1.0f, (float) getWidth()) * (float) labels.size()));
}

void VoxSegments::mouseDown (const juce::MouseEvent& e)
{
    const int i = indexAt (e.position.x);
    setSelected (i);
    if (attachment != nullptr)
        attachment->setValueAsCompleteGesture ((float) i);
    if (onSelect != nullptr)
        onSelect (i);
}

void VoxSegments::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat();
    const float corner = juce::jmin (11.0f, r.getHeight() * 0.5f);
    g.setColour (t.ink.withAlpha (0.075f));
    g.fillRoundedRectangle (r, corner);

    const float w = r.getWidth() / (float) labels.size();
    const auto pill = juce::Rectangle<float> (w * (float) marker, 0.0f, w, r.getHeight()).reduced (3.0f);
    g.setColour (t.ink);
    g.fillRoundedRectangle (pill, corner - 2.5f);

    g.setFont (VoxLookAndFeel::font (size, true));
    for (int i = 0; i < (int) labels.size(); ++i)
    {
        const float near = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) marker - (float) i));
        g.setColour (t.inkSoft.interpolatedWith (t.ink, i == hover ? 1.0f : 0.0f).interpolatedWith (paper, near));
        g.drawFittedText (labels[(size_t) i].get(), juce::Rectangle<float> (w * (float) i, 0.0f, w, r.getHeight()).reduced (4.0f, 0.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.85f);
    }
}

//==============================================================================
VoxKnob::VoxKnob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const VoxText& cap, const VoxText& hint) : caption (cap)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (220.0f), juce::degreesToRadians (500.0f), true);
    slider.setMouseDragSensitivity (200);
    slider.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
    slider.onValueChange = [this] { repaint(); };
    slider.onDragEnd = [this] { if (onRelease != nullptr) onRelease(); };
    setHint (*this, hint);

    auto* param = state.getParameter (id);
    valueText = [param] { return param != nullptr ? param->getCurrentValueAsText() : juce::String(); };
}

void VoxKnob::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds();
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (13.0f, true));
    g.drawFittedText (caption.get(), r.removeFromTop (18), juce::Justification::centred, 1, 0.8f);
    g.setColour (t.inkSoft);
    g.setFont (VoxLookAndFeel::font (13.0f));
    g.drawText (valueText(), r.removeFromBottom (18), juce::Justification::centred);
}

void VoxKnob::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (18).withTrimmedBottom (18).reduced (0, 2)); }

VoxSwitch::VoxSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *this);
}

//==============================================================================
void StyleCard::setState (bool s, bool m)
{
    if (selected == s && modified == m) return;
    selected = s;
    modified = m;
    on.to (s ? 1.0f : 0.0f);
    repaint();
}

void StyleCard::mouseUp (const juce::MouseEvent& e)
{
    if (isEnabled() && contains (e.getPosition()) && onClick != nullptr)
        onClick();
}

void StyleCard::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const float a = on, h = over;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (t.panel.interpolatedWith (juce::Colours::white, h).interpolatedWith (t.ink, a));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (t.line.interpolatedWith (t.ink, juce::jmax (h * 0.5f, a)));
    g.drawRoundedRectangle (r, 12.0f, 1.0f);

    const auto fg = t.ink.interpolatedWith (paper, a);
    auto inner = r.reduced (14.0f, 11.0f);
    if (drawPicture != nullptr)
        drawPicture (g, inner.removeFromTop (28.0f), fg.withAlpha (0.55f + 0.45f * juce::jmax (a, h)));
    auto texts = inner.removeFromBottom (36.0f);
    auto line = texts.removeFromTop (19.0f);
    g.setColour (fg);
    g.setFont (VoxLookAndFeel::font (15.0f, true));
    g.drawText (title.get(), line, juce::Justification::centredLeft);
    if (selected && modified)
    {
        static const VoxText changed { "changed", "изменён" };
        g.setFont (VoxLookAndFeel::font (11.5f));
        g.setColour (fg.withAlpha (0.65f));
        g.drawText (changed.get(), line, juce::Justification::centredRight);
    }
    g.setColour (fg.withAlpha (0.72f));
    g.setFont (VoxLookAndFeel::font (12.5f));
    g.drawFittedText (text.get(), texts.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
}

//==============================================================================
StepBar::StepBar (std::vector<VoxText> n) : names (std::move (n)) { setInterceptsMouseClicks (false, false); }

void StepBar::setCurrent (int i)
{
    if (current == i) return;
    current = i;
    pos.to ((float) i);
}

void StepBar::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const float d = 26.0f, cy = (float) getHeight() * 0.5f;
    const auto f = VoxLookAndFeel::font (14.5f, true);
    float widths = 0.0f;
    std::vector<float> w;
    for (auto& n : names)
    {
        w.push_back (d + 9.0f + juce::GlyphArrangement::getStringWidth (f, n.get()));
        widths += w.back();
    }
    const float gap = ((float) getWidth() - widths) / (float) juce::jmax (1, (int) names.size() - 1);

    float x = 0.0f;
    g.setFont (f);
    for (int i = 0; i < (int) names.size(); ++i)
    {
        const float done = juce::jlimit (0.0f, 1.0f, (float) pos - (float) i);
        const float now = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) pos - (float) i));
        const auto circle = juce::Rectangle<float> (x, cy - d * 0.5f, d, d).reduced (1.0f);

        g.setColour (t.ink.withAlpha (now));
        g.fillEllipse (circle);
        g.setColour (t.ink.withAlpha (0.28f + 0.5f * juce::jmax (now, done)));
        g.drawEllipse (circle, 1.3f);
        if (i < current)
        {
            juce::Path tick;
            const auto c = circle.getCentre();
            tick.startNewSubPath (c.x - 4.8f, c.y + 0.2f);
            tick.lineTo (c.x - 1.3f, c.y + 3.7f);
            tick.lineTo (c.x + 5.0f, c.y - 3.6f);
            g.setColour (t.ink.withAlpha (juce::jmax (0.3f, done)));
            g.strokePath (tick, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour (t.inkSoft.interpolatedWith (paper, now));
            g.drawText (juce::String (i + 1), circle, juce::Justification::centred, false);
        }
        g.setColour (t.ink.withAlpha (0.5f + 0.5f * now));
        g.drawText (names[(size_t) i].get(), juce::Rectangle<float> (x + d + 9.0f, 0.0f, w[(size_t) i], (float) getHeight()), juce::Justification::centredLeft, false);

        if (i + 1 < (int) names.size())
        {
            const float x0 = x + w[(size_t) i] + 12.0f, x1 = x + w[(size_t) i] + gap - 12.0f;
            g.setColour (t.ink.withAlpha (0.16f));
            g.fillRect (x0, cy - 0.75f, x1 - x0, 1.5f);
            g.setColour (t.ink.withAlpha (0.7f));
            g.fillRect (x0, cy - 0.75f, (x1 - x0) * done, 1.5f);
        }
        x += w[(size_t) i] + gap;
    }
}

//==============================================================================
VocalView::VocalView (VoxProcessorBase& p) : proc (p) { startTimerHz (30); }

juce::Rectangle<float> VocalView::area() const
{
    auto r = getLocalBounds().toFloat().reduced (16.0f, 0.0f);
    r.removeFromTop (38.0f);
    r.removeFromBottom (hasMap() ? 30.0f : 14.0f);
    return r;
}

juce::Rectangle<float> VocalView::mapArea() const
{
    return getLocalBounds().toFloat().reduced (16.0f, 0.0f).removeFromBottom (24.0f).withTrimmedBottom (10.0f);
}

void VocalView::refresh()
{
    const auto& b = proc.getSource();
    const void* data = b.getNumSamples() > 0 ? b.getReadPointer (0) : nullptr;
    if (data != lastBuffer || total != b.getNumSamples())
    {
        lastBuffer = data;
        total = b.getNumSamples();
        peaks.assign ((size_t) (total / 128 + 1), 0.0f);
        float top = 1.0e-5f;
        for (size_t i = 0; i < peaks.size(); ++i)
        {
            const int s = (int) i * 128, n = juce::jmin (128, total - s);
            if (n > 0) peaks[i] = b.getMagnitude (s, n);
            top = juce::jmax (top, peaks[i]);
        }
        for (auto& v : peaks) v /= top;
        viewLength = juce::jmin ((double) total, proc.getSourceRate() * 8.0);   // longer recordings scroll
        view.snap (0.0f);
        hover = -1;
        lastSelection = {};
    }
    const auto sel = proc.getSelection();
    if (sel != lastSelection && total > 0)
    {
        lastSelection = sel;
        const double v0 = (double) view.target() * total;
        if (sel.getStart() < v0 || sel.getEnd() > v0 + viewLength)
            setViewStart (sel.getStart() - viewLength * 0.3, true);
    }
    repaint();
}

void VocalView::setViewStart (double s, bool glide)
{
    if (total <= 0) return;
    const float v = (float) (juce::jlimit (0.0, juce::jmax (0.0, total - viewLength), s) / total);
    if (glide) view.to (v); else { view.snap (v); repaint(); }
}

double VocalView::toX (double s) const
{
    const auto a = area();
    return a.getX() + (s - (double) (float) view * total) / viewLength * a.getWidth();
}

int VocalView::toSample (float x) const
{
    const auto a = area();
    return juce::jlimit (0, total, (int) ((double) (float) view * total + (x - a.getX()) / a.getWidth() * viewLength));
}

int VocalView::wordAt (float x) const
{
    const int s = toSample (x);
    const auto& ws = proc.getWords();
    for (int i = 0; i < (int) ws.size(); ++i)
        if (ws[(size_t) i].contains (s)) return i;
    return -1;
}

juce::Point<int> VocalView::getWordCentre (int i) const
{
    const auto w = proc.getWords()[(size_t) i];
    return { juce::roundToInt (toX (0.5 * (w.getStart() + w.getEnd()))), (int) area().getCentreY() };
}

void VocalView::timerCallback()
{
    if (proc.isCapturing())
    {
        if (proc.getCapturedSeconds() <= 0.0) meter.clear();
        else meter.push_back (proc.takeCapturePeak());
        repaint();
    }
    else if (proc.getPlayKind() == VoxProcessorBase::PlayKind::selection || (highlightWords && isShowing()))
        repaint();
}

void VocalView::paintCapture (juce::Graphics& g)
{
    const double secs = proc.getCapturedSeconds();
    const auto r = getLocalBounds().toFloat();
    const float cy = r.getCentreY() - 12.0f;
    if (secs <= 0.0)
    {
        static const VoxText wait { "Waiting for Play", "Жду Play" };
        const float b = breath();
        g.setColour (record.withAlpha (0.10f + 0.14f * b));
        g.fillEllipse (juce::Rectangle<float> (46.0f + 10.0f * b, 46.0f + 10.0f * b).withCentre ({ r.getCentreX(), cy - 16.0f }));
        g.setColour (record);
        g.fillEllipse (juce::Rectangle<float> (22.0f, 22.0f).withCentre ({ r.getCentreX(), cy - 16.0f }));
        g.setColour (paper);
        g.setFont (VoxLookAndFeel::font (17.0f, true));
        g.drawText (wait.get(), r.withY (cy + 18.0f).withHeight (24.0f), juce::Justification::centred);
        return;
    }
    // loudness of what is being recorded, newest at the right
    const auto a = r.reduced (24.0f, 0.0f).withY (34.0f).withHeight (66.0f);
    const float step = 5.0f;
    float x = a.getRight() - 3.0f;
    for (size_t i = meter.size(); i-- > 0 && x > a.getX(); x -= step)
    {
        const float h = juce::jmax (3.0f, std::sqrt (juce::jmin (1.0f, meter[i])) * a.getHeight());
        g.setColour (paper.withAlpha (0.25f + 0.65f * (x - a.getX()) / a.getWidth()));
        g.fillRoundedRectangle (x, a.getCentreY() - h * 0.5f, 3.0f, h, 1.5f);
    }
    static const VoxText rec { "Recording", "Запись" };
    g.setColour (record.withAlpha (0.55f + 0.45f * breath()));
    g.fillEllipse (24.0f, 14.0f, 11.0f, 11.0f);
    g.setColour (paper);
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    g.drawText (rec.get() + "  " + juce::String (secs, 1) + (VoxSettings::russian() ? juce::String::fromUTF8 (" с") : juce::String (" s")),
                44, 9, 240, 21, juce::Justification::centredLeft);
}

void VocalView::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto full = getLocalBounds().toFloat();
    g.setColour (t.waveBg);
    g.fillRoundedRectangle (full, 16.0f);

    if (proc.isCapturing()) { paintCapture (g); return; }
    if (total == 0) return;

    static const VoxText cap { "Your vocal", "Твой вокал" };
    g.setColour (paper.withAlpha (0.75f));
    g.setFont (VoxLookAndFeel::font (13.0f, true));
    g.drawText (cap.get(), 18, 10, 300, 20, juce::Justification::centredLeft);

    const auto a = area();
    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f;
    const auto sel = drag == Drag::start || drag == Drag::end || drag == Drag::create ? dragSel : proc.getSelection();
    const float pulse = highlightWords ? breath() : 0.0f;

    g.saveState();
    g.reduceClipRegion (a.expanded (6.0f, 6.0f).toNearestInt());

    // words
    const auto& ws = proc.getWords();
    for (int i = 0; i < (int) ws.size(); ++i)
    {
        const auto w = ws[(size_t) i];
        if (w == sel && ! highlightWords) continue;
        const float x0 = (float) toX (w.getStart()), x1 = (float) toX (w.getEnd());
        if (x1 < a.getX() - 8.0f || x0 > a.getRight() + 8.0f) continue;
        g.setColour (paper.withAlpha (i == hover ? 0.30f : 0.09f + 0.09f * pulse));
        g.fillRoundedRectangle (juce::Rectangle<float> (x0, a.getY(), juce::jmax (3.0f, x1 - x0), a.getHeight()).reduced (1.0f, 0.0f), 7.0f);
    }

    const bool showSel = ! sel.isEmpty() && (! highlightWords || drag == Drag::create);
    const float sx0 = (float) toX (sel.getStart()), sx1 = (float) toX (sel.getEnd());
    if (showSel)
    {
        g.setColour (paper);
        g.fillRoundedRectangle (sx0, a.getY() - 3.0f, juce::jmax (2.0f, sx1 - sx0), a.getHeight() + 6.0f, 7.0f);
    }

    // waveform: 2 px bars
    const double perPx = viewLength / a.getWidth();
    for (float x = a.getX(); x < a.getRight(); x += 3.0f)
    {
        const double s0 = (double) (float) view * total + (x - a.getX()) * perPx;
        float m = 0.0f;
        for (int i = juce::jmax (0, (int) (s0 / 128.0)), e = (int) ((s0 + 3.0 * perPx) / 128.0); i <= e && i < (int) peaks.size(); ++i)
            m = juce::jmax (m, peaks[(size_t) i]);
        const float hh = juce::jmax (1.0f, std::pow (m, 0.8f) * half * 0.86f);
        const bool in = showSel && x + 1.0f >= sx0 && x + 1.0f <= sx1;
        g.setColour (in ? t.ink : paper.withAlpha (0.78f));
        g.fillRoundedRectangle (x, mid - hh, 2.0f, hh * 2.0f, 1.0f);
    }

    // grips
    if (showSel && ! highlightWords)
    {
        for (float x : { sx0, sx1 })
        {
            g.setColour (paper);
            g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 24.0f).withCentre ({ x, mid }), 4.0f);
            g.setColour (t.ink.withAlpha (0.7f));
            g.fillRect (x - 0.75f, mid - 6.0f, 1.5f, 12.0f);
        }
    }

    if (proc.getPlayKind() == VoxProcessorBase::PlayKind::selection)
    {
        const float x = (float) toX (proc.getSelection().getStart() + proc.getPlayPositionSeconds() * proc.getSourceRate());
        g.setColour (record);
        g.fillRect (x - 1.0f, a.getY() - 3.0f, 2.0f, a.getHeight() + 6.0f);
    }
    g.restoreState();

    if (hasMap())
    {
        const auto m = mapArea();
        g.setColour (paper.withAlpha (0.08f));
        g.fillRoundedRectangle (m, 5.0f);
        for (float x = m.getX() + 3.0f; x < m.getRight() - 3.0f; x += 3.0f)
        {
            const auto i = (size_t) juce::jlimit (0.0f, (float) peaks.size() - 1.0f, (x - m.getX()) / m.getWidth() * (float) peaks.size());
            const float hh = juce::jmax (0.75f, peaks[i] * m.getHeight() * 0.42f);
            g.setColour (paper.withAlpha (0.4f));
            g.fillRect (x, m.getCentreY() - hh, 2.0f, hh * 2.0f);
        }
        const auto win = juce::Rectangle<float> (m.getX() + (float) view * m.getWidth(), m.getY(), (float) (viewLength / total) * m.getWidth(), m.getHeight());
        g.setColour (paper.withAlpha (0.16f));
        g.fillRoundedRectangle (win, 5.0f);
        g.setColour (paper.withAlpha (0.7f));
        g.drawRoundedRectangle (win.reduced (0.5f), 5.0f, 1.0f);
    }
}

void VocalView::mouseMove (const juce::MouseEvent& e)
{
    if (total == 0 || proc.isCapturing()) { setMouseCursor (juce::MouseCursor::NormalCursor); return; }
    if (hasMap() && mapArea().expanded (0.0f, 4.0f).contains (e.position))
    {
        hover = -1;
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        repaint();
        return;
    }
    const auto sel = proc.getSelection();
    const bool edge = ! highlightWords && (std::abs (e.position.x - (float) toX (sel.getStart())) < 7.0f || std::abs (e.position.x - (float) toX (sel.getEnd())) < 7.0f);
    const int w = area().expanded (0.0f, 6.0f).contains (e.position) ? wordAt (e.position.x) : -1;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : w >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (hover != w) { hover = w; repaint(); }
}

void VocalView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (total == 0 || proc.isCapturing()) return;
    if (hasMap() && mapArea().expanded (0.0f, 4.0f).contains (e.position))
    {
        const auto m = mapArea();
        const double s = (e.position.x - m.getX()) / m.getWidth() * total, v0 = (double) (float) view * total;
        mapGrab = s >= v0 && s <= v0 + viewLength ? s - v0 : viewLength * 0.5;
        drag = Drag::map;
        setViewStart (s - mapGrab, false);
        return;
    }
    if (! area().expanded (0.0f, 6.0f).contains (e.position)) return;

    dragSel = proc.getSelection();
    anchor = toSample (e.position.x);
    if (! highlightWords && std::abs (e.position.x - (float) toX (dragSel.getStart())) < 7.0f)    drag = Drag::start;
    else if (! highlightWords && std::abs (e.position.x - (float) toX (dragSel.getEnd())) < 7.0f) drag = Drag::end;
    else drag = Drag::press;
}

void VocalView::mouseDrag (const juce::MouseEvent& e)
{
    const int s = toSample (e.position.x), least = (int) (0.02 * proc.getSourceRate());
    if (drag == Drag::press && e.getDistanceFromDragStart() > 5) drag = Drag::create;
    switch (drag)
    {
        case Drag::start:  dragSel.setStart (juce::jmin (s, dragSel.getEnd() - least)); break;
        case Drag::end:    dragSel.setEnd (juce::jmax (s, dragSel.getStart() + least)); break;
        case Drag::create: dragSel = { juce::jmin (s, anchor), juce::jmax (s, anchor) }; break;
        case Drag::map:
        {
            const auto m = mapArea();
            setViewStart ((e.position.x - m.getX()) / m.getWidth() * total - mapGrab, false);
            break;
        }
        case Drag::press:
        case Drag::none: break;
    }
    repaint();
}

void VocalView::mouseUp (const juce::MouseEvent& e)
{
    const auto d = drag;
    drag = Drag::none;
    bool picked = false;
    if (d == Drag::press)
    {
        const int w = wordAt (e.position.x);
        if (w >= 0) { proc.selectWord (w); picked = true; }
    }
    else if ((d == Drag::create && dragSel.getLength() > (int) (0.02 * proc.getSourceRate())) || ((d == Drag::start || d == Drag::end) && dragSel != proc.getSelection()))
    {
        proc.setSelection (dragSel);
        picked = true;
    }
    repaint();
    if (picked && onWordPicked != nullptr)
        onWordPicked();
}

void VocalView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (total == 0 || proc.isCapturing()) return;
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const int s = toSample (e.position.x);
        const double k = (e.position.x - area().getX()) / area().getWidth();
        viewLength = juce::jlimit (juce::jmin ((double) total, proc.getSourceRate()), (double) total, viewLength * std::pow (2.0, -(double) w.deltaY));
        setViewStart (s - k * viewLength, false);
        repaint();
        return;
    }
    const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : -w.deltaY;
    setViewStart ((double) view.target() * total + d * viewLength * 0.8, true);
}

//==============================================================================
ResultClip::ResultClip (VoxProcessorBase& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    startTimerHz (30);
}

juce::Rectangle<float> ResultClip::wave() const
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    r.removeFromTop (27.0f);
    return r.reduced (14.0f, 0.0f).withTrimmedBottom (21.0f);
}

void ResultClip::refresh()
{
    const auto& b = proc.getPreview();
    const int n = b.getNumSamples(), cols = juce::jmax (1, (int) (wave().getWidth() / 3.0f));
    peaks.assign ((size_t) cols, 0.0f);
    float top = 1.0e-5f;
    for (int c = 0; c < cols && n > 0; ++c)
    {
        const int s = (int) ((juce::int64) c * n / cols), e = (int) ((juce::int64) (c + 1) * n / cols);
        peaks[(size_t) c] = b.getMagnitude (s, juce::jmax (1, juce::jmin (e, n) - s));
        top = juce::jmax (top, peaks[(size_t) c]);
    }
    for (auto& v : peaks) v /= top;
    markers = getMarkers != nullptr && n > 0 ? getMarkers() : std::vector<Marker>();
    repaint();
}

void ResultClip::setReady (bool r, bool f)
{
    if (ready != r || focus != f)
    {
        ready = r;
        focus = f;
        glow.to (f ? 1.0f : 0.0f);
        setMouseCursor (r ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ResultClip::timerCallback()
{
    if (ready && (proc.getPlayKind() == VoxProcessorBase::PlayKind::preview || (focus && isShowing())))
        repaint();
}

void ResultClip::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    if (! ready)
    {
        juce::Path outline, dashed;
        outline.addRoundedRectangle (r, 12.0f);
        const float dashes[] = { 5.0f, 5.0f };
        juce::PathStrokeType (1.3f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (t.ink.withAlpha (0.25f));
        g.fillPath (dashed);
        static const VoxText none { "Your finished clip will appear here", "Здесь появится готовый клип" };
        g.setColour (t.inkSoft.withAlpha (0.85f));
        g.setFont (VoxLookAndFeel::font (14.0f));
        g.drawText (none.get(), r, juce::Justification::centred);
        return;
    }

    const float h = over, f = glow;
    if (f > 0.01f)
    {
        g.setColour (t.ink.withAlpha (f * (0.06f + 0.10f * breath())));
        g.fillRoundedRectangle (r.expanded (1.5f), 13.0f);
    }
    const auto body = r.reduced (f * 2.5f);
    g.setColour (t.panel.interpolatedWith (juce::Colours::white, juce::jmax (h, f)));
    g.fillRoundedRectangle (body, 11.0f);
    g.setColour (t.line.interpolatedWith (t.ink, juce::jmax (h * 0.6f, f)));
    g.drawRoundedRectangle (body, 11.0f, 1.0f + f * 0.6f);

    static const VoxText name { "Finished clip", "Готовый клип" }, take { "Drag into the playlist", "Тащи в плейлист" };
    auto head = body.withHeight (27.0f).reduced (14.0f, 0.0f).translated (0.0f, 1.0f);
    for (int i = 0; i < 6; ++i)   // grip
    {
        g.setColour (t.ink.withAlpha (0.35f + 0.5f * juce::jmax (h, f)));
        g.fillEllipse (head.getX() + (float) (i % 2) * 5.0f, head.getCentreY() - 6.5f + (float) (i / 2) * 5.0f, 2.6f, 2.6f);
    }
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (13.0f, true));
    g.drawText (name.get(), head.withTrimmedLeft (17.0f), juce::Justification::centredLeft);
    const auto hf = VoxLookAndFeel::font (13.0f, true);
    const float tw = juce::GlyphArrangement::getStringWidth (hf, take.get());
    g.setColour (t.ink.withAlpha (0.6f + 0.4f * juce::jmax (h, f)));
    g.drawText (take.get(), head, juce::Justification::centredRight);
    VoxLookAndFeel::drawIcon (g, "download", juce::Rectangle<float> (head.getRight() - tw - 21.0f, head.getCentreY() - 7.0f, 14.0f, 14.0f),
                              t.ink.withAlpha (0.6f + 0.4f * juce::jmax (h, f)));

    const auto w = wave();
    const int n = juce::jmax (1, proc.getPreview().getNumSamples());
    const double inClip = proc.getResult().getNumSamples() / (double) n;   // the rest is only heard, not exported
    const double play = proc.getPlayKind() == VoxProcessorBase::PlayKind::preview ? proc.getPlayPositionSeconds() * proc.getResultRate() / n : -1.0;
    for (size_t c = 0; c < peaks.size(); ++c)
    {
        const double at = ((double) c + 0.5) / (double) peaks.size();
        const float hh = juce::jmax (1.0f, std::pow (peaks[c], 0.8f) * w.getHeight() * 0.47f);
        g.setColour (t.ink.withAlpha (at > inClip ? 0.22f : play >= 0.0 && at > play ? 0.42f : 0.88f));
        g.fillRoundedRectangle (w.getX() + (float) c * 3.0f, w.getCentreY() - hh, 2.0f, hh * 2.0f, 1.0f);
    }

    g.setFont (VoxLookAndFeel::font (12.0f, true));
    float freeFrom = 0.0f;
    for (auto& m : markers)
    {
        const float x = w.getX() + (float) m.sample / (float) n * w.getWidth();
        g.setColour (t.ink.withAlpha (0.35f));
        g.fillRect (x, w.getBottom() + 3.0f, 1.0f, 13.0f);
        const float lw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), m.label) + 8.0f;
        if (x < freeFrom) continue;
        g.setColour (t.inkSoft);
        const float tx = juce::jmin (x + 5.0f, body.getRight() - lw - 2.0f);   // never past the edge
        g.drawText (m.label, juce::Rectangle<float> (tx, w.getBottom() + 2.0f, lw + 4.0f, 15.0f), juce::Justification::centredLeft, false);
        freeFrom = x + lw;
    }
}

void ResultClip::mouseDrag (const juce::MouseEvent& e)
{
    if (! ready || dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto file = proc.exportResult();
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

void ResultClip::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging && ready && contains (e.getPosition()) && onClick != nullptr)
        onClick();
    dragging = false;
}

//==============================================================================
void VoxPage::add (Group group)
{
    for (auto* k : group.knobs)
    {
        addAndMakeVisible (k);
        k->onRelease = [this] { changed(); };
    }
    if (auto* s = group.onOff)
    {
        addAndMakeVisible (s);
        s->onClick = [this] { changed(); };
        auto dim = [this, s, knobs = group.knobs]
        {
            for (auto* k : knobs) k->setAlpha (s->getToggleState() ? 1.0f : 0.4f);
            repaint();
        };
        s->onStateChange = dim;
        dim();
    }
    groups.push_back (std::move (group));
}

void VoxPage::resized()
{
    auto r = getLocalBounds();
    const int gap = 10;
    float weights = 0.0f;
    for (auto& g : groups) weights += g.weight;
    const float unit = (float) (r.getWidth() - gap * ((int) groups.size() - 1)) / weights;
    for (int i = 0; i < (int) groups.size(); ++i)
    {
        auto& g = groups[(size_t) i];
        g.bounds = i + 1 < (int) groups.size() ? r.removeFromLeft (juce::roundToInt (unit * g.weight)) : r;
        r.removeFromLeft (gap);
        auto in = g.bounds.reduced (16, 12);
        if (g.onOff != nullptr)
            g.onOff->setBounds (in.withHeight (24).removeFromRight (44));
        if (g.title.en[0] != 0) in.removeFromTop (44);
        in = layoutGroup (i, in);
        const int n = (int) g.knobs.size();
        for (int k = 0; k < n; ++k)
            g.knobs[(size_t) k]->setBounds (in.removeFromLeft (in.getWidth() / (n - k)).withSizeKeepingCentre (juce::jmin (100, g.bounds.getWidth() / juce::jmax (1, n)), juce::jmin (118, in.getHeight())));
    }
}

void VoxPage::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    for (auto& group : groups)
    {
        const auto r = group.bounds.toFloat().reduced (0.75f);
        g.setColour (t.panel);
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (t.line);
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
        if (group.title.en[0] == 0) continue;
        auto in = group.bounds.reduced (16, 12);
        g.setColour (t.ink);
        g.setFont (VoxLookAndFeel::font (15.0f, true));
        g.drawText (group.title.get(), in.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (t.inkSoft);
        g.setFont (VoxLookAndFeel::font (12.5f));
        g.drawFittedText (group.text.get(), in.removeFromTop (18), juce::Justification::centredLeft, 1, 0.85f);
    }
}

//==============================================================================
HelpSheet::HelpSheet (std::vector<std::pair<VoxText, VoxText>> l)
    : close (VoxButton::Style::primary, { "Got it", "Понятно" }), lines (std::move (l))
{
    addAndMakeVisible (close);
    close.onClick = [this] { setVisible (false); };
}

juce::Rectangle<int> HelpSheet::sheet() const
{
    return getLocalBounds().withSizeKeepingCentre (600, 150 + (int) lines.size() * 78);
}

void HelpSheet::resized()
{
    auto s = sheet();
    close.setBounds (s.removeFromBottom (68).withSizeKeepingCentre (160, 42).translated (0, -8));
}

void HelpSheet::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    g.fillAll (juce::Colour (0xff1c1d1c).withAlpha (0.45f));
    auto s = sheet();
    juce::Path p;
    p.addRoundedRectangle (s.toFloat(), 20.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 30, { 0, 12 }).drawForPath (g, p);
    g.setColour (t.panel);
    g.fillPath (p);

    static const VoxText head { "How it works", "Как это работает" };
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::display (26.0f));
    g.drawText (head.get(), s.removeFromTop (74).reduced (32, 0).translated (0, 8), juce::Justification::centredLeft);
    int i = 1;
    for (auto& [title, text] : lines)
    {
        auto row = s.removeFromTop (78).reduced (32, 0);
        const auto c = row.removeFromLeft (30).toFloat().withHeight (30.0f);
        g.setColour (t.ink);
        g.fillEllipse (c);
        g.setColour (t.panel);
        g.setFont (VoxLookAndFeel::font (15.0f, true));
        g.drawText (juce::String (i++), c, juce::Justification::centred);
        row.removeFromLeft (14);
        g.setColour (t.ink);
        g.setFont (VoxLookAndFeel::font (16.0f, true));
        g.drawText (title.host(), row.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (t.inkSoft);
        g.setFont (VoxLookAndFeel::font (14.0f));
        g.drawFittedText (text.host(), row.removeFromTop (40), juce::Justification::topLeft, 2, 0.95f);
    }
}
