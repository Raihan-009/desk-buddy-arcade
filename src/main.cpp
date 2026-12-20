// Desk Buddy Arcade: pick a game with the touch pad.
//   Menu:    tap = next game, hold = play
//   In game: tap = flap or jump, hold = back to the menu
// TFT = menu and game, OLED = score, best score and a face that reacts.
// The games live in game_flappy.h, game_dino.h and game_stack.h.
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <U8g2lib.h>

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

// ---------- shared by the menu and the games ----------
Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
GFXcanvas16 cv(320, 240);                            // the picture is built here first, so no flicker

uint16_t rgb(int r, int g, int b) {
  r = constrain(r, 0, 255);  g = constrain(g, 0, 255);  b = constrain(b, 0, 255);
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

#include "game_flappy.h"
#include "game_dino.h"
#include "game_stack.h"

// ---------- touch ----------
volatile bool     tapped = false;                    // set the instant the pad is touched
volatile uint32_t lastTap = 0;
void IRAM_ATTR onTouch() {
  uint32_t t = millis();
  if (t - lastTap > 70) { tapped = true; lastTap = t; }
}

// ---------- menu ----------
enum Mode { MENU, FLAPPY, DINO, STACK };
volatile Mode mode = MENU;
const int GAMES = 3;
volatile int  choice = 0;                            // which card is picked
const char* const NAMES[] = {"FLAPPY", "DINO RUN", "STACK"};
uint32_t heldMs = 0;                                 // how long the pad has been held

void menuText(const char* s, int cx, int y, int size, uint16_t color) {
  cv.setTextSize(size);
  cv.setTextColor(color);
  cv.setCursor(cx - ((int)strlen(s) * 6 * size - size) / 2, y);
  cv.print(s);
}

void drawMenu() {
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

  for (int i = 0; i < GAMES; i++) {
    bool on = i == choice;
    const int w = 92, h = 84;
    int x = 13 + i * 101, y = on ? 60 - (int)(sinf(t / 180.0f) * 3 + 3) : 64;
    if (on) cv.fillRoundRect(x - 5, y - 5, w + 10, h + 10, 11, rgb(255, 215, 70));
    else    cv.fillRoundRect(x - 2, y - 2, w + 4, h + 4, 9, rgb(70, 80, 130));

    if (i == 0) {                                    // Flappy preview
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
    } else if (i == 1) {                             // Dino preview
      uint16_t ink = rgb(83, 83, 83);
      cv.fillRoundRect(x, y, w, h, 7, rgb(247, 247, 247));
      cv.drawFastHLine(x + 4, y + 68, w - 8, ink);
      for (int k = 0; k < 5; k++) cv.drawFastHLine(x + 8 + k * 17, y + 73 + (k * 5) % 6, 4, ink);
      cv.fillRoundRect(x + 56, y + 14, 26, 6, 3, rgb(205, 205, 205));
      int hop = on ? (int)(fabsf(sinf(t / 260.0f)) * 14) : 0;
      dino::sprite(dino::DINO, 18, x + 6, y + 26 - hop, ink);
      dino::sprite(dino::LEGS[on && !hop ? 1 + (t / 120) % 2 : 0], 4, x + 6, y + 62 - hop, ink);
      cv.fillRoundRect(x + 70, y + 40, 6, 30, 3, ink);                     // cactus
      cv.fillRoundRect(x + 63, y + 47, 4, 11, 2, ink);  cv.fillRect(x + 63, y + 55, 9, 3, ink);
      cv.fillRoundRect(x + 79, y + 43, 4, 11, 2, ink);  cv.fillRect(x + 74, y + 51, 9, 3, ink);
    } else {                                         // Stack preview
      cv.fillRoundRect(x, y, w, h, 7, rgb(30, 24, 60));
      const int offsets[] = {0, 3, -2, 4, 1};
      for (int k = 0; k < 5; k++)
        stack::drawBlock(x + 22 + offsets[k] + k, y + 70 - k * 11, 44 - k * 3, 10, k * 3);
      int slide = on ? (int)(sinf(t / 240.0f) * 20) : 12;
      stack::drawBlock(x + 28 + slide, y + 14, 32, 10, 15);
    }

    char line[20];
    int scores[] = {(int)flappy::best, (int)dino::best, (int)stack::best};
    menuText(NAMES[i], x + w / 2, 162, 2, on ? 0xFFFF : rgb(130, 140, 190));
    snprintf(line, sizeof(line), "Best %d", scores[i]);
    menuText(line, x + w / 2, 184, 1, on ? rgb(255, 215, 70) : rgb(110, 120, 170));
  }

  if (heldMs > 120) {                                // bar fills while you hold
    int w = min(200, (int)(200 * heldMs / HOLD_TO_PLAY_MS));
    cv.drawRoundRect(58, 212, 204, 14, 6, 0xFFFF);
    cv.fillRoundRect(60, 214, w, 10, 4, rgb(255, 215, 70));
  } else {
    menuText("Tap = next     Hold = play", 160, 216, 1, 0xFFFF);
  }
}

void drawMenuOled() {
  uint32_t t = millis();
  int look = (choice - 1) * 5;                       // eyes point at the chosen card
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

  if (!cv.getBuffer()) {
    tft.fillScreen(ILI9341_RED);
    Serial.println("Not enough memory for the game screen");
    while (true) delay(1000);
  }
  cv.setTextWrap(false);

  flappy::begin();
  dino::begin();
  stack::begin();

  attachInterrupt(digitalPinToInterrupt(PAD_PIN), onTouch, RISING);
  xTaskCreatePinnedToCore(oledTask, "oled", 4096, nullptr, 1, nullptr, 0);
}

void loop() {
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
    if (heldMs >= HOLD_TO_PLAY_MS) {                 // hold = play
      holdUsed = true;  heldMs = 0;
      if (choice == 0)      { flappy::enter(); mode = FLAPPY; }
      else if (choice == 1) { dino::enter();   mode = DINO; }
      else                  { stack::enter();  mode = STACK; }
      Serial.printf("Starting %s\n", NAMES[choice]);
    } else {
      if (quickTap) choice = (choice + 1) % GAMES;            // tap = next
      drawMenu();
    }
  } else if (heldMs >= HOLD_TO_EXIT_MS) {            // hold in a game = back to the menu
    holdUsed = true;  heldMs = 0;
    mode = MENU;
  }
  if (mode == FLAPPY) flappy::frame(dt, tap);
  if (mode == DINO)   dino::frame(dt, tap);
  if (mode == STACK)  stack::frame(dt, tap);
  if (mode == MENU && holdUsed) drawMenu();          // first menu frame after leaving a game
  sendFrame();
}
