// Dino Run: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
#pragma once

namespace dino {

// ---------- difficulty: change these to taste ----------
const float JUMP = -480, GRAVITY = 1400;             // pixels per second
const float SPEED_START = 190, SPEED_MAX = 330, SPEED_GAIN = 0.11f;   // gain per point
const float GAP_MIN = 1.0f, GAP_EXTRA = 0.8f;        // seconds of running between obstacles
const int   BIRDS_FROM = 150, NIGHT_EVERY = 400;     // points

// ---------- layout ----------
const int W = 320, H = 240, GROUND = 186, TILE = 16;
const int DINO_X = 28, DINO_W = 40, DINO_H = 44;

Preferences prefs;

// ---------- pictures, drawn at double size ----------
const char* const DINO[] = {
  "..........########..",
  ".........##########.",
  ".........##.#######.",
  ".........##########.",
  ".........##########.",
  ".........##########.",
  ".........#####......",
  ".........########...",
  "#.......#####.......",
  "#......######.......",
  "##....#########.....",
  "###..########.#.....",
  "#############.......",
  "#############.......",
  ".###########........",
  "..##########........",
  "...########.........",
  "....######.........."};
const char* const LEGS[3][4] = {
  {".....###.##.........", ".....##...#.........", ".....#....#.........", ".....##...##........"},   // standing
  {".....###.##.........", "......##..#.........", "..........#.........", "..........##........"},   // step 1
  {".....###.##.........", ".....##...##........", ".....#..............", ".....##............."}};  // step 2
const char* const BIRD[2][10] = {
  {"....#...........", "...##..#........", "..###..##.......", ".#####.###......", "##########......",
   ".....##########.", "......########..", "......######....", "................", "................"},
  {"................", "...##...........", "..###...........", ".#####..........", "###############.",
   ".....#########..", "......######....", "......####......", "......###.......", "......##........"}};

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
volatile State state = READY;
volatile int   score = 0, best = 0;
volatile bool  newBest = false, inAir = false;
volatile uint32_t cheerAt = 0;

enum Kind { NONE, CACTUS, BIRD_LOW, BIRD_HIGH };
struct Obstacle { Kind kind; float x; int w, h, count; } obs[4];
float dinoY = 0, dinoV = 0;                          // height above the ground, speed
float distance = 0, speed = SPEED_START, nextGap = 0, night = 0;
uint32_t stateAt = 0;

// ---------- helpers ----------
uint16_t grey(float day, float dark) { int v = day + (dark - day) * night; return rgb(v, v, v); }
uint32_t hashOf(uint32_t i) { i = (i ^ 61) ^ (i >> 16); i *= 9; i ^= i >> 4; i *= 0x27d4eb2d; return i ^ (i >> 15); }
void setState(State s) { state = s; stateAt = millis(); }

void sprite(const char* const* rows, int count, int x, int y, uint16_t color) {
  for (int r = 0; r < count; r++)
    for (int c = 0; rows[r][c]; c++)
      if (rows[r][c] == '#') cv.fillRect(x + c * 2, y + r * 2, 2, 2, color);
}

// ---------- game rules ----------
int obstacleY(const Obstacle& o) {                   // top edge on screen
  return o.kind == BIRD_HIGH ? GROUND - 52 - o.h : o.kind == BIRD_LOW ? GROUND - 8 - o.h : GROUND + 2 - o.h;
}

void spawn(Obstacle& o) {
  o.x = W + 10;
  int pick = random(100);
  if (score >= BIRDS_FROM && pick < 22) {
    o.kind = random(2) ? BIRD_LOW : BIRD_HIGH;
    o.w = 32;  o.h = 20;  o.count = 1;
  } else {
    bool big = random(100) < 40;
    o.kind = CACTUS;
    o.w = big ? 22 : 16;  o.h = big ? 46 : 32;
    int most = speed < 230 ? (big ? 1 : 2) : speed < 280 ? (big ? 2 : 3) : 3;
    o.count = random(1, most + 1);
  }
  nextGap = speed * (GAP_MIN + random(100) / 100.0f * GAP_EXTRA);
}

void newGame() {
  score = 0;  newBest = false;  distance = 0;  speed = SPEED_START;
  dinoY = 0;  dinoV = 0;  nextGap = 220;
  for (Obstacle& o : obs) o.kind = NONE;
  setState(PLAY);
}

bool overlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

bool crashed() {
  float top = GROUND + 2 - DINO_H - dinoY;
  for (const Obstacle& o : obs) {
    if (o.kind == NONE) continue;
    // hit boxes are smaller than the drawings, to be fair
    float ox = o.x + 4, oy = obstacleY(o) + 4, ow = o.count * (o.w + 2) - 10, oh = o.h - 4;
    if (overlap(DINO_X + 20, top + 2, 16, 12, ox, oy, ow, oh)) return true;    // head
    if (overlap(DINO_X + 6, top + 16, 20, 22, ox, oy, ow, oh)) return true;    // body
  }
  return false;
}

void update(float dt, bool tap) {
  static uint32_t wantJumpAt = 0;
  bool wasNight = (score / NIGHT_EVERY) % 2;
  night = constrain(night + (wasNight ? dt : -dt) * 2, 0.0f, 1.0f);

  if (state == READY) { if (tap) newGame(); else return; }
  if (state == DEAD) {
    if (tap && millis() - stateAt > 800) setState(READY);
    return;
  }

  if (tap) wantJumpAt = millis();                    // a tap just before landing still counts
  if (dinoY <= 0 && wantJumpAt && millis() - wantJumpAt < 140) { dinoV = -JUMP; wantJumpAt = 0; }
  dinoV -= GRAVITY * dt;
  dinoY += dinoV * dt;
  if (dinoY <= 0) { dinoY = 0; dinoV = 0; }
  inAir = dinoY > 0;

  speed = min(SPEED_MAX, SPEED_START + score * SPEED_GAIN);
  float step = speed * dt;
  distance += step;
  int points = distance / 14;
  if (points / 100 > score / 100) cheerAt = millis();
  score = points;

  nextGap -= step;
  for (Obstacle& o : obs) {
    if (o.kind == NONE) { if (nextGap <= 0) spawn(o); continue; }
    o.x -= step * (o.kind == CACTUS ? 1 : 1.15f);    // birds fly towards you
    if (o.x < -90) o.kind = NONE;
  }

  if (crashed()) {
    if (score > best) {
      best = score;  newBest = true;
      prefs.putInt("best", best);                    // kept after power off
    }
    Serial.printf("Game over. Score %d, best %d\n", (int)score, (int)best);
    setState(DEAD);
  }
}

// ---------- TFT drawing ----------
void drawCactus(int x, int h, int w, uint16_t c) {
  int t = w * 2 / 5, arm = max(3, t * 2 / 3), base = GROUND + 2;
  cv.fillRoundRect(x + (w - t) / 2, base - h, t, h, t / 2, c);
  cv.fillRoundRect(x, base - h * 3 / 4, arm, h * 3 / 8, arm / 2, c);                   // left arm
  cv.fillRect(x, base - h * 3 / 8 - arm, w / 2, arm, c);
  cv.fillRoundRect(x + w - arm, base - h * 7 / 8, arm, h * 3 / 8, arm / 2, c);         // right arm
  cv.fillRect(x + w / 2, base - h / 2 - arm, w / 2, arm, c);
}

void drawNumber(int x, int y, const char* label, int value, uint16_t c) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%s%05d", label, value);
  cv.setTextSize(2);
  cv.setTextColor(c);
  cv.setCursor(x, y);
  cv.print(buf);
}

