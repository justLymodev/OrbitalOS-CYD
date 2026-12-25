# OrbitalOS 2.0 · ESP32 CYD Edition (LYMO)

<p align="center">
  <img src="screenshots/lock.png" width="160" alt="Lock Screen" />
  <img src="screenshots/home1.png" width="160" alt="Home Screen" />
  <img src="screenshots/telegram.png" width="160" alt="Telegram" />
  <img src="screenshots/gemini.png" width="160" alt="Gemini AI" />
  <img src="screenshots/weather.png" width="160" alt="Weather" />
</p>

Turn a classic yellow **ESP32-2432S028R (CYD)** board into a pocket mini-smartphone in 15 seconds!

> ### ⚠️ Supported Hardware / Совместимость плат CYD
> - **✅ Supported / Поддерживается:** **ESP32-2432S028R** — 2.8" `240×320`, `ESP32-WROOM-32`, `4MB Flash`, display drivers **ILI9341** (1× micro-USB) or **ST7789** (USB-C + micro-USB), **resistive touch XPT2046** (display SPI pins `14/13/12/2/15/21`, touch `25/32/39/33/36`).
>   *If colors are inverted or the screen/touch is rotated, hold the **BOOT** button for **2 seconds** to cycle all 5 display profiles.*
> - **❌ NOT supported / НЕ подходит:** Capacitive-touch CYD (`ESP32-2432S028C` / CST820 / GT911), other screen sizes (`2.4"` / `3.2"` / `3.5"` / `4.3"+`), and `ESP32-S3` / `C3` / `S2` boards.

### Key Features
- **15-Second AutoFlasher (`LymoAutoFlasher`):** Plug in any supported CYD over USB — auto-detects COM port and flashes `OrbitalOS_FULL.bin`.
- **Auto Display Revision Detection (ILI9341 / ST7789):** Hold **BOOT** for 2 seconds anytime to cycle display/touch profiles (even without touch!).
- **LVGL 8.3 Touch UI:** Lock screen with notifications, 3 home desktops, Quick Panel, Always-On Display, dark theme, 4 languages (`EN / RU / UK / DE`).
- **Connected Apps:** Telegram client (cloud bridge, channels, 2FA, photos), Gemini AI assistant, real-time Weather, Wikipedia, Reddit.
- **Utilities & Productivity:** Gallery, Files (`LittleFS` + `SD Card`), LymoxIdea Notes & Calendar, Tasks, LymoxPaint, LymoxTranslate, LymoxGuard, Calculator, Resource Monitor.
- **7 Built-in Games:** Tetris, Snake, 2048, Flappy, Space Invaders, Minesweeper, Breaker.
- **Wi-Fi OTA & microSD Updates:** Update wirelessly from Settings or via `/update.bin` on microSD.

---

# OrbitalOS 2.0 — ESP32 CYD Edition (Русский)

Преврати классическую жёлтую плату **ESP32-2432S028R (CYD)** в полноценный мини-смартфон за **15 секунд**!

- **Автопрошивка за 15 секунд:** распакуй `OrbitalOS_2.0_CYD_AutoFlasher.zip`, запусти `LymoAutoFlasher.bat`, подключи плату по USB — всё сделается автоматически.
- **Автоопределение экрана (ILI9341 / ST7789):** если цвета инвертированы или экран перевёрнут — просто **зажми кнопку BOOT на 2 секунды**.
- **Приложения:** Telegram (облачный мост, 2FA, фото), Gemini AI, Погода, Wikipedia, Reddit, Галерея, Файлы (LittleFS + SD), Заметки LymoxIdea, LymoxPaint, Задачи, LymoxTranslate, LymoxGuard, Калькулятор.
- **7 встроенных игр:** Tetris, Snake, 2048, Flappy, Space Invaders, Minesweeper, Breaker.
- **Обновления по Wi-Fi (OTA) и с microSD** (`/update.bin`).

### Downloads
- **`OrbitalOS_2.0_CYD_AutoFlasher.zip`** — Recommended 15-second Windows USB auto-flasher (includes CYD-only `OrbitalOS_FULL.bin` + script + README)
- **`OrbitalOS_FULL.bin`** — Standalone full flash image (`esptool`, offset `0x0`, `dio`, `40m`, `4MB`)

## Build from Source (PlatformIO)
```bash
cd firmware
pio run -e cyd
```
Exclusively configured for `-D ORBITAL_CYD_LITE` (ESP32 CYD Edition).

## Links
- **YouTube Presentation:** https://youtu.be/V6nNX_ZgDyE
- **YouTube Shorts:** https://youtube.com/shorts/xjLr-YzfOZ8
- **Telegram:** https://t.me/LymoLLC
- **Website:** https://lymo.pages.dev
- **Bot:** https://t.me/LymoPrototypeBot
