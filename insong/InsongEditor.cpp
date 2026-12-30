#include "InsongEditor.h"
#include "InsongLogo.h"
#include "VoxBinary.h"

using namespace music;
using Listening = InsongProcessor::Listening;
using Issue = InsongProcessor::Issue;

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
        { "answer", { "Answers the melody", "Отвечает мелодии" } },  { "high", { "Pattern up high", "Перебор сверху" } },         { "together", { "Moves with the melody", "Идёт вместе с мелодией" } },
        { "withbass", { "Together with the bass", "Вместе с басом" } }, { "four", { "On every beat", "На каждую долю" } },        { "calm", { "Few hits", "Редкий" } },
        { "bouncing", { "Bounces", "Качает" } },                     { "busy", { "Many hits", "Частый" } },                      { "plain", { "Plain", "Простой" } },
        { "ghosts", { "With quiet hits", "С тихими ударами" } },     { "quarters", { "Quarters", "Четвертями" } },               { "eighths", { "Eighths", "Восьмыми" } },
        { "sixteenths", { "Sixteenths", "Шестнадцатыми" } },         { "rolls", { "With rolls", "С роллами" } },                 { "threes", { "In threes", "По три" } },
        { "rare", { "Now and then", "Изредка" } },                   { "accents", { "Accents", "Акценты" } },                    { "offbeat", { "Between the beats", "Между долями" } },
        { "rim", { "Rim click", "Римшот" } },                        { "shaker", { "Shaker", "Шейкер" } },                       { "cowbell", { "Cowbell", "Ковбелл" } },
        { "claves", { "Claves", "Клавес" } }
    };
    for (auto& [name, text] : all) if (id == name) return text;
    return {};
}

static const VoxText& barsText (int bars)
{
    static const VoxText all[] = { { "1 bar", "1 такт" }, { "2 bars", "2 такта" }, { "4 bars", "4 такта" }, { "8 bars", "8 тактов" }, { "16 bars", "16 тактов" } };
    return all[bars == 1 ? 0 : bars == 2 ? 1 : bars == 4 ? 2 : bars == 8 ? 3 : 4];
}

static const VoxText partNames[] = { { "Chords", "Аккорды" }, { "Bass", "Бас" }, { "Second melody", "Вторая мелодия" }, { "Kick", "Кик" }, { "Snare", "Снейр" }, { "Hat", "Хэт" }, { "Open hat", "Опен-хэт" }, { "Perc", "Перк" } };
// the same colours in the picture and on the cards
static const juce::Colour partColours[] = { juce::Colour (0xff8f9493), juce::Colour (0xff5d6865), juce::Colour (0xffc49a5c), juce::Colour (0xff4b5351), juce::Colour (0xffb98a4e), juce::Colour (0xff8f9493), juce::Colour (0xffa9b4b0), juce::Colour (0xffcdb58f) };

//==============================================================================
SongCard::SongCard (InsongProcessor& p)
    : ideaButton (VoxButton::Style::light, { "Suggest a melody", "Подсказать мелодию" }, {}, 15.0f),
      beatButton (VoxButton::Style::outlineOnDark, { "Suggest drums", "Подсказать барабаны" }, {}, 15.0f),
      recordButton (VoxButton::Style::outlineOnDark, { "Record it", "Записать" }, {}, 15.0f),
      fileButton (VoxButton::Style::outlineOnDark, { "Open MIDI", "Открыть MIDI" }, {}, 15.0f),
      cancelButton (VoxButton::Style::outlineOnDark, { "Cancel", "Отмена" }, {}, 14.0f),
      doneButton (VoxButton::Style::light, { "Done", "Готово" }, {}, 14.0f),
      playButton (VoxButton::Style::light, {}, "play"),
      changeButton (VoxButton::Style::quietOnDark, { "Start again", "Начать заново" }, {}, 13.0f),
      melodyButton (VoxButton::Style::quietOnDark, { "Melody", "Мелодия" }, {}, 13.0f),
      previousButton (VoxButton::Style::quietOnDark, {}, "chevronLeft"),
      nextButton (VoxButton::Style::quietOnDark, {}, "chevronRight"),
      moreButton (VoxButton::Style::outlineOnDark, { "Another melody", "Ещё мелодия" }, {}, 13.5f),
      barsButton (VoxButton::Style::quietOnDark, {}, {}, 13.0f),
      melodyHandle (p, InsongProcessor::onlyMelody, { "Drag the melody", "Тащи мелодию" }),
      proc (p)
{
    for (auto& l : light) l = std::make_unique<VoxFade> (*this, 14.0f, 1.0f);
    for (auto* b : { &ideaButton, &beatButton, &recordButton, &fileButton, &cancelButton, &doneButton, &playButton, &changeButton, &melodyButton, &previousButton, &nextButton, &moreButton, &barsButton }) addChildComponent (b);
    addChildComponent (melodyHandle);
    playButton.onClick = [this] { proc.isPlaying() ? proc.stop() : proc.play(); };
    recordButton.onClick = [this] { proc.startListening(); };
    ideaButton.onClick = moreButton.onClick = [this] { proc.suggest(); };
    beatButton.onClick = [this] { proc.suggestDrums(); };
    barsButton.onClick = [this] { proc.setBars (proc.getBars() == 4 ? 8 : 4); };
    melodyHandle.onTaken = [this] { proc.taken (InsongProcessor::onlyMelody); };
    cancelButton.onClick = [this] { proc.finishListening (false); };
    doneButton.onClick = [this] { proc.finishListening (true); };
    changeButton.onClick = [this] { proc.clear(); };
    melodyButton.onClick = [this] { proc.melodyOn = ! proc.melodyOn; refresh(); };
    previousButton.onClick = [this] { proc.stepHarmony (-1); };
    nextButton.onClick = [this] { proc.stepHarmony (1); };
}

