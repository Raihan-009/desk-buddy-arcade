// Hoops: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
// The power bar swings up and down and a dotted line shows the throw. Tap to shoot.
#pragma once

namespace hoops {

// ---------- difficulty: change these to taste ----------
const int   LIVES = 3;                               // misses allowed
const float BAR_START = 0.80f, BAR_MAX = 1.70f, BAR_GAIN = 0.045f;   // bar sweeps per second, gain per point
const float AIM_START = 0.90f, AIM_MIN = 0.40f, AIM_DROP = 0.035f;   // how much of the throw the dotted line shows
const int   EASY_SHOTS = 3;                          // the first baskets are close and easy
const int   MOVE_FROM = 12;                          // from this score the hoop slides up and down
const float RIM_W = 38;                              // width of the hoop (the ball is 16 wide)

// ---------- layout and physics ----------
const int   W = 320, H = 240, FLOOR = 216;
const float BALL_R = 8, GRAVITY = 700;
const float THROW_X = 54, THROW_Y = 166;             // where the ball leaves the hand
const float THROW_COS = 0.4695f, THROW_SIN = 0.8829f;   // thrown at 62 degrees
const float POWER_MIN = 300, POWER_MAX = 560;        // throw speed at the bottom and top of the bar

Preferences prefs;

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
enum Phase { AIM, FLY };
volatile State state = READY;
volatile int   score = 0, best = 0;
volatile bool  newBest = false;
volatile int   lookX = 0, lookY = 0;                 // where the face on the OLED looks
volatile uint32_t scoredAt = 0, missAt = 0;

struct Ball { float x, y, vx, vy, spin; bool touched, scored, landed, gone; };
Ball  ball;
Phase phase = AIM;
float hoopX = 210, hoopY = 125, hoopBase = 125, hoopT = 0;
float power = 0, powerDir = 1;                       // the bar: 0 = bottom, 1 = top
int   lives = LIVES, lastPoints = 0;
bool  resolved = false;                              // this throw has been counted
uint32_t stateAt = 0, doneAt = 0;

// ---------- helpers ----------
void  setState(State s) { state = s; stateAt = millis(); }
float rimL()   { return hoopX - RIM_W / 2; }
float rimR()   { return hoopX + RIM_W / 2; }
float boardX() { return rimR() + 3; }
float barSpeed() { return min(BAR_MAX, BAR_START + score * BAR_GAIN); }

Ball thrown(float p) {                               // a ball just leaving the hand, at bar position p
  float v = POWER_MIN + p * (POWER_MAX - POWER_MIN);
  return {THROW_X, THROW_Y, v * THROW_COS, -v * THROW_SIN, 0, false, false, false, false};
}

void bounceOff(Ball& b, float px, float py) {        // the two ends of the rim are small round bumpers
  float dx = b.x - px, dy = b.y - py, d2 = dx * dx + dy * dy;
  if (d2 >= BALL_R * BALL_R || d2 < 0.0001f) return;
  float d = sqrtf(d2), nx = dx / d, ny = dy / d, into = b.vx * nx + b.vy * ny;
  b.x = px + nx * BALL_R;  b.y = py + ny * BALL_R;
  if (into < 0) { b.vx -= 1.55f * into * nx; b.vy -= 1.55f * into * ny; }
  b.touched = true;
}

void step(Ball& b, float h) {                        // move the ball on by h seconds
  float wasY = b.y;
  b.vy += GRAVITY * h;
  b.x += b.vx * h;  b.y += b.vy * h;
  b.spin += b.vx * h / BALL_R;
  bounceOff(b, rimL(), hoopY);
  bounceOff(b, rimR(), hoopY);
  float bx = boardX();                               // backboard
  if (b.vx > 0 && b.x + BALL_R > bx && b.x < bx + 4 && b.y > hoopY - 46 && b.y < hoopY + 10) {
    b.x = bx - BALL_R;  b.vx = -b.vx * 0.55f;  b.touched = true;
  }
  if (!b.scored && !b.landed && b.vy > 0 && wasY < hoopY && b.y >= hoopY && b.x > rimL() + 2 && b.x < rimR() - 2) {
    b.scored = true;  b.vx *= 0.3f;  b.vy *= 0.7f;   // through the hoop: the net slows it
  }
  if (b.y > FLOOR - BALL_R) { b.y = FLOOR - BALL_R; b.vy = -b.vy * 0.5f; b.vx *= 0.75f; b.landed = true; }
  if (b.x < -30 || b.x > W + 30) b.gone = true;
}

// ---------- game rules ----------
void placeHoop() {
  if (score < EASY_SHOTS) { hoopX = 205 + score * 8; hoopBase = 125; }
  else {
    float spread = min(1.0f, (score - EASY_SHOTS) / 12.0f);        // the hoop wanders further as you score
    hoopX = random(195, 226 + (int)(62 * spread));
    hoopBase = random(125 - (int)(50 * spread), 131 + (int)(22 * spread));
  }
  hoopY = hoopBase;  hoopT = 0;
}

void nextThrow() {
  placeHoop();
  power = random(0, 100) / 100.0f;  powerDir = random(2) ? 1 : -1;  // so you cannot shoot by rhythm alone
  ball = thrown(0);  ball.vx = ball.vy = 0;
  resolved = false;  phase = AIM;
}

void newGame() {
  score = 0;  newBest = false;  lives = LIVES;  scoredAt = 0;  missAt = 0;
  nextThrow();
  setState(PLAY);
}

void gameOver() {
  if (score > best) {
    best = score;  newBest = true;
    prefs.putInt("best", best);                      // kept after power off
  }
  Serial.printf("Game over. Score %d, best %d\n", (int)score, (int)best);
  setState(DEAD);
}

void update(float dt, bool tap) {
  uint32_t now = millis();
  if (state == DEAD) {
    if (tap && now - stateAt > 900) { score = 0; lives = LIVES; nextThrow(); setState(READY); }
    return;
  }

  if (phase == AIM) {
    power += powerDir * barSpeed() * dt;
    if (power > 1) { power = 1; powerDir = -1; }
    if (power < 0) { power = 0; powerDir = 1; }
    if (state == PLAY && score >= MOVE_FROM) {       // later on the hoop slides up and down while you aim
      hoopT += dt;
      hoopY = hoopBase + min(20, 8 + (score - MOVE_FROM)) * sinf(hoopT * 1.7f);
    }
    lookX = 3;  lookY = lroundf((0.5f - power) * 6);  // the face watches the bar
    if (state == READY) { if (tap) newGame(); return; }
    if (tap) { ball = thrown(power); phase = FLY; }
    return;
  }

  for (float left = dt; left > 0; left -= 0.004f) step(ball, min(left, 0.004f));   // small steps: nothing gets skipped
  lookX = constrain((int)((ball.x - 160) / 35), -4, 4);
  lookY = constrain((int)((ball.y - 130) / 30), -3, 3);

  if (!resolved) {
    if (ball.scored) {
      lastPoints = ball.touched ? 1 : 2;             // straight through without touching anything is worth 2
      score = score + lastPoints;
      scoredAt = now;  resolved = true;  doneAt = now + 750;
    } else if (ball.landed || ball.gone) {
      lives--;
      missAt = now;  resolved = true;  doneAt = now + 650;
    }
  } else if (now > doneAt) {
    if (lives <= 0) gameOver(); else nextThrow();
  }
}

// ---------- TFT drawing ----------
void drawBall(int x, int y, int r, float spin) {
  cv.fillCircle(x, y, r, rgb(90, 45, 15));
  cv.fillCircle(x, y, r - 1, rgb(240, 130, 40));
  int dx = lroundf(cosf(spin) * (r - 1)), dy = lroundf(sinf(spin) * (r - 1));
  cv.drawLine(x - dx, y - dy, x + dx, y + dy, rgb(90, 45, 15));     // seams turn as it flies
  cv.drawLine(x + dy, y - dx, x - dy, y + dx, rgb(90, 45, 15));
}

// A hoop with its backboard and net. "front" draws only the rim, to go over the ball.
void drawHoop(int cx, int y, int w, int floorY, bool front) {
  int l = cx - w / 2, r = cx + w / 2;
  if (front) { cv.fillRect(l - 1, y - 1, w + 5, 3, rgb(235, 60, 40)); return; }
  cv.fillRect(r + 7, y - w, 4, floorY - y + w, rgb(110, 115, 130));                 // pole
  cv.fillRect(r + 3, y - w - w / 5, 4, w + w / 2, 0xFFFF);                          // backboard
  cv.fillRect(r + 3, y - w / 2, 4, w / 3, rgb(235, 60, 40));
  int nl = cx - w / 4, nr = cx + w / 4, nh = w * 3 / 5;                             // net
  for (int k = 0; k <= 4; k++) cv.drawLine(l + (r - l) * k / 4, y, nl + (nr - nl) * k / 4, y + nh, rgb(220, 225, 235));
  for (int k = 1; k <= 2; k++) cv.drawFastHLine(l + (nl - l) * k / 3, y + nh * k / 3, (r - l) - 2 * (nl - l) * k / 3, rgb(220, 225, 235));
}

void centered(const char* s, int cx, int y, int size, uint16_t color) {
  int x = cx - ((int)strlen(s) * 6 * size - size) / 2;
  cv.setTextSize(size);
  cv.setTextColor(rgb(8, 10, 24));  cv.setCursor(x + size / 2 + 1, y + size / 2 + 1);  cv.print(s);
  cv.setTextColor(color);  cv.setCursor(x, y);  cv.print(s);
}

void drawScene() {
  uint32_t t = millis();
  uint16_t* fb = cv.getBuffer();
  for (int band = 0; band < H / 8; band++) {         // gym wall, set as raw screen colour so the steps stay even
    uint16_t c = band * 8 >= FLOOR ? rgb(196, 132, 64) : (2 << 11) | ((7 + band / 2) << 5) | (9 + band / 4);
    for (int i = band * 8 * W; i < (band + 1) * 8 * W; i++) fb[i] = c;
  }
  cv.drawFastHLine(0, FLOOR, W, rgb(240, 190, 120));
  for (int x = 30; x < W; x += 58) cv.drawFastVLine(x, FLOOR + 1, H - FLOOR - 1, rgb(160, 100, 45));

  // the player
  cv.fillRoundRect(18, 180, 24, 36, 6, rgb(40, 170, 160));
  cv.fillCircle(30, 168, 12, rgb(255, 210, 90));
  cv.fillCircle(34, 165, 2, 0);  cv.fillCircle(27, 165, 2, 0);
  cv.drawFastHLine(27, 172, 8, 0);
  bool holding = phase == AIM && state != DEAD;
  if (holding) { cv.drawLine(40, 186, 50, 174, rgb(255, 210, 90)); cv.drawLine(40, 187, 50, 175, rgb(255, 210, 90)); }
  else         { cv.drawLine(40, 186, 52, 168, rgb(255, 210, 90)); cv.drawLine(40, 187, 52, 169, rgb(255, 210, 90)); }

  // the power bar, with the dotted line of the throw it would give
  if (holding) {
    const int bx = 4, by = 84, bh = 128;
    cv.drawRoundRect(bx, by, 10, bh + 4, 3, 0xFFFF);
    int fill = lroundf(power * bh);
    for (int k = 0; k < fill; k++) cv.drawFastHLine(bx + 2, by + 1 + bh - k, 6, rgb(60 + k * 195 / bh, 230 - k * 150 / bh, 60));
    cv.fillTriangle(bx + 11, by + 2 + bh - fill, bx + 16, by - 2 + bh - fill, bx + 16, by + 6 + bh - fill, 0xFFFF);

    Ball b = thrown(power);
    float shown = state == READY ? AIM_START : max(AIM_MIN, AIM_START - score * AIM_DROP);
    float flight = (hoopX - THROW_X) / b.vx * shown;
    for (float at = 0.06f; at < flight; at += 0.06f) {
      int x = lroundf(THROW_X + b.vx * at), y = lroundf(THROW_Y + b.vy * at + GRAVITY * at * at / 2);
      if (y > 0) cv.fillRect(x - 1, y - 1, 2, 2, 0xFFFF);
    }
  }

  if (state != DEAD) {                               // the hoop is put away at game over, to keep the text clear
    drawHoop(lroundf(hoopX), lroundf(hoopY), RIM_W, FLOOR, false);
    drawBall(lroundf(ball.x), lroundf(ball.y), BALL_R, ball.spin);
    drawHoop(lroundf(hoopX), lroundf(hoopY), RIM_W, FLOOR, true);
  }

  char line[32];
  if (state == READY) {
    centered("HOOPS", 112, 14, 5, rgb(255, 215, 70));
    if ((t / 450) % 2) centered("Touch to start", 112, 66, 2, 0xFFFF);
    centered("Tap when the line meets the hoop", 112, 92, 1, 0xFFFF);
    centered("Hold for menu", 112, 106, 1, 0xFFFF);
  } else if (state == PLAY) {
    snprintf(line, sizeof(line), "%d", (int)score);
    centered(line, 130, 8, 4, 0xFFFF);
    for (int k = 0; k < LIVES; k++) {                // balls left
      if (k < lives) drawBall(12 + k * 18, 14, 6, 0.6f);
      else           cv.drawCircle(12 + k * 18, 14, 6, rgb(110, 120, 150));
    }
    if (scoredAt && t - scoredAt < 750)   centered(lastPoints == 2 ? "SWISH! +2" : "IN! +1", 112, 48, 2, rgb(255, 215, 70));
    else if (missAt && t - missAt < 650)  centered("MISS", 112, 48, 2, rgb(255, 110, 90));
  } else {
    centered("GAME OVER", 160, 60, 4, rgb(255, 90, 80));
    if (newBest) snprintf(line, sizeof(line), "Score %d  NEW BEST!", (int)score);
    else         snprintf(line, sizeof(line), "Score %d   Best %d", (int)score, (int)best);
    centered(line, 160, 104, 2, 0xFFFF);
    if (t - stateAt > 900 && (t / 450) % 2) centered("Touch to continue", 160, 134, 1, 0xFFFF);
  }
}

// ---------- OLED: score, best and face (runs on the other processor core) ----------
void drawOled() {
  uint32_t t = millis();
  State s = state;
  int points = score;
  bool happy = s == PLAY && scoredAt && t - scoredAt < 750;
  bool sad = s == PLAY && !happy && missAt && t - missAt < 650;
  char buf[16];
  oled.clearBuffer();
  oled.setDrawColor(1);

  // score on the left
  oled.setFont(u8g2_font_6x10_tr);
  oled.drawStr(2, 9, "POINTS");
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
  } else if (happy) {                                // basket
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y + 5, 8);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 42, 9);
    oled.setDrawColor(0);  oled.drawBox(89, 32, 21, 10);  oled.setDrawColor(1);
  } else {
    bool blink = t % 2600 < 130;
    int lx = lookX, ly = lookY;                      // eyes follow the bar, then the ball
    for (int cx : {L, R}) {
      if (blink) { oled.drawBox(cx - 7, Y, 15, 2); continue; }
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx + lx, Y + ly, 3);  oled.setDrawColor(1);
    }
    if (sad) {                                       // missed: a small frown
      oled.drawDisc(99, 49, 6);
      oled.setDrawColor(0);  oled.drawDisc(99, 51, 5);  oled.drawBox(92, 50, 15, 6);  oled.setDrawColor(1);
    } else if (s == PLAY) oled.drawBox(93, 45, 13, 2);   // concentrating
    else {
      oled.drawDisc(99, 42, 7);
      oled.setDrawColor(0);  oled.drawBox(91, 34, 17, 9);  oled.setDrawColor(1);
    }
  }
  oled.sendBuffer();
}

// ---------- used by the menu in main.cpp ----------
void begin() {                                       // once at power on
  prefs.begin("hoops", false);
  best = prefs.getInt("best", 0);
  nextThrow();
}

void enter() {                                       // each time the game is picked
  score = 0;  newBest = false;  lives = LIVES;  scoredAt = 0;  missAt = 0;
  nextThrow();
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace hoops
