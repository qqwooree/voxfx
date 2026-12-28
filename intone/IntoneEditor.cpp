#include "IntoneEditor.h"
#include "IntoneLogo.h"
#include "VoxBinary.h"

using namespace music;
using Listening = IntoneProcessor::Listening;
using Issue = IntoneProcessor::Issue;

static const juce::Colour paper { 0xfff4f5f5 };
static const VoxTheme& themeOf (const juce::Component& c)
{
    static const auto fallback = VoxTheme::aeth();
    if (auto* lf = dynamic_cast<VoxLookAndFeel*> (&c.getLookAndFeel())) return lf->theme;
    return fallback;
}
static float widthOf (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }
static float unit (float v) { return juce::jlimit (0.0f, 1.0f, v); }
static juce::String shortKey (const Key& k) { return noteName (k.tonic) + (k.minor ? " minor" : " major"); }
static bool isMidi (const juce::File& f) { return f.hasFileExtension ("mid;midi;smf"); }

static VoxText mannerText (const juce::String& id)
{
    static const std::pair<const char*, VoxText> all[] =
    {
        { "hold", { "Holds the chord", "Держит аккорд" } },          { "hits", { "Hits in rhythm", "Бьёт ритмом" } },             { "broken", { "Note by note", "Перебирает ноты" } },
        { "long", { "Long notes", "Тянет длинные ноты" } },          { "bounce", { "Bounces", "Качает" } },                       { "drive", { "Drives", "Идёт напористо" } },
        { "slides", { "Jumps an octave", "Прыгает на октаву" } },    { "walk", { "Walks between chords", "Гуляет между аккордами" } },
        { "answer", { "Answers the melody", "Отвечает мелодии" } },  { "high", { "Pattern up high", "Перебор сверху" } },         { "together", { "Moves with the melody", "Идёт вместе с мелодией" } }
    };
    for (auto& [name, text] : all) if (id == name) return text;
    return {};
}

//==============================================================================
SongCard::SongCard (IntoneProcessor& p)
    : recordButton (VoxButton::Style::light, { "Record a melody", "Записать мелодию" }, {}, 16.0f),
      fileButton (VoxButton::Style::outlineOnDark, { "Open MIDI", "Открыть MIDI" }),
      exampleButton (VoxButton::Style::quietOnDark, { "Try an example", "Послушать пример" }, "play", 14.0f),
      cancelButton (VoxButton::Style::outlineOnDark, { "Cancel", "Отмена" }, {}, 14.0f),
      doneButton (VoxButton::Style::light, { "Done", "Готово" }, {}, 14.0f),
      playButton (VoxButton::Style::light, {}, "play"),
      changeButton (VoxButton::Style::quietOnDark, { "Another melody", "Другая мелодия" }, {}, 13.0f),
      melodyButton (VoxButton::Style::quietOnDark, { "Melody", "Мелодия" }, {}, 13.0f),
      previousButton (VoxButton::Style::quietOnDark, {}, "chevronLeft"),
      nextButton (VoxButton::Style::quietOnDark, {}, "chevronRight"),
      proc (p)
{
    for (auto& l : light) l = std::make_unique<VoxFade> (*this, 14.0f, 1.0f);
    for (auto* b : { &recordButton, &fileButton, &exampleButton, &cancelButton, &doneButton, &playButton, &changeButton, &melodyButton, &previousButton, &nextButton }) addChildComponent (b);
    playButton.onClick = [this] { proc.isPlaying() ? proc.stop() : proc.play(); };
    recordButton.onClick = [this] { proc.startListening(); };
    exampleButton.onClick = [this] { proc.loadExample(); };
    cancelButton.onClick = [this] { proc.finishListening (false); };
    doneButton.onClick = [this] { proc.finishListening (true); };
    changeButton.onClick = [this] { proc.clear(); };
    melodyButton.onClick = [this] { proc.melodyOn = ! proc.melodyOn; refresh(); };
    previousButton.onClick = [this] { proc.stepHarmony (-1); };
    nextButton.onClick = [this] { proc.stepHarmony (1); };
}

void SongCard::refresh()
{
    const bool listening = proc.getListening() != Listening::off, has = ! listening && ! proc.getMelody().isEmpty(), empty = ! listening && ! has;
    for (auto* b : { &recordButton, &fileButton, &exampleButton }) b->setVisible (empty);
    cancelButton.setVisible (listening);
    doneButton.setVisible (proc.getListening() == Listening::hearing);
    for (auto* b : { &playButton, &changeButton, &melodyButton, &previousButton, &nextButton }) b->setVisible (has);
    playButton.setText ({}, proc.isPlaying() ? "stop" : "play");
    melodyButton.setText (proc.melodyOn ? VoxText { "Melody: on", "Мелодия слышна" } : VoxText { "Melody: off", "Мелодия молчит" });
    light[3]->to (proc.melodyOn ? 1.0f : 0.35f);
    if (listening || (has && proc.isSounding())) startTimerHz (60);
    shownPosition = has && proc.isSounding() ? (float) proc.getPosition() : -1.0f;
    resized();
    repaint();
}

void SongCard::setSpotlight (int part)
{
    for (int p = 0; p < numParts; ++p) light[(size_t) p]->to (part < 0 || part == p ? 1.0f : 0.16f);
}

