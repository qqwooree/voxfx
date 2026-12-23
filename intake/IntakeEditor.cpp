#include "IntakeEditor.h"
#include "IntakeLogo.h"
#include "VoxBinary.h"

using Phase = IntakeProcessor::Phase;
using Issue = IntakeProcessor::Issue;

static const juce::Colour paper { 0xfff4f5f5 };
static const VoxTheme& themeOf (const juce::Component& c)
{
    static const auto fallback = VoxTheme::aeth();
    if (auto* lf = dynamic_cast<VoxLookAndFeel*> (&c.getLookAndFeel())) return lf->theme;
    return fallback;
}
static float widthOf (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }
static juce::String clock (double seconds) { const int s = juce::jmax (0, (int) seconds); return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); }
static juce::String number (double v) { return std::abs (v - std::round (v)) < 0.005 ? juce::String (juce::roundToInt (v)) : juce::String (v, 2); }
static juce::String signedInt (double v)
{
    const int i = juce::roundToInt (v);
    return i > 0 ? "+" + juce::String (i) : i < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-i) : "0";
}
static juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
static bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;webm"); }
static juce::String keyText (int tonic, bool minor) { return BeatInfo::noteName (tonic) + (minor ? " minor" : " major"); }
static bool tuned (const BeatInfo& i) { return std::abs (i.cents) < 4.0; }

//==============================================================================
BeatCard::BeatCard (IntakeProcessor& p)
    : pasteButton (VoxButton::Style::light, { "Paste the link", "Вставить ссылку" }, "download", 16.0f),
      fileButton (VoxButton::Style::outlineOnDark, { "Open a file", "Открыть файл" }),
      cancelButton (VoxButton::Style::outlineOnDark, { "Cancel", "Отмена" }, {}, 14.0f),
      playButton (VoxButton::Style::light, {}, "play"),
      clickButton (VoxButton::Style::quietOnDark, { "Metronome", "Метроном" }, {}, 13.0f),
      changeButton (VoxButton::Style::quietOnDark, { "Another beat", "Другой бит" }, {}, 13.0f),
      proc (p)
{
    field.setFont (VoxLookAndFeel::font (15.0f));
    field.setColour (juce::TextEditor::textColourId, paper);
    field.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    field.setColour (juce::CaretComponent::caretColourId, paper);
    field.setColour (juce::TextEditor::highlightColourId, paper.withAlpha (0.25f));
    field.setColour (juce::TextEditor::highlightedTextColourId, paper);
    field.setIndents (0, 0);
    field.setBorder ({ 0, 0, 0, 0 });
    field.setJustification (juce::Justification::centredLeft);
    field.setInputRestrictions (300);
    field.setLookAndFeel (nullptr);
    field.onReturnKey = [this] { if (onLink != nullptr) onLink (field.getText()); };
    field.onTextChange = [this]
    {
        labelPaste();
        resized();
        repaint();
    };
    pasteButton.onClick = [this] { if (onLink != nullptr) onLink (field.isEmpty() ? juce::SystemClipboard::getTextFromClipboard() : field.getText()); };
    fileButton.onClick = [this] { if (onOpenFile != nullptr) onOpenFile(); };
    cancelButton.onClick = [this] { proc.cancel(); };
    playButton.onClick = [this] { if (proc.isPlaying()) proc.stop(); else proc.play (proc.getPlayPosition()); };
    clickButton.onClick = [this]
    {
        proc.click = ! proc.click;
        if (proc.click && ! proc.isPlaying()) proc.play (proc.getPlayPosition());
        refresh();
    };
    changeButton.onClick = [this] { if (onChange != nullptr) onChange(); };
    for (auto* c : std::initializer_list<juce::Component*> { &field, &pasteButton, &fileButton, &cancelButton, &playButton, &clickButton, &changeButton })
        addChildComponent (c);
    startTimerHz (30);
}

void BeatCard::labelPaste()
{
    pasteButton.setText (field.isEmpty() ? VoxText { "Paste the link", "Вставить ссылку" } : VoxText { "Download", "Скачать" }, "download");
}

void BeatCard::refresh()
{
    labelPaste();
    busy = proc.isBusy();
    loaded = proc.getBeat() != nullptr && ! busy;
    for (auto* c : std::initializer_list<juce::Component*> { &field, &pasteButton, &fileButton }) c->setVisible (! busy && ! loaded);
    cancelButton.setVisible (busy);
    for (auto* c : { &playButton, &clickButton, &changeButton }) c->setVisible (loaded);
    playButton.setText ({}, proc.isPlaying() ? "stop" : "play");
    clickButton.setStyle (proc.click ? VoxButton::Style::outlineOnDark : VoxButton::Style::quietOnDark);
    clickButton.setVisible (loaded && proc.getInfo().bpm > 0.0);
    if (! busy) shownProgress = 0.0f;
    resized();
    repaint();
}

void BeatCard::timerCallback()
{
    if (! isShowing()) return;
    if (busy)
    {
        const auto s = proc.getStatus();
        const float goal = s.progress < 0.0f ? shownProgress : s.progress;
        shownProgress = goal < shownProgress - 0.02f ? goal : shownProgress + (goal - shownProgress) * 0.25f;
        spin = std::fmod (spin + 0.028f, 1.0f);
        repaint();
    }
    else if (proc.isPlaying())
        repaint();
}

juce::Rectangle<float> BeatCard::wave() const
{
    return getLocalBounds().toFloat().withTrimmedTop (44.0f).withTrimmedBottom (34.0f).withTrimmedLeft (92.0f).withTrimmedRight (22.0f);
}

void BeatCard::resized()
{
    const auto r = getLocalBounds();
    auto line = r.withSizeKeepingCentre (r.getWidth() - 48, 50).translated (0, -14);
    const int fw = fileButton.getIdealWidth();
    fileButton.setBounds (line.removeFromRight (fw));
    line.removeFromRight (10);
    pasteButton.setBounds (line.removeFromRight (pasteButton.getIdealWidth() + 8));
    line.removeFromRight (10);
    field.setBounds (line.reduced (16, 0).withSizeKeepingCentre (line.getWidth() - 32, 22));

    const int cw = cancelButton.getIdealWidth();
    cancelButton.setBounds (r.getRight() - cw - 24, r.getCentreY() - 18, cw, 36);
    playButton.setBounds (24, (int) wave().getCentreY() - 25, 50, 50);
    const int bw = changeButton.getIdealWidth(), mw = clickButton.getIdealWidth();
    changeButton.setBounds (r.getRight() - bw - 10, 8, bw, 28);
    clickButton.setBounds (r.getRight() - mw - 12, r.getBottom() - 33, mw, 27);
}