void centered(const char* s, int y, int size, uint16_t c) {
  cv.setTextSize(size);
  cv.setTextColor(c);
  cv.setCursor((W - (int)strlen(s) * 6 * size + size) / 2, y);
  cv.print(s);
}

void drawScene() {
  uint16_t bg = grey(247, 32), ink = grey(83, 172), faint = grey(205, 70);
  cv.fillScreen(bg);

  if (night > 0.5f) {                                // moon and stars
    for (int i = 0; i < 26; i++) cv.drawPixel(hashOf(i) % W, hashOf(i + 99) % 120 + 8, ink);
    cv.fillCircle(292, 48, 12, ink);
    cv.fillCircle(287, 45, 10, bg);
  }
  for (int i = 0; i < 3; i++) {                      // clouds drift slowly
    int x = W + 50 - ((int)(distance * 0.15f) + i * 150) % (W + 100), y = 44 + (i * 37) % 50;
    cv.fillRoundRect(x, y, 40, 9, 4, faint);
    cv.fillRoundRect(x + 9, y - 6, 20, 10, 5, faint);
  }

  cv.drawFastHLine(0, GROUND, W, ink);               // ground with bumps and pebbles
  int first = (int)distance / 12;
  for (int i = first; i < first + 30; i++) {
    uint32_t h = hashOf(i);
    int x = i * 12 - (int)distance;
    if (h % 9 == 0) { cv.drawFastHLine(x, GROUND, 8, bg); cv.drawFastHLine(x + 1, GROUND - 1, 6, ink); }
    if (h % 3 == 0) cv.drawFastHLine(x + (h >> 8) % 8, GROUND + 5 + (h >> 4) % 9, 2 + (h >> 12) % 4, ink);
  }

  for (const Obstacle& o : obs) {
    if (o.kind == NONE) continue;
    if (o.kind == CACTUS) for (int i = 0; i < o.count; i++) drawCactus(o.x + i * (o.w + 2), o.h, o.w, ink);
    else sprite(BIRD[(millis() / 180) % 2], 10, o.x, obstacleY(o), ink);
  }

  int top = GROUND + 2 - DINO_H - lroundf(dinoY);
  int legs = (state != PLAY || dinoY > 0) ? 0 : 1 + (int)(distance / 18) % 2;
  sprite(DINO, 18, DINO_X, top, ink);
  sprite(LEGS[legs], 4, DINO_X, top + 36, ink);
  if (state == DEAD) {                               // wide shocked eye
    cv.fillRect(DINO_X + 20, top + 2, 6, 6, bg);
    cv.fillRect(DINO_X + 22, top + 4, 2, 2, ink);
  }

  bool flash = state == PLAY && score >= 100 && millis() - cheerAt < 1200 && (millis() / 150) % 2;
  if (!flash) drawNumber(236, 8, "", score, ink);    // blinks at every 100 points
  drawNumber(118, 8, "HI ", best, grey(150, 110));

  if (state == READY) {
    centered("DINO RUN", 60, 4, ink);
    if ((millis() / 450) % 2) centered("Touch to jump", 112, 2, ink);
    centered("Hold for menu", 142, 1, grey(150, 110));
  } else if (state == DEAD) {
    centered("G A M E   O V E R", 70, 2, ink);
    if (newBest) centered("NEW BEST!", 96, 2, ink);
    if (millis() - stateAt > 800) {                  // restart button
      cv.fillRoundRect(142, 120, 36, 30, 5, ink);
      cv.fillTriangle(154, 127, 154, 143, 168, 135, bg);
    }
  }
}