void SongCard::timerCallback()
{
    const bool listening = proc.getListening() != Listening::off;
    pulse += 1.0f / 60.0f;
    if (! listening && ! proc.isSounding() && shownPosition < 0.0f) { stopTimer(); return; }
    shownPosition = proc.isSounding() ? (float) proc.getPosition() : -1.0f;
    repaint();
}

juce::Rectangle<float> SongCard::roll() const { return getLocalBounds().toFloat().withTrimmedTop (44.0f).withTrimmedBottom (42.0f).reduced (52.0f, 0.0f); }
juce::Rectangle<float> SongCard::lane() const { return getLocalBounds().toFloat().removeFromBottom (38.0f).withTrimmedBottom (9.0f).reduced (52.0f, 0.0f); }

void SongCard::resized()
{
    auto r = getLocalBounds();
    {
        const int w1 = recordButton.getIdealWidth() + 26, w2 = fileButton.getIdealWidth() + 14;
        auto row = r.withSizeKeepingCentre (w1 + 10 + w2, 46).translated (0, -8);
        recordButton.setBounds (row.removeFromLeft (w1));
        row.removeFromLeft (10);
        fileButton.setBounds (row);
        exampleButton.setBounds (r.withSizeKeepingCentre (exampleButton.getIdealWidth() + 8, 32).translated (0, 46));
    }
    {
        auto row = r.reduced (16).removeFromBottom (36);
        cancelButton.setBounds (row.removeFromRight (cancelButton.getIdealWidth()));
        row.removeFromRight (8);
        doneButton.setBounds (row.removeFromRight (doneButton.getIdealWidth() + 8));
    }
    auto top = r.reduced (10, 8).removeFromTop (30);
    playButton.setBounds (top.removeFromLeft (48));
    changeButton.setBounds (top.removeFromRight (changeButton.getIdealWidth()));
    melodyButton.setBounds (top.removeFromRight (melodyButton.getIdealWidth()));
    const auto l = lane().toNearestInt();
    previousButton.setBounds (l.getX() - 40, l.getY() - 1, 34, l.getHeight() + 2);
    nextButton.setBounds (l.getRight() + 6, l.getY() - 1, 34, l.getHeight() + 2);
}

void SongCard::seek (float x)
{
    const auto& song = proc.getSong();
    if (song.chords.empty() || ! playButton.isVisible()) return;
    proc.seek (unit ((x - roll().getX()) / roll().getWidth()) * song.beats);
    if (! proc.isPlaying()) proc.play();
}

void SongCard::mouseDown (const juce::MouseEvent& e)
{
    if (roll().contains (e.position)) seek (e.position.x);
}

void SongCard::paintNotes (juce::Graphics& g, const Notes& notes, juce::Colour c, double beats, juce::Range<int> pitches, float h, bool live)
{
    const auto r = roll();
    const float row = r.getHeight() / (float) juce::jmax (1, pitches.getLength());
    for (auto& n : notes)
    {
        const float x = r.getX() + (float) (n.start / beats) * r.getWidth(), w = juce::jmax (3.0f, (float) (n.length / beats) * r.getWidth() - 1.5f);
        const float y = r.getBottom() - ((float) (n.pitch - pitches.getStart()) + 0.5f) * row;
        const bool now = live && shownPosition >= n.start && shownPosition < n.end();
        g.setColour (now ? c.interpolatedWith (juce::Colours::white, 0.65f).withMultipliedAlpha (1.25f) : c);
        g.fillRoundedRectangle (x, y - h * 0.5f - (now ? 0.6f : 0.0f), w, h + (now ? 1.2f : 0.0f), juce::jmin (h * 0.5f, 2.2f));
    }
}

