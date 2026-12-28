#include "Widgets.h"

using namespace AethColours;

static constexpr float pi = juce::MathConstants<float>::pi;

//==============================================================================
void RollText::setText (const juce::String& t, bool roll)
{
    if (t == text) return;
    if (roll && isShowing() && text.isNotEmpty())
    {
        old = text;
        v.value = v.velocity = 0.0f;
        v.target = 1.0f;
        kick();
    }
    text = t;
    repaint();
}

void RollText::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float x = Ease::clamp01 (v.value), d = r.getHeight() * 0.6f;
    g.setFont (font);
    if (x < 0.999f)
    {
        g.setColour (colour.withMultipliedAlpha (Ease::clamp01 (1.0f - x * 2.0f)));
        g.drawText (old, r.translated (0.0f, -d * x), juce::Justification::centredLeft, true);
    }
    g.setColour (colour.withMultipliedAlpha (Ease::clamp01 (x * 1.6f - 0.6f)));
    g.drawText (text, r.translated (0.0f, d * (1.0f - x)), juce::Justification::centredLeft, true);
}

//==============================================================================
PillMenu::PillMenu (float f, int w, float c)
    : Animated (static_cast<juce::Component&> (*this)), fontSize (f), corner (c), weight (w)
{
    setInterceptsMouseClicks (false, true);
}

void PillMenu::addItem (const juce::String& text, const juce::String& icon)
{
    auto* i = items.add (new Item (*this, text));
    i->icon = icon;
    const int n = items.size() - 1;
    i->onClick = [this, n] { if (onSelect) onSelect (n); };
    addAndMakeVisible (i);
}

void PillMenu::setItemBounds (int i, juce::Rectangle<int> rect)
{
    if (items[i]->getBounds() == rect) return;
    items[i]->setBounds (rect);
    if (i == selected) aim (true);
    repaint();
}

void PillMenu::setSelected (int i)
{
    if (i == selected) return;
    selected = i;
    for (int k = 0; k < items.size(); ++k)
        items[k]->setToggleState (k == i, juce::dontSendNotification);
    aim (! isShowing());
}

void PillMenu::aim (bool jump)
{
    const auto q = items[selected]->getBounds().toFloat();
    // the edge in front hurries, the one behind follows: the pill stretches like a drop
    const bool right = q.getX() > l.target, down = q.getY() > t.target;
    const float fast = 21.0f, slow = 14.5f;
    l.omega = right ? slow : fast;  r.omega = right ? fast : slow;
    t.omega = down ? slow : fast;   b.omega = down ? fast : slow;
    l.target = q.getX(); t.target = q.getY(); r.target = q.getRight(); b.target = q.getBottom();
    if (jump)
    {
        for (auto* s : { &l, &t, &r, &b }) s->snap (s->target);
        repaint();
    }
    else
        kick();
}

void PillMenu::setBadge (int i, int n)
{
    if (items[i]->badge == n) return;
    items[i]->badge = n;
    repaint();
}

void PillMenu::setTrailing (int i, const juce::String& s) { items[i]->trailing = s; repaint(); }

int PillMenu::idealWidth (int i) const
{
    const auto f = AethFonts::body (fontSize, weight);
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, items[i]->getName())) + 36 + (items[i]->badge > 0 ? 24 : 0);
}

bool PillMenu::animate (double dt)
{
    const juce::Rectangle<float> before (l.value, t.value, r.value - l.value, b.value - t.value);
    bool moving = false, busy = false;
    for (auto* s : { &l, &t, &r, &b }) moving = s->tick (dt) || moving;
    for (auto* i : items)
        if (i->hover.value != i->hover.target || i->hover.velocity != 0.0f)
        {
            busy = i->hover.tick (dt) || busy;
            repaint (i->getBounds().expanded (2));
        }
    const juce::Rectangle<float> now (l.value, t.value, r.value - l.value, b.value - t.value);
    if (now != before) repaint (before.getUnion (now).getSmallestIntegerContainer().expanded (2));
    return moving || busy;
}

