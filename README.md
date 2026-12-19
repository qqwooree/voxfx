# VoxFX — VoxStutter + VoxRiser

![VoxStutter](docs/voxstutter.png) ![VoxRiser](docs/voxriser.png)

Два аудиоплагина (VST3 / AU / Standalone) для быстрой обработки вокала прямо в DAW:

| Плагин | Что делает |
|---|---|
| **VoxStutter** | Вокальный статтер: повторяет начало выбранного слова N раз в темп («I-I-I-I'm»), потом проигрывает всё слово. Эффекты Chorus / Phone / Backverb. |
| **VoxRiser** | Reverse reverb (райзер): переворачивает слово, пропускает через длинный реверб, переворачивает обратно и обрезает в длину в долях/тактах. Нарастание заканчивается ровно там, где начинается слово. |

## Как пользоваться (FL Studio и любая DAW)

1. Вставь плагин в микшер на дорожку с вокалом.
2. Нажми **CAPTURE** и запусти воспроизведение в DAW — плагин записывает то, что играет на дорожке.
   Захват останавливается сам, когда DAW остановится (или нажми кнопку ещё раз).
   Можно просто **перетащить аудиофайл** в окно плагина (или ⚙ → Load audio file).
3. Плагин сам найдёт слова. Выбери слово: стрелки `<` `>`, клик по слову на волне,
   или выдели любой кусок мышкой (края рамки двигаются).
4. **PLAY WORD / PLAY** — послушать слово, **PREVIEW** — послушать результат.
5. **DRAG TO DAW** — потяни кнопку в плейлист: туда упадёт готовый WAV.
   Клик по кнопке сохраняет WAV в `Музыка/VoxFX Renders` и открывает папку.

Темп и размер берутся из DAW автоматически (двойной клик по BPM — ввести свой;
⚙ → Sync tempo to DAW — вернуть синхронизацию).

### VoxStutter — параметры
- **Repeats** — 2…16 повторов, **Rate** — 1/4 … 1/32 (включая триоли).
- **Fade In** — повторы нарастают по громкости к целому слову.
- **Pan** — повторы прыгают лево/право (поворот влево/вправо — с какой стороны начать).
- **Output** — уровень.
- **Chorus** (Depth, Mix), **Phone** — телефонный фильтр (Tone, Mix),
  **Backverb** — reverse-reverb нарастание перед статтером (Size, Mix; добавляет пре-ролл ½–2 доли).

### VoxRiser — параметры
- **Source** — Vocal / Instrument (разная настройка реверба).
- **Length** — ½ доли … 4 такта. **Size**, **Tone** (темнее/ярче), **Width** (стерео).
- **Tremolo** — глубина + синхронная скорость + вкл/выкл. **Low Cut** — срез низа.
- **Output** — уровень. ⚙ → «Include the word in the exported clip» — экспорт райзер + слово.

Звук захвата/файла сохраняется вместе с проектом DAW.

## Сборка

Нужны CMake ≥ 3.22 и компилятор C++17 (Xcode на Mac, Visual Studio 2022 на Windows).
JUCE 8 скачивается автоматически.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --config Release --target VoxStutter_All VoxRiser_All
```

Готовые плагины: `build/VoxStutter_artefacts/Release/{VST3,AU,Standalone}` и то же для `VoxRiser`.
С `-DVOXFX_COPY_PLUGINS=ON` они сами копируются в системные папки плагинов.

**Установщик — лаунчер Aeth.** Aeth — приложение со всеми плагинами внутри: карточки плагинов,
кнопки «Установить / Обновить / Удалить», запуск standalone-версий, выбор форматов AU/VST3.
CI собирает `Aeth-…-macOS-Installer.pkg` и `Aeth-…-Windows-Setup.exe` (Actions → Artifacts).
Тихий режим: `Aeth --aeth-install-all` / `--aeth-uninstall-all`.

![Aeth](docs/aeth.png)

**Без своей сборки:** залей проект в GitHub — workflow `.github/workflows/build.yml`
сам соберёт macOS (Universal: Apple Silicon + Intel) и Windows версии,
архивы будут во вкладке *Actions → последний запуск → Artifacts*. Установка — `INSTALL_RU.txt`.

### Тест

```bash
cmake -B build -DVOXFX_BUILD_TESTS=ON && cmake --build build --target VoxFXTest
```

```bash
./build/VoxFXTest_artefacts/Release/VoxFXTest vocal.wav out/
```

Рендерит оба эффекта в WAV, проверяет захват, сохранение/загрузку состояния и снимает скриншоты UI.

## Структура

```
shared/   общий движок: захват, детекция слов, превью, экспорт/drag, DSP (FDN-реверб, хорус, фильтры), UI
stutter/  VoxStutter: параметры, рендер статтера, интерфейс
riser/    VoxRiser: параметры, рендер reverse reverb, интерфейс
aeth/     лаунчер Aeth (установка/обновление/удаление плагинов)
installer/ сборка .pkg (macOS) и Setup.exe (Windows)
tests/    офлайн-тест
```