void SongCard::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat();
    g.setColour (t.waveBg);
    g.fillRoundedRectangle (r, 16.0f);
    const auto a = roll();
    const auto grid = [&] (double beats, int perBar)
    {
        for (int b = 0; b <= (int) beats; ++b)
        {
            const bool bar = b % perBar == 0;
            if (! bar && beats > 34) continue;
            g.setColour (paper.withAlpha (bar ? 0.13f : 0.05f));
            g.fillRect (a.getX() + (float) (b / beats) * a.getWidth() - 0.5f, a.getY(), 1.0f, a.getHeight());
        }
    };

    if (const auto listening = proc.getListening(); listening != Listening::off)
    {
        const auto heard = proc.getHeard();
        double end = 16.0;
        int low = 58, high = 82;
        for (auto& n : heard) { end = juce::jmax (end, n.end()); low = juce::jmin (low, n.pitch - 3); high = juce::jmax (high, n.pitch + 3); }
        end = std::ceil (end / 16.0) * 16.0;
        grid (end, 4);
        paintNotes (g, heard, paper, end, { low, high }, 6.0f, false);
        static const VoxText wait { "Waiting for the first note", "Жду первую ноту" }, hearing { "Recording", "Записываю" };
        const float beat = 0.5f + 0.5f * std::sin (pulse * 4.2f);
        const auto dot = juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ 24.0f, 24.0f });
        g.setColour (juce::Colour (0xffe0483c).withAlpha (0.45f + 0.55f * beat));
        g.fillEllipse (dot.expanded (beat * 1.2f));
        g.setColour (paper);
        g.setFont (VoxLookAndFeel::font (15.0f, true));
        g.drawText (listening == Listening::waiting ? wait.get() : hearing.get(), 40, 10, 300, 28, juce::Justification::centredLeft);
        return;
    }
    if (proc.getMelody().isEmpty()) return;

    // ---- the loop ----
    const auto& song = proc.getSong();
    int low = 127, high = 0;
    const auto reach = [&] (const Notes& notes) { for (auto& n : notes) { low = juce::jmin (low, n.pitch); high = juce::jmax (high, n.pitch); } };
    reach (song.melody);
    for (int p : { (int) chordPart, (int) secondPart }) reach (song.parts[(size_t) p]);
    // the bass keeps its own strip at the bottom, two octaves of empty space would only make everything smaller
    int bassLow = 127, bassHigh = 0;
    for (auto& n : song.parts[bassPart]) { bassLow = juce::jmin (bassLow, n.pitch); bassHigh = juce::jmax (bassHigh, n.pitch); }
    const int gap = 3, bassRows = juce::jmax (6, bassHigh - bassLow + 1);
    const juce::Range<int> pitches { low - 1 - gap - bassRows, high + 2 };
    grid (song.beats, song.beatsPerBar);
    const float row = a.getHeight() / (float) pitches.getLength(), h = juce::jlimit (3.0f, 7.0f, row * 1.25f);
    const auto shade = [this] (Part p) { return (proc.isOn (p) ? 1.0f : 0.18f) * (float) *light[(size_t) p]; };
    Notes bass = song.parts[bassPart];
    for (auto& n : bass) n.pitch += low - 1 - gap - bassRows - bassLow + 1;
    paintNotes (g, song.parts[chordPart], paper.withAlpha (0.34f * shade (chordPart)), song.beats, pitches, h, proc.isOn (chordPart));
    paintNotes (g, bass, juce::Colour (0xffa9b4b0).withAlpha (0.72f * shade (bassPart)), song.beats, pitches, h + 1.0f, proc.isOn (bassPart));
    paintNotes (g, song.parts[secondPart], juce::Colour (0xffd9b98a).withAlpha (shade (secondPart)), song.beats, pitches, h, proc.isOn (secondPart));
    paintNotes (g, song.melody, paper.withAlpha (juce::jmin (1.0f, 0.2f + 0.8f * (float) *light[3])), song.beats, pitches, h + 0.5f, true);

    // ---- what it is ----
    const auto& m = proc.getMelody();
    static const VoxText bars[] = { { "1 bar", "1 такт" }, { "2 bars", "2 такта" }, { "4 bars", "4 такта" }, { "8 bars", "8 тактов" }, { "16 bars", "16 тактов" } };
    const int which = m.bars == 1 ? 0 : m.bars == 2 ? 1 : m.bars == 4 ? 2 : m.bars == 8 ? 3 : 4;
    auto head = juce::Rectangle<float> (68.0f, 8.0f, (float) melodyButton.getX() - 76.0f, 30.0f);
    const auto nameFont = VoxLookAndFeel::font (15.0f, true);
    const auto tail = bars[which].get();
    const float tw = widthOf (VoxLookAndFeel::font (13.0f), tail) + 6.0f, nw = juce::jmin (widthOf (nameFont, proc.getMelodyName()) + 2.0f, head.getWidth() - tw - 10.0f);
    g.setColour (paper);
    g.setFont (nameFont);
    g.drawText (proc.getMelodyName(), head.removeFromLeft (nw), juce::Justification::centredLeft, true);
    g.setColour (paper.withAlpha (0.55f));
    g.setFont (VoxLookAndFeel::font (13.0f));
    g.drawText (tail, head.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);

    // ---- the chords under their notes ----
    const auto l = lane();
    for (auto& c : song.chords)
    {
        const auto box = juce::Rectangle<float> (l.getX() + (float) (c.start / song.beats) * l.getWidth(), l.getY(), (float) (c.length / song.beats) * l.getWidth(), l.getHeight()).reduced (1.5f, 0.0f);
        const bool now = shownPosition >= c.start && shownPosition < c.start + c.length;
        g.setColour (paper.withAlpha (now ? 0.92f : 0.10f));
        g.fillRoundedRectangle (box, 7.0f);
        g.setColour (now ? t.ink : paper);
        const auto name = c.name (proc.getChoice().key);
        float size = 14.5f;
        while (size > 9.5f && widthOf (VoxLookAndFeel::font (size, true), name) > box.getWidth() - 6.0f) size -= 0.5f;
        g.setFont (VoxLookAndFeel::font (size, true));
        g.drawText (name, box, juce::Justification::centred, false);
    }
    if (shownPosition >= 0.0f)
    {
        const float x = a.getX() + shownPosition / (float) song.beats * a.getWidth();
        g.setColour (paper.withAlpha (0.85f));
        g.fillRoundedRectangle (x - 0.8f, a.getY() - 2.0f, 1.6f, a.getHeight() + 4.0f, 0.8f);
    }
}

//==============================================================================
juce::Rectangle<float> DensityBar::track() const
{
    static const VoxText simple { "Calmer", "Проще" }, busy { "Busier", "Гуще" };
    const auto f = VoxLookAndFeel::font (12.5f);
    return getLocalBounds().toFloat().withTrimmedLeft (widthOf (f, simple.get()) + 16.0f).withTrimmedRight (widthOf (f, busy.get()) + 16.0f);
}

void DensityBar::move (float x)
{
    const float v = std::round (unit ((x - track().getX()) / track().getWidth()) * 10.0f) / 10.0f;
    at.to (v);
    if (juce::exactlyEqual (v, sent)) return;
    sent = v;
    if (onChange != nullptr) onChange (v);
}

