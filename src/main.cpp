// Desk Buddy Arcade: pick a game, or Spotify, with the touch pad.
//   Menu:    tap = next, hold = open
//   In game: tap = flap, jump, drop, turn, shoot, hop or draw, hold = back to the menu
//   Spotify: tap = play or pause, double tap = next song, hold = back to the menu
// TFT = menu, game or the song playing. OLED = score or mood face.
// Each game lives in its own game_*.h file; Spotify is in spotify_mode.h.
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <U8g2lib.h>

// Spotify is built in only when src/secrets.h exists. The games work without it.
#if !defined(NO_SPOTIFY) && __has_include("secrets.h")
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
  #include <ArduinoJson.h>
  #include <JPEGDEC.h>
  #include "secrets.h"
  #define HAS_SPOTIFY 1
#else
  #define HAS_SPOTIFY 0
#endif

// ---------- pins ----------
#define TFT_SCK   12
#define TFT_MISO  13
#define TFT_MOSI  11
#define TFT_CS    10
#define TFT_DC    14
#define TFT_RST   21
#define OLED_SDA   8
#define OLED_SCL   9
#define PAD_PIN    4

#define TFT_SPEED 27000000            // try 40000000 for smoother motion; go back if you see dots

const uint32_t HOLD_TO_PLAY_MS = 700, HOLD_TO_EXIT_MS = 1300;

// ---------- shared by the menu, the games and Spotify ----------
Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
Preferences bootPrefs;

// The games draw each frame into this picture first, so there is no flicker.
// It is only created in arcade mode: Spotify needs that memory for Wi-Fi and album covers.
GFXcanvas16* canvas = nullptr;
#define cv (*canvas)