void BeatCard::mouseDown (const juce::MouseEvent& e)
{
    if (! loaded || ! wave().expanded (4.0f, 10.0f).contains (e.mouseDownPosition)) return;
    const auto w = wave();
    proc.play (juce::jlimit (0.0, 1.0, (double) (e.position.x - w.getX()) / w.getWidth()) * proc.getBeat()->info.seconds);
}

void BeatCard::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill ({ t.waveBg.brighter (0.05f), 0.0f, 0.0f, t.waveBg, 0.0f, r.getHeight(), false });
    g.fillRoundedRectangle (r, 16.0f);

    if (busy)
    {
        const auto s = proc.getStatus();
        static const VoxText names[] = { {}, { "Getting the downloader ready. Only the first time", "Готовлю загрузчик. Это только в первый раз" }, { "Looking at the video", "Смотрю видео" },
            { "Downloading the beat", "Скачиваю бит" }, { "Opening the sound", "Открываю звук" }, { "Finding key, detune and tempo", "Ищу тональность, детюн и темп" }, { "Saving", "Сохраняю" } };
        auto area = r.reduced (24.0f, 0.0f).withTrimmedRight ((float) cancelButton.getWidth() + 28.0f);
        const auto text = area.withSizeKeepingCentre (area.getWidth(), 26.0f).translated (0.0f, -15.0f);
        g.setColour (paper);
        g.setFont (VoxLookAndFeel::font (17.0f, true));
        g.drawText (names[(int) s.phase].get(), text, juce::Justification::centredLeft);
        if (s.progress >= 0.0f)
        {
            g.setColour (paper.withAlpha (0.65f));
            g.drawText (juce::String (juce::roundToInt (shownProgress * 100.0f)) + "%", text, juce::Justification::centredRight);
        }
        const auto bar = area.withSizeKeepingCentre (area.getWidth(), 6.0f).translated (0.0f, 14.0f);
        g.setColour (paper.withAlpha (0.14f));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (paper.withAlpha (0.92f));
        if (s.progress >= 0.0f)
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * shownProgress)), 3.0f);
        else
        {
            const float w = bar.getWidth() * 0.24f, x = bar.getX() - w + (bar.getWidth() + w) * Ease::inOut (spin);
            g.saveState();
            juce::Path clip;
            clip.addRoundedRectangle (bar, 3.0f);
            g.reduceClipRegion (clip);
            g.fillRoundedRectangle (x, bar.getY(), w, bar.getHeight(), 3.0f);
            g.restoreState();
        }
        return;
    }

    if (! loaded)
    {
        const auto box = field.getBounds().toFloat().withSizeKeepingCentre ((float) field.getWidth() + 32.0f, 50.0f).reduced (0.75f);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (box, 12.0f);
        g.setColour (paper.withAlpha (field.hasKeyboardFocus (true) ? 0.7f : 0.24f));
        g.drawRoundedRectangle (box, 12.0f, 1.0f);
        if (field.isEmpty())
        {
            g.setColour (paper.withAlpha (0.5f));
            g.setFont (VoxLookAndFeel::font (15.0f));
            g.drawText ("youtube.com/watch?v=...", box.withTrimmedLeft (16.0f), juce::Justification::centredLeft);
        }
        static const VoxText fair { "Only take beats whose author lets you use them", "Бери только те биты, которые автор разрешает использовать" };
        g.setColour (paper.withAlpha (0.55f));
        g.setFont (VoxLookAndFeel::font (13.0f));
        g.drawText (fair.get(), r.withTop (box.getBottom() + 8.0f).withHeight (22.0f).reduced (26.0f, 0.0f), juce::Justification::centredLeft);
        return;
    }

    // ---- the beat ----
    const auto beat = proc.getBeat();
    const auto info = proc.getInfo();
    auto head = r.withHeight (28.0f).translated (0.0f, 9.0f).withTrimmedLeft (24.0f).withRight ((float) changeButton.getX() - 10.0f);
    const auto bold = VoxLookAndFeel::font (15.0f, true);
    const float tw = juce::jmin (widthOf (bold, beat->title) + 4.0f, head.getWidth());
    g.setColour (paper);
    g.setFont (bold);
    g.drawText (beat->title, head.removeFromLeft (tw), juce::Justification::centredLeft, true);
    if (head.getWidth() > 60.0f)
    {
        g.setColour (paper.withAlpha (0.55f));
        g.setFont (VoxLookAndFeel::font (14.0f));
        g.drawText (beat->author, head.withTrimmedLeft (10.0f), juce::Justification::centredLeft, true);
    }

    const auto w = wave();
    const double length = juce::jmax (0.1, beat->info.seconds), at = proc.getPlayPosition() / length;
    const int cols = (int) (w.getWidth() / 3.0f);
    for (int c = 0; c < cols; ++c)
    {
        const size_t a = (size_t) c * beat->peaks.size() / (size_t) cols, b = juce::jmax (a + 1, (size_t) (c + 1) * beat->peaks.size() / (size_t) cols);
        float p = 0.0f;
        for (auto i = a; i < b && i < beat->peaks.size(); ++i) p = juce::jmax (p, beat->peaks[i]);
        const float h = juce::jmax (1.2f, p * w.getHeight() * 0.48f);
        g.setColour (paper.withAlpha (((double) c + 0.5) / cols <= at ? 0.95f : 0.38f));
        g.fillRoundedRectangle (w.getX() + (float) c * 3.0f, w.getCentreY() - h, 2.0f, h * 2.0f, 1.0f);
    }
    if (at > 0.0)
    {
        g.setColour (paper);
        g.fillRoundedRectangle (w.getX() + w.getWidth() * (float) at - 0.8f, w.getY() - 3.0f, 1.6f, w.getHeight() + 6.0f, 0.8f);
    }
    auto foot = r.withTop (r.getBottom() - 32.0f).withTrimmedLeft (92.0f).withHeight (24.0f);
    g.setColour (paper.withAlpha (0.6f));
    g.setFont (VoxLookAndFeel::font (13.0f));
    juce::String line = clock (proc.getPlayPosition()) + " / " + clock (length);
    static const VoxText loud { "loudness", "громкость" };
    if (info.lufs > -70.0) line << "     " << loud.get() << " " << signedInt (info.lufs) << " LUFS";
    g.drawText (line, foot, juce::Justification::centredLeft);
}

//==============================================================================
BeatTile::BeatTile (const VoxText& c) : caption (c) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