void DensityBar::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    static const VoxText simple { "Calmer", "Проще" }, busy { "Busier", "Гуще" };
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    g.setColour (t.inkSoft.withAlpha (alpha));
    g.setFont (VoxLookAndFeel::font (12.5f));
    g.drawText (simple.get(), getLocalBounds(), juce::Justification::centredLeft, false);
    g.drawText (busy.get(), getLocalBounds(), juce::Justification::centredRight, false);
    const auto r = track();
    const float y = r.getCentreY(), x = r.getX() + unit (at) * r.getWidth();
    g.setColour (t.ink.withAlpha (0.16f * alpha));
    g.fillRoundedRectangle (r.withSizeKeepingCentre (r.getWidth(), 4.0f), 2.0f);
    g.setColour (t.ink.withAlpha (alpha));
    g.fillRoundedRectangle (r.getX(), y - 2.0f, x - r.getX(), 4.0f, 2.0f);
    g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ x, y }));
}

//==============================================================================
MidiHandle::MidiHandle (IntoneProcessor& p, int whichPart, const VoxText& label) : proc (p), part (whichPart), text (label) {}

void MidiHandle::refresh()
{
    bool any = false;
    for (int p = 0; p < numParts; ++p) any = any || proc.isOn ((Part) p);
    usable = ! proc.getSong().chords.empty() && proc.getListening() == Listening::off && (part >= 0 || any);
    setMouseCursor (usable ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    focus.to (usable && part < 0 && proc.listened && ! proc.exported ? 1.0f : 0.0f);
    repaint();
}

void MidiHandle::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const float h = usable ? unit (over) : 0.0f, f = unit (focus), hot = juce::jmax (h, f), alpha = usable ? 1.0f : 0.4f;
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    const float corner = part < 0 ? 12.0f : 9.0f;
    const bool dark = part < 0;
    if (f > 0.01f)
    {
        g.setColour (t.ink.withAlpha (0.10f * f));
        g.fillRoundedRectangle (r.expanded (1.5f), corner + 2.0f);
    }
    const auto body = r.reduced (f);
    g.setColour (dark ? t.ink.interpolatedWith (juce::Colour (0xff474a48), h).withAlpha (alpha) : t.ink.withAlpha ((0.06f + 0.06f * h) * alpha));
    g.fillRoundedRectangle (body, corner);
    const auto fg = (dark ? paper : t.ink).withAlpha (alpha * (dark ? 1.0f : 0.75f + 0.25f * hot));
    const auto font = VoxLookAndFeel::font (dark ? 16.0f : 13.5f, true);
    const auto label = text.host();
    const float tw = juce::jmin (widthOf (font, label), body.getWidth() - 40.0f), x = body.getCentreX() - (tw + 20.0f) * 0.5f;
    g.setColour (fg);
    for (int i = 0; i < 6; ++i) g.fillEllipse (x + (float) (i % 2) * 5.0f, body.getCentreY() - 6.3f + (float) (i / 2) * 5.0f, 2.7f, 2.7f);
    g.setFont (font);
    g.drawFittedText (label, juce::Rectangle<float> (x + 20.0f, body.getY(), tw + 4.0f, body.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void MidiHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (! usable || dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto file = proc.writeFile (part);
    if (! file.existsAsFile()) return;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
        [safe = juce::Component::SafePointer<MidiHandle> (this)] { if (safe != nullptr && safe->onTaken != nullptr) safe->onTaken(); });
}

//==============================================================================
PartCard::PartCard (IntoneProcessor& p, Part which, const VoxText& name)
    : previousButton (VoxButton::Style::secondary, {}, "chevronLeft"), nextButton (VoxButton::Style::secondary, {}, "chevronRight"),
      handle (p, which, { "Drag into %HOST", "Тащи в %INTO" }), proc (p), part (which), title (name)
{
    for (auto* c : std::initializer_list<juce::Component*> { &onOff, &previousButton, &nextButton, &density, &handle }) addAndMakeVisible (c);
    onOff.onClick = [this] { proc.setOn (part, onOff.getToggleState()); };
    previousButton.onClick = [this] { proc.stepVariant (part, -1); };
    nextButton.onClick = [this] { proc.stepVariant (part, 1); };
    density.onChange = [this] (float v) { proc.setDensity (part, v); };
}

void PartCard::refresh()
{
    const bool has = ! proc.getSong().chords.empty() && proc.getListening() == Listening::off;
    onOff.setToggleState (proc.isOn (part), juce::dontSendNotification);
    onOff.setEnabled (has);
    for (auto* c : std::initializer_list<juce::Component*> { &previousButton, &nextButton, &density }) { c->setEnabled (has); c->setAlpha (has ? 1.0f : 0.45f); }
    density.set (proc.getChoice().density[(size_t) part]);
    active.to (has && proc.isOn (part) ? 1.0f : 0.0f);
    handle.refresh();
    repaint();
}

void PartCard::resized()
{
    auto r = getLocalBounds().reduced (14, 12);
    onOff.setBounds (r.withHeight (26).removeFromRight (44));
    handle.setBounds (r.removeFromBottom (36).expanded (2, 0));
    r.removeFromBottom (8);
    density.setBounds (r.removeFromBottom (22));
    r.removeFromBottom (8);
    auto row = r.removeFromBottom (32);
    previousButton.setBounds (row.removeFromLeft (38));
    nextButton.setBounds (row.removeFromRight (38));
    counter = row;
}

void PartCard::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float a = 0.45f + 0.55f * unit (active);
    g.setColour (t.panel);
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (t.line.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 14.0f, 1.0f);
    auto text = getLocalBounds().reduced (14, 12);
    // the same colour as in the picture above
    const juce::Colour marks[] = { juce::Colour (0xff8f9493), juce::Colour (0xff5d6865), juce::Colour (0xffc49a5c) };
    auto top = text.removeFromTop (26);
    g.setColour (marks[part].withAlpha (a));
    g.fillRoundedRectangle (top.removeFromLeft (5).toFloat().withSizeKeepingCentre (5.0f, 18.0f), 2.5f);
    top.removeFromLeft (9);
    g.setColour (t.ink.withAlpha (a));
    g.setFont (VoxLookAndFeel::display (20.0f));
    g.drawFittedText (title.get(), top.withTrimmedRight (48), juce::Justification::centredLeft, 1, 0.8f);
    const auto& song = proc.getSong();
    const bool has = ! song.chords.empty() && proc.getListening() == Listening::off;
    g.setColour (t.inkSoft.withAlpha (a));
    g.setFont (VoxLookAndFeel::font (13.5f));
    if (has) g.drawText (mannerText (song.manner[(size_t) part]).get(), text.removeFromTop (22), juce::Justification::centredLeft, false);
    g.setColour (t.ink.withAlpha (has ? 1.0f : 0.35f));
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    static const VoxText of { " of ", " из " };
    if (has) g.drawText (juce::String (proc.getChoice().variant[(size_t) part] + 1) + of.get() + juce::String (proc.getNumVariants (part)), counter, juce::Justification::centred, false);
}

//==============================================================================
IntoneEditor::IntoneEditor (IntoneProcessor& p)
    : AudioProcessorEditor (p), proc (p), lnf (VoxTheme::aeth()), theme (lnf.theme),
      mist (juce::ImageCache::getFromMemory (VoxBinary::mist_a_jpg, VoxBinary::mist_a_jpgSize)),
      languageButton (VoxButton::Style::quiet, { "RU", "EN" }, {}, 13.0f),
      helpButton (VoxButton::Style::quiet, { "?", "?" }, {}, 17.0f),
      gearButton (VoxButton::Style::quiet, {}, "gear"),
      steps ({ { "Melody", "Мелодия" }, { "Choose", "Подбор" }, { "Into the song", "В песню" } }),
      card (p),
      genres ({ { "Trap", "Трэп" }, { "Drill", "Дрилл" }, { "Plugg", "Плагг" }, { "Phonk", "Фонк" }, { "R&B", "R&B" }, { "Lo-fi", "Лоу-фай" }, { "Pop", "Поп" }, { "House", "Хаус" } }, 13.5f),
      keyButton (VoxButton::Style::secondary, {}, {}, 14.0f),
      tempoButton (VoxButton::Style::secondary, {}, {}, 14.0f),
      everything (p, -1, { "Drag everything into %HOST", "Тащи всё сразу в %INTO" }),
      help ({ { { "Give it a melody", "Дай мелодию" }, { "Press \"Record a melody\", copy your notes into Intone's piano roll and press Play. Or drop a MIDI file on the window.",
                                                        "Нажми «Записать мелодию», скопируй свои ноты в пиано-ролл Intone и нажми Play. Или брось MIDI-файл прямо в окно." } },
              { { "Choose the genre", "Выбери жанр" }, { "Chords, bass and a second melody appear at once. The key is found by itself and can be changed.",
                                                        "Аккорды, бас и вторая мелодия появятся сразу. Тональность найдётся сама, её можно поменять." } },
              { { "Go through the variants", "Листай варианты" }, { "The arrows change the chords, the rhythm or the whole part. With the project playing you hear it together with your beat.",
                                                                   "Стрелки меняют аккорды, ритм или партию целиком. Включи проект, и подбор заиграет вместе с твоим битом." } },
              { { "Drag it into %HOST", "Тащи в %INTO" }, { "Drop a part on a channel with your own sound. These are ordinary notes, change them as you like.",
                                                           "Брось партию на канал со своим звуком. Это обычные ноты, меняй их как хочешь." } } })
{
    setLookAndFeel (&lnf);
    static const VoxText names[] = { { "Chords", "Аккорды" }, { "Bass", "Бас" }, { "Second melody", "Вторая мелодия" } };
    static const VoxText rhythmHint[] = { { "Another rhythm for the chords", "Другой ритм аккордов" }, { "Another rhythm for the bass", "Другой ритм баса" }, { "Another second melody", "Другая вторая мелодия" } };
    static const VoxText dragHint[] = { { "Only the chords: drop them on a channel with your sound", "Только аккорды: брось на канал со своим звуком" }, { "Only the bass: drop it on your 808", "Только бас: брось на канал со своим 808" },
                                        { "Only the second melody: drop it on a channel with your sound", "Только вторая мелодия: брось на канал со своим звуком" } };
    static const VoxText densityHint[] = { { "How often the chords are hit", "Как часто звучат аккорды" }, { "How many notes the bass plays", "Сколько нот играет бас" }, { "How many notes the second melody has", "Сколько нот во второй мелодии" } };
    for (int i = 0; i < numParts; ++i)
    {
        auto& c = parts[(size_t) i];
        c = std::make_unique<PartCard> (p, (Part) i, names[i]);
        setHint (c->previousButton, rhythmHint[i]);
        setHint (c->nextButton, rhythmHint[i]);
        setHint (c->handle, dragHint[i]);
        setHint (c->density, densityHint[i]);
        setHint (c->onOff, { "Switches this part on or off", "Включает и выключает эту партию" });
        c->handle.onTaken = [this, i] { proc.taken (i); };
        addAndMakeVisible (*c);
    }
    setHint (languageButton, { "Перейти на русский", "Switch to English" });
    setHint (helpButton, { "How the plug-in works, in four steps", "Как пользоваться плагином, за четыре шага" });
    setHint (gearButton, { "Folder with the MIDI files, language", "Папка с MIDI-файлами, язык" });
    setHint (card.recordButton, { "Then play your pattern or a MIDI keyboard", "После этого включи свой паттерн или сыграй на MIDI-клавиатуре" });
    setHint (card.fileButton, { "You can also drop a MIDI file onto the window", "MIDI-файл можно и просто перетащить в окно" });
    setHint (card.exampleButton, { "Shows what the plug-in does with a ready melody", "Покажет на готовой мелодии, что умеет плагин" });
    setHint (card.playButton, { "Plays the loop. A click on the notes jumps to that place", "Играет всё вместе. Клик по нотам переходит в это место" });
    setHint (card.changeButton, { "Take another melody", "Взять другую мелодию" });
    setHint (card.melodyButton, { "Whether your melody is heard here too", "Слышно ли здесь саму мелодию" });
    setHint (card.previousButton, { "Other chords for the same melody", "Другие аккорды к этой же мелодии" });
    setHint (card.nextButton, { "Other chords for the same melody", "Другие аккорды к этой же мелодии" });
    setHint (card, { "Your melody is white, the second one is golden, chords and bass are grey", "Белая: твоя мелодия, золотая: вторая, серые: аккорды и бас" });
    setHint (genres, { "Chords and rhythms of this genre", "Аккорды и ритмы этого жанра" });
    setHint (keyButton, { "Found by the melody. Choose another one if the chords sound wrong", "Нашлась по мелодии. Если аккорды звучат мимо, выбери другую" });
    setHint (tempoButton, { "Tempo of the preview. In a project it is taken from there", "Темп прослушивания. В проекте берётся оттуда" });
    setHint (followSwitch, { "Plays along while the project is running", "Играет вместе с проектом, пока он идёт" });
    setHint (everything, { "All parts that are switched on, in one file", "Все включённые партии одним файлом" });

    languageButton.onClick = [this] { setLanguage (! VoxSettings::russian()); };
    helpButton.onClick = [this] { help.setVisible (true); help.toFront (false); };
    gearButton.onClick = [this] { showSettingsMenu(); };
    card.fileButton.onClick = [this] { chooseFile(); };
    genres.onSelect = [this] (int i) { proc.setGenre ((Genre) i); };
    keyButton.onClick = [this] { showKeyMenu(); };
    tempoButton.onClick = [this] { showTempoMenu(); };
    followSwitch.onClick = [this] { proc.setFollowing (followSwitch.getToggleState()); };
    everything.onTaken = [this] { proc.taken (-1); };

    for (auto* c : std::initializer_list<juce::Component*> { &languageButton, &helpButton, &gearButton, &steps, &guide, &card, &genres, &keyButton, &tempoButton, &followSwitch, &everything }) addAndMakeVisible (c);
    addChildComponent (help);
    addMouseListener (this, true);
    setSize (width, height);
    proc.addChangeListener (this);
    startTimerHz (10);
    refreshNow();
}

IntoneEditor::~IntoneEditor()
{
    removeMouseListener (this);
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void IntoneEditor::refreshNow()
{
    card.refresh();
    for (auto& p : parts) p->refresh();
    everything.refresh();
    updateState();
    repaint();
}

void IntoneEditor::timerCallback()
{
    const int b = proc.getBlockCounter();
    stillTicks = b == lastBlock && (proc.isPlaying() || proc.getListening() != Listening::off) ? stillTicks + 1 : 0;
    lastBlock = b;
    if (proc.isSounding() || proc.getListening() != Listening::off) card.refresh();
    updateState();
}

void IntoneEditor::updateState()
{
    const auto listening = proc.getListening();
    const bool has = listening == Listening::off && ! proc.getSong().chords.empty();
    steps.setCurrent (! has ? 0 : ! proc.listened ? 1 : ! proc.exported ? 1 : 3);
    genres.setSelected ((int) proc.getChoice().genre);
    static const VoxText key { "Key", "Тональность" };
    keyButton.setEnabled (has);
    keyButton.setAlpha (has ? 1.0f : 0.5f);
    keyButton.setLabel (has ? shortKey (proc.getChoice().key) : key.get());
    tempoButton.setLabel (juce::String (juce::roundToInt (proc.getBpm())) + " BPM");
    tempoButton.setEnabled (! proc.hasHostBpm());
    followSwitch.setToggleState (proc.followHost, juce::dontSendNotification);

    struct Say { VoxText title, text; };
    static const Say start { { "Give me a melody", "Дай мне свою мелодию" }, { "I'll find chords, a bass and a second melody for it. Record it from a pattern or drop a MIDI file here",
                                                                              "Подберу к ней аккорды, бас и вторую мелодию. Запиши её из паттерна или брось сюда MIDI-файл" } },
        wait { { "Now play it", "Теперь включи мелодию" }, { "Copy the notes into Intone's piano roll and press Play in %HOST. Or play a MIDI keyboard", "Скопируй ноты в пиано-ролл Intone и нажми Play в %HOST. Или сыграй на MIDI-клавиатуре" } },
        hearing { { "I'm listening", "Слушаю" }, { "I stop by myself when the pattern comes round", "Когда паттерн пойдёт по второму кругу, остановлюсь сам" } },
        byHand { { "I'm listening", "Слушаю" }, { "Play to the end and press \"Done\"", "Доиграй до конца и нажми «Готово»" } },
        found { { "Done, have a listen", "Готово, послушай" }, { "Chords, bass and a second melody for your melody", "Аккорды, бас и вторая мелодия к твоей" } },
        choose { { "Choose what you like", "Выбери, что нравится" }, { "The arrows change chords and rhythm. Then drag the parts into %HOST", "Стрелки меняют аккорды и ритм. Потом тащи партии в %INTO" } },
        done { { "The notes are in %HOST", "Ноты в %HOST" }, { "Give them your own sounds. Switch off here what already plays there", "Поставь на них свои звуки. Что уже играет там, здесь выключи" } },
        all { { "The notes are in %HOST", "Ноты в %HOST" }, { "Give them your own sounds. I am silent now so that nothing sounds twice", "Поставь на них свои звуки. Я пока молчу, чтобы ничего не звучало дважды" } },
        silent { { "No sound?", "Нет звука?" }, { "The plug-in is not running in %HOST. Check the sound device", "Плагин в %HOST пока не запущен. Проверь звуковую карту" } };
    static const Say issues[] =
    {
        {},
        { { "This file does not open", "Этот файл не открывается" }, { "A MIDI file works, it ends in .mid. In FL Studio: piano roll menu, File, Export as MIDI", "Нужен MIDI-файл, он заканчивается на .mid. В FL Studio: меню пиано-ролла, File, Export as MIDI" } },
        { { "There are no notes in here", "Здесь нет нот" }, { "Try another file or record the melody", "Попробуй другой файл или запиши мелодию" } },
        { { "I heard no notes", "Я не услышал ни одной ноты" }, { "The notes have to be in Intone's own piano roll. Copy them there and try again", "Ноты должны лежать в пиано-ролле самого Intone. Скопируй их туда и попробуй ещё раз" } },
        { { "The file could not be saved", "Не вышло сохранить файл" }, { "Check the free space and the folder Music / Aeth MIDI", "Проверь место на диске и папку «Музыка / Aeth MIDI»" } },
    };
    auto& button = guide.action;
    bool showButton = false;
    const Say* say = &start;
    if (stillTicks > 12) say = &silent;
    else if (listening == Listening::waiting) say = &wait;
    else if (listening == Listening::hearing) say = proc.isHearingHost() ? &hearing : &byHand;
    else if (proc.getIssue() != Issue::none) say = &issues[(int) proc.getIssue()];
    else if (has && ! proc.listened)
    {
        say = &found;
        showButton = true;
        button.setText ({ "Listen", "Слушать" }, "play");
        button.onClick = [this] { proc.play(); };
    }
    else if (has) say = ! proc.exported ? &choose : proc.isQuietNow() ? &all : &done;
    if (button.isVisible() != showButton) button.setVisible (showButton);
    guide.resized();
    guide.setTexts (say->title.host(), say->text.host());
}

//==============================================================================
void IntoneEditor::paint (juce::Graphics& g)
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
    for (auto* d : intoneLogo) g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (0.19f).translated (45.0f, 37.0f));
    const auto nameFont = VoxLookAndFeel::display (27.0f);
    g.setFont (nameFont);
    g.drawText ("Intone", 76, 19, 200, 36, juce::Justification::centredLeft);
    static const VoxText tagline { "Chords, bass and a second melody for yours", "Аккорды, бас и вторая мелодия к твоей" };
    const int x = 76 + (int) widthOf (nameFont, "Intone") + 14;
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (14.0f));
    g.drawFittedText (tagline.get(), x, 21, languageButton.getX() - x - 8, 36, juce::Justification::centredLeft, 1, 0.85f);

    static const VoxText along { "Play along with %HOST", "Играть вместе с %WITH" };
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    g.drawFittedText (along.host(), followArea.withTrimmedLeft (52), juce::Justification::centredLeft, 2, 0.9f);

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