uint16_t rgb(int r, int g, int b) {
  r = constrain(r, 0, 255);  g = constrain(g, 0, 255);  b = constrain(b, 0, 255);
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// ---------- touch ----------
volatile bool     tapped = false;                    // set the instant the pad is touched
volatile uint8_t  shortTaps = 0;                     // quick touches waiting to be handled (used by Spotify)
volatile uint32_t lastTap = 0, padDownAt = 0, shortTapAt = 0;
void IRAM_ATTR onTouch() {                           // runs on every touch and every release
  uint32_t t = millis();
  if (digitalRead(PAD_PIN)) {
    padDownAt = t ? t : 1;
    if (t - lastTap > 70) { tapped = true; lastTap = t; }
  } else if (padDownAt && t - padDownAt < 500) {
    shortTaps = shortTaps + 1;                       // counted on release, so a hold is not a tap
    shortTapAt = t;
  }
}

// ---------- switching between the arcade and Spotify ----------
// The board restarts to switch, so each mode gets all the memory to itself.
// The choice is saved, so after a power cut it comes back in the same mode.
bool spotifyBoot = false;                            // this start is in Spotify mode
bool spotifyConfigured = false;                      // secrets.h exists and has been filled in

void restartInto(bool spotify, const char* message) {
  bootPrefs.putBool("spotify", spotify);
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(14, 110);
  tft.print(message);
  delay(400);
  ESP.restart();
}

// Called often while in Spotify mode: a long hold goes back to the arcade
void checkExitHold() {
  uint32_t down = padDownAt;
  if (down && digitalRead(PAD_PIN) && millis() - down > HOLD_TO_EXIT_MS) restartInto(false, "Back to the arcade...");
}

#include "game_flappy.h"
#include "game_dino.h"
#include "game_stack.h"
#include "game_rocket.h"
#include "game_hoops.h"
#include "game_orbit.h"
#include "game_duel.h"
#if HAS_SPOTIFY
  #include "spotify_mode.h"
#endif

// ---------- menu ----------
enum Mode { MENU, FLAPPY, DINO, STACK, ROCKET, HOOPS, ORBIT, DUEL };
volatile Mode mode = MENU;
const int ITEMS = 8, SPOTIFY_ITEM = 7;
const char* const NAMES[] = {"FLAPPY", "DINO RUN", "STACK", "ROCKET", "HOOPS", "ORBIT", "DUEL", "SPOTIFY"};
volatile int choice = 0;                             // which card is picked
volatile int menuLook = 0;                           // the OLED eyes follow the sliding cards
float    scroll = 0;                                 // card position, chases "choice"
uint32_t heldMs = 0;                                 // how long the pad has been held
uint32_t noticeUntil = 0;                            // shows the "not set up" message

void menuText(const char* s, int cx, int y, int size, uint16_t color) {
  cv.setTextSize(size);
  cv.setTextColor(color);
  cv.setCursor(cx - ((int)strlen(s) * 6 * size - size) / 2, y);
  cv.print(s);
}

// The picture on a card, 92 x 84 pixels. "on" = this card is picked, so it moves.
void drawPreview(int i, int x, int y, bool on, uint32_t t) {
  const int w = 92, h = 84;
  if (i == 0) {                                      // Flappy
    cv.fillRoundRect(x, y, w, h, 7, rgb(90, 185, 240));
    cv.fillRect(x, y + h - 15, w, 9, rgb(105, 190, 70));
    cv.fillRoundRect(x, y + h - 9, w, 9, 5, rgb(222, 200, 130));
    cv.fillCircle(x + 14, y + 18, 6, 0xFFFF);  cv.fillCircle(x + 23, y + 15, 8, 0xFFFF);  cv.fillCircle(x + 32, y + 18, 6, 0xFFFF);
    for (int k = 0; k < 2; k++) {
      int py = k ? y + 56 : y, ph = k ? h - 56 - 13 : 22, cap = k ? py : py + ph - 7;
      cv.fillRect(x + 62, py, 20, ph, rgb(70, 170, 70));
      cv.fillRect(x + 65, py, 4, ph, rgb(150, 225, 110));
      cv.fillRect(x + 59, cap, 26, 7, rgb(40, 120, 50));
    }
    int by = y + 40 + (on ? (int)(sinf(t / 150.0f) * 6) : 0);
    cv.fillCircle(x + 34, by, 10, rgb(50, 35, 25));
    cv.fillCircle(x + 34, by, 9, rgb(255, 205, 50));
    cv.fillTriangle(x + 41, by - 1, x + 41, by + 5, x + 50, by + 2, rgb(255, 110, 40));
    cv.fillCircle(x + 38, by - 3, 4, 0xFFFF);  cv.fillCircle(x + 39, by - 3, 2, 0);
    cv.fillTriangle(x + 26, by, x + 35, by, x + 29, by + ((on && (t / 150) % 2) ? -7 : 7), 0xFFFF);
  } else if (i == 1) {                               // Dino
    uint16_t ink = rgb(83, 83, 83);
    cv.fillRoundRect(x, y, w, h, 7, rgb(247, 247, 247));
    cv.drawFastHLine(x + 4, y + 68, w - 8, ink);
    for (int k = 0; k < 5; k++) cv.drawFastHLine(x + 8 + k * 17, y + 73 + (k * 5) % 6, 4, ink);
    cv.fillRoundRect(x + 56, y + 14, 26, 6, 3, rgb(205, 205, 205));
    int hop = on ? (int)(fabsf(sinf(t / 260.0f)) * 14) : 0;
    dino::sprite(dino::DINO, 18, x + 6, y + 26 - hop, ink);
    dino::sprite(dino::LEGS[on && !hop ? 1 + (t / 120) % 2 : 0], 4, x + 6, y + 62 - hop, ink);
    cv.fillRoundRect(x + 70, y + 40, 6, 30, 3, ink);                       // cactus
    cv.fillRoundRect(x + 63, y + 47, 4, 11, 2, ink);  cv.fillRect(x + 63, y + 55, 9, 3, ink);
    cv.fillRoundRect(x + 79, y + 43, 4, 11, 2, ink);  cv.fillRect(x + 74, y + 51, 9, 3, ink);
  } else if (i == 2) {                               // Stack
    cv.fillRoundRect(x, y, w, h, 7, rgb(30, 24, 60));
    const int offsets[] = {0, 3, -2, 4, 1};
    for (int k = 0; k < 5; k++)
      stack::drawBlock(x + 22 + offsets[k] + k, y + 70 - k * 11, 44 - k * 3, 10, k * 3);
    int slide = on ? (int)(sinf(t / 240.0f) * 20) : 12;
    stack::drawBlock(x + 28 + slide, y + 14, 32, 10, 15);
  } else if (i == 3) {                               // Rocket
    cv.fillRoundRect(x, y, w, h, 7, rgb(8, 8, 30));
    for (int k = 0; k < 9; k++) cv.drawPixel(x + 6 + (k * 37) % 80, y + 6 + (k * 23 + (on ? t / 40 : 0)) % 72, k % 2 ? 0xFFFF : rgb(130, 140, 190));
    int fall = on ? (t / 22) % 60 : 20;
    rocket::drawRock(x + 66, y + 12 + fall / 3, 11, 5);
    rocket::drawRock(x + 22, y + 8 + fall, 8, 42);
    rocket::drawStar(x + 76, y + 58, 7, rgb(255, 225, 80));
    int slide = on ? (int)(sinf(t / 300.0f) * 16) : 0;
    rocket::drawShip(x + 44 + slide, y + 58, on ? (cosf(t / 300.0f) > 0 ? 1 : -1) : 0, t, on);
  } else if (i == 4) {                               // Hoops
    cv.fillRoundRect(x, y, w, h, 7, rgb(22, 60, 84));
    cv.fillRoundRect(x, y + h - 14, w, 14, 5, rgb(196, 132, 64));
    cv.fillRect(x, y + h - 14, w, 6, rgb(196, 132, 64));
    hoops::drawHoop(x + 62, y + 34, 26, y + h - 14, false);
    float u = on ? (t % 1300) / 1300.0f : 0.42f;       // the ball arcs into the hoop, then drops through
    float fly = min(1.0f, u / 0.8f), drop = max(0.0f, u - 0.8f) / 0.2f;
    int bx = x + 16 + lroundf(46 * fly), by = y + 58 - lroundf(28 * fly) - lroundf(104 * fly * (1 - fly)) + lroundf(26 * drop);
    hoops::drawBall(bx, by, 6, u * 9);
    hoops::drawHoop(x + 62, y + 34, 26, y + h - 14, true);
  } else if (i == 5) {                               // Orbit
    cv.fillRoundRect(x, y, w, h, 7, rgb(20, 8, 40));
    int cx = x + w / 2, cy = y + h / 2;
    for (int k = 0; k < 40; k++) {
      float a = k * 0.157f;
      cv.drawPixel(cx + lroundf(cosf(a) * 20), cy + lroundf(sinf(a) * 20), rgb(90, 86, 150));
      cv.drawPixel(cx + lroundf(cosf(a) * 35), cy + lroundf(sinf(a) * 35), rgb(90, 86, 150));
    }
    orbit::drawSun(cx, cy, 10, on ? t : 0);
    orbit::drawMine(cx + 30, cy - 18, 5, on ? t / 500.0f : 0);
    orbit::drawMine(cx - 14, cy + 14, 5, on ? t / 500.0f : 0.4f);
    orbit::drawStar(cx - 27, cy - 22, 6, rgb(255, 225, 80));
    float a = on ? t / 420.0f : 2.2f;                  // the planet goes round, hopping rings to miss the mines
    float r = on ? 27.5f + 7.5f * constrain(3 * sinf(a + 0.3f), -1.0f, 1.0f) : 35;
    orbit::drawPlanet(cx + lroundf(cosf(a) * r), cy + lroundf(sinf(a) * r), 5);
  } else if (i == 6) {                               // Duel
    cv.fillRoundRect(x, y, w, h, 7, rgb(214, 120, 70));
    cv.fillCircle(x + 46, y + 70, 20, rgb(255, 225, 130));
    cv.fillRoundRect(x, y + 70, w, 14, 5, rgb(150, 86, 46));
    cv.fillRect(x, y + 70, w, 6, rgb(150, 86, 46));
    int beat = on ? t % 2400 : 0;                      // stand, "!", then the shot
    bool fired = beat > 1500;
    duel::drawGunman(x + 20, y + 76, 1, rgb(40, 170, 160), fired ? 1 : 0, fired && beat < 1700);
    duel::drawGunman(x + 70, y + 76, -1, rgb(200, 55, 60), fired ? 2 : 0);
    if (beat > 1250 && !fired) menuText("!", x + 46, y + 10, 3, 0xFFFF);
  } else {                                           // Spotify: a small "now playing" screen
    uint16_t green = rgb(30, 215, 96);
    cv.fillRoundRect(x, y, w, h, 7, rgb(16, 20, 24));
    cv.fillRoundRect(x + 8, y + 9, 38, 38, 5, green);                      // album cover with a note
    cv.fillCircle(x + 20, y + 36, 4, 0);  cv.fillCircle(x + 34, y + 32, 4, 0);
    cv.fillRect(x + 22, y + 18, 2, 18, 0);  cv.fillRect(x + 36, y + 14, 2, 18, 0);
    for (int k = 0; k < 3; k++) cv.drawLine(x + 22, y + 18 + k, x + 37, y + 14 + k, 0);
    cv.fillRoundRect(x + 52, y + 13, 32, 5, 2, 0xFFFF);                    // title and artist
    cv.fillRoundRect(x + 52, y + 23, 22, 4, 2, rgb(140, 150, 160));
    for (int k = 0; k < 5; k++) {                                          // dancing bars
      int bar = on ? 4 + (int)(fabsf(sinf(t / 170.0f + k * 1.3f)) * 13) : 5 + (k * 7) % 9;
      cv.fillRect(x + 53 + k * 6, y + 47 - bar, 4, bar, green);
    }
    int played = on ? (t / 60) % 76 : 30;                                  // progress bar
    cv.fillRoundRect(x + 8, y + 62, 76, 5, 2, rgb(70, 78, 86));
    cv.fillRoundRect(x + 8, y + 62, max(4, played), 5, 2, green);
  }
}

void drawMenu(float dt) {
  uint32_t t = millis();
  uint16_t* fb = cv.getBuffer();
  for (int y = 0; y < 240; y++) {
    uint16_t c = rgb(14 + y / 12, 16 + y / 16, 44 + y / 5);
    for (int x = 0; x < 320; x++) fb[y * 320 + x] = c;
  }
  for (int i = 0; i < 30; i++)
    if ((t / 300 + i) % 5) cv.drawPixel((i * 97 + 31) % 320, (i * 53 + 11) % 240, rgb(120, 130, 190));

  menuText("ARCADE", 162, 15, 4, rgb(40, 30, 90));
  menuText("ARCADE", 160, 12, 4, rgb(255, 215, 70));

  // the cards slide round in a loop; the picked one sits in the middle
  float gap = choice - scroll;
  while (gap > ITEMS / 2.0f) gap -= ITEMS;
  while (gap < -ITEMS / 2.0f) gap += ITEMS;
  scroll += gap * min(1.0f, 12 * dt);
  if (fabsf(gap) < 0.01f) scroll = choice;
  menuLook = constrain((int)(gap * 8), -5, 5);

  for (int i = 0; i < ITEMS; i++) {
    float place = i - scroll;
    while (place >= ITEMS / 2.0f) place -= ITEMS;
    while (place < -ITEMS / 2.0f) place += ITEMS;
    const int w = 92, h = 84;
    bool on = i == choice;
    int x = 114 + lroundf(place * 104), y = on ? 60 - (int)(sinf(t / 180.0f) * 3 + 3) : 64;
    if (x <= -w - 6 || x >= 326) continue;
    if (on) cv.fillRoundRect(x - 5, y - 5, w + 10, h + 10, 11, rgb(255, 215, 70));
    else    cv.fillRoundRect(x - 2, y - 2, w + 4, h + 4, 9, rgb(70, 80, 130));
    drawPreview(i, x, y, on, t);

    char line[20];
    int scores[] = {(int)flappy::best, (int)dino::best, (int)stack::best, (int)rocket::best, (int)hoops::best, (int)orbit::best, (int)duel::best};
    if (i == SPOTIFY_ITEM) snprintf(line, sizeof(line), spotifyConfigured ? "Now playing" : "Needs setup");
    else                   snprintf(line, sizeof(line), "Best %d", scores[i]);
    menuText(NAMES[i], x + w / 2, 160, 2, on ? 0xFFFF : rgb(130, 140, 190));
    menuText(line, x + w / 2, 181, 1, on ? rgb(255, 215, 70) : rgb(110, 120, 170));
  }
  for (int i = 0; i < ITEMS; i++)                    // dots: which card you are on
    cv.fillCircle(160 + (i * 2 - ITEMS + 1) * 7, 201, i == choice ? 3 : 2, i == choice ? rgb(255, 215, 70) : rgb(90, 100, 150));

  if (t < noticeUntil) {
    cv.fillRoundRect(24, 76, 272, 92, 10, rgb(20, 25, 45));
    cv.drawRoundRect(26, 78, 268, 88, 9, rgb(255, 215, 70));
    menuText("Spotify is not set up", 160, 90, 2, 0xFFFF);
    menuText("Copy src/secrets.example.h to", 160, 120, 1, rgb(200, 205, 230));
    menuText("src/secrets.h, fill it in and upload.", 160, 134, 1, rgb(200, 205, 230));
    menuText("Steps are in the README.", 160, 148, 1, rgb(200, 205, 230));
  } else if (heldMs > 120) {                         // bar fills while you hold
    int w = min(200, (int)(200 * heldMs / HOLD_TO_PLAY_MS));
    cv.drawRoundRect(58, 214, 204, 14, 6, 0xFFFF);
    cv.fillRoundRect(60, 216, w, 10, 4, rgb(255, 215, 70));
  } else {
    menuText("Tap = next     Hold = open", 160, 218, 1, 0xFFFF);
  }
}

void drawMenuOled() {
  uint32_t t = millis();
  int look = menuLook;
  bool blink = t % 3000 < 130;
  oled.clearBuffer();
  oled.setDrawColor(1);
  for (int cx : {40, 88}) {
    if (blink) { oled.drawBox(cx - 12, 20, 25, 3); continue; }
    oled.drawDisc(cx, 20, 13);
    oled.setDrawColor(0);  oled.drawDisc(cx + look, 21, 5);  oled.setDrawColor(1);
  }
  oled.drawDisc(64, 34, 6);
  oled.setDrawColor(0);  oled.drawBox(57, 27, 15, 7);  oled.setDrawColor(1);
  oled.drawBox(0, 46, 128, 18);
  oled.setDrawColor(0);
  oled.setFont(u8g2_font_7x13B_tr);
  const char* name = NAMES[choice];
  oled.drawStr((128 - oled.getStrWidth(name)) / 2, 59, name);
  oled.drawTriangle(6, 55, 12, 50, 12, 60);
  oled.drawTriangle(122, 55, 116, 50, 116, 60);
  oled.setDrawColor(1);
  oled.sendBuffer();
}

// Sends only the 16 x 16 tiles that changed, which is much faster than the full screen
void sendFrame() {
  const int W = 320, H = 240, TILE = 16;
  static uint32_t seen[(W / TILE) * (H / TILE)];
  uint16_t* fb = cv.getBuffer();
  tft.startWrite();
  for (int ty = 0; ty < H / TILE; ty++) {
    int run = -1;
    for (int tx = 0; tx <= W / TILE; tx++) {
      bool dirty = false;
      if (tx < W / TILE) {
        uint32_t h = 2166136261u;
        for (int y = 0; y < TILE; y++) {
          const uint16_t* row = fb + (ty * TILE + y) * W + tx * TILE;
          for (int x = 0; x < TILE; x++) h = (h ^ row[x]) * 16777619u;
        }
        h |= 1;                                      // never 0, so the first frame sends everything
        uint32_t& old = seen[ty * (W / TILE) + tx];
        dirty = h != old;
        old = h;
      }
      if (dirty && run < 0) run = tx;
      if (!dirty && run >= 0) {
        int w = (tx - run) * TILE;
        tft.setAddrWindow(run * TILE, ty * TILE, w, TILE);
        for (int y = 0; y < TILE; y++) tft.writePixels(fb + (ty * TILE + y) * W + run * TILE, w);
        run = -1;
      }
    }
  }
  tft.endWrite();
}

void oledTask(void*) {                               // runs on the other processor core
  for (;;) {
    switch (mode) {
      case FLAPPY: flappy::drawOled(); break;
      case DINO:   dino::drawOled(); break;
      case STACK:  stack::drawOled(); break;
      case ROCKET: rocket::drawOled(); break;
      case HOOPS:  hoops::drawOled(); break;
      case ORBIT:  orbit::drawOled(); break;
      case DUEL:   duel::drawOled(); break;
      default:     drawMenuOled(); break;
    }
    vTaskDelay(pdMS_TO_TICKS(30));
  }
}

// ---------- setup / loop ----------
void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  pinMode(PAD_PIN, INPUT_PULLDOWN);

  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);
  tft.begin(TFT_SPEED);
  tft.setRotation(1);
  Wire.begin(OLED_SDA, OLED_SCL);
  oled.setBusClock(400000);
  oled.begin();
  attachInterrupt(digitalPinToInterrupt(PAD_PIN), onTouch, CHANGE);

  bootPrefs.begin("arcade", false);
