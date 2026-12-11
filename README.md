<!-- LOGO -->
<p align="center">
  <img src="pics/clawd_mochi_banner.png" alt="Clawd Mochi Logo" width="700"/>
</p>

# Clawd Mochi v2 🦀🤖

A physical desk companion inspired by **Clawd** — the pixel-crab mascot of Claude Code by Anthropic. An ESP32-C3 drives a 1.54" color TFT display and hosts a mobile web controller — no app, no internet, no cloud required.

> 🍴 **Personal fork (v2)** of [yousifamanuel/clawd-mochi](https://github.com/yousifamanuel/clawd-mochi). Original project, firmware base and 3D models by **Yousif Amanuel** (MIT). This fork adds:
>
> - **12 animated expressions** — idle, thinking, happy, heart, surprised, sleepy, loading, sad, love, plus the original normal / squish / code / canvas views
> - **Idle animation** — blinks and glances around, returns to idle automatically
> - **WiFi AP + STA dual mode** — phone hotspot as before, plus joins your home WiFi so a PC can control it (static IP supported)
> - **PC-side scripts** — `clawd_control.py` CLI and `clawd.bat` Claude Code integration

**Cost: ~$6–8 · Build time: ~1 hour · Skill level: Beginner**

Original project's Instagram: [![Instagram](https://img.shields.io/badge/Instagram-E4405F?logo=instagram&logoColor=fff&style=for-the-badge)](https://instagram.com/clawd.mochi)

📦 3D printable case on MakerWorld: [https://makerworld.com/en/models/2559505-clawd-mochi-physical-claude-code-mascot#profileId-2820000](https://makerworld.com/en/models/2559505-clawd-mochi-physical-claude-code-mascot#profileId-2820000)

---

> ⚠️ This is an independent fan project. It is not affiliated with, sponsored by, or endorsed by Anthropic. "Claude" and "Clawd" are trademarks of Anthropic.

---

<p align="center">
  <img src="pics/clawd_mochi_3_4.jpeg" alt="Assembled Clawd Mochi on a desk" width="500"/>
  &nbsp;
  <img src="pics/clawd_mochi_claude_code.jpeg" alt="Claude Code view" width="500"/>
</p>

## What it does

Clawd Mochi sits on your desk and shows animated expressions on a small color display. You control it from any phone or browser by connecting to its built-in WiFi hotspot — or from your PC over your home network (STA mode).

### Expressions

| Mood | What it looks like |
| ---- | ------------------ |
| `idle` / `normal` | Pixel square eyes with wiggle and blink animation |
| `squish` | `> <` happy squint with blush |
| `thinking` | Eyes looking up with bouncing dots |
| `happy` | Twinkling star eyes |
| `heart` | Glossy heart-shaped pupils that pulse |
| `surprised` | Big round eyes with raised brows |
| `sleepy` | Heavy eyelids with floating Z's |
| `loading` | Spinning-wheel animation |
| `sad` | Droopy eyes, tear and frown |
| `love` | Blushing face with drifting hearts |
| `code` | "Claude Code" view with an interactive terminal |
| `canvas` | Draw on the display in real time from your phone |

---

## Parts list

| Part                | Spec                             | ~Price |
| ------------------- | -------------------------------- | ------ |
| ESP32-C3 Super Mini | microcontroller with WiFi        | ~$2.50 |
| ST7789 1.54" TFT    | 240×240 SPI color display        | ~$3.00 |
| 8 short wires       | 8–10 cm Dupont / jumper wires    | ~$0.50 |
| 2× M2×6mm screws    | to mount display bezel           | ~$0.10 |
| Double-sided tape   | to secure components inside case | ~$0.10 |
| USB-C cable         | for power                        | —      |
| 3D printed case     | PLA or PETG, ~30g                | ~$0.50 |

**Total: ~$7–8**

---

## Wiring

> ⚠️ Connect VCC to **3.3V only** — never 5V. Use GPIO 8 and 10 for SPI (hardware SPI, fast). Do not use GPIO 6/7 for SPI.

| Display pin | ESP32-C3 GPIO  | Wire color (suggested) |
| ----------- | -------------- | ---------------------- |
| VCC         | 3V3            | Red                    |
| GND         | GND            | Black                  |
| SDA         | GPIO 10 (MOSI) | Orange                 |
| SCL         | GPIO 8 (SCK)   | Green                  |
| RES         | GPIO 2         | Purple                 |
| DC          | GPIO 1         | Blue                   |
| CS          | GPIO 4         | White                  |
| BL          | GPIO 3         | Yellow                 |

---

## Software setup

### Step 1 — Install Arduino IDE

Download [Arduino IDE 2.x](https://www.arduino.cc/en/software) and install it.

### Step 2 — Add ESP32 board support

1. Open Arduino IDE → **File → Preferences**
2. In "Additional boards manager URLs" paste:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
3. Go to **Tools → Board → Boards Manager**, search `esp32`, install **"esp32 by Espressif Systems"**

### Step 3 — Install libraries

Go to **Tools → Library Manager** and install both:

- `Adafruit GFX Library`
- `Adafruit ST7735 and ST7789 Library`

### Step 4 — Configure board settings

Go to **Tools** and set:

| Setting         | Value                   |
| --------------- | ----------------------- |
| Board           | ESP32C3 Dev Module      |
| USB CDC On Boot | **Enabled** ← important |
| CPU Frequency   | 160 MHz                 |
| Upload Speed    | 921600                  |

### Step 5 — Configure WiFi (optional STA mode)

The sketch always starts a WiFi hotspot (`ClaWD-Mochi` / `clawd1234`) that you can control from a phone. To also join your **home WiFi** (so a PC on the same router can reach it), create a file named `wifi_secrets.h` next to `clawd_mochi.ino`:

```cpp
// wifi_secrets.h — local only, already in .gitignore
#define STA_SSID "your-home-wifi"
#define STA_PASS "your-password"
```

Then adjust the static IP near the top of `clawd_mochi.ino` to match your network:

```cpp
IPAddress staticIP(192, 168, 1, 104);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
```

If `wifi_secrets.h` does not exist (or `STA_SSID` is left as `"your-wifi-name"`), the device skips STA mode and only runs the hotspot — everything still works.

### Step 6 — Upload the sketch

1. Clone or download this repo
2. Open `clawd_mochi/clawd_mochi.ino` in Arduino IDE
3. Connect the ESP32 via USB-C
4. Select the correct port under **Tools → Port**
5. Click **Upload** (→ arrow button)
6. Wait for "Hard resetting via RTS pin..." — this means success

---

## How to use it

### Option A — phone via the built-in hotspot

1. Power the ESP32 via USB-C (any USB charger or power bank)
2. Wait ~3 seconds for the boot animation to finish
3. On your phone or computer, go to **WiFi settings**
4. Connect to the network: **`ClaWD-Mochi`** · password: **`clawd1234`**
5. Open a browser and go to **`http://192.168.4.1`**

### Option B — PC via your home WiFi (STA mode)

1. Follow Step 5 above and flash the sketch
2. The boot screen shows both addresses: `AP: 192.168.4.1` and `LAN: 192.168.x.x`
3. From any device on the same router, open **`http://192.168.x.x`** (the static IP you configured, e.g. `http://192.168.1.104`)

You should see the web controller:

<img src="pics/clawd_mochi_webpage.jpeg" alt="Webpage view" width="500"/>

### Controller features

| Button / control   | What it does                                            |
| ------------------ | ------------------------------------------------------- |
| Mood buttons       | idle · think · happy · heart · wow · sleepy · loading · sad · blush |
| ▶ demo             | Auto-plays every expression once, then returns to idle  |
| Classic views      | Normal eyes, Squish eyes (`> <`), Claude Code, Canvas   |
| Speed slider       | Controls animation speed (slow / normal / fast)         |
| Background color   | Changes background color of all views                   |
| Pen color          | Sets drawing color for canvas                           |
| Display on/off     | Toggles the backlight                                   |
| Terminal input     | Type into the on-screen terminal (in Code view)         |
| ✓ done (in canvas) | Exits canvas mode                                       |

---

## PC-side control

Two helper scripts talk to the device over HTTP. They default to the LAN IP `192.168.1.104` — edit `CLAWD_IP` at the top of each script if yours differs.

### `clawd_control.py`

```bash
pip install requests
python clawd_control.py idle        # switch moods
python clawd_control.py thinking
python clawd_control.py happy
python clawd_control.py backlight on/off
python clawd_control.py demo        # play every expression once
python clawd_control.py watch       # watch Claude Code and switch moods automatically
```

### `clawd.bat`

A one-liner wrapper for Claude Code on Windows (add it to your PATH):

```bat
clawd [your question]
```

It sends `thinking` before launching Claude Code, then `happy` when Claude exits successfully / `idle` on failure.

---

## HTTP API

Handy for your own scripts:

| Endpoint | Description |
| -------- | ----------- |
| `/mood?m=<name>` | Switch expression: `idle`, `thinking`, `happy`, `heart`, `surprised`, `sleepy`, `loading`, `sad`, `love`, `normal` |
| `/demo` | Auto-play every expression once (2 s each), then return to idle |
| `/cmd?k=w` / `s` / `d` / `a` | Normal eyes / Squish eyes / Code terminal / Logo animation |
| `/char?c=<char>` | Send a character to the on-screen terminal |
| `/speed?v=1..3` | Animation speed |
| `/backlight?on=0/1` | Display on/off |
| `/redraw?bg=%23RRGGBB` | Change background color and redraw current view |
| `/draw/clear?bg=%23RRGGBB` | Enter canvas mode with a background color |
| `/draw/stroke?pts=x,y;x,y&pen=%23RRGGBB` | Draw a stroke on the canvas |
| `/state` | JSON state: `view`, `busy`, `term`, `bl`, `speed` |

---

## 3D case

The electronics case (body + back) is in the `clawd_mochi` model folder:

| File                                                                                 | Description                               |
| ------------------------------------------------------------------------------------ | ----------------------------------------- |
| [`./models/clawd_mochi/clawd_mochi_v1.stl`](./models/clawd_mochi/clawd_mochi_v1.stl) | Main case layout with body and back parts |

### Print settings

| Setting      | Value                               |
| ------------ | ----------------------------------- |
| Material     | PLA or PETG                         |
| Layer height | 0.15–0.20 mm                        |
| Infill       | 15% gyroid                          |
| Supports     | Yes — for display window overhang   |
| Orientation  | Face-down, flat back on build plate |

Suggested colors: orange PLA for body, matte black for back plate.

You can also download the models from MakerWorld: [https://makerworld.com/en/models/2559505-clawd-mochi-physical-claude-code-mascot#profileId-2820000](https://makerworld.com/en/models/2559505-clawd-mochi-physical-claude-code-mascot#profileId-2820000)

### 3D Clawd (no electronics)

If you just want a display piece, use the separate 3D Clawd model (no screen or electronics cutouts).

<img src="pics/clawd_3D_squished_eyes_4_3.png" alt="3D printed Clawd model with squished eyes" width="500"/>

Model files:

| File | Description |
| ---- | ----------- |
| [`./models/clawd_3d/clawd_3D_no_AMS.stl`](./models/clawd_3d/clawd_3D_no_AMS.stl) | Original Clawd 3D model |
| [`./models/clawd_3d_squished_eyes/clawd_3D_squished_eyes_no_AMS.stl`](./models/clawd_3d_squished_eyes/clawd_3D_squished_eyes_no_AMS.stl) | Squished eyes variant |

You can also download the models from MakerWorld: [https://makerworld.com/en/models/2576503-clawd-claude-code-mascot#profileId-2841183](https://makerworld.com/en/models/2576503-clawd-claude-code-mascot#profileId-2841183)

---

## Assembly tips

1. Print the case file (body + back) and test-fit the display before gluing anything
2. Thread the 8 wires through the back plate slot before soldering
3. Use double-sided tape to fix the ESP32 against the inside of the back plate
4. Secure the display with 2× M2×6mm screws through the bezel holes
5. Route the USB-C cable through the back plate slot and snap the back on

---

## Customisation

### Eye size and position

Edit these constants near the top of `clawd_mochi.ino`:

```cpp
#define EYE_W   30    // eye width in pixels
#define EYE_H   60    // eye height in pixels
#define EYE_GAP 120   // gap between eyes
#define EYE_OX  0     // horizontal offset
#define EYE_OY  40    // vertical offset upward
```

### Adding a new expression

Each expression is one draw function plus (optionally) one animation loop:

1. Add a `VIEW_*` constant near the top
2. Write `drawYourFace()` next to the other `draw*()` functions
3. Add a branch in `routeMood()` (e.g. `mood == "yourface"`)
4. If it animates, call your loop from `loop()`

The mood is then available as `/mood?m=yourface`.

### Demo sequence

The ▶ demo button plays the list in `DEMO_SEQ[]` once. Change `DEMO_STEP_MS` (default 2000) to adjust how long each expression is shown, or reorder `DEMO_SEQ[]` to change the sequence. Any manual control interrupts the demo.

### WiFi credentials

Real WiFi credentials live in `wifi_secrets.h`, which is gitignored — never commit it to a public repo.

---

## Contributing

Contributions are very welcome! Some ideas:

- **New animations** — add new expressions, transitions, or idle behaviors
- **New views** — weather display, clock, notification badges, pixel art scenes
- **Sound** — add a small buzzer for sound effects
- **Sensors** — connect a touch sensor or button for physical interaction
- **OTA updates** — add over-the-air firmware updates
- **MQTT / Home Assistant** — connect to smart home platforms

Please keep the single-file structure (`clawd_mochi.ino`) so it stays easy for beginners to flash.

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details. Original work © 2026 Yousif Amanuel.

**Note:** 3D models and media assets are licensed under **CC BY-NC-SA 4.0**.

---

## Star History (original project)

[![Star History Chart](https://api.star-history.com/svg?repos=yousifamanuel/clawd-mochi)](https://www.star-history.com/#yousifamanuel/clawd-mochi)