void PillMenu::drawItem (juce::Graphics& g, const Item& i, juce::Colour main, juce::Colour quiet, juce::Colour badgeFill, juce::Colour badgeText) const
{
    auto q = i.getBounds().toFloat();
    const auto f = AethFonts::body (fontSize, weight);
    if (i.icon.isNotEmpty())
    {
        drawAethIcon (g, i.icon, juce::Rectangle<float> (26.0f, 26.0f).withCentre ({ q.getX() + 28.0f, q.getCentreY() }), main, i.hover.value, 1.55f);
        q.removeFromLeft (60.0f);
    }
    else
        q.removeFromLeft (18.0f);
    g.setColour (main);
    g.setFont (f);
    g.drawText (i.getName(), q, juce::Justification::centredLeft, false);
    if (i.trailing.isNotEmpty())
    {
        g.setColour (quiet);
        g.setFont (AethFonts::body (13.5f, 400));
        g.drawText (i.trailing, q.withTrimmedRight (12.0f), juce::Justification::centredRight, false);
    }
    if (i.badge > 0)
    {
        const auto s = juce::String (i.badge);
        const float bx = i.icon.isNotEmpty() ? q.getRight() - 32.0f : q.getRight() - 34.0f;
        const juce::Rectangle<float> c (bx, q.getCentreY() - 10.0f, 20.0f, 20.0f);
        g.setColour (badgeFill);
        g.fillEllipse (c);
        g.setColour (badgeText);
        g.setFont (AethFonts::body (12.0f, 700));
        g.drawText (s, c, juce::Justification::centred, false);
    }
}

void PillMenu::paint (juce::Graphics& g)
{
    if (items.isEmpty()) return;
    for (auto* i : items)
        if (i->hover.value > 0.002f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.055f * Ease::clamp01 (i->hover.value)));
            g.fillRoundedRectangle (i->getBounds().toFloat(), corner);
        }
    for (auto* i : items)
        drawItem (g, *i, ink, text3, dark, paper);

    const juce::Rectangle<float> pill (l.value, t.value, r.value - l.value, b.value - t.value);
    if (! g.getClipBounds().toFloat().intersects (pill)) return;
    juce::Path p;
    p.addRoundedRectangle (pill, corner);
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (p);
    g.setColour (dark);
    g.fillRect (pill.expanded (1.0f));
    for (auto* i : items)
        if (i->getBounds().toFloat().intersects (pill))
            drawItem (g, *i, paper, paper.withAlpha (0.6f), paper, dark);
}

//==============================================================================
RefreshButton::RefreshButton() : juce::Button (RU ("Проверить обновления")), Animated (static_cast<juce::Component&> (*this))
{
    setTooltip (RU ("Проверить обновления"));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);
}

void RefreshButton::setBusy (bool on)
{
    if (busy == on || instantMode) return;
    busy = on;
    if (! on)
    {
        // finish the turn it is in, without a jerk
        angle.velocity = speed.value;
        const float full = 2.0f * pi;
        angle.target = std::ceil ((angle.value + 1.2f) / full) * full;
    }
    speed.target = on ? 7.0f : 0.0f;
    if (on) speed.snap (juce::jmax (0.0f, angle.velocity)), speed.target = 7.0f;
    kick();
}

bool RefreshButton::animate (double dt)
{
    bool b = hover.tick (dt);
    b = press.tick (dt) || b;
    if (busy)
    {
        speed.tick (dt);
        angle.value += speed.value * (float) dt;
        b = true;
    }
    else if (! angle.tick (dt)) angle.snap (0.0f);
    else b = true;
    repaint();
    return b;
}

