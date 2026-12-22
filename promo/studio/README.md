# Исходники промо-роликов

Порядок сборки (нужны ffmpeg, Playwright, numpy, scipy, soundfile):

1. `voc.py` — синтезированный вокал `voc_dry.wav` (можно заменить своим, 141 BPM).
2. `PromoShots.cpp` — собрать вместо `tests/RenderTest.cpp`: рендер эффектов и снимки окон в `sh/`.
3. `film.py` — съёмка лаунчера (dev-сборка, `AETH_SLOWMO=5`, `AETH_ZOOM=2`), кадры в `lf/`.
4. `mix.py` — бит и сведение в `a/`. Структура роликов — `videos.json`.
5. `render.sh <main|retake|inhale> <ШxВ> <имя>` — кадры из `index.html` и сборка mp4
   (страница раздаётся на 127.0.0.1:8790 вместе с `sh/`, `lf/`, шрифтами и фоном из `aeth/assets`).