void IntoneEditor::paintOverChildren (juce::Graphics& g)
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
    static const VoxText drop { "Let go to open the melody", "Отпусти, и я открою мелодию" };
    g.setColour (theme.ink);
    g.setFont (VoxLookAndFeel::display (28.0f));
    g.drawText (drop.get(), r, juce::Justification::centred);
}

void IntoneEditor::resized()
{
    auto r = getLocalBounds();
    help.setBounds (r);
    auto h = r.removeFromTop (70).withTrimmedTop (19).withHeight (36).reduced (22, 0);
    gearButton.setBounds (h.removeFromRight (38));
    helpButton.setBounds (h.removeFromRight (36));
    languageButton.setBounds (h.removeFromRight (42));
    footerArea = r.removeFromBottom (38);
    r.reduce (24, 0);
    steps.setBounds (r.removeFromTop (30));
    r.removeFromTop (8);
    guide.setBounds (r.removeFromTop (62));
    r.removeFromTop (6);
    auto bottom = r.removeFromBottom (54);
    r.removeFromBottom (12);
    auto cards = r.removeFromBottom (186);
    r.removeFromBottom (12);
    auto row = r.removeFromBottom (38);
    r.removeFromBottom (10);
    card.setBounds (r);

    tempoButton.setBounds (row.removeFromRight (92));
    row.removeFromRight (8);
    keyButton.setBounds (row.removeFromRight (116));
    row.removeFromRight (12);
    genres.setBounds (row);
    const int w = (cards.getWidth() - 24) / 3;
    for (int i = 0; i < numParts; ++i)
    {
        parts[(size_t) i]->setBounds (cards.removeFromLeft (w));
        cards.removeFromLeft (12);
    }
    followArea = bottom.removeFromLeft (w);
    followSwitch.setBounds (followArea.withWidth (44));
    bottom.removeFromLeft (12);
    everything.setBounds (bottom);
}

