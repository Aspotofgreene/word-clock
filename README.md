# Word Clock (ESP32-C6, 16×16 WS2812B)

A word clock that spells out the time on a 16×16 WS2812B LED panel, driven by an ESP32-C6 SuperMini. It has a settings page served by the clock itself, animations for holidays and birthdays, and good morning / good night greetings (good night starts at sunset). It keeps running without internet.

The 3D-printable case files are in [`print/`](print).

## Hardware

| Part | Notes |
|---|---|
| ESP32-C6 SuperMini | Any ESP32-C6 board should work; others may need the build settings changed |
| 16×16 WS2812B panel | 256 LEDs, zig-zag rows (most panels). The settings page can adapt to other wiring |
| DS3231 module (optional) | Battery-backed clock, so the time survives power cuts without internet |
| USB-C cable **that carries data** | Charge-only cables won't let you flash the board |

### Wiring

| Panel wire (usual colour) | ESP32-C6 pin |
|---|---|
| DIN / data (green) | **GPIO 3** |
| GND (white) | GND |
| 5V (red) | 5V |

- Connect to the panel's **input** end (DIN), not the output end.
- Wire colours vary between panels, so check the labels on the panel's pads.
- The data pin is set by `DATA_PIN` near the top of `WordClock.ino`. Avoid GPIO 8, 9 and 15, which affect how the board starts up.
- At the default brightness (40 of 255), the panel can run from the board's 5V pin on USB. For much higher brightness, give the panel its own 5V supply and connect the grounds.
- If the panel flickers, a 330 Ω resistor in the data wire helps.

### Optional DS3231 module

| DS3231 pin | ESP32-C6 pin |
|---|---|
| VCC | **3V3** (not 5V) |
| GND | GND |
| SDA | GPIO 6 |
| SCL | GPIO 7 |

- Use 3V3: most modules pull SDA and SCL up to VCC, and 5V there can damage the ESP32.
- Connect it with the power off. The clock looks for it at power-up.
- It needs the correct time once, from the internet or your phone. After that it's kept up to date automatically.
- The pins are set by `RTC_SDA` and `RTC_SCL` near the top of `WordClock.ino`.

## Features

### The clock face
- Shows the time in words, e.g. "IT IS TWENTY FIVE TO NINE PM", plus the weekday and day of the month.
- **Exact minutes:** the words round down to the 5-minute step, and 1 to 4 letters of **GOOD** light up green for the extra minutes. For example, 8:37 shows "twenty five to nine" with green **G O**. If this is turned off, the words round to the nearest 5 minutes instead.
- **Greeting:** GOOD MORNING from midnight to noon, GOOD on its own from noon to sunset, and GOOD NIGHT from sunset until midnight. Sunset is calculated on the clock from your latitude and longitude.
- Time comes from the internet (NTP) with your time zone, including daylight saving.
  - It re-syncs every 15 minutes.
  - If 2 hours pass without a sync, the clock quietly restarts its time service.
  - If 12 hours pass, **one dim red LED** lights up in the top-right corner as a sign the time may be off. Setting the time from your phone clears it, a working DS3231 module prevents it, and you can turn the warning off on the settings page.

### Animations
- **Holidays** play all day whenever an animation is due:
  - Feb 14: heart.
  - Jan 1: fireworks, plus a 60-second show at midnight.
  - Jul 1: Canada flag.
  - Oct 31: jack-o'-lantern.
  - Dec 1–25: Christmas tree, alternating with the random animations.
- **Birthdays:** a cake with candles that blow out. Add the dates on the settings page.
- **Random everyday animations:** bouncing balls, plasma, matrix rain, twinkle, fire, game of life, ripples, aquarium, lava lamp and warp stars.
- **Timing:** by default an animation plays every 5 to 15 minutes, at random. You can also choose a fixed interval (15, 30, 60 or 120 minutes) or never.
- **Quiet hours:** no animations from 11 pm to 7 am by default.

### Without internet
- **With a DS3231 module:** the clock has the right time at power-up, even with no Wi-Fi, and re-reads the module every hour while there's no internet time.
- **If Wi-Fi drops while the clock is running:** the clock keeps time and reconnects by itself.
- **If it starts up with no Wi-Fi or internet, and no DS3231:** it shows a blue **IT IS** and opens its own hotspot, **WordClock-Setup**. Join it, open **http://192.168.4.1** and press **"Set it to this phone's time"**.
- Home Wi-Fi is retried every 3 minutes. Once the clock is back online it switches to internet time.

## Flashing

