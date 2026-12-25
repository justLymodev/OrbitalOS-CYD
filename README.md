# OrbitalOS 2.0 — Mobile OS for ESP32 CYD

<p align="center">
  <img src="screenshots/lock.png" width="160" alt="Lock Screen" />
  <img src="screenshots/home1.png" width="160" alt="Home Screen" />
  <img src="screenshots/telegram.png" width="160" alt="Telegram" />
  <img src="screenshots/gemini.png" width="160" alt="Gemini AI" />
  <img src="screenshots/weather.png" width="160" alt="Weather" />
</p>

Turn a cheap yellow **ESP32-2432S028R (CYD)** display board into a pocket mini-smartphone with **LVGL 8.3**, **Telegram**, **Gemini AI**, utilities, **7 built-in games**, and **Wi-Fi OTA updates**.

## Quick Install (15 seconds — Windows)
1. Download **`OrbitalOS_2.0_CYD_AutoFlasher.zip`** from Releases.
2. Make sure **Python 3** is installed (`Add to PATH` checked).
3. Unzip and double-click **`LymoAutoFlasher.bat`** (auto-installs `pyserial` and `esptool` on first run).
4. Plug your CYD board into USB — flashing starts **automatically**!

### Display Revision / Inverted Colors Fix
- OrbitalOS auto-detects **ILI9341 / ST7789** on first boot.
- If colors are inverted or the screen/touch is rotated:
  - **Method 1 (no touch needed):** hold the **BOOT** button for **2 seconds** to switch to the next revision profile.
  - **Method 2:** go to **Settings → Display → Panel: CYD v1 / v2**.

## Key Features
- **UI & System:** Lock screen with notifications, 3 home desktops, Quick Panel, Always-On Display, dark theme, 4 languages (`EN / RU / UK / DE`), battery & resource monitors.
- **Connected Apps:** Telegram client (cloud bridge, channels, 2FA, photos), Gemini AI assistant, Weather, Wikipedia, Reddit.
- **Productivity & Tools:** Gallery, File Manager (`LittleFS` + `SD Card`), LymoxIdea Notes & Calendar, Tasks, LymoxPaint, LymoxTranslate, LymoxGuard, Calculator.
- **7 Built-in Games:** Tetris, Snake, 2048, Flappy, Space Invaders, Minesweeper, Breaker.
- **OTA Updates:** Wireless firmware updates over Wi-Fi straight from Settings.

## Repository Structure
- `firmware/` — PlatformIO project sources (`main.cpp`, app headers, LVGL fonts, `platformio.ini`, `partitions_ota.csv`)
  - *Note:* Supply your board's `LGFX_CYD.hpp` display configuration when compiling from source.
- `flasher/` — `LymoAutoFlasher.bat`, `auto_flash_cyd.py`, `README.txt`
- `screenshots/` — Real device UI previews

---

# OrbitalOS 2.0 (Русский)

Мобильная ОС для дешёвой жёлтой платы **ESP32-2432S028R (CYD)** с сенсорным интерфейсом **LVGL 8.3**, **Telegram**, **Gemini AI**, утилитами, **7 встроенными играми** и **обновлениями по Wi-Fi (OTA)**.

### Установка за 15 секунд
1. Скачай `OrbitalOS_2.0_CYD_AutoFlasher.zip` из Releases.
2. Распакуй архив и запусти `LymoAutoFlasher.bat`.
3. Подключи плату CYD по USB — прошивка `OrbitalOS_FULL.bin` запишется **автоматически**.
4. Если цвета инвертированы или экран перевёрнут — **зажми кнопку BOOT на 2 секунды** (или выбери профиль в *Настройки → Экран*).

### Links
- Telegram: https://t.me/LymoLLC
- Website: https://lymo.pages.dev
- Bot: https://t.me/LymoPrototypeBot
