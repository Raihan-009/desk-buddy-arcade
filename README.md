# Desk Buddy Arcade

Three small games on an ESP32-S3, all played with a single touch pad. A colour screen shows the game, and a second screen shows your score, your best score and a face that reacts to how you play.

It needs no Wi-Fi, no account and no setup: wire it, upload it, play.

![The menu and the three games on the colour screen](docs/tft-screens.png)

![The score screen for the menu and each game](docs/oled-screens.png)

*These pictures are drawn by the game code running on a computer. They are not photos of the hardware.*

## Contents

- [Games](#games)
- [Controls](#controls)
- [Hardware](#hardware)
- [Wiring](#wiring)
- [Build and upload](#build-and-upload)
- [Tuning the games](#tuning-the-games)
- [How it works](#how-it-works)
- [Adding a game](#adding-a-game)
- [Troubleshooting](#troubleshooting)
- [Known limits](#known-limits)
- [Contributing](#contributing)
- [License](#license)

## Games

| Game | How to play | Score |
|---|---|---|
| **Flappy Buddy** | Tap to flap. Fly through the gaps between the pipes. The scene changes from day to sunset to night every 10 points. | Gaps passed |
| **Dino Run** | Tap to jump over cacti. Birds appear from 150 points: jump the low ones, stay on the ground for the high ones. Day turns to night every 400 points. | Distance run |
| **Stack Tower** | A block slides across. Tap to drop it on the tower. Whatever hangs over the edge is cut off. A near-exact drop is "perfect" and cuts nothing; three in a row make the block wider again. | Blocks stacked |

Every game gets faster as you score. Each keeps its own best score, which is saved on the board and survives power off.

## Controls

There is one touch pad. A short tap and a long hold do different things.

| Where | Tap | Hold |
|---|---|---|
| Menu | Next game | Play the chosen game (0.7 s, a bar fills up) |
| In a game | Flap, jump or drop | Back to the menu (1.3 s) |

Notes:

- In the menu, only a quick tap changes the game. A hold released early does nothing.
- The touch that begins a hold also counts as one tap in the game.
- Leaving a game part-way through drops that run's score.

## Hardware

| Part | Notes |
|---|---|
| ESP32-S3 dev board (ESP32-S3-DevKitC-1 or similar) | Two processor cores are used: one per screen |
| 2.4" TFT, ILI9341, SPI, 240 × 320 | The touch pins on the module are not used |
| 1.3" OLED, 128 × 64, I2C | SSD1306 driver in the code. Some 1.3" modules use SH1106; see [Troubleshooting](#troubleshooting). |
| TTP223 capacitive touch pad | Its output goes high while touched |
| Breadboard and jumper wires | |
| USB-C data cable | Charge-only cables cannot upload firmware |

## Wiring

Everything runs on **3.3 V**. Pin numbers are the GPIO numbers printed on the ESP32 board. Wire by the labels on each module, not by pin position, because pin order varies between sellers.

### Touch pad

| Pad pin | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| I/O (may be labelled SIG or OUT) | GPIO 4 |

### OLED (I2C)

| OLED pin | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCK (may be labelled SCL) | GPIO 9 |
| SDA | GPIO 8 |

### TFT (SPI)

| TFT pin | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CS | GPIO 10 |
| RESET | GPIO 21 |
| DC | GPIO 14 |
| SDI (MOSI) | GPIO 11 |
| SCK | GPIO 12 |
| LED (backlight) | 3V3 |
| SDO (MISO) | GPIO 13 |
| T_CLK, T_CS, T_DIN, T_DO, T_IRQ | not connected |

### Wiring notes

- Do not connect anything to the 5V pin.
- Both displays have a pin called SCK. They go to different GPIOs (OLED to 9, TFT to 12).
- Solder the touch pad's header pins. Pins that are only pushed through the holes make poor contact.
- Unplug USB before moving wires.

The pins are set at the top of `src/main.cpp` if you need to change them.

## Build and upload

You need [VS Code](https://code.visualstudio.com/) with the **PlatformIO IDE** extension.

1. Clone this repository, or download it as a ZIP, and open the folder in VS Code.
2. Connect the board through the USB-C port labelled **UART** or **COM**.
3. Click the **Upload** arrow in the PlatformIO status bar. The libraries are installed on the first build.
4. The menu appears on the TFT. Tap to choose a game, hold to play.

If the upload cannot connect: hold **BOOT**, tap **RST**, release **BOOT**, and upload again.

From a terminal, the same thing is `pio run -t upload`.

## Tuning the games

Each game has its settings at the top of its file, under "difficulty".

| File | Setting | Effect |
|---|---|---|
| `src/game_flappy.h` | `GAP_START`, `GAP_MIN` | Size of the gap between pipes, at the start and at its smallest |
| | `SPEED_START`, `SPEED_MAX` | How fast the pipes move |
| | `GRAVITY`, `FLAP` | How fast the bird falls, and how strong a flap is |
| `src/game_dino.h` | `SPEED_START`, `SPEED_MAX` | Running speed |
| | `GAP_MIN`, `GAP_EXTRA` | Seconds of running between obstacles |
| | `BIRDS_FROM`, `NIGHT_EVERY` | Score at which birds appear, and how often night falls |
| `src/game_stack.h` | `PERFECT` | How close (in pixels) a drop must be to count as perfect |
| | `SPEED_START`, `SPEED_GAIN` | Block speed, and how much it grows per block |
| | `TRAVEL` | How far past the tower the block slides |
| `src/main.cpp` | `HOLD_TO_PLAY_MS`, `HOLD_TO_EXIT_MS` | How long a hold must be |
| | `TFT_SPEED` | Screen data rate. 40000000 is smoother; go back to 27000000 if you see dots. |

## How it works

```mermaid
flowchart LR
    P["Touch pad<br/>TTP223"]
    subgraph ESP["ESP32-S3"]
        C1["Core 1<br/>game logic, TFT drawing"]
        C0["Core 0<br/>OLED drawing"]
    end
    T["2.4 in TFT<br/>menu and game"]
    O["1.3 in OLED<br/>score and face"]

    P -->|"GPIO 4"| C1
    C1 -->|"SPI"| T
    C1 -.->|"score, state"| C0
    C0 -->|"I2C"| O
```

- **Touch.** An interrupt records the instant the pad is touched, so a tap is never missed while a frame is being drawn. Holds are measured by reading the pin each frame.
- **No flicker.** Each frame is drawn into memory first (a 320 × 240 picture, about 150 KB), then sent to the TFT.
- **Only what changed.** The picture is split into 16 × 16 tiles. A tile is sent only if it differs from the last frame, which is much faster than sending the whole screen.
- **Two cores.** The OLED is drawn by a task on the second core, so the two screens do not slow each other down.
- **Same speed everywhere.** Movement is based on the time since the last frame, so the games play the same at any frame rate.
- **Best scores** are stored in the board's flash memory with the `Preferences` library.

### Project layout

```
desk-buddy-arcade/
├── platformio.ini         board and library settings
├── README.md
├── CONTRIBUTING.md
├── LICENSE
├── docs/                  pictures for this README
└── src/
    ├── main.cpp           hardware, touch pad, menu, screen updates
    ├── game_flappy.h      Flappy Buddy
    ├── game_dino.h        Dino Run
    └── game_stack.h       Stack Tower
```

## Adding a game

Each game is one header file inside its own `namespace`, so games can reuse names like `score` without clashing. A game provides four functions:

| Function | Called | Job |
|---|---|---|
| `begin()` | Once at power on | Load the best score |
| `enter()` | When the game is picked from the menu | Reset to the title screen |
| `frame(dt, tap)` | Every frame | Update the game and draw it into `cv` |
| `drawOled()` | About 30 times a second, on the other core | Draw the score screen |

`dt` is the time since the last frame in seconds. `tap` is true on the frame after the pad was touched.

To add one, copy the game closest to your idea, rename its namespace, then in `src/main.cpp` add it to the `#include` list, the `Mode` list, `NAMES`, `GAMES`, and the places where the other games are called. The menu also needs a preview picture for the new card, and room for it: three cards fill the screen at the current size. See [CONTRIBUTING.md](CONTRIBUTING.md) for more.

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Touch does nothing, pad's light does come on | The signal is not reaching GPIO 4. Check the I/O wire and that the pad's header is soldered. |
| Touch does nothing, no light on the pad | The pad has no power. Check VCC and GND. |
| One touch acts as "on", the next as "off" | The pad is in toggle mode, set by a solder jumper on the module |
| Taps react slightly late | Normal for this pad, more so on the first touch after a pause. Tap a little early. |
| Holding never returns to the menu | Some pads switch off during a long press. Lower `HOLD_TO_EXIT_MS`. |
| Red TFT at power on | Not enough memory for the picture buffer. Use an ESP32-S3; smaller chips may not fit it. |
| Random dots on the TFT | Jumper wires too long for the data rate. Lower `TFT_SPEED`. |
| TFT is white | Backlight is on but data is not arriving. Check CS, DC, RESET, SDI, SCK. |
| TFT is black | No backlight power. Check LED and VCC. |
| OLED image shifted, or a noisy strip on one edge | The module is an SH1106. In `src/main.cpp`, replace `U8G2_SSD1306_128X64_NONAME_F_HW_I2C` with `U8G2_SH1106_128X64_NONAME_F_HW_I2C`. |
| OLED stays black | SDA and SCK swapped, or a loose wire |

## Known limits

- **One button.** Games must work with tap and hold only. The dino cannot duck.
- **No sound.**
- **Touch pads react a little late.** The games are tuned to be forgiving, but they are not as tight as with a real button.
- **Three games fill the menu.** A fourth needs a new menu layout.

## Contributing

New games, fixes and ideas are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Released under the [MIT License](LICENSE). The libraries it uses have their own licenses.

This is a hobby project. Flappy Buddy, Dino Run and Stack Tower are original code and drawings inspired by well-known games. The project is not affiliated with or endorsed by the makers of those games.