void BeatTile::set (const juce::String& v, const juce::String& u, const juce::String& l, const juce::String& c)
{
    if (v == value && u == unit && l == line && c == copyText) return;
    if (v != value && v.isNotEmpty())
    {
        shown.snap (0.0f);
        shown.to (1.0f);
    }
    value = v; unit = u; line = l; copyText = c;
    setMouseCursor (c.isNotEmpty() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    for (auto* b : buttons) b->setVisible (c.isNotEmpty());
    repaint();
}

void BeatTile::addButton (VoxButton& b)
{
    buttons.add (&b);
    addChildComponent (b);
}

void BeatTile::resized()
{
    int x = getWidth() - 10;
    for (int i = buttons.size(); --i >= 0;)
    {
        const int w = juce::jmax (36, buttons[i]->getIdealWidth() - 8);
        x -= w;
        buttons[i]->setBounds (x, 9, w, 26);
        x -= 4;
    }
}

void BeatTile::mouseUp (const juce::MouseEvent& e)
{
    if (copyText.isEmpty() || ! contains (e.getPosition())) return;
    juce::SystemClipboard::copyTextToClipboard (copyText);
    copied.snap (1.0f);
    repaint();
    const int mine = ++copyCount;
    juce::Timer::callAfterDelay (1100, [safe = juce::Component::SafePointer<BeatTile> (this), mine] { if (safe != nullptr && safe->copyCount == mine) safe->copied.to (0.0f); });
}

void BeatTile::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.75f);
    const bool full = copyText.isNotEmpty();
    g.setColour (t.panel.withAlpha (full ? 1.0f : 0.45f).interpolatedWith (juce::Colours::white, full ? (float) over : 0.0f));
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (t.line.interpolatedWith (t.ink, full ? over * 0.55f : 0.0f));
    g.drawRoundedRectangle (r, 14.0f, 1.0f);

    auto a = r.reduced (18.0f, 11.0f);
    static const VoxText done { "Copied", "Скопировано" };
    g.setColour (t.inkSoft.withAlpha (full ? 1.0f : 0.7f));
    g.setFont (VoxLookAndFeel::font (13.5f, true));
    const float c = juce::jlimit (0.0f, 1.0f, (float) copied);
    const auto top = a.removeFromTop (22.0f);
    if (c > 0.01f)
    {
        g.setColour (t.ink.withAlpha (c));
        g.drawText (done.get(), top, juce::Justification::centredLeft);
        g.setColour (t.inkSoft.withAlpha (1.0f - c));
    }
    g.drawText (caption.get(), top, juce::Justification::centredLeft);

    const auto bottom = a.removeFromBottom (34.0f);
    const float in = juce::jlimit (0.0f, 1.0f, (float) shown);
    if (value.isEmpty())
    {
        g.setColour (t.ink.withAlpha (0.18f));
        g.fillRoundedRectangle (a.getX(), a.getCentreY() - 1.5f, 34.0f, 3.0f, 1.5f);
        return;
    }
    a.translate (0.0f, (1.0f - in) * 8.0f);
    float size = 40.0f;
    while (size > 24.0f && widthOf (VoxLookAndFeel::display (size), value) + (unit.isEmpty() ? 0.0f : widthOf (VoxLookAndFeel::font (15.0f, true), unit) + 8.0f) > a.getWidth()) size -= 1.0f;
    const auto big = VoxLookAndFeel::display (size);
    g.setColour (t.ink.withAlpha (in));
    g.setFont (big);
    g.drawText (value, a.expanded (0.0f, 6.0f), juce::Justification::centredLeft, false);
    g.setColour (t.inkSoft.withAlpha (in));
    g.setFont (VoxLookAndFeel::font (15.0f, true));
    g.drawText (unit, a.withTrimmedLeft (widthOf (big, value) + 7.0f).translated (0.0f, size * 0.17f), juce::Justification::centredLeft, false);
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText (line, bottom.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
}

//==============================================================================
static bool isBlack (int k) { const int n = k % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

juce::Rectangle<float> KeyStrip::keyArea (int k) const
{
    static const int whitesBefore[] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
    const float w = (float) getWidth() / (float) (keys / 12 * 7);
    const float x = w * (float) (k / 12 * 7 + whitesBefore[k % 12]);
    if (isBlack (k)) return { x - w * 0.31f, 0.0f, w * 0.62f, (float) getHeight() * 0.58f };
    return { x + 1.0f, 0.0f, w - 2.0f, (float) getHeight() };
}

int KeyStrip::keyAt (juce::Point<float> p) const
{
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < keys; ++k)
            if (isBlack (k) == (pass == 0) && keyArea (k).contains (p)) return k;
    return -1;
}

void KeyStrip::press (int k)
{
    pressed = k;
    proc.playNote (lowest + k);
    repaint();
}

void KeyStrip::mouseDown (const juce::MouseEvent& e) { if (const int k = keyAt (e.position); k >= 0) press (k); }

void KeyStrip::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto info = proc.getInfo();
    const bool known = proc.getBeat() != nullptr && ! proc.isBusy();
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < keys; ++k)
        {
            const bool black = isBlack (k);
            if (black != (pass == 1)) continue;
            const auto a = keyArea (k);
            const bool in = known && info.isInScale (k), root = k % 12 == info.tonic;
            auto fill = black ? t.ink.interpolatedWith (juce::Colour (0xff8d918f), in ? 0.0f : 0.55f) : juce::Colours::white.interpolatedWith (t.bg, in ? 0.0f : 0.75f);
            if (k == pressed) fill = fill.interpolatedWith (t.inkSoft, 0.45f);
            else if (k == hover) fill = fill.interpolatedWith (black ? juce::Colours::white : t.ink, 0.10f);
            juce::Path p;
            p.addRoundedRectangle (a.getX(), a.getY(), a.getWidth(), a.getHeight(), 5.0f, 5.0f, false, false, true, true);
            g.setColour (fill);
            g.fillPath (p);
            if (! black)
            {
                g.setColour (t.line);
                g.strokePath (p, juce::PathStrokeType (1.0f));
            }
            if (in)
            {
                const float s = juce::jmin (18.0f, a.getWidth() - (black ? 3.0f : 6.0f));
                const auto dot = juce::Rectangle<float> (s, s).withCentre ({ a.getCentreX(), a.getBottom() - s * 0.5f - (black ? 5.0f : 7.0f) });
                const auto fg = black ? paper : t.ink;
                if (root)
                {
                    g.setColour (fg);
                    g.fillEllipse (dot);
                }
                g.setColour (root ? (black ? t.ink : paper) : fg.withAlpha (0.85f));
                g.setFont (VoxLookAndFeel::font (black ? 9.5f : 11.5f, true));
                g.drawText (BeatInfo::noteName (k), dot.expanded (4.0f, 0.0f), juce::Justification::centred, false);
            }
        }
}