void SongCard::refresh()
{
    const bool listening = proc.getListening() != Listening::off, melodic = ! proc.getMelody().isEmpty();
    beginning = ! listening && ! melodic && ! (proc.isDrumsAlone() && drums);
    const bool has = ! listening && ! beginning, notes = has && ! drums;
    for (auto* b : { &ideaButton, &recordButton, &fileButton }) b->setVisible (beginning);
    beatButton.setVisible (beginning && ! proc.isDrumsAlone());
    cancelButton.setVisible (listening);
    doneButton.setVisible (proc.getListening() == Listening::hearing);
    for (auto* b : { &playButton, &changeButton }) b->setVisible (has);
    for (auto* b : { &melodyButton, &previousButton, &nextButton }) b->setVisible (notes);
    moreButton.setVisible (notes && proc.isIdea());
    melodyHandle.setVisible (notes && proc.isIdea());
    barsButton.setVisible (has && (proc.isIdea() || proc.isDrumsAlone()));
    barsButton.setText (barsText (proc.getBars()));
    playButton.setText ({}, proc.isPlaying() ? "stop" : "play");
    melodyButton.setText (proc.melodyOn ? VoxText { "Melody: on", "Мелодия слышна" } : VoxText { "Melody: off", "Мелодия молчит" });
    light[numParts]->to (proc.melodyOn ? 1.0f : 0.35f);
    if (listening || (has && proc.isSounding())) startTimerHz (60);
    shownPosition = has && proc.isSounding() ? (float) proc.getPosition() : -1.0f;
    melodyHandle.refresh();
    resized();
    repaint();
}

void SongCard::showDrums (bool b) { drums = b; }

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

juce::Rectangle<float> SongCard::roll() const
{
    if (drums && proc.getListening() == Listening::off) return getLocalBounds().toFloat().withTrimmedTop (50.0f).withTrimmedBottom (18.0f).withTrimmedLeft (96.0f).withTrimmedRight (24.0f);
    return getLocalBounds().toFloat().withTrimmedTop (44.0f).withTrimmedBottom (42.0f).reduced (52.0f, 0.0f);
}
juce::Rectangle<float> SongCard::lane() const { return getLocalBounds().toFloat().removeFromBottom (38.0f).withTrimmedBottom (9.0f).reduced (52.0f, 0.0f); }

