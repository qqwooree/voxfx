#include "InhaleEditor.h"
#include "LogoData.h"

static VoxCopy inhaleCopy()
{
    return {
        "Inhale",
        { "a reversed echo that breathes into the word", "перевёрнутое эхо, которое вдыхает в слово" },
        { "Click the word that needs a breath before it", "Нажми на слово, перед которым нужен вдох" },
        { "Use an empty track. The breath ends exactly where the word begins.",
          "На пустую дорожку. Вдох закончится ровно там, где начинается слово." },
        { "The end of the clip has to touch the start of the word. Use an empty track.",
          "Конец клипа должен упереться в начало слова. Клади на пустую дорожку." },
        { { { "Give it a vocal", "Дай плагину вокал" },
            { "Put Inhale on the mixer track with the vocal. Press Record, then Play in %HOST. Or drop a file into the window.",
              "Поставь Inhale на дорожку микшера с вокалом. Нажми «Записать», потом Play в %HOST. Или перетащи файл в окно." } },
          { { "Click a word", "Нажми на слово" },
            { "Words are found by themselves. Click one and you hear a breath that leads into it. Its edges can be dragged.",
              "Слова находятся сами. Нажми на любое и услышишь вдох, который в него ведёт. Края можно подвинуть мышкой." } },
          { { "Choose the sound", "Выбери звучание" },
            { "Try the ready-made styles. Want it your way? The tabs next to them hold the length and extras.",
              "Пощёлкай готовые стили. Хочешь по-своему? На соседних вкладках длина вдоха и добавки." } },
          { { "Drag the clip into the song", "Перетащи клип в песню" },
            { "Hold “Finished clip” and drag it to an empty track. The plug-in tells you which bar to put it on.",
              "Зажми «Готовый клип» и тащи на пустую дорожку. Плагин подскажет, на какой такт положить." } } }
    };
}

//==============================================================================
InhaleEditor::BreathPage::BreathPage (InhaleProcessor& p)
    : length (p.apvts, "length", { { "1/2 beat", "1/2 доли" }, { "1 beat", "1 доля" }, { "2 beats", "2 доли" }, { "1 bar", "1 такт" }, { "2 bars", "2 такта" }, { "4 bars", "4 такта" } }, 13.0f),
      source (p.apvts, "source", { { "Voice", "Голос" }, { "Instrument", "Инструмент" } }),
      size (p.apvts, "size", { "Space", "Простор" }, { "From a small room to a huge hall", "От маленькой комнаты до огромного зала" }),
      tone (p.apvts, "tone", { "Brightness", "Яркость" }, { "Left: dark and dull. Right: bright and airy", "Левее: темно и глухо. Правее: ярко и воздушно" }),
      width (p.apvts, "width", { "Width", "Ширина" }, { "How far the breath spreads to the sides. 0% = in the middle", "Насколько вдох расходится в стороны. 0% = по центру" }),
      output (p.apvts, "output", { "Volume", "Громкость" }, { "Volume of the clip", "Громкость клипа" })
{
    setHint (length, { "How long before the word the breath starts", "За сколько до слова начинается вдох" });
    setHint (source, { "What you recorded. For a voice the lows are cleaned, for instruments they stay", "Что ты записал. У голоса низы убираются, у инструмента остаются" });
    for (auto* s : { &length, &source })
    {
        addAndMakeVisible (s);
        s->onSelect = [this] (int) { changed(); };
    }
    add ({ {}, {}, nullptr, {}, {}, 1.25f });
    add ({ {}, {}, nullptr, { &size, &tone, &width, &output }, {}, 1.0f });
}

juce::Rectangle<int> InhaleEditor::BreathPage::layoutGroup (int i, juce::Rectangle<int> r)
{
    if (i > 0) return r;
    r = r.withSizeKeepingCentre (r.getWidth(), 144);
    lengthCaption = r.removeFromTop (26);
    length.setBounds (r.removeFromTop (38));
    r.removeFromTop (16);
    sourceCaption = r.removeFromTop (26);
    source.setBounds (r.removeFromTop (38));
    return {};
}

void InhaleEditor::BreathPage::paint (juce::Graphics& g)
{
    VoxPage::paint (g);
    const auto& t = dynamic_cast<VoxLookAndFeel&> (getLookAndFeel()).theme;
    static const VoxText len { "Length of the breath", "Длина вдоха" }, src { "What was recorded", "Что записано" };
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    g.drawText (len.get(), lengthCaption, juce::Justification::topLeft);
    g.drawText (src.get(), sourceCaption, juce::Justification::topLeft);
}