//==============================================================================
void OptionRow::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const float a = enabled ? 1.0f : 0.4f, v = juce::jlimit (0.0f, 1.0f, (float) on);
    auto r = getLocalBounds().toFloat();
    const auto s = r.removeFromLeft (38.0f).withSizeKeepingCentre (38.0f, 22.0f);
    g.setColour (t.ink.withAlpha (0.2f * a).interpolatedWith (t.ink.withAlpha (a), v));
    g.fillRoundedRectangle (s, 11.0f);
    g.setColour (paper);
    g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ s.getX() + 11.0f + 16.0f * v, s.getCentreY() }));
    g.setColour (t.ink.withAlpha (a));
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    g.drawFittedText (text.get(), r.withTrimmedLeft (10.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
}

//==============================================================================
void BeatClip::refresh()
{
    const bool ready = proc.isClipReady();
    setMouseCursor (ready ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    focus.to (ready && proc.listened && ! proc.exported ? 1.0f : 0.0f);
    repaint();
}

void BeatClip::paint (juce::Graphics& g)
{
    const auto beat = proc.getBeat();
    const auto& t = themeOf (*this);
    if (beat == nullptr || proc.isBusy())
    {
        juce::Path outline, dashed;
        outline.addRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 12.0f);
        const float dashes[] = { 5.0f, 5.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (t.inkSoft.withAlpha (0.45f));
        g.fillPath (dashed);
        static const VoxText soon { "The clip for your playlist will be here", "Здесь появится клип для плейлиста" };
        g.setColour (t.inkSoft.withAlpha (0.8f));
        g.setFont (VoxLookAndFeel::font (14.0f));
        g.drawText (soon.get(), getLocalBounds(), juce::Justification::centred);
        return;
    }
    const bool ready = proc.isClipReady();
    const float h = ready ? (float) over : 0.0f, f = juce::jlimit (0.0f, 1.0f, (float) focus), hot = juce::jmax (h, f);
    const auto body = getLocalBounds().toFloat().reduced (1.5f);
    if (f > 0.01f)
    {
        g.setColour (t.ink.withAlpha (f * 0.10f));
        g.fillRoundedRectangle (body.expanded (1.5f), 14.0f);
    }
    const auto r = body.reduced (f * 2.0f);
    g.setColour (t.panel.interpolatedWith (juce::Colours::white, hot));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (t.line.interpolatedWith (t.ink, juce::jmax (h * 0.6f, f)));
    g.drawRoundedRectangle (r, 12.0f, 1.0f + f * 0.6f);

    auto head = r.withHeight (28.0f).reduced (14.0f, 0.0f).translated (0.0f, 2.0f);
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (t.ink.withAlpha (0.35f + 0.5f * hot));
        g.fillEllipse (head.getX() + (float) (i % 2) * 5.0f, head.getCentreY() - 6.5f + (float) (i / 2) * 5.0f, 2.6f, 2.6f);
    }
    static const VoxText take { "Drag into the playlist", "Тащи в плейлист" }, wait { "Preparing the file...", "Готовлю файл..." };
    const auto font = VoxLookAndFeel::font (13.0f, true);
    const auto label = ready ? take.get() : wait.get();
    const float tw = widthOf (font, label);
    g.setFont (font);
    g.setColour (t.ink.withAlpha (0.6f + 0.4f * hot));
    g.drawText (label, head, juce::Justification::centredRight);
    if (ready) VoxLookAndFeel::drawIcon (g, "download", juce::Rectangle<float> (head.getRight() - tw - 21.0f, head.getCentreY() - 7.0f, 14.0f, 14.0f), t.ink.withAlpha (0.6f + 0.4f * hot));
    g.setColour (t.ink);
    g.drawText ((ready ? proc.getClip() : beat->file).getFileNameWithoutExtension(), head.withTrimmedLeft (17.0f).withTrimmedRight (tw + 36.0f), juce::Justification::centredLeft, true);

    const auto w = r.withTrimmedTop (32.0f).withTrimmedBottom (9.0f).reduced (14.0f, 0.0f);
    const double from = proc.fromFirstBeat ? beat->info.firstBeat / juce::jmax (0.1, beat->info.seconds) : 0.0;
    const int cols = (int) (w.getWidth() / 3.0f);
    g.setColour (t.ink.withAlpha (ready ? 0.88f : 0.3f));
    for (int c = 0; c < cols; ++c)
    {
        const auto i = (size_t) juce::jlimit (0.0, (double) beat->peaks.size() - 1.0, (from + (1.0 - from) * c / cols) * (double) beat->peaks.size());
        const float hh = juce::jmax (1.0f, beat->peaks[i] * w.getHeight() * 0.5f);
        g.fillRoundedRectangle (w.getX() + (float) c * 3.0f, w.getCentreY() - hh, 2.0f, hh * 2.0f, 1.0f);
    }
}

void BeatClip::mouseDrag (const juce::MouseEvent& e)
{
    if (! proc.isClipReady() || dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    proc.stop();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ proc.getClip().getFullPathName() }, false, this,
        [safe = juce::Component::SafePointer<BeatClip> (this)] { if (safe != nullptr && safe->onTaken != nullptr) safe->onTaken(); });
}

//==============================================================================
void RecentList::paint (juce::Graphics& g)
{
    if (items.empty()) return;
    const auto& t = themeOf (*this);
    static const VoxText title { "Your last beats", "Твои последние биты" };
    g.setColour (t.inkSoft);
    g.setFont (VoxLookAndFeel::font (13.5f, true));
    g.drawText (title.get(), 2, 0, getWidth(), head - 6, juce::Justification::centredLeft);
    for (int i = 0; i < shown(); ++i)
    {
        const auto& item = items[(size_t) i];
        auto r = juce::Rectangle<int> (0, head + i * row, getWidth(), row).toFloat();
        g.setColour (t.line);
        g.fillRect (r.withHeight (1.0f));
        if (i == hover)
        {
            g.setColour (t.ink.withAlpha (0.06f));
            g.fillRoundedRectangle (r.reduced (0.0f, 2.0f), 8.0f);
        }
        r.reduce (10.0f, 0.0f);
        g.setColour (t.inkSoft);
        g.setFont (VoxLookAndFeel::font (14.0f));
        g.drawText (item.key, r.removeFromRight (46.0f), juce::Justification::centredRight);
        g.drawText (item.bpm > 0.0 ? number (item.bpm) + " BPM" : juce::String(), r.removeFromRight (100.0f), juce::Justification::centredRight);
        g.setColour (t.ink);
        g.setFont (VoxLookAndFeel::font (14.5f, true));
        g.drawText (item.title, r, juce::Justification::centredLeft, true);
    }
}