void RefreshButton::paintButton (juce::Graphics& g, bool, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f + 1.4f * press.value);
    const float h = Ease::clamp01 (hover.value);
    g.setColour (juce::Colour (0xffd9dbdb).interpolatedWith (dark, h));
    g.fillEllipse (r);
    g.setColour (juce::Colour (0xffc4c7c6).interpolatedWith (dark, h));
    g.drawEllipse (r.reduced (0.5f), 1.0f);
    drawAethIcon (g, "refresh", r.withSizeKeepingCentre (21.0f, 21.0f), ink.interpolatedWith (paper, h),
                  angle.value / (2.0f * pi), 1.9f);
}

//==============================================================================
NewsButton::NewsButton() : juce::Button (RU ("Новости")), Animated (static_cast<juce::Component&> (*this))
{
    setTooltip (RU ("Новости"));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);
}

bool NewsButton::animate (double dt)
{
    bool b = hover.tick (dt);
    b = press.tick (dt) || b;
    b = open.tick (dt) || b;
    repaint();
    return b;
}

void NewsButton::paintButton (juce::Graphics& g, bool, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f + 1.4f * press.value);
    const float h = Ease::clamp01 (hover.value), o = Ease::clamp01 (open.value);
    g.setColour (juce::Colour (0xffd9dbdb).interpolatedWith (dark, h));
    g.fillEllipse (r);
    g.setColour (juce::Colour (0xffc4c7c6).interpolatedWith (dark, juce::jmax (h, o)));
    g.drawEllipse (r.reduced (0.5f), 1.0f + 0.5f * o);
    drawAethIcon (g, "news", r.withSizeKeepingCentre (21.0f, 21.0f), ink.interpolatedWith (paper, h), h, 1.9f);
}

//==============================================================================
SearchBox::SearchBox() : Animated (static_cast<juce::Component&> (*this))
{
    editor.setTextToShowWhenEmpty (RU ("Поиск плагинов"), text3);
    editor.setFont (AethFonts::body (16.0f, 400));
    editor.setIndents (0, 0);
    editor.setBorder ({});
    editor.setJustification (juce::Justification::centredLeft);
    editor.onTextChange = [this]
    {
        filled.target = editor.isEmpty() ? 0.0f : 1.0f;
        clear.setVisible (! editor.isEmpty());
        kick();
        if (onChange) onChange();
    };
    editor.onEscapeKey = [this] { editor.clear(); editor.giveAwayKeyboardFocus(); };
    clear.onClick = [this] { editor.clear(); };
    clear.setTooltip (RU ("Очистить"));
    addAndMakeVisible (editor);
    addChildComponent (clear);
    juce::Desktop::getInstance().addFocusChangeListener (this);
}

SearchBox::~SearchBox() { juce::Desktop::getInstance().removeFocusChangeListener (this); }

void SearchBox::globalFocusChanged (juce::Component* c)
{
    const float t = c != nullptr && (c == &editor || editor.isParentOf (c)) ? 1.0f : 0.0f;
    if (focus.target != t) { focus.target = t; kick(); }
}

bool SearchBox::animate (double dt)
{
    const bool a = focus.tick (dt), b = filled.tick (dt);
    repaint();
    return a || b;
}

void SearchBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float f = Ease::clamp01 (focus.value);
    g.setColour (field.brighter (0.35f * f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (juce::Colour (0xff9b9f9d).interpolatedWith (dark, f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f + 0.5f * f);
    drawAethIcon (g, "search", juce::Rectangle<float> (22.0f, 22.0f).withCentre ({ r.getX() + 23.0f, r.getCentreY() }), ink, f, 1.9f);
}

void SearchBox::resized()
{
    auto r = getLocalBounds();
    r.removeFromLeft (46);
    clear.setBounds (r.removeFromRight (34).withSizeKeepingCentre (24, 30));
    editor.setBounds (r.reduced (0, 5));
}

//==============================================================================
SmoothViewport::SmoothViewport() : Animated (static_cast<juce::Component&> (*this))
{
    setScrollBarsShown (true, false);
    setScrollBarThickness (11);
}

void SmoothViewport::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    auto* c = getViewedComponent();
    const int range = c != nullptr ? c->getHeight() - getViewHeight() : 0;
    if (range <= 0) return;
    if (w.isSmooth || instantMode || e.mods.isAnyModifierKeyDown())
    {
        gliding = false;
        juce::Viewport::mouseWheelMove (e, w);
        return;
    }
    if (! gliding) pos.snap ((float) getViewPositionY());
    pos.target = juce::jlimit (0.0f, (float) range, pos.target - w.deltaY * (w.isReversed ? -1.0f : 1.0f) * 300.0f);
    gliding = true;
    kick();
}

bool SmoothViewport::animate (double dt)
{
    if (! gliding) return false;
    gliding = pos.tick (dt);
    setViewPosition (getViewPositionX(), juce::roundToInt (pos.value));
    return gliding;
}

//==============================================================================
EmptyState::EmptyState() : Animated (static_cast<juce::Component&> (*this))
{
    fill.snap (1.0f);
    addChildComponent (button);
    setInterceptsMouseClicks (false, true);
}

void EmptyState::set (const juce::String& t, const juce::String& x, bool load, const juce::String& b)
{
    title = t;
    text = x;
    loading = load && ! instantMode;
    if (b.isNotEmpty()) button.setLabel (b, {}, false);
    button.setVisible (b.isNotEmpty());
    setVisible (t.isNotEmpty());
    resized();
    if (isVisible()) kick();
}

bool EmptyState::animate (double dt)
{
    if (! isVisible()) return false;
    phase = loading ? phase + dt : 0.0;
    fill.target = loading ? 0.5f + 0.5f * std::cos ((float) phase * 4.4f) : 1.0f;
    const bool b = fill.tick (dt);
    repaint();
    return b || loading;
}

void EmptyState::paint (juce::Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f, cy = (float) getHeight() * 0.42f;
    AethLockup m;
    m.fill = Ease::clamp01 (fill.value);
    for (auto& l : m.letters) l = 0.0f;
    m.draw (g, { cx, cy - 58.0f }, 26.0f, dark);
    g.setColour (ink);
    g.setFont (AethFonts::display (27.0f));
    g.drawText (title, juce::Rectangle<float> (0.0f, cy - 14.0f, (float) getWidth(), 34.0f), juce::Justification::centred, false);
    g.setColour (text2);
    g.setFont (AethFonts::body (16.0f));
    g.drawText (text, juce::Rectangle<float> (0.0f, cy + 22.0f, (float) getWidth(), 24.0f), juce::Justification::centred, true);
}

void EmptyState::resized()
{
    const int w = juce::jmax (130, button.idealWidth());
    button.setBounds ((getWidth() - w) / 2, (int) ((float) getHeight() * 0.42f) + 66, w, 42);
}

//==============================================================================
Sheet::Sheet (const juce::String& title, const juce::String& text, const juce::String& y, const juce::String& n, std::function<void (bool)> cb)
    : Animated (static_cast<juce::Component&> (*this)), yes (y, AethButton::Style::primary), no (n, AethButton::Style::outline), done (std::move (cb))
{
    card.title = title;
    juce::AttributedString s;
    s.append (text, AethFonts::body (16.0f), text2);
    s.setLineSpacing (4.0f);
    s.setWordWrap (juce::AttributedString::byWord);
    card.layout.createLayout (s, 404.0f);
    addAndMakeVisible (card);
    card.addAndMakeVisible (yes);
    yes.onClick = [this] { close (true); };
    no.onClick = [this] { close (false); };
    if (n.isNotEmpty()) card.addAndMakeVisible (no);
    setWantsKeyboardFocus (true);
}

void Sheet::show (juce::Component& parent, const juce::String& title, const juce::String& text,
                  const juce::String& yes, const juce::String& no, std::function<void (bool)> cb)
{
    auto* s = new Sheet (title, text, yes, no, std::move (cb));     // deletes itself when closed
    s->setBounds (parent.getLocalBounds());
    s->takeBackdrop();
    s->backdropScale = juce::jmax (1.0f, s->backdropScale);
    parent.addAndMakeVisible (s);
    s->open();
}

void Sheet::open()
{
    if (backdrop.isNull()) takeBackdrop();
    v.snap (0.0f);
    v.target = 1.0f;
    setOpaque (backdrop.isValid());
    Layer::move (card, 0.0f, 22.0f, 0.0f);
    grabKeyboardFocus();
    kick();
}

// While the sheet moves, the window behind it is a still picture, so only two images are drawn per frame.
void Sheet::takeBackdrop()
{
    auto* p = getParentComponent();
    if (p == nullptr) return;
    const bool wasVisible = isVisible();
    setVisible (false);
    if (auto* peer = p->getPeer())
        backdropScale = (float) peer->getPlatformScaleFactor() * p->getDesktopScaleFactor();
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (p->getScreenBounds()))
        backdropScale = (float) d->scale;
    backdrop = p->createComponentSnapshot (p->getLocalBounds(), true, backdropScale);
    setVisible (wasVisible);
}