// ---------- OLED: score, best and face (runs on the other processor core) ----------
void drawOled() {
  uint32_t t = millis();
  State s = state;
  int points = score;
  bool happy = s == PLAY && points >= 100 && t - cheerAt < 1200;
  char buf[16];
  oled.clearBuffer();
  oled.setDrawColor(1);

  // score on the left
  oled.setFont(u8g2_font_6x10_tr);
  oled.drawStr(2, 9, "SCORE");
  snprintf(buf, sizeof(buf), "%d", points);
  oled.setFont(points > 9999 ? u8g2_font_logisoso16_tn : points > 999 ? u8g2_font_logisoso20_tn : points > 99 ? u8g2_font_logisoso26_tn : u8g2_font_logisoso32_tn);
  oled.drawStr(1, happy && (t / 150) % 2 ? 44 : 47, buf);
  oled.setFont(u8g2_font_6x10_tr);
  if (s == DEAD && newBest) {
    if ((t / 250) % 2) { oled.drawBox(0, 53, 62, 11); oled.setDrawColor(0); }
    oled.drawStr(4, 62, "NEW BEST!");
    oled.setDrawColor(1);
  } else {
    snprintf(buf, sizeof(buf), "BEST %d", (int)best);
    oled.drawStr(2, 62, buf);
  }

  // face on the right
  oled.drawRFrame(70, 4, 58, 56, 12);
  const int L = 86, R = 112, Y = 26;
  if (s == DEAD) {                                   // X eyes and a frown
    for (int cx : {L, R}) for (int d = 0; d < 3; d++) {
      oled.drawLine(cx - 6 + d, Y - 6, cx + 4 + d, Y + 4);
      oled.drawLine(cx + 4 + d, Y - 6, cx - 6 + d, Y + 4);
    }
    oled.drawDisc(99, 49, 8);
    oled.setDrawColor(0);  oled.drawDisc(99, 51, 7);  oled.drawBox(88, 50, 23, 8);  oled.setDrawColor(1);
  } else if (happy) {                                // every 100 points
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y + 5, 8);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 42, 9);
    oled.setDrawColor(0);  oled.drawBox(89, 32, 21, 10);  oled.setDrawColor(1);
  } else {
    bool blink = t % 2600 < 130;
    int lookX = s == PLAY ? 3 : lroundf(sinf(t / 700.0f) * 3), lookY = inAir ? -3 : 0;   // eyes follow the jump
    for (int cx : {L, R}) {
      if (blink) { oled.drawBox(cx - 7, Y, 15, 2); continue; }
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx + lookX, Y + lookY, 3);  oled.setDrawColor(1);
    }
    if (s == PLAY && inAir) {                        // "o" while in the air
      oled.drawDisc(99, 46, 4);
      oled.setDrawColor(0);  oled.drawDisc(99, 46, 2);  oled.setDrawColor(1);
    } else if (s == PLAY) oled.drawBox(93, 45, 13, 2);
    else {
      oled.drawDisc(99, 42, 7);
      oled.setDrawColor(0);  oled.drawBox(91, 34, 17, 9);  oled.setDrawColor(1);
    }
  }
  oled.sendBuffer();
}

// ---------- used by the menu in main.cpp ----------
void begin() {                                         // once at power on
  prefs.begin("dino", false);
  best = prefs.getInt("best", 0);
}

void enter() {                                         // each time the game is picked
  score = 0;  newBest = false;  distance = 0;  dinoY = 0;
  for (Obstacle& o : obs) o.kind = NONE;
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace dino