void SongCard::resized()
{
    auto r = getLocalBounds();
    // two columns: nothing yet, or a melody of one's own
    {
        const int w = columnWidth();
        const auto column = [&] (int x, VoxButton& first, VoxButton& second, bool both)
        {
            auto c = r.withX (x).withWidth (w).withSizeKeepingCentre (238, 98).translated (0, 30);
            if (! both) c.translate (0, 27);
            first.setBounds (c.removeFromTop (44));
            c.removeFromTop (10);
            second.setBounds (c);
        };
        column (12, ideaButton, beatButton, ! proc.isDrumsAlone());
        column (getWidth() - 12 - w, recordButton, fileButton, true);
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
    if (melodyButton.isVisible()) melodyButton.setBounds (top.removeFromRight (melodyButton.getIdealWidth()));
    if (melodyHandle.isVisible()) { top.removeFromRight (4); melodyHandle.setBounds (top.removeFromRight (melodyHandle.getIdealWidth())); }
    {
        const auto name = proc.isIdea() || proc.isDrumsAlone() ? headName() : juce::String();
        top.removeFromLeft (12 + (int) widthOf (VoxLookAndFeel::font (15.0f, true), name) + 12);
        if (moreButton.isVisible()) { moreButton.setBounds (top.removeFromLeft (moreButton.getIdealWidth() - 8)); top.removeFromLeft (4); }
        if (barsButton.isVisible()) barsButton.setBounds (top.removeFromLeft (barsButton.getIdealWidth() - 6));
    }
    const auto l = lane().toNearestInt();
    previousButton.setBounds (l.getX() - 40, l.getY() - 1, 34, l.getHeight() + 2);
    nextButton.setBounds (l.getRight() + 6, l.getY() - 1, 34, l.getHeight() + 2);
}

void SongCard::seek (float x)
{
    const auto& song = proc.getSong();
    if (! proc.hasSong() || ! playButton.isVisible()) return;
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
    if (beginning) { paintBeginning (g); return; }
    if (drums) { paintDrums (g); return; }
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
    paintNotes (g, song.melody, paper.withAlpha (juce::jmin (1.0f, 0.2f + 0.8f * (float) *light[numParts])), song.beats, pitches, h + 0.5f, true);

    paintHead (g);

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
    paintPosition (g);
}

void SongCard::paintPosition (juce::Graphics& g)
{
    if (shownPosition < 0.0f) return;
    const auto a = roll();
    const float x = a.getX() + shownPosition / (float) proc.getSong().beats * a.getWidth();
    g.setColour (paper.withAlpha (0.85f));
    g.fillRoundedRectangle (x - 0.8f, a.getY() - 2.0f, 1.6f, a.getHeight() + 4.0f, 0.8f);
}

juce::String SongCard::headName() const
{
    static const VoxText beat { "Drums", "Барабаны" };
    return proc.getMelody().isEmpty() ? beat.get() : proc.getMelodyName();
}

void SongCard::paintHead (juce::Graphics& g)
{
    const auto font = VoxLookAndFeel::font (15.0f, true);
    const auto name = headName();
    const bool own = ! barsButton.isVisible();          // a melody of the user's: its length is only told
    const float right = own ? (float) (melodyButton.isVisible() ? melodyButton.getX() : changeButton.getX()) - 8.0f : (float) (moreButton.isVisible() ? moreButton.getX() : barsButton.getX());
    auto head = juce::Rectangle<float>::leftTopRightBottom (70.0f, 8.0f, right, 38.0f);
    const auto tail = own ? barsText (proc.getMelody().bars).get() : juce::String();
    const float tw = own ? widthOf (VoxLookAndFeel::font (13.0f), tail) + 16.0f : 0.0f, nw = juce::jmin (widthOf (font, name) + 2.0f, head.getWidth() - tw);
    g.setColour (paper);
    g.setFont (font);
    g.drawText (name, head.removeFromLeft (nw), juce::Justification::centredLeft, true);
    if (! own) return;
    g.setColour (paper.withAlpha (0.55f));
    g.setFont (VoxLookAndFeel::font (13.0f));
    g.drawText (tail, head.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
}

void SongCard::paintBeginning (juce::Graphics& g)
{
    static const VoxText nothing { "No melody yet", "Мелодии ещё нет" }, own { "I have a melody", "Мелодия уже есть" }, over { "Add a melody to the drums", "Добавить мелодию к барабанам" };
    const auto say = [&] (const VoxText& t, const VoxButton& under)
    {
        g.setColour (paper.withAlpha (0.62f));
        g.setFont (VoxLookAndFeel::font (14.5f));
        g.drawText (t.get(), under.getBounds().toFloat().withHeight (22.0f).translated (0.0f, -32.0f).expanded (40.0f, 0.0f), juce::Justification::centred, false);
    };
    say (proc.isDrumsAlone() ? over : nothing, ideaButton);
    say (own, recordButton);
    g.setColour (paper.withAlpha (0.12f));
    g.fillRect ((float) getWidth() * 0.5f - 0.5f, 40.0f, 1.0f, (float) getHeight() - 80.0f);
}

void SongCard::paintDrums (juce::Graphics& g)
{
    const auto& song = proc.getSong();
    const auto a = roll();
    const int bars = juce::jmax (1, juce::roundToInt (song.beats / song.beatsPerBar)), rows = numParts - numTuned;
    const float row = a.getHeight() / (float) rows, step = a.getWidth() / (float) (song.beats * 4.0);
    // every second beat a little lighter, so that the hits can be counted
    for (int b = 0; b < (int) song.beats; ++b)
        if (b % 2 == 0) { g.setColour (paper.withAlpha (0.035f)); g.fillRoundedRectangle (a.getX() + (float) b * 4.0f * step, a.getY(), 4.0f * step, a.getHeight(), 3.0f); }
    for (int b = 0; b <= bars; ++b)
    {
        g.setColour (paper.withAlpha (0.16f));
        g.fillRect (a.getX() + (float) (b * song.beatsPerBar) * 4.0f * step - 0.5f, a.getY() - 2.0f, 1.0f, a.getHeight() + 4.0f);
    }
    for (int i = 0; i < rows; ++i)
    {
        const auto part = (Part) (numTuned + i);
        const float y = a.getY() + ((float) i + 0.5f) * row, on = (proc.isOn (part) ? 1.0f : 0.22f) * (float) *light[(size_t) part];
        g.setColour (paper.withAlpha (0.25f + 0.6f * juce::jmin (1.0f, on)));
        g.setFont (VoxLookAndFeel::font (13.0f, true));
        g.drawText (partNames[part].get(), juce::Rectangle<float> (18.0f, y - 10.0f, a.getX() - 26.0f, 20.0f), juce::Justification::centredLeft, false);
        const auto colour = part == snarePart ? juce::Colour (0xffd9b98a) : part == percPart ? juce::Colour (0xffcdb58f) : paper;
        for (auto& n : song.parts[(size_t) part])
        {
            const float w = juce::jmax (1.6f, juce::jmin (step, (float) n.length * 4.0f * step) - 1.6f), x = a.getX() + (float) n.start * 4.0f * step + 0.8f;
            const float h = (row - 7.0f) * (0.35f + 0.65f * n.velocity);
            const bool now = proc.isOn (part) && shownPosition >= n.start && shownPosition < n.start + 0.2;
            g.setColour (now ? juce::Colours::white : colour.withAlpha ((0.30f + 0.60f * n.velocity) * on));
            g.fillRoundedRectangle (juce::Rectangle<float> (w, h + (now ? 2.0f : 0.0f)).withCentre ({ x + w * 0.5f, y }), juce::jmin (2.4f, w * 0.5f));
        }
    }
    paintHead (g);
    paintPosition (g);
}

//==============================================================================
juce::Rectangle<float> DensityBar::track() const
{
    static const VoxText simple { "Calmer", "Проще" }, busy { "Busier", "Гуще" };
    const auto f = VoxLookAndFeel::font (12.5f);
    if (bare) return getLocalBounds().toFloat().reduced (8.0f, 0.0f);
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
    if (! bare)
    {
        g.drawText (simple.get(), getLocalBounds(), juce::Justification::centredLeft, false);
        g.drawText (busy.get(), getLocalBounds(), juce::Justification::centredRight, false);
    }
    const auto r = track();
    const float y = r.getCentreY(), x = r.getX() + unit (at) * r.getWidth();
    g.setColour (t.ink.withAlpha (0.16f * alpha));
    g.fillRoundedRectangle (r.withSizeKeepingCentre (r.getWidth(), 4.0f), 2.0f);
    g.setColour (t.ink.withAlpha (alpha));
    g.fillRoundedRectangle (r.getX(), y - 2.0f, x - r.getX(), 4.0f, 2.0f);
    g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ x, y }));
}

//==============================================================================
MidiHandle::MidiHandle (InsongProcessor& p, int whichPart, const VoxText& label) : proc (p), part (whichPart), text (label) {}

int MidiHandle::getIdealWidth() const { return (int) std::ceil (widthOf (VoxLookAndFeel::font (13.0f, true), text.host())) + 44; }