//==============================================================================
bool IntoneEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (isMidi (juce::File (f)) && juce::File (f).getParentDirectory() != IntoneProcessor::getFolder()) return true;     // not our own parts on their way out
    return false;
}

void IntoneEditor::filesDropped (const juce::StringArray& files, int, int)
{
    setDragOver (false);
    for (auto& f : files) if (isMidi (juce::File (f))) { proc.loadFile (juce::File (f)); break; }
}

void IntoneEditor::mouseMove (const juce::MouseEvent& e)
{
    juce::String found;
    int part = -1;
    if (getLocalBounds().contains (e.getEventRelativeTo (this).getPosition()))
        for (auto* c = e.originalComponent; c != nullptr && c != this; c = c->getParentComponent())
        {
            for (int i = 0; i < numParts; ++i) if (c == parts[(size_t) i].get()) part = i;
            if (found.isEmpty() && c->getProperties().contains ("hintRu")) found = c->getProperties()[VoxSettings::russian() ? "hintRu" : "hintEn"].toString();
        }
    if (part != spotlight) { spotlight = part; card.setSpotlight (part); }
    if (hint != found)
    {
        hint = found;
        repaint (footerArea);
    }
}

void IntoneEditor::chooseFile()
{
    static const VoxText title { "Open a melody", "Открыть мелодию" };
    chooser = std::make_unique<juce::FileChooser> (title.get(), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile()) proc.loadFile (c.getResult());
    });
}

