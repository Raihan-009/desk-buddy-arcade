# Desk Buddy Arcade

Seven small games and a Spotify display on an ESP32-S3, all controlled with a single touch pad. A colour screen shows the game or the song that is playing, and a second screen shows your score or a face whose mood follows the music.

The games need no Wi-Fi, no account and no setup: wire it, upload it, play. [Spotify mode](#spotify-mode) is optional and takes a few minutes to set up.

![The menu and the seven games on the colour screen](docs/tft-screens.png)

![The score screen for the menu and each game](docs/oled-screens.png)

*These pictures are drawn by the game code running on a computer. They are not photos of the hardware.*

## Contents

- [Games](#games)
- [Controls](#controls)
- [Spotify mode](#spotify-mode)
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
| **Rocket Dodge** | The rocket never stops flying sideways and bounces off the edges. Tap to turn it round. Dodge the falling rocks and catch the stars. Some rocks are aimed at where you are heading, so flying straight on does not work for long. | 1 per rock dodged, 3 per star |
| **Hoops** | A power bar swings up and down, and a dotted line shows where the ball would go. Tap when the line meets the hoop. The hoop moves after every basket, the bar speeds up, the dotted line gets shorter, and from 12 points the hoop slides up and down. Three misses end the game. | 2 for a clean shot, 1 if it touches the rim or backboard |
| **Orbit** | A planet circles the sun and never stops. Tap to hop between the inner and the outer ring. Dodge the mines sitting on the rings and catch the stars. The planet speeds up as you score and the mines get closer together. | 1 per mine passed, 3 per star |
| **Reaction Duel** | A stand-off at sunset. Wait through "READY..." and "STEADY...", which lasts a random 1.2 to 3.8 seconds, then tap the instant "DRAW!" appears. Beat your rival's time to win the round. Tap too soon, or too late, and the run is over. The rival starts at 650 ms and gets 20 ms quicker after every win, down to 270 ms. Your time is shown in milliseconds, and your quickest draw is saved. | Duels won in a row |

Every game gets faster as you score. Each keeps its own best score, which is saved on the board and survives power off.

## Controls

There is one touch pad. A short tap and a long hold do different things.

| Where | Tap | Hold |
|---|---|---|
| Menu | Next card | Open the chosen card (0.7 s, a bar fills up) |
| In a game | Flap, jump, drop, turn round, shoot, hop rings or draw | Back to the menu (1.3 s) |
| In Spotify mode | One tap: play or pause. Two quick taps: next song. | Back to the menu (1.3 s) |

Notes:

- The menu is a row of cards that slides round in a loop. Only a quick tap moves it; a hold released early does nothing.
- The touch that begins a hold also counts as one tap in the game.
- Leaving a game part-way through drops that run's score.

## Spotify mode

Pick **SPOTIFY** in the menu and the board joins your Wi-Fi and shows what is playing on your Spotify account. The audio keeps playing on your phone or laptop; the board only reads the playback state.

| Screen | Shows |
|---|---|
| TFT | Album cover, song title, artist, play or pause state, and a progress bar coloured from the cover. With no music, a clock and the date. |
| OLED | A face whose mood is picked from the cover's colour and the title. It reacts to new songs, looks around now and then, and sleeps when nothing is playing. |

Things to know:

- **Tap to play or pause.** The board waits 0.4 seconds to see whether a second tap follows, then acts. Spotify confirms the change within a second.
- **Double tap for the next song.** The new cover and title appear a moment later.
- **If Spotify cannot do it**, a short message on the bottom line of the TFT says why.
- **The board restarts** when you enter or leave Spotify mode. That takes a second or two. It lets each mode use all of the memory.
- **It remembers the mode.** After a power cut it starts in the mode it was in. Hold the touch pad to go back to the arcade.
- **Without setup**, the card says "Needs setup" and the games work as normal.

### Setting it up

You need a **Spotify Premium** account (Spotify requires it for the owner of a developer app), a **2.4 GHz** Wi-Fi network, and Python 3 on your computer.

1. **Create a Spotify app.** Open the [Spotify developer dashboard](https://developer.spotify.com/dashboard), create an app with any name, and add this redirect URI exactly:
   ```
   http://127.0.0.1:8888/callback
   ```
   Select **Web API** if asked. Note the app's **Client ID** and **Client secret**.
2. **Get a refresh token.** From the project folder, run the login script. It needs no extra Python packages:
   ```
   python3 tools/get_spotify_token.py
   ```
   Paste the Client ID and secret when asked, approve in the browser, and the script prints a **refresh token**.
3. **Add your secrets.** Copy the template, then fill in the copy:
   ```
   cp src/secrets.example.h src/secrets.h
   ```
   | Value | What to enter |
   |---|---|
   | `WIFI_SSID`, `WIFI_PASS` | Your 2.4 GHz Wi-Fi name and password |
   | `SPOTIFY_CLIENT_ID`, `SPOTIFY_CLIENT_SECRET` | From the Spotify app you created |
   | `SPOTIFY_REFRESH_TOKEN` | Printed by the login script |
4. **Set your time zone** for the idle clock: `TZ_INFO` near the top of `src/spotify_mode.h`. The default is Asia/Dhaka (`"<+06>-6"`). The format reverses the sign, so UTC+6 is written `-6`; India is `"IST-5:30"`, UTC is `"UTC0"`.
5. **Upload** again. The SPOTIFY card now says "Now playing".

> **Keep these private.** `src/secrets.h` is listed in `.gitignore`, so Git skips it. Uploading files through the GitHub website does not apply `.gitignore`, so never drag this file in. The compiled firmware in `.pio/` contains the same values; do not share it either.

If a secret is ever exposed, reset the client secret in the Spotify dashboard, run the login script again, and change your Wi-Fi password if that was exposed too.

## Hardware

| Part | Notes |
|---|---|
| ESP32-S3 dev board (ESP32-S3-DevKitC-1 or similar) | Two processor cores are used in the games: one per screen |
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
4. The menu appears on the TFT. Tap to choose a card, hold to open it.

If the upload cannot connect: hold **BOOT**, tap **RST**, release **BOOT**, and upload again.

From a terminal, the same thing is `pio run -t upload`.

Spotify mode is built in only when `src/secrets.h` exists. Without that file you get the games alone, in a smaller firmware.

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
| `src/game_rocket.h` | `SHIP_START`, `SHIP_MAX` | Sideways speed of the rocket |
| | `FALL_START`, `FALL_MAX` | How fast the rocks fall |
| | `GAP_START`, `GAP_MIN` | Seconds between rocks |
| | `AIMED`, `STAR_EVERY` | Percent of rocks aimed at your path, and how often a star appears |
| `src/game_hoops.h` | `LIVES` | Misses allowed |
| | `BAR_START`, `BAR_MAX` | How fast the power bar swings |
| | `AIM_START`, `AIM_MIN` | How much of the throw the dotted line shows |
| | `RIM_W`, `MOVE_FROM` | Width of the hoop, and the score at which it starts sliding |
| `src/game_orbit.h` | `SPIN_START`, `SPIN_MAX` | How fast the planet circles |
| | `GAP_START`, `GAP_MIN` | Least flying time between two mines |
| | `HOP_TIME` | How long a hop between rings takes |
| `src/game_duel.h` | `LIMIT_START`, `LIMIT_MIN`, `LIMIT_STEP` | The rival's time in the first round, its fastest, and how much quicker it gets per win |
| | `WAIT_MIN`, `WAIT_MAX` | How long "STEADY..." can last |
| `src/spotify_mode.h` | `TZ_INFO`, `CLOCK_24H` | Time zone and 12 or 24 hour clock |
| | `DOUBLE_TAP_MS` | How quickly the second tap must follow the first. Lower it for a snappier single tap. |
| | `PAUSE_TO_CLOCK_MS` | How long a song stays paused before the clock takes over |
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

The diagram shows the arcade. In Spotify mode one core does everything, and the board also talks to Spotify over Wi-Fi.

- **Touch.** An interrupt records the instant the pad is touched, so a tap is never missed while a frame is being drawn. Holds are measured by reading the pin each frame.
- **No flicker.** Each frame is drawn into memory first (a 320 × 240 picture, about 150 KB), then sent to the TFT.
- **Only what changed.** The picture is split into 16 × 16 tiles. A tile is sent only if it differs from the last frame, which is much faster than sending the whole screen.
- **Two cores.** The OLED is drawn by a task on the second core, so the two screens do not slow each other down.
- **Same speed everywhere.** Movement is based on the time since the last frame, so the games play the same at any frame rate.
- **Best scores** are stored in the board's flash memory with the `Preferences` library.
- **Two modes, one at a time.** The game picture buffer and Spotify's Wi-Fi and album covers do not fit in memory together. Choosing Spotify saves that choice and restarts the board, which then starts without the picture buffer. Holding the pad saves the opposite choice and restarts again.
- **Spotify** is polled every 3 seconds while a track is loaded and every 8 seconds when nothing is playing. A tap sends a play, pause or next command, then polls again straight away. The cover is downloaded as a JPEG, decoded straight onto the TFT, and its average colour picks the face's mood.

### Project layout

```
desk-buddy-arcade/
├── platformio.ini             board and library settings
├── README.md
├── CONTRIBUTING.md
├── LICENSE
├── docs/                      pictures for this README
├── src/
│   ├── main.cpp               hardware, touch pad, menu, screen updates
│   ├── game_flappy.h          Flappy Buddy
│   ├── game_dino.h            Dino Run
│   ├── game_stack.h           Stack Tower
│   ├── game_rocket.h          Rocket Dodge
│   ├── game_hoops.h           Hoops
│   ├── game_orbit.h           Orbit
│   ├── game_duel.h            Reaction Duel
│   ├── spotify_mode.h         Spotify display, mood face and idle clock
│   ├── secrets.example.h      template to copy
│   └── secrets.h              your values, not committed
└── tools/
    └── get_spotify_token.py   one-time Spotify login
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

To add one, copy the game closest to your idea, rename its namespace, then in `src/main.cpp` add it to the `#include` list, the `Mode` list, `NAMES` and `ITEMS`, and the places where the other games are called. Keep Spotify as the last card and update `SPOTIFY_ITEM` to match. The new card also needs a picture in `drawPreview`. The menu slides, so it has room for any number of cards. See [CONTRIBUTING.md](CONTRIBUTING.md) for more.

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Touch does nothing, pad's light does come on | The signal is not reaching GPIO 4. Check the I/O wire and that the pad's header is soldered. |
| Touch does nothing, no light on the pad | The pad has no power. Check VCC and GND. |
| One touch acts as "on", the next as "off" | The pad is in toggle mode, set by a solder jumper on the module |
| Taps react slightly late | Normal for this pad, more so on the first touch after a pause. Tap a little early. |
| Holding never returns to the menu | Some pads switch off during a long press. Lower `HOLD_TO_EXIT_MS`. |
| SPOTIFY card says "Needs setup" | `src/secrets.h` is missing or still has the template values. Fill it in and upload again. |
| "Wi-Fi failed" | Wrong name or password, or a 5 GHz-only network |
| "Spotify login failed" | See the serial monitor. `invalid_client`: wrong ID or secret. `invalid_grant`: refresh token wrong, cut off or expired; run the login script again. |
| HTTP 403 in the serial monitor | Add your Spotify account under **User Management** in the dashboard app |
| Clock says "Nothing playing on Spotify" while music plays | Different Spotify account, or a private session |
| Double tap only pauses | The taps were too far apart. Tap faster, or raise `DOUBLE_TAP_MS`. |
| Tap gives "No active device" | Spotify has nothing to resume. Open Spotify on your phone or computer and start a song there. |
| Tap gives "No permission" | The refresh token was made without playback control. Run the login script again and put the new token in `src/secrets.h`. |
| Tap gives "Spotify refused" | Playback control needs Spotify Premium, or there is nothing to resume |
| Clock shows the wrong hour | Set `TZ_INFO` to your time zone |
| Board always starts in Spotify mode | That is the saved mode. Hold the touch pad for 1.3 seconds to return to the arcade. |
| Red TFT at power on | Not enough memory for the picture buffer. Use an ESP32-S3; smaller chips may not fit it. |
| Random dots on the TFT | Jumper wires too long for the data rate. Lower `TFT_SPEED`. |
| TFT is white | Backlight is on but data is not arriving. Check CS, DC, RESET, SDI, SCK. |
| TFT is black | No backlight power. Check LED and VCC. |
| OLED image shifted, or a noisy strip on one edge | The module is an SH1106. In `src/main.cpp`, replace `U8G2_SSD1306_128X64_NONAME_F_HW_I2C` with `U8G2_SH1106_128X64_NONAME_F_HW_I2C`. |
| OLED stays black | SDA and SCK swapped, or a loose wire |

## Known limits

- **One button.** Games must work with tap and hold only. The dino cannot duck.
- **No sound.**
- **Touch pads react a little late.** The games are tuned to be forgiving, but they are not as tight as with a real button. Times in Reaction Duel include that delay, so they read slower than your true reaction time.
- **Switching to or from Spotify restarts the board**, so a game in progress is lost.
- **Three controls only:** play, pause and next. The pad cannot go back a track or change the volume.
- **A tap can take a moment.** The board is briefly busy while it asks Spotify what is playing or downloads a cover, and the tap is acted on right after.
- **TLS certificates are not verified** in Spotify mode (`setInsecure`), so someone in control of your network could intercept the Spotify credentials. Acceptable on a home network you trust; do not use it on public Wi-Fi.
- **Secrets are compiled in.** Changing Wi-Fi or tokens means editing `secrets.h` and uploading again.
- **Latin text only.** Song titles in other scripts show as `?`.
- **Refresh tokens can expire.** If login starts failing, run the login script again.
- **Depends on Spotify's developer rules**, which limit a development app to a handful of users and can change.

## Contributing

New games, fixes and ideas are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Released under the [MIT License](LICENSE). The libraries it uses have their own licenses.

This is a hobby project. Flappy Buddy, Dino Run, Stack Tower, Rocket Dodge, Hoops, Orbit and Reaction Duel are original code and drawings inspired by well-known games. The project is not affiliated with or endorsed by the makers of those games, or by Spotify.
