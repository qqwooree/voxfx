#include "RetakeEditor.h"
#include "LogoData.h"

static VoxCopy retakeCopy()
{
    return {
        "Retake",
        { "repeats the start of a word in time: “I-I-I-I’m”", "повторяет начало слова в ритм: «я-я-я-я знаю»" },
        { "Click the word you want to repeat", "Нажми на слово, которое надо повторить" },
        { "Use an empty track. The clip already contains the word, so mute or cut the original one.",
          "На пустую дорожку. Слово уже внутри клипа, поэтому исходное заглуши или вырежи." },
        { "The repeats come first, then the whole word. Mute or cut the original word, the clip contains it.",
          "Сначала идут повторы, потом слово целиком. Исходное слово заглуши или вырежи, оно уже в клипе." },
        { { { "Give it a vocal", "Дай плагину вокал" },
            { "Put Retake on the mixer track with the vocal. Press Record, then Play in %HOST. Or drop a file into the window.",
              "Поставь Retake на дорожку микшера с вокалом. Нажми «Записать», потом Play в %HOST. Или перетащи файл в окно." } },
          { { "Click a word", "Нажми на слово" },
            { "Words are found by themselves. Click one and you hear it with repeats. Its edges can be dragged.",
              "Слова находятся сами. Нажми на любое, и оно прозвучит с повторами. Края можно подвинуть мышкой." } },
          { { "Choose the sound", "Выбери звучание" },
            { "Try the ready-made styles. Want it your way? The tabs next to them hold the repeats and effects.",
              "Пощёлкай готовые стили. Хочешь по-своему? На соседних вкладках повторы и эффекты." } },
          { { "Drag the clip into the song", "Перетащи клип в песню" },
            { "Hold “Finished clip” and drag it to an empty track. The plug-in tells you which bar to put it on.",
              "Зажми «Готовый клип» и тащи на пустую дорожку. Плагин подскажет, на какой такт положить." } } }
    };
}

//==============================================================================
RetakeEditor::RepeatsPage::RepeatsPage (RetakeProcessor& p)
    : repeats (p.apvts, "repeats", { { "2", "2" }, { "3", "3" }, { "4", "4" }, { "6", "6" }, { "8", "8" }, { "12", "12" }, { "16", "16" } }, 15.0f),
      rate (p.apvts, "rate", { { "1/4", "1/4" }, { "1/8", "1/8" }, { "1/8T", "1/8Т" }, { "1/16", "1/16" }, { "1/16T", "1/16Т" }, { "1/32", "1/32" } }),
      fadeIn (p.apvts, "fadeIn", { "Build-up", "Нарастание" }, { "Every repeat is louder than the one before. 0% = all equal", "Каждый повтор громче предыдущего. 0% = все одинаковые" }),
      pan (p.apvts, "pan", { "Left-right", "Лево-право" }, { "Repeats jump between the left and right ear. In the middle = no jumping", "Повторы прыгают между левым и правым ухом. Посередине = не прыгают" }),
      level (p.apvts, "mix", { "Repeats", "Повторы" }, { "How loud the repeats are next to the whole word", "Насколько громкие повторы рядом с целым словом" }),
      output (p.apvts, "output", { "Volume", "Громкость" }, { "Volume of the whole clip", "Громкость всего клипа" })
{
    setHint (repeats, { "How many times the start of the word sounds before the whole word", "Сколько раз прозвучит начало слова, прежде чем слово пойдёт целиком" });
    setHint (rate, { "How often it repeats: 1/4 once per beat, 1/16 four times per beat. T = triplets", "Как часто повторять: 1/4 раз в долю, 1/16 четыре раза в долю. Т = триоли" });
    pan.valueText = [this]
    {
        static const VoxText centre { "off", "нет" }, l { "from the left", "слева" }, r { "from the right", "справа" };
        const int v = juce::roundToInt (pan.slider.getValue() * 100.0);
        return v == 0 ? centre.get() : juce::String (std::abs (v)) + "% " + (v < 0 ? l : r).get();
    };
    for (auto* s : { &repeats, &rate })
    {
        addAndMakeVisible (s);
        s->onSelect = [this] (int) { changed(); };
    }
    add ({ {}, {}, nullptr, {}, {}, 1.15f });
    add ({ {}, {}, nullptr, { &fadeIn, &pan, &level, &output }, {}, 1.0f });
}

juce::Rectangle<int> RetakeEditor::RepeatsPage::layoutGroup (int i, juce::Rectangle<int> r)
{
    if (i > 0) return r;
    r = r.withSizeKeepingCentre (r.getWidth(), 144);
    repeatsCaption = r.removeFromTop (26);
    repeats.setBounds (r.removeFromTop (38));
    r.removeFromTop (16);
    rateCaption = r.removeFromTop (26);
    rate.setBounds (r.removeFromTop (38));
    return {};
}

void RetakeEditor::RepeatsPage::paint (juce::Graphics& g)
{
    VoxPage::paint (g);
    const auto& t = dynamic_cast<VoxLookAndFeel&> (getLookAndFeel()).theme;
    static const VoxText count { "How many repeats", "Сколько повторов" }, speed { "How fast", "Как быстро" }, scale { "slower → faster", "медленнее → быстрее" };
    g.setColour (t.ink);
    g.setFont (VoxLookAndFeel::font (14.0f, true));
    g.drawText (count.get(), repeatsCaption, juce::Justification::topLeft);
    g.drawText (speed.get(), rateCaption, juce::Justification::topLeft);
    g.setColour (t.inkSoft);
    g.setFont (VoxLookAndFeel::font (12.5f));
    g.drawText (scale.get(), rateCaption, juce::Justification::topRight);
}