void MidiHandle::refresh()
{
    usable = proc.canWrite (part);
    setMouseCursor (usable ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    focus.to (usable && (part == InsongProcessor::everything || part == InsongProcessor::allDrums) && proc.listened && ! proc.exported ? 1.0f : 0.0f);
    repaint();
}

void MidiHandle::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const float h = usable ? unit (over) : 0.0f, f = unit (focus), hot = juce::jmax (h, f), alpha = usable ? 1.0f : 0.4f;
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    const bool onDark = part == InsongProcessor::onlyMelody, dark = part < 0 && ! onDark;
    const float corner = dark ? 12.0f : 9.0f;
    if (f > 0.01f)
    {
        g.setColour (t.ink.withAlpha (0.10f * f));
        g.fillRoundedRectangle (r.expanded (1.5f), corner + 2.0f);
    }
    const auto body = r.reduced (f);
    g.setColour (onDark ? paper.withAlpha (0.12f + 0.12f * h) : dark ? t.ink.interpolatedWith (juce::Colour (0xff474a48), h).withAlpha (alpha) : t.ink.withAlpha ((0.06f + 0.06f * h) * alpha));
    g.fillRoundedRectangle (body, corner);
    const auto fg = (dark || onDark ? paper : t.ink).withAlpha (alpha * (dark || onDark ? 1.0f : 0.75f + 0.25f * hot));
    const auto font = VoxLookAndFeel::font (dark ? 16.0f : onDark ? 13.0f : 13.5f, true);
    const auto label = text.host();
    const float tw = juce::jmin (widthOf (font, label), body.getWidth() - 34.0f), x = body.getCentreX() - (tw + 20.0f) * 0.5f;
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
PartCard::PartCard (InsongProcessor& p, Part which, const VoxText& name)
    : previousButton (VoxButton::Style::secondary, {}, "chevronLeft"), nextButton (VoxButton::Style::secondary, {}, "chevronRight"),
      keepButton (VoxButton::Style::quiet, {}, "lockOpen"),
      handle (p, which, isDrum (which) ? VoxText { "Drag", "Тащи" } : VoxText { "Drag into %HOST", "Тащи в %INTO" }), proc (p), part (which), title (name)
{
    for (auto* c : std::initializer_list<juce::Component*> { &onOff, &previousButton, &nextButton, &keepButton, &density, &handle }) addAndMakeVisible (c);
    density.bare = isDrum (which);
    keepButton.onClick = [this] { proc.setKept (part, ! proc.isKept (part)); };
    onOff.onClick = [this] { proc.setOn (part, onOff.getToggleState()); };
    previousButton.onClick = [this] { proc.stepVariant (part, -1); };
    nextButton.onClick = [this] { proc.stepVariant (part, 1); };
    density.onChange = [this] (float v) { proc.setDensity (part, v); };
}

void PartCard::refresh()
{
    const bool has = canPlay();
    onOff.setToggleState (proc.isOn (part), juce::dontSendNotification);
    onOff.setEnabled (has);
    for (auto* c : std::initializer_list<juce::Component*> { &previousButton, &nextButton, &density, &keepButton }) { c->setEnabled (has); c->setAlpha (has ? 1.0f : 0.45f); }
    density.set (proc.getChoice().density[(size_t) part]);
    keepButton.setText ({}, proc.isKept (part) ? "lock" : "lockOpen");
    active.to (has && proc.isOn (part) ? 1.0f : 0.0f);
    handle.refresh();
    repaint();
}

bool PartCard::canPlay() const { return proc.hasSong() && proc.getListening() == Listening::off && (isDrum (part) || ! proc.isDrumsAlone()); }

void PartCard::resized()
{
    auto r = getLocalBounds().reduced (narrow() ? 11 : 14, 12);
    onOff.setBounds (r.withHeight (26).removeFromRight (44));
    keepButton.setBounds (r.withTrimmedTop (27).withHeight (28).removeFromRight (30).translated (3, 0));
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
    auto text = getLocalBounds().reduced (narrow() ? 11 : 14, 12);
    auto top = text.removeFromTop (26);
    g.setColour (partColours[part].withAlpha (a));
    g.fillRoundedRectangle (top.removeFromLeft (5).toFloat().withSizeKeepingCentre (5.0f, 18.0f), 2.5f);
    top.removeFromLeft (9);
    g.setColour (t.ink.withAlpha (a));
    g.setFont (VoxLookAndFeel::display (narrow() ? 16.0f : 20.0f));
    g.drawFittedText (title.get(), top.withTrimmedRight (narrow() ? 46 : 48), juce::Justification::centredLeft, 1, 0.75f);
    const auto& song = proc.getSong();
    const bool has = canPlay();
    g.setColour (t.inkSoft.withAlpha (a));
    g.setFont (VoxLookAndFeel::font (narrow() ? 12.5f : 13.5f));
    if (has) g.drawFittedText (mannerText (song.manner[(size_t) part]).get(), text.removeFromTop (30).withTrimmedRight (28), juce::Justification::centredLeft, narrow() ? 2 : 1, 0.85f);
    g.setColour (t.ink.withAlpha (has ? 1.0f : 0.35f));
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    static const VoxText of { " of ", " из " };
    if (has) g.drawText (juce::String (proc.getChoice().variant[(size_t) part] + 1) + of.get() + juce::String (proc.getNumVariants (part)), counter, juce::Justification::centred, false);
}

//==============================================================================
InsongEditor::InsongEditor (InsongProcessor& p)
    : AudioProcessorEditor (p), proc (p), lnf (VoxTheme::aeth()), theme (lnf.theme),
      mist (juce::ImageCache::getFromMemory (VoxBinary::mist_a_jpg, VoxBinary::mist_a_jpgSize)),
      languageButton (VoxButton::Style::quiet, { "RU", "EN" }, {}, 13.0f),
      helpButton (VoxButton::Style::quiet, { "?", "?" }, {}, 17.0f),
      gearButton (VoxButton::Style::quiet, {}, "gear"),
      steps ({ { "Idea", "Идея" }, { "Choose", "Подбор" }, { "Into the song", "В песню" } }),
      card (p),
      genres ({ { "Trap", "Трэп" }, { "Drill", "Дрилл" }, { "Plugg", "Плагг" }, { "Phonk", "Фонк" }, { "R&B", "R&B" }, { "Lo-fi", "Лоу-фай" }, { "Pop", "Поп" }, { "House", "Хаус" } }, 13.5f),
      keyButton (VoxButton::Style::secondary, {}, {}, 14.0f),
      tempoButton (VoxButton::Style::secondary, {}, {}, 14.0f),
      tabs ({ { "Chords and bass", "Аккорды и бас" }, { "Drums", "Барабаны" } }, 14.0f),
      shuffleButton (VoxButton::Style::secondary, { "Shuffle", "Перемешать" }, "shuffle", 14.0f),
      undoButton (VoxButton::Style::secondary, { "Back", "Назад" }, "back", 14.0f),
      everything (p, InsongProcessor::everything, { "Drag everything into %HOST", "Тащи всё сразу в %INTO" }),
      help ({ { { "Begin", "Начни" }, { "Press \"Suggest a melody\" or \"Suggest drums\". If you have a melody, record it from the piano roll or drop a MIDI file on the window.",
                                       "Нажми «Подсказать мелодию» или «Подсказать барабаны». Если мелодия уже есть, запиши её из пиано-ролла или брось MIDI-файл в окно." } },
              { { "Choose the genre", "Выбери жанр" }, { "Melody, chords, bass and drums change with it. Key, tempo and length can be changed, too.",
                                                        "Вместе с ним поменяются мелодия, аккорды, бас и барабаны. Тональность, темп и длину тоже можно поменять." } },
              { { "Go through the variants", "Листай варианты" }, { "The arrows change one part, \"Shuffle\" changes all of them. The lock keeps a part as it is, \"Back\" takes the last change back.",
                                                                   "Стрелки меняют одну партию, «Перемешать» меняет все. Замок оставляет партию как есть, «Назад» отменяет последнее." } },
              { { "Drag it into %HOST", "Тащи в %INTO" }, { "Drop a part on a channel with your own sound: kick on the kick, bass on the 808. These are ordinary notes, change them as you like.",
                                                           "Брось партию на канал со своим звуком: кик на кик, бас на 808. Это обычные ноты, меняй их как хочешь." } } })
{
    setLookAndFeel (&lnf);
    static const VoxText rhythmHint[] = { { "Another rhythm for the chords", "Другой ритм аккордов" }, { "Another rhythm for the bass", "Другой ритм баса" }, { "Another second melody", "Другая вторая мелодия" },
                                          { "Another kick", "Другой рисунок кика" }, { "Another snare", "Другой рисунок снейра" }, { "Other hats", "Другие хэты" }, { "Other open hats", "Другие опен-хэты" }, { "Other percussion", "Другая перкуссия" } };
    static const VoxText dragHint[] = { { "Only the chords: drop them on a channel with your sound", "Только аккорды: брось на канал со своим звуком" }, { "Only the bass: drop it on your 808", "Только бас: брось на канал со своим 808" },
                                        { "Only the second melody: drop it on a channel with your sound", "Только вторая мелодия: брось на канал со своим звуком" },
                                        { "Only the kick: drop it on the channel with your kick", "Только кик: брось на канал со своим киком" }, { "Only the snare: drop it on the channel with your snare or clap", "Только снейр: брось на канал со своим снейром или клэпом" },
                                        { "Only the closed hat: drop it on the channel with your hat", "Только закрытый хэт: брось на канал со своим хэтом" }, { "Only the open hat: drop it on the channel with your open hat", "Только опен-хэт: брось на канал со своим опен-хэтом" },
                                        { "Only the percussion: drop it on any short sound you like", "Только перкуссия: брось на любой короткий звук" } };
    static const VoxText densityHint[] = { { "How often the chords are hit", "Как часто звучат аккорды" }, { "How many notes the bass plays", "Сколько нот играет бас" }, { "How many notes the second melody has", "Сколько нот во второй мелодии" },
                                           { "How often the kick is hit: fewer on the left, more on the right", "Как часто бьёт кик: левее реже, правее чаще" }, { "How many quiet hits the snare has", "Сколько у снейра тихих ударов" },
                                           { "How busy the hats are: fewer on the left, more on the right", "Как часто бьют хэты: левее реже, правее чаще" }, { "How often the open hat is heard", "Как часто звучит опен-хэт" }, { "How often the percussion is heard", "Как часто звучит перкуссия" } };
    for (int i = 0; i < numParts; ++i)
    {
        auto& c = parts[(size_t) i];
        c = std::make_unique<PartCard> (p, (Part) i, partNames[i]);
        setHint (c->keepButton, { "Locked parts stay as they are when you shuffle", "Закрытый замок: партия останется, когда нажмёшь «Перемешать»" });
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
    setHint (parts[chordPart]->keepButton, { "Locked: shuffling keeps these chords, and new melodies are written over them", "Закрытый замок: аккорды останутся, и новые мелодии будут под них" });
    setHint (card.ideaButton, { "Thinks of a melody in the chosen genre, with chords, bass and drums", "Придумает мелодию в выбранном жанре, сразу с аккордами, басом и барабанами" });
    setHint (card.beatButton, { "Only drums: kick, snare, hats and percussion", "Только барабаны: кик, снейр, хэты и перкуссия" });
    setHint (card.moreButton, { "Thinks of the next melody. If you want to return, press \"Back\"", "Придумает следующую мелодию. Захочешь вернуться, нажми «Назад»" });
    setHint (card.barsButton, { "4 or 8 bars", "4 такта или 8" });
    setHint (card.melodyHandle, { "Only the melody: drop it on a channel with your sound", "Только мелодия: брось на канал со своим звуком" });
    setHint (tabs, { "What is on the cards below", "Что показывать на карточках ниже" });
    setHint (shuffleButton, { "Changes all parts below at once. Locked ones stay", "Меняет сразу все партии ниже. Те, что на замке, останутся" });
    setHint (undoButton, { "Takes the last change back", "Отменяет последнее изменение" });
    setHint (drumSwitch, { "All drums on or off", "Включает и выключает все барабаны" });
    setHint (card.recordButton, { "Then play your pattern or a MIDI keyboard", "После этого включи свой паттерн или сыграй на MIDI-клавиатуре" });
    setHint (card.fileButton, { "You can also drop a MIDI file onto the window", "MIDI-файл можно и просто перетащить в окно" });
    setHint (card.playButton, { "Plays the loop. A click on the notes jumps to that place", "Играет всё вместе. Клик по нотам переходит в это место" });
    setHint (card.changeButton, { "Clears everything and asks how to begin", "Убирает всё и спрашивает, с чего начать" });
    setHint (card.melodyButton, { "Whether the melody is heard here too", "Слышно ли здесь саму мелодию" });
    setHint (card.previousButton, { "Other chords for the same melody", "Другие аккорды к этой же мелодии" });
    setHint (card.nextButton, { "Other chords for the same melody", "Другие аккорды к этой же мелодии" });
    setHint (card, { "The melody is white, the second one is golden, chords and bass are grey", "Белая: мелодия, золотая: вторая, серые: аккорды и бас" });
    setHint (genres, { "Melodies, chords and rhythms of this genre", "Мелодии, аккорды и ритмы этого жанра" });
    setHint (keyButton, { "Found by your melody. Choose another one if the chords sound wrong", "Найдена по твоей мелодии. Если аккорды звучат мимо, выбери другую" });
    setHint (tempoButton, { "Tempo of the preview. In a project it is taken from there", "Темп прослушивания. В проекте берётся оттуда" });
    setHint (followSwitch, { "Plays along while the project is running", "Играет вместе с проектом, пока он идёт" });

    languageButton.onClick = [this] { setLanguage (! VoxSettings::russian()); };
    helpButton.onClick = [this] { help.setVisible (true); help.toFront (false); };
    gearButton.onClick = [this] { showSettingsMenu(); };
    card.fileButton.onClick = [this] { chooseFile(); };
    genres.onSelect = [this] (int i) { proc.setGenre ((Genre) i); };
    keyButton.onClick = [this] { showKeyMenu(); };
    tempoButton.onClick = [this] { showTempoMenu(); };
    followSwitch.onClick = [this] { proc.setFollowing (followSwitch.getToggleState()); };
    everything.onTaken = [this] { proc.taken (everything.getPart()); };
    tabs.onSelect = [this] (int i) { showTab (i); };
    shuffleButton.onClick = [this] { proc.shuffle (tab == 1); };
    undoButton.onClick = [this] { proc.undo(); };
    drumSwitch.onClick = [this] { proc.setDrumsOn (drumSwitch.getToggleState()); };
    tab = proc.isDrumsAlone() ? 1 : 0;

    for (auto* c : std::initializer_list<juce::Component*> { &languageButton, &helpButton, &gearButton, &steps, &guide, &card, &genres, &keyButton, &tempoButton, &tabs, &shuffleButton, &undoButton, &followSwitch, &everything }) addAndMakeVisible (c);
    addChildComponent (drumSwitch);
    addChildComponent (help);
    addMouseListener (this, true);
    setSize (width, height);
    if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        fitting = juce::jlimit (0.6f, 1.0f, (float) (screen->userArea.getHeight() - 70) / (float) height);      // the title bar of the DAW needs some room as well
    if (fitting < 1.0f) setScaleFactor (1.0f);
    proc.addChangeListener (this);
    startTimerHz (10);
    refreshNow();
}

InsongEditor::~InsongEditor()
{
    removeMouseListener (this);
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void InsongEditor::setScaleFactor (float s) { AudioProcessorEditor::setScaleFactor (s * fitting); }

void InsongEditor::showTab (int i)
{
    tab = i;
    if (i == 1 && proc.hasSong()) proc.openDrums();
    refreshNow();
}

void InsongEditor::refreshNow()
{
    // only drums were asked for, or a melody came: show it
    if (const bool only = proc.isDrumsAlone(); only != onlyDrums) { onlyDrums = only; tab = only ? 1 : 0; }
    if (! proc.hasSong()) tab = 0;
    tabs.setSelected (tab);
    card.showDrums (tab == 1);
    for (int i = 0; i < numParts; ++i) parts[(size_t) i]->setVisible (isDrum (i) == (tab == 1));
    drumSwitch.setVisible (tab == 1);
    drumSwitch.setToggleState (proc.areDrumsOn(), juce::dontSendNotification);
    static const VoxText all { "Drag everything into %HOST", "Тащи всё сразу в %INTO" }, beat { "Drag all drums into %HOST", "Тащи все барабаны в %INTO" };
    everything.set (tab == 1 ? InsongProcessor::allDrums : InsongProcessor::everything, tab == 1 ? beat : all);
    if (tab == 1) setHint (everything, { "All drums in one file, for FPC or another drum kit", "Все барабаны одним файлом: для FPC или другого драм-кита" });
    else setHint (everything, { "All parts that are switched on, in one file, drums as well", "Все включённые партии одним файлом, барабаны тоже" });
    card.refresh();
    for (auto& p : parts) p->refresh();
    everything.refresh();
    updateState();
    repaint();
}

void InsongEditor::timerCallback()
{
    const int b = proc.getBlockCounter();
    stillTicks = b == lastBlock && (proc.isPlaying() || proc.getListening() != Listening::off) ? stillTicks + 1 : 0;
    lastBlock = b;
    if (proc.isSounding() || proc.getListening() != Listening::off) card.refresh();
    updateState();
}

void InsongEditor::updateState()
{
    const auto listening = proc.getListening();
    const bool has = listening == Listening::off && proc.hasSong(), tuned = has && ! proc.isDrumsAlone();
    steps.setCurrent (! has ? 0 : ! proc.listened ? 1 : ! proc.exported ? 1 : 3);
    genres.setSelected ((int) proc.getChoice().genre);
    static const VoxText key { "Key", "Тональность" };
    for (auto* c : std::initializer_list<juce::Component*> { &tabs, &shuffleButton })
    {
        const bool usable = c == &tabs ? has : tab == 1 ? has : tuned;
        c->setEnabled (usable);
        c->setAlpha (usable ? 1.0f : 0.45f);
    }
    tabs.setInterceptsMouseClicks (has, false);
    undoButton.setEnabled (proc.canUndo());
    undoButton.setAlpha (proc.canUndo() ? 1.0f : 0.45f);
    keyButton.setEnabled (tuned);
    keyButton.setAlpha (tuned ? 1.0f : 0.5f);
    keyButton.setLabel (tuned ? shortKey (proc.getChoice().key) : key.get());
    tempoButton.setLabel (juce::String (juce::roundToInt (proc.getBpm())) + " BPM");
    tempoButton.setEnabled (! proc.hasHostBpm());
    followSwitch.setToggleState (proc.followHost, juce::dontSendNotification);

    struct Say { VoxText title, text; };
    static const Say start { { "How do we begin?", "С чего начнём?" }, { "Choose a genre below and I'll suggest a melody or drums. Or give me your melody, and I'll find chords and a bass for it",
                                                                        "Выбери жанр ниже, и я подскажу мелодию или барабаны. Или дай свою, подберу к ней аккорды и бас" } },
        idea { { "Here is a melody", "Вот тебе мелодия" }, { "Not yours? Press \"Another melody\". When you like it, drag it into %HOST", "Не то? Нажми «Ещё мелодия». Когда понравится, тащи в %INTO" } },
        beat { { "Here are the drums", "Вот барабаны" }, { "\"Shuffle\" brings other ones, the lock on a card keeps what you like", "«Перемешать» даст другие, замок на карточке оставит то, что нравится" } },
        add { { "The drums are ready", "Барабаны готовы" }, { "If you like, I'll add a melody with chords and a bass to them", "Если хочешь, добавлю к ним мелодию с аккордами и басом" } },
        wait { { "Now play it", "Теперь включи мелодию" }, { "Copy the notes into Insong's piano roll and press Play in %HOST. Or play a MIDI keyboard", "Скопируй ноты в пиано-ролл Insong и нажми Play в %HOST. Или сыграй на MIDI-клавиатуре" } },
        hearing { { "I'm listening", "Слушаю" }, { "I stop by myself when the pattern comes round", "Когда паттерн пойдёт по второму кругу, остановлюсь сам" } },
        byHand { { "I'm listening", "Слушаю" }, { "Play to the end and press \"Done\"", "Доиграй до конца и нажми «Готово»" } },
        found { { "Done, have a listen", "Готово, послушай" }, { "Chords, bass and a second melody are there. The drums are on the next tab", "Аккорды, бас и вторая мелодия готовы. Барабаны на соседней вкладке" } },
        choose { { "Choose what you like", "Выбери, что нравится" }, { "The arrows change chords and rhythm. Then drag the parts into %HOST", "Стрелки меняют аккорды и ритм. Потом тащи партии в %INTO" } },
        done { { "The notes are in %HOST", "Ноты в %HOST" }, { "Give them your own sounds. Switch off here what already plays there", "Поставь на них свои звуки. Что уже играет там, здесь выключи" } },
        all { { "The notes are in %HOST", "Ноты в %HOST" }, { "Give them your own sounds. I am silent now so that nothing sounds twice", "Поставь на них свои звуки. Я пока молчу, чтобы ничего не звучало дважды" } },
        silent { { "No sound?", "Нет звука?" }, { "The plug-in is not running in %HOST. Check the sound device", "Плагин в %HOST пока не запущен. Проверь звуковую карту" } };
    static const Say issues[] =
    {
        {},
        { { "This file does not open", "Этот файл не открывается" }, { "A MIDI file works, it ends in .mid. In FL Studio: piano roll menu, File, Export as MIDI", "Нужен MIDI-файл, он заканчивается на .mid. В FL Studio: меню пиано-ролла, File, Export as MIDI" } },
        { { "There are no notes in here", "Здесь нет нот" }, { "Try another file or record the melody", "Попробуй другой файл или запиши мелодию" } },
        { { "I heard no notes", "Я не услышал ни одной ноты" }, { "The notes have to be in Insong's own piano roll. Copy them there and try again", "Ноты должны лежать в пиано-ролле самого Insong. Скопируй их туда и попробуй ещё раз" } },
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
    else if (has) say = ! proc.exported ? (tab == 1 ? &beat : proc.isDrumsAlone() ? &add : proc.isIdea() ? &idea : &choose) : proc.isQuietNow() ? &all : &done;
    if (button.isVisible() != showButton) button.setVisible (showButton);
    guide.resized();
    guide.setTexts (say->title.host(), say->text.host());
}

//==============================================================================
void InsongEditor::paint (juce::Graphics& g)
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
    for (auto* d : insongLogo) g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (0.19f).translated (45.0f, 37.0f));
    const auto nameFont = VoxLookAndFeel::display (27.0f);
    g.setFont (nameFont);
    g.drawText ("Insong", 76, 19, 200, 36, juce::Justification::centredLeft);
    static const VoxText tagline { "Melodies, chords, bass and drums", "Мелодии, аккорды, бас и барабаны" };
    const int x = 76 + (int) widthOf (nameFont, "Insong") + 14;
    g.setColour (theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (14.0f));
    g.drawFittedText (tagline.get(), x, 21, languageButton.getX() - x - 8, 36, juce::Justification::centredLeft, 1, 0.85f);

    if (tab == 1)
    {
        static const VoxText hear { "Drums are heard", "Барабаны слышны" };
        g.setColour (theme.ink);
        g.setFont (VoxLookAndFeel::font (14.0f));
        g.drawFittedText (hear.get(), drumArea.withTrimmedLeft (52), juce::Justification::centredLeft, 1, 0.85f);
    }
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

void InsongEditor::paintOverChildren (juce::Graphics& g)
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

void InsongEditor::resized()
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
    auto choice = r.removeFromBottom (36);
    r.removeFromBottom (10);
    auto row = r.removeFromBottom (38);
    r.removeFromBottom (10);
    card.setBounds (r);
    tabs.setBounds (choice.removeFromLeft (264));
    shuffleButton.setBounds (choice.removeFromRight (142));
    choice.removeFromRight (8);
    undoButton.setBounds (choice.removeFromRight (100));
    choice.removeFromLeft (16);
    drumArea = choice.withTrimmedRight (8);
    drumSwitch.setBounds (drumArea.withWidth (44));

    tempoButton.setBounds (row.removeFromRight (92));
    row.removeFromRight (8);
    keyButton.setBounds (row.removeFromRight (116));
    row.removeFromRight (12);
    genres.setBounds (row);
    const int w = (cards.getWidth() - 24) / 3, drums = numParts - numTuned, dw = (cards.getWidth() - 10 * (drums - 1)) / drums;
    for (int i = 0; i < numTuned; ++i) parts[(size_t) i]->setBounds (cards.withX (cards.getX() + i * (w + 12)).withWidth (w));
    for (int i = 0; i < drums; ++i) parts[(size_t) (numTuned + i)]->setBounds (cards.withX (cards.getX() + i * (dw + 10)).withWidth (dw));
    followArea = bottom.removeFromLeft (w);
    followSwitch.setBounds (followArea.withWidth (44));
    bottom.removeFromLeft (12);
    everything.setBounds (bottom);
}

//==============================================================================
bool InsongEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (isMidi (juce::File (f)) && juce::File (f).getParentDirectory() != InsongProcessor::getFolder()) return true;     // not our own parts on their way out
    return false;
}

void InsongEditor::filesDropped (const juce::StringArray& files, int, int)
{
    setDragOver (false);
    for (auto& f : files) if (isMidi (juce::File (f))) { proc.loadFile (juce::File (f)); break; }
}

void InsongEditor::mouseMove (const juce::MouseEvent& e)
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

void InsongEditor::chooseFile()
{
    static const VoxText title { "Open a melody", "Открыть мелодию" };
    chooser = std::make_unique<juce::FileChooser> (title.get(), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile()) proc.loadFile (c.getResult());
    });
}

