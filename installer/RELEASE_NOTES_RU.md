## Скачать

| Система | Установщик | Без установщика |
|---|---|---|
| **macOS** (Apple Silicon + Intel, 10.13+) | `VoxFX-…-macOS-Installer.pkg` | `VoxFX-…-macOS.zip` |
| **Windows** 10/11 x64 | `VoxFX-…-Windows-Setup.exe` | `VoxFX-…-Windows.zip` |

Плагины: **VoxStutter** (вокальный статтер) и **VoxRiser** (reverse reverb райзер), форматы AU / VST3 / Standalone.

### macOS
1. Скачай `.pkg` и дважды кликни по нему.
2. Установщик не подписан сертификатом Apple, поэтому macOS сначала его заблокирует:
   - **macOS 15 и новее:** нажми «Готово», открой *Системные настройки → Конфиденциальность и безопасность*, внизу нажми **«Всё равно открыть»** рядом с VoxFX, затем снова открой `.pkg`.
   - **macOS 14 и старше:** правый клик по `.pkg` → **Открыть** → **Открыть**.
   - Или одной командой в Терминале: `xattr -d com.apple.quarantine ~/Downloads/VoxFX-*-macOS-Installer.pkg`
3. Пройди установку (кнопка «Настроить» позволяет выбрать AU / VST3 / приложения).
4. FL Studio: **Options → Manage plugins → Find installed plugins**. Плагины у производителя **VoxFX**.

### Windows
1. Запусти `Setup.exe`. Если SmartScreen предупредит — **Подробнее → Выполнить в любом случае**.
2. VST3 ставятся в `C:\Program Files\Common Files\VST3`.
3. FL Studio: **Options → Manage plugins → Find installed plugins**.
