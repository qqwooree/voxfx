# Публикация: обновления и новые плагины

Схема: этот репозиторий (`qqwooree/voxfx`, публичный) — исходники и сборка.
Публичный репозиторий **`qqwooree/aeth`** — то, что видят люди: релизы с файлами, подписанный
`catalog.json` (его читает Aeth) и сайт для скачивания. CI сам кладёт туда всё нужное.

## Один раз: настройка (≈10 минут)

1. **Публичный репозиторий `qqwooree/aeth`** — создай его публичным, с README (чтобы была ветка `main`).

2. **Секрет `AETH_SIGNING_KEY`** — ключ, которым подписывается каталог.
   - Открой файл `aeth-signing-key.PRIVATE.txt` в корне рабочей папки (он не попадает в git) и скопируй строку.
   - `qqwooree/voxfx` → Settings → Secrets and variables → Actions → **New repository secret**,
     имя `AETH_SIGNING_KEY`, значение — эта строка.
   - Сохрани копию в менеджере паролей и удали файл. **Не публикуй ключ.** Если ключ потерять,
     уже установленные Aeth не примут каталог, подписанный новым ключом, пока люди не скачают новую версию Aeth.

3. **Секрет `AETH_PUBLISH_TOKEN`** — доступ CI к публичному репозиторию.
   - https://github.com/settings/personal-access-tokens/new → Repository access: *Only select repositories* →
     `qqwooree/aeth` → Permissions → **Contents: Read and write** → Generate.
   - Добавь его в `qqwooree/voxfx` как секрет `AETH_PUBLISH_TOKEN`.

4. **Сайт:** `qqwooree/aeth` → Settings → Pages → Deploy from a branch → `main` / `(root)`.
   Адрес: https://qqwooree.github.io/aeth/

5. **Первый выпуск:** `qqwooree/voxfx` → Actions → *Build and publish* → **Run workflow** → галочка *publish*.

## Выпустить обновление плагина

1. В `catalog/plugins.json` подними `version` у плагина и напиши `changelog`.
2. Закоммить и запушь в `main`.

CI соберёт, проверит установку на macOS и Windows и опубликует. У людей в Aeth появится **Обновить**
(при запуске и каждые несколько часов; с включённым *Ставить обновления сами* обновится само).
Плагины, у которых версия не менялась, остаются прежними файлами — им обновление не показывается.

## Добавить новый плагин (без переустановки Aeth у людей)

1. Папка с кодом, например `echoes/` (процессор от `VoxProcessorBase`, редактор от `VoxEditorBase`).
2. В `CMakeLists.txt`: `voxfx_add_plugin(Echoes "Echoes" Echo echoes/EchoesProcessor.cpp echoes/EchoesEditor.cpp)`
   (код из 4 букв — уникальный).
3. В `catalog/plugins.json` добавь запись: `id` = имя цели маленькими буквами (`echoes`), `name` = `Echoes`,
   `version`, `tagline`, `tagline_ru`, `description`, `released` (дата — 45 дней висит метка «Новый»), `formats`.
4. Картинки карточки: `catalog/thumbs/echoes.jpg` (816×500) и `catalog/art/echoes.jpg` (1200×735), пример: `tools/make_card.js`.
5. Push в `main` — плагин появится на странице «Обзор» и в библиотеке у всех.

## Придержать плагин

`"hold": true` у плагина в `catalog/plugins.json`: он собирается и проверяется, но не публикуется. У людей остаётся прежняя
версия, новый плагин в каталог не попадает. Чтобы выпустить, убери строку.

## Имя автора и ссылка в лаунчере

В `catalog/plugins.json`, раздел `launcher`: `author` и `author_url`. Меняются у всех со следующей публикацией каталога,
новый Aeth для этого не нужен (начиная с 1.4). Разрешены только t.me, TikTok, YouTube, Instagram и VK по https.

## Обновить сам Aeth

Подними `launcher.version` (и `notes`) в `catalog/plugins.json`. Старые Aeth покажут плашку
с новой версией → скачают установщик, проверят SHA-256 и запустят его.

## Без предупреждений системы (по желанию)

Сейчас Aeth подписан ad-hoc, поэтому при первом запуске macOS просит «Всё равно открыть», а Windows — «Выполнить
в любом случае» (инструкция есть на сайте). Чтобы убрать это полностью, нужны Apple Developer ID ($99/год,
подпись + нотаризация) и сертификат подписи кода для Windows — их можно добавить в CI как секреты.

## Сборка прошла, а публикация нет

Собирать заново не нужно: Actions → *Build and publish* → **Run workflow** → галочка *publish*, а в поле *from_run*
вставь число из адреса удачной сборки (`.../actions/runs/ЧИСЛО`). Её файлы опубликуются примерно за минуту.

Если GitHub пишет «recent account payments have failed or your spending limit needs to be increased» — кончились
бесплатные минуты месяца (минута macOS считается за десять). Они вернутся в начале следующего месяца, либо подними лимит
в Settings → Billing and licensing.
