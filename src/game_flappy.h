// Flappy Buddy: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
#pragma once

namespace flappy {

// ---------- difficulty: change these to taste ----------
const float GRAVITY = 600, FLAP = -205;              // pixels per second
const float SPEED_START = 90, SPEED_MAX = 150;
const int   GAP_START = 100, GAP_MIN = 74;

// ---------- layout ----------
const int W = 320, H = 240, GROUND = 212;
const int PIPE_W = 44, PIPE_STEP = 150, PIPES = 3;
const int BIRD_X = 78, BIRD_R = 11, HIT_R = 8;       // hit circle is smaller than the drawing, to be fair
const int TILE = 16;

Preferences prefs;

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
volatile State state = READY;
volatile int   score = 0, best = 0;
volatile bool  newBest = false;
volatile uint32_t scoredAt = 0;

struct Pipe { float x; int mid, gap; bool passed; } pipes[PIPES];
struct Puff { float x, y, vx, vy, life; uint16_t color; } puffs[24];
float birdY = 100, birdV = 0, distance = 0;
uint32_t stateAt = 0, flappedAt = 0;

// ---------- helpers ----------
int mix(int a, int b, float k) { return a + (b - a) * k; }

void setState(State s) { state = s; stateAt = millis(); }

void puff(float x, float y, int count, uint16_t color, float power) {
  for (Puff& p : puffs) {
    if (count == 0) return;
    if (p.life > 0) continue;
    float a = random(628) / 100.0f, v = power * (40 + random(60)) / 100.0f;
    p = {x, y, cosf(a) * v, sinf(a) * v, 0.5f + random(40) / 100.0f, color};
    count--;
  }
}

// ---------- game rules ----------
void placePipe(Pipe& p, float x, int lastMid) {
  p.x = x;
  p.gap = max(GAP_MIN, GAP_START - score);
  int low = max(p.gap / 2 + 18, lastMid - 62), high = min(GROUND - p.gap / 2 - 14, lastMid + 62);
  p.mid = random(low, high + 1);
  p.passed = false;
}

void newGame() {
  score = 0;  newBest = false;
  birdY = 100;  birdV = FLAP;
  int mid = 105;
  for (int i = 0; i < PIPES; i++) { placePipe(pipes[i], 360 + i * PIPE_STEP, mid); mid = pipes[i].mid; }
  setState(PLAY);
}

bool hitsBox(float x, float y, float w, float h) {
  if (w <= 0 || h <= 0) return false;
  float dx = BIRD_X - constrain((float)BIRD_X, x, x + w), dy = birdY - constrain(birdY, y, y + h);
  return dx * dx + dy * dy < HIT_R * HIT_R;
}

void die() {
  puff(BIRD_X, birdY, 16, rgb(255, 220, 90), 160);
  birdV = -170;
  if (score > best) {
    best = score;  newBest = true;
    prefs.putInt("best", best);                      // kept after power off
  }
  Serial.printf("Game over. Score %d, best %d\n", (int)score, (int)best);
  setState(DEAD);
}

void update(float dt, bool tap) {
  for (Puff& p : puffs) if (p.life > 0) { p.x += p.vx * dt; p.y += p.vy * dt; p.vy += 200 * dt; p.life -= dt; }

  if (state == READY) {
    distance += 45 * dt;
    birdY = 112 + sinf(millis() / 260.0f) * 7;
    birdV = 0;
    if (tap) { newGame(); flappedAt = millis(); }
    return;
  }
  if (state == DEAD) {
    birdV += GRAVITY * 1.3f * dt;
    birdY = min(birdY + birdV * dt, (float)GROUND - BIRD_R + 2);
    if (tap && millis() - stateAt > 800) setState(READY);
    return;
  }

  float speed = min(SPEED_MAX, SPEED_START + score * 1.5f);
  distance += speed * dt;
  if (tap) { birdV = FLAP; flappedAt = millis(); puff(BIRD_X - 8, birdY + 8, 3, 0xFFFF, 50); }
  birdV = min(birdV + GRAVITY * dt, 330.0f);
  birdY += birdV * dt;
  if (birdY < BIRD_R) { birdY = BIRD_R; birdV = 0; }

  for (int i = 0; i < PIPES; i++) {
    Pipe& p = pipes[i];
    p.x -= speed * dt;
    if (!p.passed && p.x + PIPE_W < BIRD_X) {
      p.passed = true;  score = score + 1;  scoredAt = millis();
      puff(BIRD_X + 8, birdY - 6, 5, rgb(255, 230, 80), 90);
    }
    if (p.x < -PIPE_W - 6) {
      Pipe& last = pipes[(i + PIPES - 1) % PIPES];
      placePipe(p, last.x + PIPE_STEP, last.mid);
    }
    int top = p.mid - p.gap / 2, bottom = p.mid + p.gap / 2;
    if (hitsBox(p.x, -100, PIPE_W, top + 100) || hitsBox(p.x, bottom, PIPE_W, GROUND - bottom)) { die(); return; }
  }
  if (birdY > GROUND - HIT_R) die();
}

// ---------- TFT drawing ----------
// sky top, sky bottom, hills: changes every 10 points (day, sunset, night)
const uint8_t THEME[3][9] = {
  {70, 170, 235,  190, 235, 250,  110, 195, 130},
  {90, 60, 140,   255, 165, 100,  120, 75, 110},
  {8, 12, 45,     45, 55, 115,    25, 45, 75}};

void drawText(const char* s, int y, int size, uint16_t color) {
  int x = (W - (int)strlen(s) * 6 * size + size) / 2;
  cv.setTextSize(size);
  cv.setTextColor(rgb(20, 25, 45));
  for (int d = 1; d <= max(1, size - 1); d++) { cv.setCursor(x + d, y + d); cv.print(s); }
  cv.setTextColor(color);
  cv.setCursor(x, y);
  cv.print(s);
}

void drawBackground() {
  int theme = (score / 10) % 3;
  const uint8_t* c = THEME[theme];
  uint16_t* fb = cv.getBuffer();
  for (int y = 0; y < GROUND; y++) {
    float k = (y / 8) * 8 / (float)GROUND;
    uint16_t col = rgb(mix(c[0], c[3], k), mix(c[1], c[4], k), mix(c[2], c[5], k));
    for (int x = 0; x < W; x++) fb[y * W + x] = col;
  }
  if (theme == 2) {
    for (int i = 0; i < 40; i++) cv.drawPixel((i * 97 + 13) % W, (i * 53 + 7) % 150, 0xFFFF);
    cv.fillCircle(262, 42, 17, rgb(250, 245, 210));
    cv.fillCircle(255, 37, 15, rgb(16, 21, 60));
  } else {
    cv.fillCircle(262, theme ? 130 : 42, 20, theme ? rgb(255, 225, 130) : rgb(255, 240, 120));
  }
  uint16_t cloud = theme == 2 ? rgb(50, 60, 105) : theme == 1 ? rgb(235, 160, 150) : 0xFFFF;
  for (int i = 0; i < 3; i++) {
    int x = W + 40 - ((int)(distance * 0.12f) + i * 137) % (W + 90), y = 36 + i * 27;
    cv.fillCircle(x, y, 9, cloud);  cv.fillCircle(x + 13, y - 5, 12, cloud);
    cv.fillCircle(x + 27, y, 9, cloud);  cv.fillRect(x, y, 28, 10, cloud);
  }
  uint16_t hill = rgb(c[6], c[7], c[8]);
  int off = distance * 0.25f;
  for (int x = 0; x < W; x++) {
    int h = 26 + 11 * sinf((x + off) * 0.021f) + 7 * sinf((x + off) * 0.053f);
    for (int y = GROUND - h; y < GROUND; y++) fb[y * W + x] = hill;
  }
}

void pipePart(int x, int y, int w, int h) {          // shaded like a round tube
  for (int i = 0; i < w; i++) {
    if (x + i < 0 || x + i >= W) continue;
    float k = i / (float)(w - 1), light = 1 - fabsf(k - 0.3f) * 1.15f;
    uint16_t c = (i == 0 || i == w - 1) ? rgb(20, 60, 35) : rgb(30 + 120 * light, 95 + 135 * light, 45 + 50 * light);
    cv.drawFastVLine(x + i, y, h, c);
  }
}

void drawPipes() {
  uint16_t edge = rgb(20, 60, 35);
  for (Pipe& p : pipes) {
    int x = floorf(p.x), top = p.mid - p.gap / 2, bottom = p.mid + p.gap / 2;
    if (x > W + 4 || x < -PIPE_W - 4) continue;
    pipePart(x, 0, PIPE_W, top - 14);
    pipePart(x - 3, top - 14, PIPE_W + 6, 14);
    pipePart(x - 3, bottom, PIPE_W + 6, 14);
    pipePart(x, bottom + 14, PIPE_W, GROUND - bottom - 14);
    cv.drawRect(x - 3, top - 14, PIPE_W + 6, 14, edge);
    cv.drawRect(x - 3, bottom, PIPE_W + 6, 14, edge);
  }
}

void drawGround() {
  cv.fillRect(0, GROUND, W, H - GROUND, rgb(222, 200, 130));
  cv.fillRect(0, GROUND, W, 8, rgb(105, 190, 70));
  cv.drawFastHLine(0, GROUND, W, rgb(40, 80, 40));
  int off = (int)distance % 16;
  for (int x = -off; x < W; x += 16)
    for (int i = 0; i < 8; i++) cv.drawFastHLine(x + 7 - i, GROUND + i, 8, rgb(140, 220, 90));
}

void drawBird() {
  int x = BIRD_X, y = lroundf(birdY);
  int tilt = constrain((int)(birdV / 55), -3, 5);    // nose up when rising, down when falling
  uint16_t dark = rgb(50, 35, 25), body = rgb(255, 205, 50);
  cv.fillTriangle(x - 8, y - 2 - tilt, x - 17, y - 7 - tilt, x - 16, y + 4 - tilt, rgb(235, 140, 30));
  cv.fillCircle(x, y, BIRD_R + 1, dark);
  cv.fillCircle(x, y, BIRD_R, body);
  cv.fillCircle(x + 1, y + 5, 5, rgb(255, 240, 170));
  cv.fillTriangle(x + 9, y - 1 + tilt, x + 9, y + 6 + tilt, x + 18, y + 3 + tilt * 2, rgb(255, 110, 40));
  int ey = y - 4 + tilt / 2;
  if (state == DEAD) {
    cv.drawLine(x + 2, ey - 3, x + 8, ey + 3, dark);  cv.drawLine(x + 8, ey - 3, x + 2, ey + 3, dark);
    cv.drawLine(x + 3, ey - 3, x + 9, ey + 3, dark);  cv.drawLine(x + 9, ey - 3, x + 3, ey + 3, dark);
  } else {
    cv.fillCircle(x + 5, ey, 4, 0xFFFF);
    cv.fillCircle(x + 6, ey, 2, 0x0000);
  }
  bool up = state != DEAD && millis() - flappedAt < 130;
  if (state == READY) up = (millis() / 160) % 2;
  cv.fillTriangle(x - 9, y, x + 2, y, x - 6, y + (up ? 9 : -10), dark);
  cv.fillTriangle(x - 7, y, x, y, x - 5, y + (up ? 7 : -8), 0xFFFF);
}

void drawScene() {
  drawBackground();
  if (state != READY) drawPipes();
  drawGround();
  for (Puff& p : puffs) if (p.life > 0) cv.fillCircle(p.x, p.y, p.life > 0.35f ? 2 : 1, p.color);
  drawBird();

  bool blink = (millis() / 450) % 2;
  if (state == READY) {
    drawText("FLAPPY BUDDY", 40, 4, rgb(255, 220, 70));
    if (blink) drawText("Touch to start", 160, 2, 0xFFFF);
    drawText("Hold for menu", 190, 1, 0xFFFF);
  } else if (state == DEAD && millis() - stateAt > 500) {
    char line[28];
    cv.fillRoundRect(50, 48, 220, 116, 10, rgb(20, 25, 45));
    cv.drawRoundRect(52, 50, 216, 112, 9, rgb(255, 220, 70));
    drawText("GAME OVER", 62, 3, rgb(255, 90, 80));
    snprintf(line, sizeof(line), "Score %d", (int)score);
    drawText(line, 96, 2, 0xFFFF);
    snprintf(line, sizeof(line), newBest ? "NEW BEST!" : "Best %d", (int)best);
    drawText(line, 118, 2, rgb(255, 220, 70));
    if (blink) drawText("Touch to continue", 144, 1, 0xFFFF);
  }
}

// ---------- OLED: score, best and face (runs on the other processor core) ----------
void drawOled() {
  uint32_t t = millis();
  State s = state;
  bool happy = s == PLAY && t - scoredAt < 450;
  char buf[16];
  oled.clearBuffer();
  oled.setDrawColor(1);

  // score on the left
  oled.setFont(u8g2_font_6x10_tr);
  oled.drawStr(2, 9, "SCORE");
  snprintf(buf, sizeof(buf), "%d", (int)score);
  oled.setFont(score > 99 ? u8g2_font_logisoso24_tn : u8g2_font_logisoso32_tn);
  oled.drawStr(2, happy ? 45 : 48, buf);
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
  } else if (happy) {                                // point scored
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y + 5, 8);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 42, 9);
    oled.setDrawColor(0);  oled.drawBox(89, 32, 21, 10);  oled.setDrawColor(1);
  } else {
    bool blink = t % 2600 < 130;
    int look = s == PLAY ? 3 : lroundf(sinf(t / 700.0f) * 3);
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
void begin() {                                         // once at power on
  prefs.begin("flappy", false);
  best = prefs.getInt("best", 0);
}

void enter() {                                         // each time the game is picked
  score = 0;  newBest = false;
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace flappy
