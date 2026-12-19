# Aeth — Retake + Inhale

![Aeth](docs/aeth.png)

Вокальные плагины (VST3 / AU / Standalone) и лаунчер **Aeth**, который их ставит и обновляет.

| Плагин | Что делает |
|---|---|
| **Retake** | Вокальный статтер: повторяет начало выбранного слова N раз в темп («I-I-I-I'm»), потом всё слово. Fade In, Pan, Level, эффекты Chorus / Phone / Backverb, пресеты. |
| **Inhale** | Reverse reverb райзер: перевёрнутый реверб нарастает и заканчивается ровно на начале слова. Length в долях/тактах, Size, Tone, Width, Tremolo, Low Cut, пресеты. |

<p><img src="docs/retake.png" width="49%"> <img src="docs/inhale.png" width="49%"></p>

**Скачать:** https://qqwooree.github.io/aeth/ (или https://github.com/qqwooree/aeth/releases/latest).
Как выпускать обновления и добавлять плагины — в [PUBLISHING.md](PUBLISHING.md).

## Как пользоваться (FL Studio и любая DAW)

1. Вставь плагин на дорожку с вокалом.
2. Нажми **CAPTURE** и запусти DAW — плагин записывает то, что играет на дорожке, и сам останавливается
   вместе с DAW. Или просто **перетащи аудиофайл** в окно (или ⚙ → Load audio file).
3. Плагин сам находит слова: `<` `>` под волной, клик по слову или выдели кусок мышкой.
4. **PLAY** — слово, **PREVIEW** — результат. **SRC / OUT** — что показывать на волне.
5. **DRAG AUDIO** — потяни в плейлист, туда упадёт готовый WAV (клик — сохранить в `Музыка/Aeth Renders`).

Темп и размер берутся из DAW (двойной клик по BPM — свой темп). Пресеты — меню справа вверху,
⏻ — bypass. Записанный звук сохраняется вместе с проектом.

## Aeth — лаунчер

- Список плагинов приходит из онлайн-каталога (`catalog.json` в публичном репозитории `qqwooree/aeth`),
  поэтому **новые плагины и обновления появляются без переустановки Aeth**: вкладки Library / Discover,
  бейджи NEW и UPDATE, кнопки Install / Update / Open, «Update all», автообновление в Settings.
- **Безопасность:** каталог подписан Ed25519 (публичный ключ вшит в Aeth, приватный — только в секрете CI),
  каждый файл проверяется по размеру и SHA-256 до установки, загрузка только по HTTPS с github.com,
  каталог старее уже виденного отклоняется, архивы распаковываются во временную папку с проверкой путей.
- Куда ставит: macOS — `~/Library/Audio/Plug-Ins/{VST3,Components}` и `~/Applications/Aeth`;
  Windows — `C:\Program Files\Common Files\VST3\Aeth` и `%LOCALAPPDATA%\Programs\Aeth`.

## Сборка

Нужны CMake ≥ 3.22 и C++17 (Xcode / Visual Studio 2022). JUCE 8 скачивается сам.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --config Release --target Retake_All Inhale_All Aeth
```

Версии плагинов и Aeth берутся из `catalog/plugins.json`. Тест рендера и снимки интерфейса:
`-DVOXFX_BUILD_TESTS=ON`, цель `VoxFXTest`. Разработческая сборка Aeth с локальным каталогом: `-DAETH_DEV=ON`.

CI (`.github/workflows/build.yml`) на каждый push собирает всё на macOS и Windows, упаковывает каждый
плагин отдельно, собирает установщики Aeth и прогоняет настоящую установку из локального подписанного
каталога. Публикация — см. [PUBLISHING.md](PUBLISHING.md).
