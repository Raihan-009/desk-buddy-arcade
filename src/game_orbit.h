// Orbit: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
// A planet circles the sun. Tap to hop between the inner and outer ring, away from the mines.
#pragma once

namespace orbit {

// ---------- difficulty: change these to taste ----------
const float SPIN_START = 1.9f, SPIN_MAX = 3.4f;      // how fast the planet circles, in radians per second (a lap is 6.28)
const float GAP_START = 0.62f, GAP_MIN = 0.30f;      // least seconds of flying between two mines
const int   FULL_SPEED_AT = 50;                      // score at which everything reaches top speed
const float HOP_TIME = 0.14f;                        // seconds to cross from one ring to the other
const int   STAR_EVERY = 5, STAR_POINTS = 3;         // a star comes with every 5th mine; points for catching it

// ---------- layout ----------
const int   W = 320, H = 240, CX = 160, CY = 128;    // the sun is at CX, CY
const float RING_IN = 46, RING_OUT = 84;             // size of the two rings
const float LAP = 6.2832f;
const int   MAX_THINGS = 10, MAX_SPARKS = 26;

Preferences prefs;

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
volatile State state = READY;
volatile int   score = 0, best = 0;
volatile bool  newBest = false;
volatile int   lookX = 0, lookY = 0;                 // the face on the OLED watches the planet go round
volatile uint32_t starAt = 0;                        // when a star was last caught

struct Thing { float at; int ring; float age; bool star, alive; } things[MAX_THINGS];   // mines and stars, fixed on a ring
struct Spark { float x, y, vx, vy, life; uint16_t color; } sparks[MAX_SPARKS];
float angle = 0;                                     // where the planet is; keeps counting up, lap after lap
float hop = 1, wantRing = 1;                         // 0 = inner ring, 1 = outer ring, in between while hopping
float nextAt = 0, starDue = 0;                       // where the next mine will be put, and a star waiting its turn
bool  starWaiting = false;
int   made = 0;
uint32_t stateAt = 0;

// ---------- helpers ----------
void  setState(State s) { state = s; stateAt = millis(); }
float level()  { return min(1.0f, score / (float)FULL_SPEED_AT); }   // 0 at the start, 1 at top speed
float spin()   { return SPIN_START + (SPIN_MAX - SPIN_START) * level(); }
float radius(float h) { return RING_IN + (RING_OUT - RING_IN) * h; }
float planetX() { return CX + cosf(angle) * radius(hop); }
float planetY() { return CY + sinf(angle) * radius(hop); }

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
float nextGap() {                                    // how far round the next mine goes: never too close to hop
  float least = spin() * (GAP_START + (GAP_MIN - GAP_START) * level());
  return least * random(100, 170) / 100.0f;
}

void clearField() {
  for (Thing& t : things) t.alive = false;
  for (Spark& s : sparks) s.life = 0;
  made = 0;  starWaiting = false;
  nextAt = angle + 2.6f;                             // the first mine is a little under half a lap away
}

void newGame() {
  score = 0;  newBest = false;  starAt = 0;
  clearField();
  setState(PLAY);
}

void addThing(float at, int ring, bool star) {
  for (Thing& t : things)
    if (!t.alive) { t = {at, ring, 0, star, true}; return; }
}

void gameOver() {
  burst(planetX(), planetY(), 22, rgb(120, 190, 255), 170);
  if (score > best) {
    best = score;  newBest = true;
    prefs.putInt("best", best);                      // kept after power off
  }
  Serial.printf("Game over. Score %d, best %d\n", (int)score, (int)best);
  setState(DEAD);
}

void update(float dt, bool tap) {
  for (Spark& s : sparks)
    if (s.life > 0) { s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; }
  for (Thing& t : things) if (t.alive) t.age += dt;

  if (state == DEAD) {
    if (tap && millis() - stateAt > 900) { hop = wantRing = 1; clearField(); setState(READY); }
    return;
  }

  angle += (state == READY ? SPIN_START * 0.7f : spin()) * dt;
  if (tap && state == PLAY) wantRing = 1 - wantRing;                 // the one control: hop to the other ring
  if (hop < wantRing) hop = min(wantRing, hop + dt / HOP_TIME);
  if (hop > wantRing) hop = max(wantRing, hop - dt / HOP_TIME);
  lookX = lroundf(cosf(angle) * 4);  lookY = lroundf(sinf(angle) * 3);

  if (state == READY) { if (tap) newGame(); return; }

  if (nextAt - angle < LAP - 0.9f) {                 // put the next mine in, most of a lap ahead of the planet
    int ring = random(2);
    float gap = nextGap();
    addThing(nextAt, ring, false);
    made++;
    if (made % STAR_EVERY == 0) { starDue = nextAt + gap / 2; starWaiting = true; }   // a star in the space after it
    nextAt += gap;
  }
  if (starWaiting && starDue - angle < LAP - 0.9f) { addThing(starDue, random(2), true); starWaiting = false; }

  float px = planetX(), py = planetY();
  for (Thing& t : things) {
    if (!t.alive) continue;
    float dx = CX + cosf(t.at) * radius(t.ring) - px, dy = CY + sinf(t.at) * radius(t.ring) - py;
    float d2 = dx * dx + dy * dy;
    if (t.star) {
      if (d2 < 15 * 15) {
        t.alive = false;  starAt = millis();
        score = score + STAR_POINTS;
        burst(px, py, 9, rgb(255, 225, 80), 100);
      } else if (angle - t.at > 0.35f) t.alive = false;
    } else {
      if (d2 < 11 * 11 && t.age > 0.3f) { gameOver(); return; }     // a little smaller than it looks: forgiving
      if (angle - t.at > 0.35f) { t.alive = false; score = score + 1; }   // safely past
    }
  }
}

// ---------- TFT drawing ----------
void drawPlanet(int x, int y, int r) {
  cv.fillCircle(x, y, r, rgb(50, 130, 250));
  cv.fillCircle(x + r / 3, y + r / 4, r / 2, rgb(70, 200, 120));    // land
  cv.fillCircle(x - r / 3, y - r / 3, max(1, r / 4), rgb(200, 230, 255));   // shine
  cv.drawCircle(x, y, r, rgb(20, 50, 130));
}

void drawMine(int x, int y, int r, float turn) {
  if (r < 2) return;
  for (int k = 0; k < 4; k++) {                      // spikes
    int dx = lroundf(cosf(turn + k * 0.7854f) * (r + 3)), dy = lroundf(sinf(turn + k * 0.7854f) * (r + 3));
    cv.drawLine(x - dx, y - dy, x + dx, y + dy, rgb(255, 120, 90));
  }
  cv.fillCircle(x, y, r, rgb(190, 35, 50));
  cv.fillCircle(x, y, r - 3, rgb(255, 120, 90));
}

void drawStar(int x, int y, int r, uint16_t color) {
  cv.fillTriangle(x, y - r, x - r / 3, y, x + r / 3, y, color);
  cv.fillTriangle(x, y + r, x - r / 3, y, x + r / 3, y, color);
  cv.fillTriangle(x - r, y, x, y - r / 3, x, y + r / 3, color);
  cv.fillTriangle(x + r, y, x, y - r / 3, x, y + r / 3, color);
}

void drawSun(int x, int y, int r, uint32_t t) {
  cv.fillCircle(x, y, r + 3 + (t / 300) % 2, rgb(120, 50, 10));     // glow
  cv.fillCircle(x, y, r, rgb(255, 150, 30));
  cv.fillCircle(x, y, r - 3, rgb(255, 215, 70));
}

void centered(const char* s, int y, int size, uint16_t color, bool shadow = true) {
  int x = (W - (int)strlen(s) * 6 * size + size) / 2;
  cv.setTextSize(size);
  if (shadow) { cv.setTextColor(rgb(6, 4, 16)); cv.setCursor(x + size / 2 + 1, y + size / 2 + 1); cv.print(s); }
  cv.setTextColor(color);
  cv.setCursor(x, y);
  cv.print(s);
}

void drawScene() {
  uint32_t t = millis();
  uint16_t* fb = cv.getBuffer();
  for (int band = 0; band < H / 16; band++) {        // purple space, set as raw screen colour so the steps stay even
    uint16_t c = ((1 + band / 5) << 11) | (1 << 5) | (4 + band / 3);
    for (int i = band * 16 * W; i < (band + 1) * 16 * W; i++) fb[i] = c;
  }
  for (int i = 0; i < 36; i++)                       // far stars, some twinkling
    if ((t / 400 + i) % 6) cv.drawPixel((i * 97 + 31) % W, (i * 53 + 11) % H, i % 3 ? rgb(120, 120, 170) : 0xFFFF);

  for (int ring = 0; ring < 2; ring++) {             // the two rings, as dots; the one you are heading for is brighter
    int dots = ring ? 72 : 44;
    uint16_t c = (ring == (int)wantRing && state != DEAD) ? rgb(130, 130, 190) : rgb(70, 66, 120);
    for (int k = 0; k < dots; k++) {
      float a = k * LAP / dots;
      cv.drawPixel(CX + lroundf(cosf(a) * radius(ring)), CY + lroundf(sinf(a) * radius(ring)), c);
    }
  }
  drawSun(CX, CY, 24, t);

  for (const Thing& th : things) {
    if (!th.alive) continue;
    int x = CX + lroundf(cosf(th.at) * radius(th.ring)), y = CY + lroundf(sinf(th.at) * radius(th.ring));
    float grow = min(1.0f, th.age / 0.3f);           // things swell into place, so nothing appears from nowhere
    if (th.star) drawStar(x, y, lroundf((8 + (t / 140) % 2 * 2) * grow), rgb(255, 225, 80));
    else         drawMine(x, y, lroundf(7 * grow), t / 500.0f);
  }
  if (state != DEAD) {
    for (int k = 4; k >= 1; k--)                     // a short tail behind the planet
      cv.fillCircle(CX + lroundf(cosf(angle - k * 0.09f) * radius(hop)), CY + lroundf(sinf(angle - k * 0.09f) * radius(hop)), k < 3 ? 2 : 1, rgb(60, 90, 170));
    drawPlanet(lroundf(planetX()), lroundf(planetY()), 7);
  }
  for (const Spark& s : sparks) if (s.life > 0) cv.fillRect(lroundf(s.x), lroundf(s.y), s.life > 0.3f ? 3 : 2, s.life > 0.3f ? 3 : 2, s.color);

  char line[32];
  if (state == READY) {
    centered("ORBIT", 6, 4, rgb(255, 215, 70));
    if ((t / 450) % 2) centered("Touch to start", 166, 2, 0xFFFF);
    centered("Tap to hop rings. Dodge mines, catch stars.", 222, 1, 0xFFFF);
    centered("Hold for menu", 232, 1, 0xFFFF, false);
  } else if (state == PLAY) {
    snprintf(line, sizeof(line), "%d", (int)score);  // the score sits in the sun
    centered(line, CY - (score > 99 ? 7 : 10), score > 99 ? 2 : 3, rgb(110, 45, 10), false);
    if (starAt && t - starAt < 800) {
      snprintf(line, sizeof(line), "+%d", STAR_POINTS);
      cv.setTextSize(2);  cv.setTextColor(rgb(255, 225, 80));  cv.setCursor(8, 8);  cv.print(line);
    }
  } else {
    centered("GAME OVER", 50, 4, rgb(255, 90, 80));
    if (newBest) snprintf(line, sizeof(line), "Score %d  NEW BEST!", (int)score);
    else         snprintf(line, sizeof(line), "Score %d   Best %d", (int)score, (int)best);
    centered(line, 172, 2, 0xFFFF);
    if (t - stateAt > 900 && (t / 450) % 2) centered("Touch to continue", 200, 1, 0xFFFF);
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
    int lx = lookX, ly = lookY;                      // the eyes roll round with the planet
    for (int cx : {L, R}) {
      if (blink) { oled.drawBox(cx - 7, Y, 15, 2); continue; }
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx + lx, Y + ly, 3);  oled.setDrawColor(1);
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
  prefs.begin("orbit", false);
  best = prefs.getInt("best", 0);
  clearField();
}

void enter() {                                       // each time the game is picked
  score = 0;  newBest = false;  starAt = 0;
  angle = -1.5708f;  hop = wantRing = 1;             // starts at the top of the outer ring
  clearField();
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace orbit