RetakeEditor::EffectsPage::EffectsPage (RetakeProcessor& p)
    : chorusOn (p.apvts, "chorusOn"), phoneOn (p.apvts, "phoneOn"), breathOn (p.apvts, "verbOn"),
      chorusDepth (p.apvts, "chorusDepth", { "Depth", "Глубина" }, { "How far the second voice drifts", "Насколько сильно «плавает» второй голос" }),
      chorusMix (p.apvts, "chorusMix", { "Amount", "Сколько" }, { "How much of the effect is mixed in", "Сколько эффекта подмешать" }),
      phoneTone (p.apvts, "phoneTone", { "Tone", "Тон" }, { "Duller or sharper phone", "Трубка глуше или звонче" }),
      phoneMix (p.apvts, "phoneMix", { "Amount", "Сколько" }, { "100% = only the phone sound", "100% = остаётся только звук трубки" }),
      breathSize (p.apvts, "verbSize", { "Length", "Длина" }, { "How long the breath in is", "Какой длины вдох перед повторами" }),
      breathMix (p.apvts, "verbMix", { "Amount", "Сколько" }, { "How loud the breath in is", "Насколько громкий вдох" })
{
    add ({ { "Second voice", "Второй голос" }, { "Thicker, as if two people sing", "Плотнее, будто поют двое" }, &chorusOn, { &chorusDepth, &chorusMix }, {}, 1.0f });
    add ({ { "Telephone", "Телефон" }, { "Like a call or an old radio", "Как из трубки или старого радио" }, &phoneOn, { &phoneTone, &phoneMix }, {}, 1.0f });
    add ({ { "Breath in", "Вдох" }, { "A rising echo before the repeats", "Нарастающее эхо перед повторами" }, &breathOn, { &breathSize, &breathMix }, {}, 1.0f });
}

//==============================================================================
RetakeEditor::RetakeEditor (RetakeProcessor& p) : VoxEditorBase (p, retakeCopy()), sp (p), repeatsPage (p), effectsPage (p)
{
    repeatsPage.onChange = effectsPage.onChange = [this] { soundChanged(); };
    addPage ({ "Repeats", "Повторы" }, repeatsPage);
    addPage ({ "Effects", "Эффекты" }, effectsPage);

    getClip().getMarkers = [this]
    {
        static const VoxText word { "whole word", "слово целиком" }, breath { "breath", "вдох" };
        std::vector<ResultClip::Marker> m;
        const int start = sp.getResultPreRoll(), step = sp.getStepSamples();
        if (start > 0) m.push_back ({ 0, breath.get() });
        for (int i = 0; i < sp.getRepeats(); ++i)
            m.push_back ({ start + i * step, juce::String (i + 1) });
        m.push_back ({ sp.getWordOffset(), word.get() });
        return m;
    };
    finishSetup();
}

void RetakeEditor::drawLogo (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
{
    g.setColour (col);
    for (auto* d : AethLogoData::retakeWhole)
        g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (r / 100.0f).translated (c));
}

// bars = repeats (spacing, build-up), the long block = the word
void RetakeEditor::drawStylePicture (juce::Graphics& g, int index, juce::Rectangle<float> r, juce::Colour col)
{
    static const float beats[] = { 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f };
    const int n = RetakeProcessor::repeatChoices[(int) presetValue (index, "repeats")].getIntValue();
    const float step = 14.0f + 26.0f * beats[(int) presetValue (index, "rate")] - (n > 8 ? 8.0f : 0.0f);
    const float fade = presetValue (index, "fadeIn"), pan = presetValue (index, "pan");
    const float bar = juce::jmin (9.0f, step - 3.0f), wordW = 40.0f;
    float x = r.getX();
    if (presetValue (index, "verbOn") > 0.5f)
    {
        juce::Path swell;
        swell.startNewSubPath (x, r.getCentreY());
        swell.quadraticTo (x + 16.0f, r.getCentreY(), x + 24.0f, r.getY() + 4.0f);
        swell.lineTo (x + 24.0f, r.getBottom() - 4.0f);
        swell.quadraticTo (x + 16.0f, r.getCentreY(), x, r.getCentreY());
        g.setColour (col.withMultipliedAlpha (0.45f));
        g.fillPath (swell);
        x += 29.0f;
    }
    const bool phone = presetValue (index, "phoneOn") > 0.5f;
    auto block = [&] (float bx, float w, float h, float dy, float alpha)
    {
        const auto b = juce::Rectangle<float> (bx, r.getCentreY() - h * 0.5f + dy, w, h);
        g.setColour (col.withMultipliedAlpha (alpha));
        if (phone) g.drawRoundedRectangle (b.reduced (0.7f), 2.5f, 1.4f);
        else       g.fillRoundedRectangle (b, 2.5f);
    };
    for (int i = 0; i < n; ++i)
    {
        const float t = n > 1 ? (float) i / (float) (n - 1) : 1.0f;
        const float k = 1.0f - fade * (1.0f - t * t);
        block (x, bar, 5.0f + 17.0f * k, (i % 2 == 0 ? -1.0f : 1.0f) * pan * 5.0f, 0.55f + 0.45f * k);
        x += step;
    }
    block (x, juce::jmin (wordW, r.getRight() - x), 24.0f, 0.0f, 1.0f);
}
