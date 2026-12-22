# Amnexo Keychain Studio

A tiny **Wi-Fi controlled LED keychain**. An ESP32-C3 drives an 8x8 LED matrix, and you control everything from your phone's browser: 150 ready-made animations, your own pixel animations, scrolling text, brightness, Auto Play, 10 themes, and a touch sensor on the keychain itself.

Made by **Aman Verma** for **[Amnexo.in](https://amnexo.in)**. *Imagine. Create. Innovate.*

<p align="center">
  <img src="docs/screenshot-home.jpg" width="250" alt="Home">
  <img src="docs/screenshot-library-neon.jpg" width="250" alt="Animation library (Neon theme)">
  <img src="docs/screenshot-autoplay-sakura.jpg" width="250" alt="Auto Play (Sakura theme)">
</p>

> **Live demo (works in any browser):** after you enable GitHub Pages for the `/docs` folder (see below), the page `docs/index.html` shows the same app with a simulated keychain screen.

## Features

- **150 built-in animations** (hearts, faces, weather, rings, arrows, characters...) with search and categories
- **Pixel Studio**: draw your own animation (up to 32 frames) and upload it
- **Scrolling text** with speed control
- **Brightness** control (0 to 15)
- **Auto Play**: build a playlist of up to 16 animations, play in order or shuffle
- **10 themes**: Honey, Sakura, Lavender, Peach, Unicorn, Ocean, Forest, Neon, Midnight, Lava
- **Touch sensor (TTP223)**: tap = next animation, hold 10 s = factory reset. It can be switched OFF from the web page
- **Change the Wi-Fi password** from the web page
- **Easy to open**: sign-in pop-up on phones, `http://10.0.0.1`, or `http://keychain.local`. The address also scrolls on the LED screen at power-on
- Everything is saved in flash, so it comes back the way you left it
- Works on Android and iPhone, no app and no internet needed

## Parts list

| # | Part | Qty | Notes |
|---|------|-----|-------|
| 1 | **ESP32-C3 SuperMini** board | 1 | USB-C, ESP32-C3 chip with Wi-Fi |
| 2 | **MAX7219 8x8 LED dot matrix module** (FC16 type, 5 pins: VCC GND DIN CS CLK) | 1 | Red LEDs |
| 3 | **TTP223 capacitive touch sensor module** | 1 | Leave the jumpers at default (momentary, active HIGH) |
| 4 | Jumper wires or thin wires for soldering | 8 | |
| 5 | USB-C cable and a 5 V power bank or charger | 1 | Powers the keychain |
| 6 | *(optional)* Keyring, 3D-printed case, slide switch | | Makes it a real keychain |

## Circuit diagram

![Circuit diagram](docs/circuit.png)

([SVG version](docs/circuit.svg))

### Wiring table

| MAX7219 module | ESP32-C3 SuperMini |
|----------------|--------------------|
| VCC | 5V |
| GND | GND |
| DIN | GPIO 6 |
| CS | GPIO 7 |
| CLK | GPIO 4 |

| TTP223 module | ESP32-C3 SuperMini |
|---------------|--------------------|
| VCC | 3V3 |
| GND | GND |
| I/O (signal) | GPIO 3 |

Pins are set at the top of `Keychain_Studio.ino`. The touch pin is `#define TOUCH_PIN 3`. If your TTP223 gives LOW when touched, change `TOUCH_ACTIVE` to `LOW`.

## Software setup (Arduino IDE)

1. Install the **Arduino IDE**.
2. Open **File > Preferences** and add this to *Additional boards manager URLs*:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Open **Tools > Board > Boards Manager**, search **esp32** and install *esp32 by Espressif Systems* (version 3.x).
4. Open **Sketch > Include Library > Manage Libraries**, search **MD_MAX72XX** and install *MD_MAX72XX by MajicDesigns*.
5. Open `Keychain_Studio/Keychain_Studio.ino`.
6. Select **Tools > Board > ESP32C3 Dev Module** and **Tools > USB CDC On Boot > Enabled**.
7. Plug in the board, select its port, click **Upload**. If the board is not detected, hold the **BOOT** button while plugging in USB.

## How to use

1. On your phone, join the Wi-Fi **Keychain** (default password **12345678**).
2. A sign-in page may pop up. Tap it. If not, open the browser and go to **`10.0.0.1`** (or `keychain.local`).
3. Tap any animation to play it on the keychain.

iPhone tip: if the pop-up looks odd, tap *Cancel*, then *Use Without Internet*, and open Safari with `10.0.0.1`.
Android tip: if it asks to keep the Wi-Fi without internet, tap *Yes*.

### Touch sensor

| Action | Result |
|--------|--------|
| Tap | Next animation (or next in Auto Play) |
| Hold 1.5 s or more | A progress bar fills the screen |
| Hold 10 s | Factory reset, Wi-Fi password goes back to `12345678`, the address scrolls on the screen |

The touch sensor can be turned OFF with the switch in the web page. The 10 second reset still works when it is OFF, so you can never get locked out.

## Customize

- **Wi-Fi name / IP:** search for `WiFi.softAP` and `apIP` in the `.ino`.
- **Screen is mirrored or upside down:** change `MD_MAX72XX::FC16_HW` to `GENERIC_HW` or `PAROLA_HW`.
- **Add an animation:** open the `LIB` list near the top of the `.ino` and add one line: `["Name", speed_ms, "hex of the frames"]`. Each frame is 8 bytes (16 hex characters), up to 32 frames. Also update `LIB_COUNT`.

## HTTP endpoints

The page talks to the keychain with simple GET requests:

| Endpoint | What it does |
|----------|--------------|
| `/save?speed=&d=` | Play an animation (hex frames) |
| `/text?speed=&t=` | Scrolling text |
| `/bright?v=` | Brightness 0 to 15 |
| `/pl?i=&speed=&d=` and `/auto?n=&dur=&sh=` | Upload a playlist and start Auto Play |
| `/touch?on=0\|1` | Touch sensor ON/OFF (no argument = read the state) |
| `/pass?p=` | Change the Wi-Fi password (8 to 32 characters) |
| `/reset` | Reset settings (keeps the Wi-Fi password) |

## Troubleshooting

| Problem | Fix |
|---------|-----|
| Page does not open | Make sure the phone is on the **Keychain** Wi-Fi, then open `http://10.0.0.1` (not https) |
| Nothing on the LED screen | Check the 5 wires of the MAX7219 and that VCC goes to 5V |
| Image is flipped | Change `FC16_HW` to `GENERIC_HW` or `PAROLA_HW` |
| Touch does nothing | Check the wire to GPIO 3 and that the switch in the web page is ON |
| Forgot the Wi-Fi password | Hold the touch sensor for 10 seconds |

## Project structure

```
Amnexo-Keychain-Studio/
├── Keychain_Studio/
│   └── Keychain_Studio.ino   firmware + web app (single file)
├── docs/
│   ├── index.html            live demo page (GitHub Pages)
│   ├── circuit.png / .svg    wiring diagram
│   └── screenshot-*.jpg
├── LICENSE
└── README.md
```

## License

MIT License, see [LICENSE](LICENSE).

Made with love by **Aman Verma** - [Amnexo.in](https://amnexo.in)