void InsongEditor::showKeyMenu()
{
    const auto now = proc.getChoice().key;
    const auto guess = proc.getKeyGuess();
    juce::PopupMenu m, minors, majors;
    const auto id = [] (const Key& k) { return 1 + k.tonic * 2 + (k.minor ? 1 : 0); };
    std::vector<Key> offered;
    const auto item = [&] (juce::PopupMenu& to, const Key& k) { to.addItem (id (k), shortKey (k), true, k == now); };
    static const VoxText likely { "Most likely", "Вероятнее всего" }, min { "Any minor", "Любой минор" }, maj { "Any major", "Любой мажор" };
    if (! proc.isIdea()) m.addSectionHeader (likely.get());
    const auto relative = [] (const Key& k) { return Key { (k.tonic + (k.minor ? 3 : 9)) % 12, ! k.minor }; };
    for (auto& k : { guess.best, guess.second, relative (guess.best), relative (guess.second) })
        if (! proc.isIdea() && std::find (offered.begin(), offered.end(), k) == offered.end()) { offered.push_back (k); item (m, k); }
    if (! proc.isIdea()) m.addSeparator();
    for (int i = 0; i < 12; ++i) { item (minors, { i, true }); item (majors, { i, false }); }
    m.addSubMenu (min.get(), minors);
    m.addSubMenu (maj.get(), majors);
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&keyButton), [safe = juce::Component::SafePointer<InsongEditor> (this)] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.setKey ({ (r - 1) / 2, (r - 1) % 2 == 1 });
    });
}