void IntoneEditor::showKeyMenu()
{
    const auto now = proc.getChoice().key;
    const auto guess = proc.getKeyGuess();
    juce::PopupMenu m, minors, majors;
    const auto id = [] (const Key& k) { return 1 + k.tonic * 2 + (k.minor ? 1 : 0); };
    std::vector<Key> offered;
    const auto item = [&] (juce::PopupMenu& to, const Key& k) { to.addItem (id (k), shortKey (k), true, k == now); };
    static const VoxText likely { "Most likely", "Вероятнее всего" }, min { "Any minor", "Любой минор" }, maj { "Any major", "Любой мажор" };
    m.addSectionHeader (likely.get());
    const auto relative = [] (const Key& k) { return Key { (k.tonic + (k.minor ? 3 : 9)) % 12, ! k.minor }; };
    for (auto& k : { guess.best, guess.second, relative (guess.best), relative (guess.second) })
        if (std::find (offered.begin(), offered.end(), k) == offered.end()) { offered.push_back (k); item (m, k); }
    m.addSeparator();
    for (int i = 0; i < 12; ++i) { item (minors, { i, true }); item (majors, { i, false }); }
    m.addSubMenu (min.get(), minors);
    m.addSubMenu (maj.get(), majors);
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&keyButton), [safe = juce::Component::SafePointer<IntoneEditor> (this)] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.setKey ({ (r - 1) / 2, (r - 1) % 2 == 1 });
    });
}