#if HAS_SPOTIFY
  spotifyConfigured = strlen(WIFI_SSID) > 0 && strcmp(WIFI_SSID, "your-wifi-name") != 0 && strlen(SPOTIFY_REFRESH_TOKEN) > 0;
  spotifyBoot = spotifyConfigured && bootPrefs.getBool("spotify", false);
  if (spotifyBoot) {
    Serial.println("Starting in Spotify mode. Hold the touch pad to return to the arcade.");
    spotify::begin();
    return;
  }
#endif

  canvas = new GFXcanvas16(320, 240);
  if (!canvas || !cv.getBuffer()) {
    tft.fillScreen(ILI9341_RED);
    Serial.println("Not enough memory for the game screen");
    while (true) delay(1000);
  }
  cv.setTextWrap(false);

  flappy::begin();
  dino::begin();
  stack::begin();
  rocket::begin();
  hoops::begin();
  orbit::begin();
  duel::begin();
  xTaskCreatePinnedToCore(oledTask, "oled", 4096, nullptr, 1, nullptr, 0);
}

void loop() {
#if HAS_SPOTIFY
  if (spotifyBoot) {
    checkExitHold();
    spotify::loop();
    return;
  }
#endif

  static uint32_t last = micros(), pressedAt = 0;
  static bool wasDown = false, holdUsed = false;     // holdUsed: this hold already did its job
  uint32_t t = micros();
  float dt = min((t - last) / 1000000.0f, 0.05f);    // same game speed at any frame rate
  last = t;

  bool tap = tapped;
  if (tap) tapped = false;
  bool down = digitalRead(PAD_PIN);
  if (down && !wasDown) pressedAt = millis();
  heldMs = down && !holdUsed ? millis() - pressedAt : 0;
  bool quickTap = !down && wasDown && !holdUsed && millis() - pressedAt < 350;   // a half-finished hold does nothing
  if (!down) holdUsed = false;
  wasDown = down;

  if (mode == MENU) {
    if (heldMs >= HOLD_TO_PLAY_MS) {                 // hold = open
      holdUsed = true;  heldMs = 0;
      Serial.printf("Opening %s\n", NAMES[choice]);
      if (choice == 0)      { flappy::enter(); mode = FLAPPY; }
      else if (choice == 1) { dino::enter();   mode = DINO; }
      else if (choice == 2) { stack::enter();  mode = STACK; }
      else if (choice == 3) { rocket::enter(); mode = ROCKET; }
      else if (choice == 4) { hoops::enter();  mode = HOOPS; }
      else if (choice == 5) { orbit::enter();  mode = ORBIT; }
      else if (choice == 6) { duel::enter();   mode = DUEL; }
      else if (spotifyConfigured) restartInto(true, "Starting Spotify...");
      else noticeUntil = millis() + 4000;
    } else {
      if (quickTap) { choice = (choice + 1) % ITEMS; noticeUntil = 0; }   // tap = next
    }
    if (mode == MENU) drawMenu(dt);
  } else if (heldMs >= HOLD_TO_EXIT_MS) {            // hold in a game = back to the menu
    holdUsed = true;  heldMs = 0;
    mode = MENU;
    drawMenu(dt);
  }
  if (mode == FLAPPY) flappy::frame(dt, tap);
  if (mode == DINO)   dino::frame(dt, tap);
  if (mode == STACK)  stack::frame(dt, tap);
  if (mode == ROCKET) rocket::frame(dt, tap);
  if (mode == HOOPS)  hoops::frame(dt, tap);
  if (mode == ORBIT)  orbit::frame(dt, tap);
  if (mode == DUEL)   duel::frame(dt, tap);
  sendFrame();
}