InhaleEditor::ExtrasPage::ExtrasPage (InhaleProcessor& p)
    : proc (p), pulseOn (p.apvts, "tremOn"), cutOn (p.apvts, "lowCut"),
      pulseDepth (p.apvts, "tremolo", { "Depth", "Глубина" }, { "How strong the pulses are", "Насколько сильные толчки" }),
      pulseRate (p.apvts, "tremRate", { "Speed", "Скорость" }, { "How often it pulses: 1/4 once per beat, 1/16 four times", "Как часто толчки: 1/4 раз в долю, 1/16 четыре раза" }),
      cutFreq (p.apvts, "lowCutFreq", { "Below", "Ниже" }, { "Everything lower than this is removed", "Всё, что ниже этой частоты, убирается" })
{
    add ({ { "Pulse", "Пульсация" }, { "The breath swings in time", "Вдох качается в ритм" }, &pulseOn, { &pulseDepth, &pulseRate }, {}, 1.25f });
    add ({ { "Clean lows", "Убрать низы" }, { "No rumble under the song", "Чтобы не гудело с битом" }, &cutOn, { &cutFreq }, {}, 1.0f });
    add ({ { "Word in the clip", "Слово в клипе" }, { "Breath and word in one file", "Вдох и слово одним файлом" }, &withWord, {}, {}, 1.0f });

    withWord.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    withWord.setToggleState (p.getIncludeWordInExport(), juce::dontSendNotification);
    withWord.onClick = [this] { proc.setIncludeWordInExport (withWord.getToggleState()); repaint(); changed(); };
    setHint (withWord, { "Off: the clip holds only the breath, the word stays on your track", "Выключено: в клипе только вдох, а слово остаётся на твоей дорожке" });
}

void InhaleEditor::ExtrasPage::paint (juce::Graphics& g)
{
    VoxPage::paint (g);
    static const VoxText off { "Now the clip holds only the breath. The word stays where it is.", "Сейчас в клипе только вдох. Слово остаётся на своём месте." },
        on { "Now the word is in the clip too. Mute the original one.", "Сейчас слово тоже в клипе. Исходное заглуши." };
    g.setColour (dynamic_cast<VoxLookAndFeel&> (getLookAndFeel()).theme.inkSoft);
    g.setFont (VoxLookAndFeel::font (13.5f));
    g.drawFittedText ((withWord.getToggleState() ? on : off).get(), groups.back().bounds.reduced (16, 12).withTrimmedTop (50), juce::Justification::topLeft, 4, 1.0f);
}

//==============================================================================
InhaleEditor::InhaleEditor (InhaleProcessor& p) : VoxEditorBase (p, inhaleCopy()), rp (p), breathPage (p), extrasPage (p)
{
    breathPage.onChange = extrasPage.onChange = [this] { soundChanged(); };
    addPage ({ "Breath", "Вдох" }, breathPage);
    addPage ({ "Extras", "Добавки" }, extrasPage);

    getClip().getMarkers = [this]
    {
        static const VoxText breath { "breath", "вдох" }, word { "word", "слово" };
        return std::vector<ResultClip::Marker> { { 0, breath.get() }, { rp.getWordOffset(), word.get() } };
    };
    finishSetup();
}

void InhaleEditor::drawLogo (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
{
    g.setColour (col);
    for (auto* d : AethLogoData::inhale)
        g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (r / 100.0f).translated (c));
}

// a rising swell (length, strength, pulses) that runs into the word
void InhaleEditor::drawStylePicture (juce::Graphics& g, int index, juce::Rectangle<float> r, juce::Colour col)
{
    static const float lengths[] = { 26.0f, 44.0f, 66.0f, 96.0f, 138.0f, 156.0f };
    const float w = juce::jmin (lengths[(int) presetValue (index, "length")], r.getWidth() - 34.0f);
    const float size = presetValue (index, "size"), tone = presetValue (index, "tone");
    const float pulse = presetValue (index, "tremOn") > 0.5f ? presetValue (index, "tremolo") : 0.0f;
    const float cycles = presetValue (index, "tremRate") > 1.5f ? 8.0f : 4.0f;
    for (float x = 0.0f; x < w; x += 3.0f)
    {
        const float t = x / w;
        const float env = std::pow (t, 2.4f - 1.4f * size) * (1.0f - pulse * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * cycles * (1.0f - t))));
        const float h = 1.5f + env * (r.getHeight() - 5.0f);
        g.setColour (col.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, (0.35f + 0.5f * t) * (0.65f + 0.6f * tone))));
        g.fillRoundedRectangle (r.getX() + x, r.getCentreY() - h * 0.5f, 2.0f, h, 1.0f);
    }
    g.setColour (col);
    g.fillRoundedRectangle (r.getX() + w + 3.0f, r.getCentreY() - 12.0f, 28.0f, 24.0f, 2.5f);
}
