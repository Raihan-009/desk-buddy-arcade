// Rocket Dodge: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
// The rocket never stops moving sideways; tap to turn it round. Dodge the rocks, catch the stars.
#pragma once

namespace rocket {

// ---------- difficulty: change these to taste ----------
const float SHIP_START = 135, SHIP_MAX = 205;        // sideways speed of the rocket, pixels per second
const float FALL_START = 100, FALL_MAX = 270;        // how fast the rocks fall
const float GAP_START = 0.90f, GAP_MIN = 0.34f;      // seconds between rocks
const int   FULL_SPEED_AT = 50;                      // score at which everything reaches top speed
const int   STAR_EVERY = 5, STAR_POINTS = 3;         // a star follows every 5th rock; points for catching it
const int   AIMED = 45;                              // percent of rocks aimed at where the rocket is heading

// ---------- layout ----------
const int W = 320, H = 240;
const int SHIP_Y = 198, EDGE = 16;                   // rocket height on screen, and how close it gets to the sides
const int MAX_ROCKS = 10, MAX_SPARKS = 28;

Preferences prefs;

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
volatile State state = READY;
volatile int   score = 0, best = 0;
volatile bool  newBest = false;
volatile int   shipDir = 1;                          // -1 = flying left, 1 = right (the face looks that way)
volatile uint32_t starAt = 0;                        // when a star was last caught

struct Rock  { float x, y, r, vy; int look; bool alive; } rocks[MAX_ROCKS];
struct Spark { float x, y, vx, vy, life; uint16_t color; } sparks[MAX_SPARKS];
float shipX = W / 2, starX = 0, starY = 0, space = 0, nextRock = 0;
bool  starAlive = false;
int   rocksMade = 0;
uint32_t stateAt = 0;

// ---------- helpers ----------
void setState(State s) { state = s; stateAt = millis(); }
float level() { return min(1.0f, score / (float)FULL_SPEED_AT); }   // 0 at the start, 1 at top speed

void burst(float x, float y, int n, uint16_t color, float power) {
  for (Spark& s : sparks) {
    if (n <= 0) return;
    if (s.life > 0) continue;
    float a = random(0, 628) / 100.0f, v = power * random(30, 100) / 100.0f;
    s = {x, y, cosf(a) * v, sinf(a) * v, random(40, 90) / 100.0f, color};
    n--;
  }
}

// ---------- game rules ----------
void clearField() {
  for (Rock& r : rocks) r.alive = false;
  for (Spark& s : sparks) s.life = 0;
  starAlive = false;  rocksMade = 0;  nextRock = 0.8f;
}

void newGame() {
  score = 0;  newBest = false;
  clearField();
  setState(PLAY);
}

void addRock() {
  for (Rock& r : rocks) {
    if (r.alive) continue;
    float size = random(9, 17);
    float fall = (FALL_START + (FALL_MAX - FALL_START) * level()) * random(88, 113) / 100.0f;
    float x = random(0, W);
    if (random(100) < AIMED) {                       // aimed: where the rocket will be if it flies straight on
      float ahead = shipX + shipDir * (SHIP_START + (SHIP_MAX - SHIP_START) * level()) * (SHIP_Y + size) / fall;
      float span = W - 2 * EDGE;                     // fold the path back in at the sides, as the rocket bounces
      ahead = fmodf(fmodf(ahead - EDGE, 2 * span) + 2 * span, 2 * span);
      x = EDGE + (ahead > span ? 2 * span - ahead : ahead) + random(-18, 19);
    }
    x = constrain(x, size, W - size);
    r = {x, -size, size, fall, (int)random(0, 1000), true};
    rocksMade++;
    if (rocksMade % STAR_EVERY == 0 && !starAlive) {  // a star, well away from this rock
      starX = x < W / 2 ? random(W / 2 + 20, W - 20) : random(20, W / 2 - 20);
      starY = -12;  starAlive = true;
    }
    return;
  }
}

void gameOver() {
  burst(shipX, SHIP_Y, 22, rgb(255, 170, 40), 190);
  if (score > best) {
    best = score;  newBest = true;
    prefs.putInt("best", best);                      // kept after power off
  }
  Serial.printf("Game over. Score %d, best %d\n", (int)score, (int)best);
  setState(DEAD);
}

void update(float dt, bool tap) {
  float lvl = level();
  space += (state == PLAY ? 60 + 90 * lvl : 35) * dt;                // the stars in the background drift down
  for (Spark& s : sparks)
    if (s.life > 0) { s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 160 * dt; }
  for (Rock& r : rocks)                              // rocks keep falling after a crash
    if (r.alive) { r.y += r.vy * dt; if (r.y - r.r > H) r.alive = false; }

  if (state == DEAD) {
    if (tap && millis() - stateAt > 900) { clearField(); shipX = W / 2; setState(READY); }
    return;
  }

  if (tap && state == PLAY) shipDir = -shipDir;      // the one control: turn round
  shipX += shipDir * (state == READY ? SHIP_START * 0.6f : SHIP_START + (SHIP_MAX - SHIP_START) * lvl) * dt;
  if (shipX < EDGE)     { shipX = EDGE;     shipDir = 1; }           // the sides bounce it back
  if (shipX > W - EDGE) { shipX = W - EDGE; shipDir = -1; }

  if (state == READY) { if (tap) newGame(); return; }

  nextRock -= dt;
  if (nextRock <= 0) { addRock(); nextRock = GAP_START + (GAP_MIN - GAP_START) * lvl; }

  for (Rock& r : rocks) {
    if (!r.alive) continue;
    float dx = r.x - shipX, dy = r.y - SHIP_Y, reach = r.r + 7;      // a little smaller than it looks: forgiving
    if (dx * dx + dy * dy < reach * reach) { gameOver(); return; }
    if (r.look >= 0 && r.y - r.r > SHIP_Y + 14) { r.look = -1 - r.look; score = score + 1; }   // dodged
  }
  if (starAlive) {
    starY += (FALL_START + (FALL_MAX - FALL_START) * lvl) * 0.8f * dt;
    if (fabsf(starX - shipX) < 18 && fabsf(starY - SHIP_Y) < 18) {
      starAlive = false;  starAt = millis();
      score = score + STAR_POINTS;
      burst(starX, starY, 10, rgb(255, 225, 80), 110);
    } else if (starY > H + 12) starAlive = false;
  }
}

// ---------- TFT drawing ----------
void drawRock(int x, int y, int r, int look) {
  if (look < 0) look = -1 - look;
  cv.fillCircle(x, y, r, rgb(70, 60, 58));
  cv.fillCircle(x - 1, y - 1, r - 2, rgb(138, 122, 110));
  cv.fillCircle(x - r / 3, y - r / 3, r / 3, rgb(165, 150, 136));    // lit side
  for (int k = 0; k < 3; k++) {                      // craters, different on every rock
    int a = look * 7 + k * 131, cx = x + ((a % 11) - 5) * r / 9, cy = y + (((a / 11) % 11) - 4) * r / 9;
    cv.fillCircle(cx, cy, max(1, r / 5), rgb(92, 80, 74));
  }
}

void drawStar(int x, int y, int r, uint16_t color) {
  cv.fillTriangle(x, y - r, x - r / 3, y, x + r / 3, y, color);
  cv.fillTriangle(x, y + r, x - r / 3, y, x + r / 3, y, color);
  cv.fillTriangle(x - r, y, x, y - r / 3, x, y + r / 3, color);
  cv.fillTriangle(x + r, y, x, y - r / 3, x, y + r / 3, color);
}

// The rocket, 28 pixels tall, centred on x, y. It leans the way it is flying.
void drawShip(int x, int y, int dir, uint32_t t, bool flame = true) {
  int lean = dir * 3;
  if (flame) {
    int len = 9 + (t / 45) % 3 * 3;
    cv.fillTriangle(x - 5 - lean, y + 9, x + 5 - lean, y + 9, x - lean * 2, y + 11 + len, rgb(255, 120, 30));
    cv.fillTriangle(x - 3 - lean, y + 9, x + 3 - lean, y + 9, x - lean * 2, y + 7 + len, rgb(255, 230, 120));
  }
  cv.fillTriangle(x - 7 - lean, y + 2, x - 13 - lean, y + 12, x - 5 - lean, y + 10, rgb(225, 60, 60));   // fins
  cv.fillTriangle(x + 7 - lean, y + 2, x + 13 - lean, y + 12, x + 5 - lean, y + 10, rgb(225, 60, 60));
  cv.fillTriangle(x + lean, y - 15, x - 7, y - 4, x + 7, y - 4, rgb(225, 60, 60));                       // nose
  cv.fillRoundRect(x - 7 - lean / 2, y - 5, 14, 16, 3, rgb(232, 236, 245));                              // body
  cv.fillRect(x + 3 - lean / 2, y - 3, 3, 12, rgb(175, 185, 205));
  cv.fillCircle(x - lean / 2, y + 1, 4, rgb(40, 60, 110));                                               // window
  cv.fillCircle(x - lean / 2, y + 1, 3, rgb(110, 200, 255));
}

void centered(const char* s, int y, int size, uint16_t color, bool shadow = true) {
  int x = (W - (int)strlen(s) * 6 * size + size) / 2;
  cv.setTextSize(size);
  if (shadow) { cv.setTextColor(rgb(4, 4, 14)); cv.setCursor(x + size / 2 + 1, y + size / 2 + 1); cv.print(s); }
  cv.setTextColor(color);
  cv.setCursor(x, y);
  cv.print(s);
}

void drawScene() {
  uint32_t t = millis();
  uint16_t* fb = cv.getBuffer();
  for (int band = 0; band < H / 16; band++) {        // deep space, a little lighter lower down
    uint16_t c = ((1 + band / 4) << 5) | (3 + band / 3);      // set as raw screen colour so the steps stay even
    for (int i = band * 16 * W; i < (band + 1) * 16 * W; i++) fb[i] = c;
  }
  for (int i = 0; i < 42; i++) {                     // far stars drift slowly, near ones faster
    int depth = i % 3;
    int y = (int)(i * 53 + space * (0.25f + depth * 0.3f)) % H;
    uint16_t c = depth == 2 ? 0xFFFF : depth ? rgb(150, 160, 200) : rgb(80, 90, 130);
    cv.drawPixel((i * 97 + 31) % W, y, c);
    if (depth == 2) cv.drawPixel((i * 97 + 31) % W, y + 1, rgb(150, 160, 200));
  }

  if (starAlive) drawStar(lroundf(starX), lroundf(starY), 9 + (t / 140) % 2 * 2, rgb(255, 225, 80));
  for (const Rock& r : rocks) if (r.alive) drawRock(lroundf(r.x), lroundf(r.y), (int)r.r, r.look);
  if (state != DEAD) drawShip(lroundf(shipX), SHIP_Y, (int)shipDir, t);
  for (const Spark& s : sparks) if (s.life > 0) cv.fillRect(lroundf(s.x), lroundf(s.y), s.life > 0.3f ? 3 : 2, s.life > 0.3f ? 3 : 2, s.color);

  char line[32];
  if (state == READY) {
    centered("ROCKET DODGE", 30, 4, rgb(255, 215, 70));
    if ((t / 450) % 2) centered("Touch to start", 80, 2, 0xFFFF);
    centered("Tap to turn round. Dodge rocks, catch stars.", 108, 1, 0xFFFF);
    centered("Hold for menu", 122, 1, 0xFFFF);
  } else if (state == PLAY) {
    snprintf(line, sizeof(line), "%d", (int)score);
    centered(line, 10, 4, 0xFFFF);
    if (t - starAt < 800 && starAt) {
      snprintf(line, sizeof(line), "+%d", STAR_POINTS);
      centered(line, 48, 2, rgb(255, 225, 80));
    }
  } else {
    centered("GAME OVER", 66, 4, rgb(255, 90, 80));
    if (newBest) snprintf(line, sizeof(line), "Score %d  NEW BEST!", (int)score);
    else         snprintf(line, sizeof(line), "Score %d   Best %d", (int)score, (int)best);
    centered(line, 110, 2, 0xFFFF);
    if (t - stateAt > 900 && (t / 450) % 2) centered("Touch to continue", 140, 1, 0xFFFF);
  }
}

// ---------- OLED: score, best and face (runs on the other processor core) ----------
void drawOled() {
  uint32_t t = millis();
  State s = state;
  int points = score;
  bool happy = s == PLAY && starAt && t - starAt < 700;
  char buf[16];
  oled.clearBuffer();
  oled.setDrawColor(1);

  // score on the left
  oled.setFont(u8g2_font_6x10_tr);
  oled.drawStr(2, 9, "SCORE");
  snprintf(buf, sizeof(buf), "%d", points);
  oled.setFont(points > 99 ? u8g2_font_logisoso26_tn : u8g2_font_logisoso32_tn);
  oled.drawStr(1, happy ? 45 : 48, buf);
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
  } else if (happy) {                                // caught a star
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y + 5, 8);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 42, 9);
    oled.setDrawColor(0);  oled.drawBox(89, 32, 21, 10);  oled.setDrawColor(1);
  } else {
    bool blink = t % 2600 < 130;
    int look = s == PLAY ? shipDir * 4 : 0;          // eyes look the way the rocket flies
    for (int cx : {L, R}) {
      if (blink) { oled.drawBox(cx - 7, Y, 15, 2); continue; }
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx + look, Y, 3);  oled.setDrawColor(1);
    }
    if (s == PLAY) oled.drawBox(93, 45, 13, 2);      // concentrating
    else {
      oled.drawDisc(99, 42, 7);
      oled.setDrawColor(0);  oled.drawBox(91, 34, 17, 9);  oled.setDrawColor(1);
    }
  }
  oled.sendBuffer();
}

// ---------- used by the menu in main.cpp ----------
void begin() {                                       // once at power on
  prefs.begin("rocket", false);
  best = prefs.getInt("best", 0);
  clearField();
}

void enter() {                                       // each time the game is picked
  score = 0;  newBest = false;  starAt = 0;
  clearField();
  shipX = W / 2;  shipDir = 1;
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace rocket