//==============================================================================
IntakeEditor::IntakeEditor (IntakeProcessor& p)
    : AudioProcessorEditor (p), proc (p), lnf (VoxTheme::aeth()), theme (lnf.theme),
      mist (juce::ImageCache::getFromMemory (VoxBinary::mist_a_jpg, VoxBinary::mist_a_jpgSize)),
      languageButton (VoxButton::Style::quiet, { "RU", "EN" }, {}, 13.0f),
      helpButton (VoxButton::Style::quiet, { "?", "?" }, {}, 17.0f),
      gearButton (VoxButton::Style::quiet, {}, "gear"),
      steps ({ { "Beat", "Бит" }, { "Check", "Проверка" }, { "Into the song", "В песню" } }),
      card (p),
      keyTile ({ "Key", "Тональность" }), tuneTile ({ "Detune", "Детюн" }), tempoTile ({ "Tempo", "Темп" }),
      keyButton (VoxButton::Style::quiet, { "Change", "Другая" }, {}, 12.5f),
      halfButton (VoxButton::Style::quiet, { "\xc3\xb7""2", "\xc3\xb7""2" }, {}, 13.5f),
      doubleButton (VoxButton::Style::quiet, { "\xc3\x97""2", "\xc3\x97""2" }, {}, 13.5f),
      strip (p),
      detuneOption ({ "Remove detune", "Убрать детюн" }), startOption ({ "From the first beat", "С первого удара" }),
      clip (p),
      help ({ { { "Paste a link", "Вставь ссылку" }, { "Copy the address of a YouTube video and press \"Paste the link\". A beat from your computer works too: drop it on the window.",
                                                       "Скопируй адрес видео на YouTube и нажми «Вставить ссылку». Бит с компьютера тоже можно: просто перетащи файл в окно." } },
              { { "Check it by ear", "Проверь на слух" }, { "Play the beat and press the marked keys. If they fit, the key is right. The metronome checks the tempo.",
                                                            "Включи бит и понажимай отмеченные клавиши. Звучат в лад, значит тональность верная. Темп проверяет метроном." } },
              { { "Set up your autotune", "Настрой автотюн" }, { "Enter the key and the detune in cents. No detune setting in your autotune? Switch on \"Remove detune\".",
                                                                 "Впиши тональность и детюн в центах. Если в автотюне детюна нет, включи «Убрать детюн»: бит станет ровно в строй." } },
              { { "Drag it into the song", "Тащи в песню" }, { "Set the project tempo to the number shown and drag the clip into the playlist.",
                                                              "Поставь в проекте темп с карточки и перетащи клип в плейлист." } } })
{
    setLookAndFeel (&lnf);
    setHint (languageButton, { "Перейти на русский", "Switch to English" });
    setHint (helpButton, { "How the plug-in works, in four steps", "Как пользоваться плагином, за четыре шага" });
    setHint (gearButton, { "Folder with beats, language, details of the last error", "Папка с битами, язык, подробности последней ошибки" });
    languageButton.onClick = [this] { setLanguage (! VoxSettings::russian()); };
    helpButton.onClick = [this] { help.setVisible (true); help.toFront (false); };
    gearButton.onClick = [this] { showSettingsMenu(); };

    setHint (card.pasteButton, { "Takes the copied link and downloads the beat at once", "Возьмёт скопированную ссылку и сразу скачает бит" });
    setHint (card.fileButton, { "WAV, MP3, FLAC, AIFF or OGG. You can also drop a file onto the window", "WAV, MP3, FLAC, AIFF или OGG. Файл можно и просто перетащить в окно" });
    setHint (card.playButton, { "Plays the beat. A click on the wave jumps to that place", "Играет бит. Клик по волне переходит в это место" });
    setHint (card.clickButton, { "Clicks along with the beat: if it stays in time, the tempo is right", "Щёлкает вместе с битом: если попадает ровно, темп верный" });
    setHint (card.changeButton, { "Back to the link field", "Вернуться к полю для ссылки" });
    setHint (card.cancelButton, { "Stop and go back", "Остановить и вернуться" });
    setHint (keyTile, { "Key for your autotune. A click copies it", "Тональность для автотюна. Клик копирует" });
    setHint (keyButton, { "Choose another key if this one sounds wrong", "Выбрать другую тональность, если эта звучит мимо" });
    setHint (tuneTile, { "How far the beat is from standard tuning, 440 Hz. A click copies the cents", "Насколько бит съехал от обычного строя 440 Гц. Клик копирует центы" });
    setHint (tempoTile, { "Tempo for your project. A click copies it", "Темп для проекта. Клик копирует" });
    setHint (halfButton, { "The same beat counted half as fast", "Тот же бит, если считать вдвое медленнее" });
    setHint (doubleButton, { "The same beat counted twice as fast", "Тот же бит, если считать вдвое быстрее" });
    setHint (strip, { "The marked notes fit the beat. Click to hear them in its tuning", "Отмеченные ноты подходят к биту. Нажми: прозвучат в его строе" });
    setHint (detuneOption, { "Moves the beat to exactly 440 Hz. Its speed changes a little, the tempo above already counts that",
                             "Ставит бит ровно в строй 440 Гц. Скорость чуть меняется, темп выше это уже учитывает" });
    setHint (startOption, { "Cuts the silence before the first beat, so the clip lands on the grid", "Отрезает тишину перед первым ударом: клип ляжет ровно в сетку" });
    setHint (clip, { "Hold and drag into the playlist", "Зажми и тащи в плейлист" });
    setHint (recents, { "Opens the beat again", "Открыть этот бит снова" });

    card.onLink = [this] (const juce::String& s) { takeLink (s); };
    card.onOpenFile = [this] { chooseFile(); };
    card.onChange = [this] { card.field.clear(); proc.unload(); };
    keyTile.addButton (keyButton);
    tempoTile.addButton (halfButton);
    tempoTile.addButton (doubleButton);
    keyButton.onClick = [this] { showKeyMenu(); };
    halfButton.onClick = [this] { proc.changeTempo (0.5); };
    doubleButton.onClick = [this] { proc.changeTempo (2.0); };
    detuneOption.onClick = [this] { proc.removeDetune = ! proc.removeDetune; proc.optionsChanged(); };
    startOption.onClick = [this] { proc.fromFirstBeat = ! proc.fromFirstBeat; proc.optionsChanged(); };
    clip.onTaken = [this] { proc.exported = true; updateState(); };
    recents.onPick = [this] (const juce::File& f) { proc.loadFile (f); };

    for (auto* c : std::initializer_list<juce::Component*> { &languageButton, &helpButton, &gearButton, &steps, &guide, &card, &keyTile, &tuneTile, &tempoTile })
        addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &strip, &detuneOption, &startOption, &clip, &recents, &help })
        addChildComponent (c);
    addMouseListener (this, true);
    setSize (VoxEditorBase::defaultWidth, VoxEditorBase::defaultHeight);
    recents.refresh();
    proc.addChangeListener (this);
    startTimerHz (10);
    refreshNow();
}

