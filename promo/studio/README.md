# Исходники промо-роликов

Порядок сборки (нужны ffmpeg, Playwright, numpy, scipy, soundfile):

1. `voc.py` — синтезированный вокал `voc_dry.wav` (можно заменить своим, 141 BPM).
2. `PromoShots.cpp` — собрать вместо `tests/RenderTest.cpp`: рендер эффектов и снимки окон в `sh/`.
   Рассчитан на окна плагинов 1.1 (коммит `48db1d8`); в 1.2 окна новые, снимки делает `VoxFXTest`.
3. `film.py` — съёмка лаунчера (dev-сборка, `AETH_SLOWMO=5`, `AETH_ZOOM=2`), кадры в `lf/`.
4. `mix.py` — бит и сведение в `a/`. Структура роликов — `videos.json`.
5. `render.sh <main|retake|inhale> <ШxВ> <имя>` — кадры из `index.html` и сборка mp4
   (страница раздаётся на 127.0.0.1:8790 вместе с `sh/`, `lf/`, шрифтами и фоном из `aeth/assets`).

## Ролик с диктором (`voice`)

Видео `voice` в `videos.json` идёт по словам озвучки: картинка берёт времена из `voice.json`.

1. `voice/words.py` находит в `user.wav` (48 кГц) фразы и время каждого слова (sherpa-onnx, русская модель zipformer) и пишет `user.json`.
2. `voice/mix.py` раскладывает фразы по тактам (`CUT`, `AT`), пишет музыку, которая уступает место голосу, `a/voice.wav` и `voice.json`. Папка с файлами задаётся переменной `WORK`.
3. `voice/film.py` снимает лаунчер (`AETH_SLOWMO=5`, каталог отдаёт `slow_server.py`, чтобы была видна загрузка) и пишет `cursor2.json`. Кадры `lf/0001.jpg…`, 60 в секунду, ширина 1854.
4. `voice/shots.cpp` снимает окна Retake и Inhale, `IntakeTest plugin` снимает окна Intake (`k_empty`, `k_load`, `k_ready`).

В `logos.json` нужен ещё ключ `intake`: три контура из `intake/IntakeLogo.h`.
Запись голоса в репозиторий не кладём: он публичный.

## Ролик про Invite (`invite`)

1. Снимки окна делает тест Invite (`ui_1_off`, `ui_3_choosing`, `ui_4_waiting`, `ui_11_watch`, `ui_13_panel_asked`, `ui_15_panel_given`): положить в `sh/` как `v_off`, `v_choose`, `v_wait`, `v_watch`, `v_ask`, `v_given`.
2. `invite_mix.py` пишет музыку `a/invite.wav` и `invite.json` (громкость по кадрам и клики в проекте). `invite.json` положить рядом со страницей.
3. `render.sh invite 1080x1080 invite_1080x1080` и то же для `1080x1920`.

Проект в окнах нарисован в `index.html` (функция `daw`): это не снимок FL Studio. Он играет те же удары, что и музыка.

## Зацикленные ролики для Telegram (`loops`)

`build.py` пишет страницы `update.html` и `stats.html`, `film.js <имя> <номер> <сколько всего>` снимает их в 60 кадров.
Рядом нужны шрифты и `mist_a.jpg` с сайта, `intake.png` и `retake.png` (вырезки окон). Собирать в mp4 без звука: тогда Telegram крутит ролик как гифку.

## Ролик про Intone (`intone`)

1. `IntoneWindowTest film <папка>/w <k> 4` (k от 0 до 3, `AETH_IN_FL=1`) снимает настоящее окно по кадрам и пишет MIDI-партии в `AETH_INTONE_FOLDER`.
2. `IntoneWindowTest render example <жанр> <папка> <партия>` для жанров 0, 1, 4 и партий 0–3, потом `intone/mix.py`: звук плагина и барабаны к нему.
3. `intone/build.py <папка с MIDI> <1350|1920> <страница>`, рядом шрифты и `mist_a.jpg`, потом `intone/render.sh <страница> <звук> <mp4>`.