void InsongEditor::showTempoMenu()
{
    juce::PopupMenu m;
    const int now = juce::roundToInt (proc.getBpm());
    for (int b : { 70, 80, 90, 100, 110, 120, 126, 130, 138, 140, 142, 145, 150, 155, 160, 170 }) m.addItem (b, juce::String (b) + " BPM", true, b == now);
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tempoButton), [safe = juce::Component::SafePointer<InsongEditor> (this)] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.setBpm (r);
    });
}

void InsongEditor::showSettingsMenu()
{
    static const VoxText open { "Open a MIDI file...", "Открыть MIDI-файл..." }, folder { "Folder with the parts", "Папка с готовыми партиями" }, lang { "Русский язык", "English" };
    juce::PopupMenu m;
    m.addItem (1, open.get());
    m.addItem (2, folder.get());
    m.addSeparator();
    m.addItem (3, lang.get());
    m.setLookAndFeel (&lnf);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearButton), [safe = juce::Component::SafePointer<InsongEditor> (this)] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->chooseFile();
        if (r == 2) { InsongProcessor::getFolder().createDirectory(); InsongProcessor::getFolder().startAsProcess(); }
        if (r == 3) safe->setLanguage (! VoxSettings::russian());
    });
}

void InsongEditor::setLanguage (bool ru)
{
    VoxSettings::setRussian (ru);
    hint.clear();
    refreshNow();
    std::function<void (juce::Component&)> all = [&all] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
}