void Sheet::close (bool r)
{
    if (closing) return;
    closing = true;
    result = r;
    takeBackdrop();
    setOpaque (backdrop.isValid());
    v.omega = 22.0f;
    v.target = 0.0f;
    kick();
}

bool Sheet::animate (double dt)
{
    bool busy = v.tick (dt);
    if (closing && v.value < 0.01f) busy = false;
    const float x = Ease::clamp01 (v.value);
    Layer::move (card, 0.0f, (1.0f - x) * 22.0f, x);
    repaint();
    if (! busy)
    {
        if (closing)
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Sheet> (this)]
            {
                if (safe == nullptr) return;
                auto cb = std::move (safe->done);
                const bool r = safe->result;
                delete safe.getComponent();
                if (cb) cb (r);
            });
            return false;
        }
        backdrop = {};
        setOpaque (false);
    }
    return busy;
}

void Sheet::paint (juce::Graphics& g)
{
    if (backdrop.isValid())
    {
        g.setColour (juce::Colours::black);
        g.drawImageTransformed (backdrop, juce::AffineTransform::scale (1.0f / backdropScale));
    }
    g.setColour (juce::Colour (0xffc4c8c6).withAlpha (0.72f * Ease::clamp01 (v.value)));
    g.fillRect (getLocalBounds());
}

void Sheet::resized()
{
    if (backdrop.isValid() && ! closing) { backdrop = {}; setOpaque (false); }
    const int pad = 24, h = 30 + 36 + 10 + (int) std::ceil (card.layout.getHeight()) + 26 + 42 + 26;
    card.setBounds (getLocalBounds().withSizeKeepingCentre (460 + pad * 2, h + pad * 2));
    auto row = card.getLocalBounds().reduced (pad).reduced (28, 26).removeFromBottom (42);
    yes.setBounds (row.removeFromRight (juce::jmax (110, yes.idealWidth())));
    row.removeFromRight (10);
    no.setBounds (row.removeFromRight (juce::jmax (110, no.idealWidth())));
}

void Sheet::mouseUp (const juce::MouseEvent& e) { if (! e.mouseWasDraggedSinceMouseDown()) close (false); }

bool Sheet::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close (false); return true; }
    if (k == juce::KeyPress::returnKey) { close (true); return true; }
    return true;
}

void Sheet::Card::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (24.0f);
    juce::Path p;
    p.addRoundedRectangle (r, 12.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 22, { 0, 8 }).drawForPath (g, p);
    g.setColour (juce::Colour (0xffeeefef));
    g.fillPath (p);
    r = r.reduced (28.0f, 26.0f);
    g.setColour (ink);
    g.setFont (AethFonts::display (27.0f));
    g.drawText (title, r.removeFromTop (36.0f), juce::Justification::centredLeft, true);
    r.removeFromTop (10.0f);
    layout.draw (g, r.withHeight (layout.getHeight() + 2.0f));
}