void IntoneEditor::showTempoMenu()
{
    juce::PopupMenu m;
    const int now = juce::roundToInt (proc.getBpm());
    for (int b : { 70, 80, 90, 100, 110, 120, 126, 130, 138, 140, 142, 145, 150, 155, 160, 170 }) m.addItem (b, juce::String (b) + " BPM", true, b == now);
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tempoButton), [safe = juce::Component::SafePointer<IntoneEditor> (this)] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.setBpm (r);
    });
}

void IntoneEditor::showSettingsMenu()
{
    static const VoxText open { "Open a MIDI file...", "Открыть MIDI-файл..." }, folder { "Folder with the parts", "Папка с готовыми партиями" }, lang { "Русский язык", "English" };
    juce::PopupMenu m;
    m.addItem (1, open.get());
    m.addItem (2, folder.get());
    m.addSeparator();
    m.addItem (3, lang.get());
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearButton), [safe = juce::Component::SafePointer<IntoneEditor> (this)] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->chooseFile();
        if (r == 2) { IntoneProcessor::getFolder().createDirectory(); IntoneProcessor::getFolder().startAsProcess(); }
        if (r == 3) safe->setLanguage (! VoxSettings::russian());
    });
}

void IntoneEditor::setLanguage (bool ru)
{
    VoxSettings::setRussian (ru);
    hint.clear();
    refreshNow();
    std::function<void (juce::Component&)> all = [&all] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
}