IntakeEditor::~IntakeEditor()
{
    removeMouseListener (this);
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void IntakeEditor::takeLink (const juce::String& s)
{
    const auto link = YouTubeLink::parse (s);
    if (link.isValid()) card.field.setText (link.getUrl(), false);
    proc.loadLink (link);
}

void IntakeEditor::refreshNow()
{
    if (proc.getBeat() == nullptr) recents.refresh();
    card.refresh();
    clip.refresh();
    updateState();
    repaint();
}

void IntakeEditor::timerCallback()
{
    const int b = proc.getBlockCounter();
    stillTicks = b == lastBlock && proc.isPlaying() ? stillTicks + 1 : 0;
    lastBlock = b;
    updateState();
}

void IntakeEditor::updateState()
{
    const auto status = proc.getStatus();
    const bool busy = status.phase != Phase::idle, has = proc.getBeat() != nullptr && ! busy;
    const auto info = proc.getInfo();
    const bool showRecents = ! has && ! busy && ! recents.isEmpty();
    for (auto* c : std::initializer_list<juce::Component*> { &strip, &detuneOption, &startOption, &clip }) c->setVisible (! showRecents);
    strip.setAlpha (has ? 1.0f : 0.5f);
    strip.setInterceptsMouseClicks (has, false);
    if (recents.isVisible() != showRecents) recents.setVisible (showRecents);
    steps.setCurrent (! has ? 0 : ! proc.listened ? 1 : ! proc.exported ? 2 : 3);

    // ---- the three numbers ----
    if (! has)
        for (auto* t : { &keyTile, &tuneTile, &tempoTile }) t->set ({}, {}, {}, {});
    else
    {
        static const VoxText same { "The same notes as ", "Те же ноты, что " }, maybe { "Or maybe ", "А может, " }, mine { "Your choice", "Твой выбор" };
        const int rel = (info.tonic + (info.minor ? 3 : 9)) % 12;
        juce::String line = same.get() + keyText (rel, ! info.minor);
        if (proc.isKeyChanged()) line = mine.get() + ". " + line;
        else if (info.unsureOfKey())
        {
            // neighbours differ in one note: name it, that is all there is to listen for
            BeatInfo other = info;
            other.tonic = info.altTonic;
            other.minor = info.altMinor;
            juce::StringArray here, there;
            for (int k = 0; k < 12; ++k)
                if (info.isInScale (k) != other.isInScale (k)) (info.isInScale (k) ? here : there).add (BeatInfo::noteName (k));
            static const VoxText with { ": it has ", ": там " }, instead { ", not ", " вместо " }, ear { ". Check by ear", ". Проверь на слух" };
            line = maybe.get() + keyText (info.altTonic, info.altMinor) + (here.size() == 1 ? with.get() + there[0] + instead.get() + here[0] : ear.get());
        }
        keyTile.set (keyText (info.tonic, info.minor), {}, line, keyText (info.tonic, info.minor));

        static const VoxText cents { "cents", "центов" }, fine { "Standard tuning, nothing to change", "Обычный строй, менять ничего не надо" }, gone { "Removed: the clip is at A = 440 Hz", "Убран: клип будет в строе A = 440 Гц" },
            tuning { "The beat is tuned to A = ", "Бит настроен на A = " }, hz { " Hz", " Гц" }, unsure { "Hard to tell: few clear notes", "Не уверен: мало чистых нот" };
        const juce::String a = juce::String (info.referenceHz(), 1);
        tuneTile.set (proc.removeDetune ? "0" : signedInt (info.cents), cents.get(),
                      info.tuningConfidence < 0.15f ? unsure.get() : proc.removeDetune ? gone.get() : tuned (info) ? fine.get() : tuning.get() + a + hz.get(),
                      proc.removeDetune ? "0" : juce::String (juce::roundToInt (info.cents)));

        static const VoxText none { "No steady beat found", "Ровный ритм не найден" }, matches { "The project has the same tempo", "В проекте такой же темп" }, project { "Your project is at ", "В проекте сейчас " },
            alone { "Set the same in your project", "Поставь такой же в проекте" };
        const double bpm = proc.getBpm(), host = proc.getHostBpm();
        tempoTile.set (bpm > 0.0 ? number (bpm) : "?", bpm > 0.0 ? "BPM" : "", bpm <= 0.0 ? none.get() : host <= 0.0 ? alone.get() : std::abs (host - bpm) < 0.02 ? matches.get() : project.get() + number (host),
                       bpm > 0.0 ? number (bpm) : juce::String());
    }
    detuneOption.set (proc.removeDetune, has && (proc.removeDetune || ! tuned (info)));
    startOption.set (proc.fromFirstBeat, has && info.bpm > 0.0 && info.firstBeat > 0.002);

    // ---- what to do now ----
    struct Say { VoxText title, text; };
    static const Say issues[] =
    {
        {},
        { { "That is not a YouTube link", "Это не ссылка на YouTube" }, { "Open the video, copy its address and press \"Paste the link\"", "Открой видео, скопируй его адрес и нажми «Вставить ссылку»" } },
        { { "No internet connection", "Нет связи с интернетом" }, { "Check the connection and try again. A file from your computer opens without it", "Проверь подключение и попробуй снова. Файл с компьютера откроется и без него" } },
        { { "The downloader could not be prepared", "Не вышло подготовить загрузчик" }, { "It comes from github.com. An antivirus or a network filter may be in the way", "Он берётся с github.com. Мог помешать антивирус или фильтр сети" } },
        { { "This video is not available", "Это видео недоступно" }, { "It was removed or is closed in your country. Try another link", "Его удалили или закрыли в твоей стране. Попробуй другую ссылку" } },
        { { "This video is behind a sign-in", "Видео открыто не всем" }, { "Private, 18+ or for members. Such videos can't be downloaded", "Оно приватное, 18+ или для спонсоров. Такие скачать нельзя" } },
        { { "This is a live stream", "Это прямой эфир" }, { "Wait until it ends, or take another link", "Подожди, пока он закончится, или возьми другую ссылку" } },
        { { "Too long or a live stream", "Слишком длинное или прямой эфир" }, { "Up to 15 minutes works. Look for the beat as a separate video", "Можно до 15 минут. Поищи этот бит отдельным видео" } },
        { { "YouTube refused the download", "YouTube не отдал звук" }, { "It does that at times. Wait a few minutes or switch off your VPN, then try again", "Такое бывает. Подожди пару минут или выключи VPN и попробуй снова" } },
        { { "No suitable sound in this video", "В видео нет подходящего звука" }, { "Try another link or open a file", "Попробуй другую ссылку или открой файл" } },
        { { "The file could not be saved", "Не вышло сохранить файл" }, { "Check the free space and the folder Music / Aeth Beats", "Проверь место на диске и папку «Музыка / Aeth Beats»" } },
        { { "That did not work", "Не получилось" }, { "Try again. If it repeats, the details are under the gear", "Попробуй ещё раз. Если повторится, подробности есть под шестерёнкой" } },
        { { "This file does not open", "Этот файл не открывается" }, { "WAV, MP3, FLAC, AIFF or OGG longer than three seconds works", "Подойдёт WAV, MP3, FLAC, AIFF или OGG длиннее трёх секунд" } },
        { { "The beat's file is gone", "Файл бита не найден" }, { "It was moved or deleted. It can be downloaded once more", "Его переместили или удалили. Можно скачать ещё раз" } },
    };
    auto& button = guide.action;
    bool showButton = false;
    juce::String title, text;
    if (busy)
    {
        static const Say say { { "One moment", "Секунду" }, { "Then you will see the key, the detune and the tempo", "Скачаю бит и сам найду тональность, детюн и темп" } };
        title = say.title.get(); text = say.text.get();
    }
    else if (status.issue != Issue::none)
    {
        const auto& say = issues[(int) status.issue];
        title = say.title.host(); text = say.text.host();
        const bool again = status.issue == Issue::offline || status.issue == Issue::tools || status.issue == Issue::refused || status.issue == Issue::other || status.issue == Issue::disk || status.issue == Issue::fileGone;
        if (again && proc.getBeat() == nullptr)
        {
            showButton = true;
            button.setText ({ "Try again", "Ещё раз" });
            button.onClick = [this] { proc.retry(); };
        }
    }
    else if (! has)
    {
        static const Say say { { "Paste a link to a beat", "Вставь ссылку на бит" }, { "Copy the address of a YouTube video and press the button. Key, detune and tempo appear by themselves",
                                                                                      "Скопируй адрес видео на YouTube и нажми кнопку. Тональность, детюн и темп найдутся сами" } };
        title = say.title.get(); text = say.text.get();
    }
    else if (stillTicks > 12)
    {
        static const Say say { { "No sound?", "Нет звука?" }, { "The effect is not running in %HOST. Press Play there once, or check the sound device", "Эффект в %HOST пока не запущен. Нажми там Play один раз или проверь звуковую карту" } };
        title = say.title.host(); text = say.text.host();
    }
    else if (! proc.listened)
    {
        static const Say say { { "Check it by ear", "Проверь на слух" }, { "Play the beat and press the marked keys. If they fit, the key is right", "Включи бит и понажимай отмеченные клавиши. Звучат в лад, значит тональность верная" } };
        title = say.title.get(); text = say.text.get();
        showButton = true;
        button.setText ({ "Listen", "Слушать" }, "play");
        button.onClick = [this] { proc.play (0.0); };
    }
    else
    {
        static const VoxText set { "Now set up the autotune and the tempo", "Теперь настрой автотюн и темп" }, done { "The beat is in the song", "Бит в песне" }, tempo { ", project tempo ", ", темп проекта " };
        title = proc.exported ? done.get() : set.get();
        // what to type in, in the words autotune plug-ins use
        text = "Key " + BeatInfo::noteName (info.tonic) + ", Scale " + (info.minor ? "Minor" : "Major");
        if (! proc.removeDetune && ! tuned (info) && info.tuningConfidence >= 0.15f) text << ", Detune " << signedInt (info.cents);
        if (proc.getBpm() > 0.0) text << tempo.get() << number (proc.getBpm());
        if (! proc.exported)
        {
            static const VoxText drag { ". Then drag the clip into the playlist", ". Потом тащи клип в плейлист" };
            text << drag.get();
        }
    }
    if (button.isVisible() != showButton) button.setVisible (showButton);
    guide.resized();
    guide.setTexts (title, text);
}

//==============================================================================
void IntakeEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme.bg);
    if (mist.isValid())
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (0, 0, getWidth(), 190);
        g.setOpacity (0.55f);
        g.drawImage (mist, juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth(), 190.0f), juce::RectanglePlacement::fillDestination);
        g.setGradientFill ({ theme.bg.withAlpha (0.0f), 0.0f, 40.0f, theme.bg, 0.0f, 190.0f, false });
        g.fillRect (0, 0, getWidth(), 190);
    }
    g.setColour (theme.ink);
    for (auto* d : intakeLogo) g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (0.2f).translated (45.0f, 38.0f));
    const auto nameFont = VoxLookAndFeel::display (27.0f);
    g.setFont (nameFont);
    g.drawText ("Intake", 76, 20, 200, 36, juce::Justification::centredLeft);
    static const VoxText tagline { "Beats by link, with key and tempo", "Бит по ссылке, сразу с тональностью и темпом" };
    const int x = 76 + (int) widthOf (nameFont, "Intake") + 14;
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (14.0f));
    g.drawFittedText (tagline.get(), x, 22, languageButton.getX() - x - 8, 36, juce::Justification::centredLeft, 1, 0.85f);

    if (proc.getBeat() != nullptr && ! proc.isBusy())
    {
        static const VoxText notes { "Notes that fit", "Подходящие ноты" };
        const auto info = proc.getInfo();
        juce::StringArray names;
        for (int i = 0; i < 12; ++i)
            if (info.isInScale (info.tonic + i)) names.add (BeatInfo::noteName (info.tonic + i));
        auto n = notesArea;
        g.setColour (theme.inkSoft);
        g.setFont (VoxLookAndFeel::font (13.5f, true));
        g.drawText (notes.get(), n.removeFromTop (22), juce::Justification::centredLeft);
        g.setColour (theme.ink);
        g.setFont (VoxLookAndFeel::font (15.0f, true));
        g.drawFittedText (names.joinIntoString ("  "), n.removeFromTop (44), juce::Justification::topLeft, 2, 0.9f);
    }

    auto f = footerArea.reduced (26, 0);
    const auto dot = f.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f);
    g.setColour (theme.inkSoft.withAlpha (hint.isEmpty() ? 0.45f : 0.9f));
    g.drawEllipse (dot.reduced (0.7f), 1.2f);
    g.setFont (VoxLookAndFeel::font (11.5f, true));
    g.drawText ("i", dot, juce::Justification::centred, false);
    static const VoxText idle { "Point at anything: its explanation appears here", "Наведи мышку на что угодно: здесь появится объяснение" };
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText (hint.isEmpty() ? idle.get() : hint, f.withTrimmedLeft (9), juce::Justification::centredLeft, 1, 0.85f);
}

