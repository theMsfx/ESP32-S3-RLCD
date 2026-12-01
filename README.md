# 🌦️ RLCD Weather Clock

**A glanceable clock, weather station and 4-day forecast for the Waveshare ESP32-S3-RLCD-4.2 – on a paper-like reflective display that needs no backlight.**

![version](https://img.shields.io/badge/version-1.0.0-blue) ![license](https://img.shields.io/badge/license-MIT-green) ![platform](https://img.shields.io/badge/platform-ESP32--S3-orange)

<!-- Add a photo of your display here: ![Screenshot](docs/photo.jpg) -->

## Features

- 🕐 Large clock with weekday and date – synced via NTP, timezone and daylight saving derived automatically
- 🌡️ Current weather: temperature, condition, humidity, wind
- 📅 4-day forecast with min/max temperature and chance of rain
- 📍 Zero-config location via IP geolocation (no API keys anywhere)
- 🌗 Inverted (light-on-dark) rendering, one flag to switch back
- 🔌 Self-healing: reconnects Wi-Fi, refreshes weather every 30 minutes, redraws every minute

The UI is in German (weekdays, months, weather texts). Strings are plain arrays/functions at the top of the sketch if you want to translate them.

## Hardware

| | |
|---|---|
| Board | [Waveshare ESP32-S3-RLCD-4.2](https://docs.waveshare.com/ESP32-S3-RLCD-4.2/) (ESP32-S3, 16 MB flash, 8 MB OPI PSRAM) |
| Display | 4.2" reflective LCD, 400 × 300, ST7305 controller |
| Connection | USB-C (native USB-JTAG/serial) |

## Software requirements

| Component | Tested version |
|---|---|
| [arduino-esp32](https://github.com/espressif/arduino-esp32) core | 3.3.12 (3.3.0 or newer required) |
| [U8g2](https://github.com/olikraus/u8g2) | 2.36.19 |
| [ArduinoJson](https://arduinojson.org) | 7.4.3 (v7.x required) |
| [arduino-cli](https://arduino.github.io/arduino-cli/) *or* Arduino IDE 2.x | 1.6.0 |

The ST7305 display driver (`ST7305_U8g2.h/.cpp`) is bundled in the sketch folder, see [Third-party notices](THIRD_PARTY_NOTICES.md).

## Configure

1. Clone the repository:
   ```bash
   git clone <your-repo-url>
   cd <repo>
   ```
2. Create your Wi-Fi config from the template:
   ```bash
   cp rlcd_wetter/secrets.h.example rlcd_wetter/secrets.h
   ```
3. Edit `rlcd_wetter/secrets.h` and enter your SSID and password.
   `secrets.h` is git-ignored – it never leaves your machine.

## Build & flash

### Option A – arduino-cli

```bash
arduino-cli core update-index
arduino-cli core install esp32:esp32
arduino-cli lib install "U8g2" "ArduinoJson"

FQBN="esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc"

arduino-cli compile --fqbn "$FQBN" rlcd_wetter
arduino-cli upload  --fqbn "$FQBN" -p COM3 rlcd_wetter     # Linux/macOS: e.g. /dev/ttyACM0
```

Find your port with `arduino-cli board list`.

### Option B – Arduino IDE

1. Install the **esp32** board package (3.3.0+) via *Boards Manager* and the libraries **U8g2** and **ArduinoJson** (7.x) via *Library Manager*.
2. Open `rlcd_wetter/rlcd_wetter.ino`.
3. Select these board settings:
   - Board: **ESP32S3 Dev Module**
   - Flash Size: **16MB**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)**
   - PSRAM: **OPI PSRAM**
   - USB CDC On Boot: **Enabled**
4. Pick the serial port and click **Upload**.

> If the board does not show up for flashing, hold **BOOT**, tap **RESET**, release **BOOT**, and try again.

## Usage

After flashing, the board boots on its own:

1. Connects to your Wi-Fi ("Verbinde mit WLAN …" is shown on screen).
2. Determines your approximate location and loads the weather.
3. Shows clock, current weather and the 4-day forecast.

Open a serial monitor at **115200 baud** for diagnostics (Wi-Fi, location, HTTP/JSON errors).

### Customisation

| What | Where (in `rlcd_wetter.ino`) |
|---|---|
| Invert the display | `INVERT_DISPLAY` |
| Weather refresh interval | `WEATHER_INTERVAL_MS` |
| Number of forecast days | `DAYS` |
| Fixed location instead of IP lookup | set `wx.lat` / `wx.lon` / `wx.city` before the first `fetchWeather()` |
| Language | `wmoText()`, `wmoShort()`, `WT[]`, `WT_LANG[]`, `MON[]` |

### Troubleshooting

| Symptom | Fix |
|---|---|
| "WLAN fehlgeschlagen" | Check `secrets.h`; the ESP32-S3 supports 2.4 GHz networks only |
| "Wetter konnte nicht geladen werden" | Check the serial log for the HTTP/JSON error; the network must allow HTTPS |
| Wrong location | IP geolocation is approximate (VPN/mobile networks); set a fixed location (see above) |
| Time shows `--:--` | NTP is only started after the first successful weather download |

## Privacy

- Wi-Fi credentials stay in your local `secrets.h`.
- The device contacts [ipwho.is](https://ipwho.is) (location from your public IP) and [Open-Meteo](https://open-meteo.com) (weather for those coordinates) plus NTP servers. No account or API key is involved.
- HTTPS requests use `setInsecure()` (no certificate validation) because only public weather data is transferred. Pin the certificates if you adapt the sketch for sensitive data.

## Versioning

This project uses [Semantic Versioning](https://semver.org/). Releases are git tags (`v1.0.0`), changes are listed in the [CHANGELOG](CHANGELOG.md). The firmware prints its version on the serial port at boot.

## ☕ Support the project

If this little weather clock brightens your desk (or your day), you can fuel the next feature – more coffee means more pixels:

- ☕ **[Buy me a coffee](https://buymeacoffee.com/themsfx)**
- 💙 **[Support on Ko-fi](https://ko-fi.com/themsfx)**

Stars ⭐, issues and pull requests are just as welcome. Thank you!

## License

[MIT](LICENSE) © 2026 theMsfx.
The bundled ST7305 driver by Waveshare is licensed under Apache-2.0 – see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