### 1. Install the tools
- [Arduino IDE](https://www.arduino.cc/en/software) 2.x.
- The ESP32 board package: **Boards Manager → "esp32" by Espressif**. Tested with 3.3.8.
- These libraries, from **Library Manager**:
  - **Adafruit NeoPixel**. Tested with 1.15.5.
  - **WiFiManager** by tzapu. Tested with 2.0.17.

### 2. Open and upload
1. Download or clone this repo. Keep the folder named `WordClock`, and keep the four `.ino` files together; they're tabs of one sketch.
2. Open `WordClock.ino`.
3. Choose **Tools → Board → esp32 → ESP32C6 Dev Module**.
4. Set **USB CDC On Boot: Enabled** and **Flash Size: 4MB**.
5. Choose the board's COM port and click **Upload**.

Or, with arduino-cli, from the folder that contains `WordClock`:

```
arduino-cli compile --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=4M" --upload -p COM3 WordClock
```

### If the upload fails
- **The board doesn't show up at all:** use a USB cable that carries data.
- **"Write timeout" or a failure to connect:** unplug the board, hold **BOOT**, plug it back in, let go of BOOT, then upload again.

## First-time Wi-Fi setup

1. Power the clock. It shows a blue **IT IS**.
2. On your phone, join the Wi-Fi network **WordClock-Setup** (it has no password).
3. A setup page opens. If it doesn't, browse to **http://192.168.4.1**.
4. Tap **Configure WiFi**, pick your network, enter the password and save.

## Settings page: http://wordclock.local

Open it from any device on the same Wi-Fi. If `wordclock.local` doesn't resolve, use the clock's IP address, which is printed on the Serial Monitor at 115200 baud. Changes are saved on the clock straight away and survive power cuts.

- **Display**
  - Brightness.
  - Colours for the time, date, greeting and minute letters.
  - Greeting, exact minutes and date on/off.
  - Your location, with today's sunrise and sunset times.
  - Rotation and test pattern.
  - **"Find the right way round":** steps through all 8 panel orientations.
  - Advanced panel wiring.
- **Animations**
  - How often, how long, quiet hours, and the power-up demo.
  - A play button for every animation, plus Play all and Stop.
  - The last automatic animation and when the next one is due.
- **Birthdays:** add or remove dates, up to 12.
- **Time**
  - Time zone presets, or type your own POSIX time zone.
  - Set the time from your phone.
  - Turn the "time may be off" warning on or off.
  - Whether a DS3231 module is fitted and keeping time.
- **Wi-Fi**
  - Current network and signal strength.
  - Scan for networks and switch to another.
  - Forget Wi-Fi.

### Defaults
These can be changed on the settings page:
- Time zone: Eastern (Toronto).
- Location: Toronto.
- Brightness: 40.
- Quiet hours: 11 pm to 7 am.
- No birthdays.

To change them in the code instead, edit `setDefaults()` in `WordClock.ino`.

### Getting the panel the right way round
After flashing, the test pattern should run **red along the top, left to right, then green down the left side**. If it doesn't, press **"Find the right way round"** on the settings page until it does. Your choice is saved.

### HTTP API

| Method | Path | What it does |
|---|---|---|
| GET | `/api/state` | Settings plus time, Wi-Fi, sunrise/sunset and animation status (JSON) |
| POST | `/api/settings` | Change settings, e.g. `brightness=60` |
| POST | `/api/settime` | `epoch=<Unix seconds>` sets the clock |
| POST | `/api/resync` | Fetch internet time now |
| POST | `/api/play?i=N` | Play animation N (0–15) |
| POST | `/api/demo`, `/api/test`, `/api/stop` | Play all / test pattern / stop |
| GET | `/api/scan` | Nearby Wi-Fi networks |
| POST | `/api/wifi`, `/api/forget` | Join another network / forget Wi-Fi |

### Serial Monitor (115200 baud)
- Type `0`–`15` to play an animation.
- Type `d` to play them all.
- Type `?` to list them.

## Code layout

| File | What it does |
|---|---|
| `WordClock.ino` | Settings, panel mapping, clock face, sunrise/sunset, Wi-Fi and offline mode, `setup()` / `loop()` |
| `Animations.ino` | All animations and when they play |
| `Rtc.ino` | The optional DS3231 module |
| `WebUI.ino` | The settings page and its API |

## 3D print files (`print/`)

| File | What it is |
|---|---|
| `wordclock_front_multicolor.3mf` | Front face with the letters (multicolour print) |
| `wordclock_back_with_stand.stl` | Back of the case, with the stand mount |
| `wordclock_stand_leg.stl` | Stand leg |
| `wordclock_esp32_cover.stl` | Cover for the ESP32 board |
| `wordclock_pod_test.stl` | Test print of the pod |

## Licence
MIT. See [LICENSE](LICENSE).