void IntakeEditor::paintOverChildren (juce::Graphics& g)
{
    if (! dragOver) return;
    g.fillAll (theme.bg.withAlpha (0.86f));
    const auto r = getLocalBounds().toFloat().reduced (22.0f);
    juce::Path outline, dashed;
    outline.addRoundedRectangle (r, 20.0f);
    const float dashes[] = { 9.0f, 8.0f };
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (theme.ink.withAlpha (0.6f));
    g.fillPath (dashed);
    static const VoxText drop { "Let go to open the beat", "Отпусти, и я открою бит" };
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::display (28.0f));
    g.drawText (drop.get(), r, juce::Justification::centred);
}

void IntakeEditor::resized()
{
    auto r = getLocalBounds();
    help.setBounds (r);
    auto h = r.removeFromTop (72).withTrimmedTop (20).withHeight (36).reduced (22, 0);
    gearButton.setBounds (h.removeFromRight (38));
    helpButton.setBounds (h.removeFromRight (36));
    languageButton.setBounds (h.removeFromRight (42));
    footerArea = r.removeFromBottom (40);
    r.reduce (24, 0);
    steps.setBounds (r.removeFromTop (32));
    r.removeFromTop (14);
    guide.setBounds (r.removeFromTop (68));
    r.removeFromTop (8);
    card.setBounds (r.removeFromTop (156));
    r.removeFromTop (12);

    auto tiles = r.removeFromTop (128);
    const int w = (tiles.getWidth() - 24) / 3;
    keyTile.setBounds (tiles.removeFromLeft (w));
    tiles.removeFromLeft (12);
    tempoTile.setBounds (tiles.removeFromRight (w));
    tiles.removeFromRight (12);
    tuneTile.setBounds (tiles);
    r.removeFromTop (14);
    recents.setBounds (r.withTrimmedBottom (4));

    auto notes = r.removeFromTop (76);
    notesArea = notes.removeFromLeft (190).withTrimmedLeft (2);
    strip.setBounds (notes);
    r.removeFromTop (14);
    auto row = r.removeFromTop (92);
    auto options = row.removeFromLeft (190);
    detuneOption.setBounds (options.removeFromTop (44).withTrimmedLeft (2));
    startOption.setBounds (options.removeFromTop (44).withTrimmedLeft (2));
    clip.setBounds (row);
}

//==============================================================================
bool IntakeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (isAudioFile (juce::File (f))) return true;
    return false;
}

void IntakeEditor::filesDropped (const juce::StringArray& files, int, int)
{
    setDragOver (false);
    for (auto& f : files)
        if (isAudioFile (juce::File (f)))
        {
            // our own clip let go over our own window
            if (juce::File (f) != proc.getClip()) proc.loadFile (juce::File (f));
            break;
        }
}

void IntakeEditor::mouseMove (const juce::MouseEvent& e)
{
    juce::String found;
    for (auto* c = e.originalComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (c->getProperties().contains ("hintRu"))
        {
            found = c->getProperties()[VoxSettings::russian() ? "hintRu" : "hintEn"].toString();
            break;
        }
    if (hint != found)
    {
        hint = found;
        repaint (footerArea);
    }
}

void IntakeEditor::chooseFile()
{
    static const VoxText title { "Open a beat", "Открыть бит" };
    chooser = std::make_unique<juce::FileChooser> (title.get(), IntakeProcessor::getBeatsFolder().isDirectory() ? IntakeProcessor::getBeatsFolder() : juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg;*.m4a;*.webm");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile()) proc.loadFile (c.getResult());
    });
}

void IntakeEditor::showKeyMenu()
{
    const auto info = proc.getInfo();
    const auto found = proc.getBeat()->info;
    juce::PopupMenu m, minors, majors;
    const auto id = [] (int tonic, bool minor) { return 1 + tonic * 2 + (minor ? 1 : 0); };
    const auto item = [&] (juce::PopupMenu& to, int tonic, bool minor) { to.addItem (id (tonic, minor), keyText (tonic, minor), true, tonic == info.tonic && minor == info.minor); };
    static const VoxText likely { "Most likely", "Вероятнее всего" }, min { "Any minor", "Любой минор" }, maj { "Any major", "Любой мажор" };
    m.addSectionHeader (likely.get());
    item (m, found.tonic, found.minor);
    const int rel = (found.tonic + (found.minor ? 3 : 9)) % 12;
    item (m, rel, ! found.minor);
    item (m, found.altTonic, found.altMinor);
    m.addSeparator();
    for (int i = 0; i < 12; ++i) { item (minors, i, true); item (majors, i, false); }
    m.addSubMenu (min.get(), minors);
    m.addSubMenu (maj.get(), majors);
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&keyButton), [safe = juce::Component::SafePointer<IntakeEditor> (this)] (int r)
    {
        if (safe == nullptr || r == 0) return;
        safe->proc.setKey ((r - 1) / 2, (r - 1) % 2 == 1);
        safe->proc.playNote (KeyStrip::lowest + (r - 1) / 2);
    });
}

void IntakeEditor::showSettingsMenu()
{
    static const VoxText open { "Open a beat...", "Открыть бит..." }, folder { "Folder with my beats", "Папка с моими битами" }, page { "Open the video in the browser", "Открыть видео в браузере" },
        lang { "Русский язык", "English" }, details { "Copy details of the last error", "Скопировать подробности ошибки" };
    const auto beat = proc.getBeat();
    const auto status = proc.getStatus();
    juce::PopupMenu m;
    m.addItem (1, open.get(), ! proc.isBusy());
    m.addItem (2, folder.get());
    m.addItem (3, page.get(), beat != nullptr && YouTubeLink::parse (beat->url).isValid());
    m.addSeparator();
    m.addItem (4, details.get(), status.details.isNotEmpty());
    m.addItem (5, lang.get());
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearButton), [safe = juce::Component::SafePointer<IntakeEditor> (this), details = status.details] (int r)
    {
        if (safe == nullptr) return;
        switch (r)
        {
            case 1: safe->chooseFile(); break;
            case 2: IntakeProcessor::getBeatsFolder().createDirectory(); IntakeProcessor::getBeatsFolder().startAsProcess(); break;
            case 3: if (auto b = safe->proc.getBeat()) juce::URL (YouTubeLink::parse (b->url).getUrl()).launchInDefaultBrowser(); break;
            case 4: juce::SystemClipboard::copyTextToClipboard (details); break;
            case 5: safe->setLanguage (! VoxSettings::russian()); break;
            default: break;
        }
    });
}

void IntakeEditor::setLanguage (bool ru)
{
    VoxSettings::setRussian (ru);
    hint.clear();
    card.resized();
    keyTile.resized();
    refreshNow();
    std::function<void (juce::Component&)> all = [&all] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
}
