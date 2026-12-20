// Stack Tower: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
// A block slides across; tap to drop it. Anything hanging over the edge is cut off.
#pragma once

namespace stack {

// ---------- difficulty: change these to taste ----------
const float SPEED_START = 115, SPEED_MAX = 300, SPEED_GAIN = 3.5f;   // pixels per second, gain per block
const int   START_W = 120;                           // width of the first block
const int   PERFECT = 4;                             // a drop this close (pixels) counts as perfect
const int   GROW_AFTER = 3, GROW_BY = 6;             // 3 perfect drops in a row widen the block
const int   TRAVEL = 125;                            // how far past the tower the block slides, each side

// ---------- layout ----------
const int W = 320, H = 240;
const int BH = 16, DEPTH = 7;                        // block height, and how far the 3D top leans
const int TOP_Y = 150;                               // where the top of the tower sits while playing
const int MAX_BLOCKS = 400;

Preferences prefs;

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
volatile State state = READY;
volatile int   score = 0, best = 0, combo = 0;
volatile bool  newBest = false;
volatile int   moverSide = 0;                        // -1, 0, 1: where the sliding block is, for the face
volatile uint32_t perfectAt = 0;

int16_t blockX[MAX_BLOCKS], blockW[MAX_BLOCKS];
int   count = 0, firstColor = 0;                     // blocks in the tower, colour number of block 0
float moverX = 0, moverW = START_W, moverDir = 1, speed = SPEED_START;
float camera = 0;                                    // slides the tower down after each drop
float viewX = 0;                                     // the view follows the tower sideways
struct Piece { float x, y, w, vy; int color; bool alive; } pieces[4];   // cut-off bits falling away
uint32_t stateAt = 0;

// ---------- helpers ----------
void setState(State s) { state = s; stateAt = millis(); }
float smooth(float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }

uint16_t hsv(float h, float s, float v) {            // h in degrees, s and v from 0 to 1
  h = fmodf(h, 360);
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60, 2) - 1)), m = v - c, r = 0, g = 0, b = 0;
  if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; } else if (h < 180) { g = c; b = x; }
  else if (h < 240) { g = x; b = c; } else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
  return rgb((r + m) * 255, (g + m) * 255, (b + m) * 255);
}
float hueOf(int color) { return 200 + color * 11; }

// ---------- game rules ----------
void resetTower() {
  count = 1;  firstColor = 0;
  blockX[0] = (W - START_W) / 2;  blockW[0] = START_W;
  moverW = START_W;  moverX = blockX[0] - TRAVEL;  moverDir = 1;
  speed = SPEED_START;  camera = 0;  viewX = 0;  combo = 0;
  for (Piece& p : pieces) p.alive = false;
}

void newGame() {
  score = 0;  newBest = false;
  resetTower();
  setState(PLAY);
}

void dropPiece(float x, float w, int color) {
  for (Piece& p : pieces)
    if (!p.alive) { p = {x, (float)(TOP_Y - BH), w, 0, color, true}; return; }
}

void gameOver() {
  if (score > best) {
    best = score;  newBest = true;
    prefs.putInt("best", best);                      // kept after power off
  }
  Serial.printf("Game over. Score %d, best %d\n", (int)score, (int)best);
  setState(DEAD);
}

void dropBlock() {
  int topX = blockX[count - 1], topW = blockW[count - 1], color = firstColor + count;
  float x = moverX, w = moverW;
  float off = x - topX;

  if (fabsf(off) <= PERFECT) {                       // perfect: nothing is cut
    x = topX;
    combo = combo + 1;
    perfectAt = millis();
    if (combo >= GROW_AFTER && w < START_W) {        // reward: the block grows back a little
      w = min((float)START_W, w + GROW_BY);
      x -= GROW_BY / 2.0f;
    }
  } else {
    combo = 0;
    float left = max(x, (float)topX), right = min(x + w, (float)(topX + topW));
    if (right - left < 2) {                          // missed the tower completely
      dropPiece(x, w, color);
      gameOver();
      return;
    }
    if (off > 0) dropPiece(right, x + w - right, color);    // the overhang falls away
    else         dropPiece(x, left - x, color);
    x = left;  w = right - left;
  }

  if (count == MAX_BLOCKS) {                         // very tall tower: forget the oldest blocks
    memmove(blockX, blockX + 100, (MAX_BLOCKS - 100) * sizeof(int16_t));
    memmove(blockW, blockW + 100, (MAX_BLOCKS - 100) * sizeof(int16_t));
    count -= 100;  firstColor += 100;
  }
  blockX[count] = lroundf(x);  blockW[count] = lroundf(w);
  count++;
  score = score + 1;
  camera = -BH;                                      // the tower glides down to make room

  moverW = w;
  speed = min(SPEED_MAX, SPEED_START + score * SPEED_GAIN);
  moverDir = (score % 2) ? -1 : 1;                   // comes in from alternate sides
  moverX = moverDir > 0 ? x - TRAVEL : x + w + TRAVEL - moverW;
}

void update(float dt, bool tap) {
  for (Piece& p : pieces)
    if (p.alive) { p.vy += 900 * dt; p.y += p.vy * dt; if (p.y > H + 20) p.alive = false; }
  camera = min(0.0f, camera + 110 * dt);
  float wantX = blockX[count - 1] + blockW[count - 1] / 2.0f - (W - DEPTH) / 2.0f;   // keep the top block centred
  viewX += (wantX - viewX) * min(1.0f, 5 * dt);

  if (state == DEAD) {
    if (tap && millis() - stateAt > 900) { resetTower(); setState(READY); }
    return;
  }

  float lo = blockX[count - 1] - TRAVEL;             // the block slides the same distance past each side
  float hi = blockX[count - 1] + blockW[count - 1] + TRAVEL - moverW;
  moverX += moverDir * (state == READY ? SPEED_START : speed) * dt;
  if (moverX < lo) { moverX = lo; moverDir = 1; }
  if (moverX > hi) { moverX = hi; moverDir = -1; }
  float middle = moverX + moverW / 2 - (blockX[count - 1] + blockW[count - 1] / 2.0f);
  moverSide = middle < -25 ? -1 : middle > 25 ? 1 : 0;

  if (state == READY) { if (tap) newGame(); return; }
  if (tap) dropBlock();
}

// ---------- TFT drawing ----------
// One block with a lit top and a shaded side, so it looks solid
void drawBlock(float x, float y, float w, float h, int color, bool flash = false) {
  int X = lroundf(x), Y = lroundf(y), Wd = lroundf(w), Hh = max(1, (int)lroundf(h));
  int d = min(DEPTH, max(1, Hh / 2));
  float hue = hueOf(color);
  uint16_t front = hsv(hue, 0.62f, 0.92f), top = flash ? 0xFFFF : hsv(hue, 0.38f, 1.0f), side = hsv(hue, 0.70f, 0.60f);
  if (Wd < 1) return;
  cv.fillRect(X, Y, Wd, Hh, front);
  for (int k = 1; k <= d; k++) {
    cv.drawFastHLine(X + k, Y - k, Wd, top);
    cv.drawFastVLine(X + Wd + k - 1, Y - k + 1, Hh, side);
  }
}

void centered(const char* s, int y, int size, uint16_t color, bool shadow = true) {
  int x = (W - (int)strlen(s) * 6 * size + size) / 2;
  cv.setTextSize(size);
  if (shadow) { cv.setTextColor(rgb(10, 12, 30)); cv.setCursor(x + size / 2 + 1, y + size / 2 + 1); cv.print(s); }
  cv.setTextColor(color);
  cv.setCursor(x, y);
  cv.print(s);
}

void drawScene() {
  uint32_t t = millis();
  uint16_t* fb = cv.getBuffer();
  float hue = hueOf(firstColor + count) + 150;       // background drifts with the tower's colour
  for (int band = 0; band < H / 16; band++) {
    uint16_t c = hsv(hue + band * 2, 0.55f, 0.13f + band * 0.016f);
    for (int i = band * 16 * W; i < (band + 1) * 16 * W; i++) fb[i] = c;
  }

  // while playing the top stays put; after game over the view pulls back to show the whole tower
  float bh = BH, topY = TOP_Y - camera;
  if (state == DEAD) {
    float k = smooth((t - stateAt - 350) / 900.0f);
    float endBh = min((float)BH, 160.0f / count), endTop = 222 - count * endBh;
    bh += (endBh - bh) * k;
    topY += (endTop - topY) * k;
  }
  for (int i = 0; i < count; i++) {
    float y = topY + (count - 1 - i) * bh;
    if (y > H + DEPTH || y < -BH) continue;
    bool flash = i == count - 1 && state == PLAY && t - perfectAt < 160;
    drawBlock(blockX[i] - viewX, y, blockW[i], bh, firstColor + i, flash);
  }
  for (const Piece& p : pieces) if (p.alive) drawBlock(p.x - viewX, p.y, p.w, BH, p.color);
  if (state != DEAD) drawBlock(moverX - viewX, TOP_Y - BH, moverW, BH, firstColor + count);

  char line[32];
  if (state == READY) {
    centered("STACK TOWER", 28, 4, rgb(255, 215, 70));
    if ((t / 450) % 2) centered("Touch to start", 76, 2, 0xFFFF);
    centered("Hold for menu", 100, 1, 0xFFFF);
  } else if (state == PLAY) {
    snprintf(line, sizeof(line), "%d", (int)score);
    centered(line, 14, 5, 0xFFFF);
    if (combo >= 1 && t - perfectAt < 900) {
      if (combo > 1) snprintf(line, sizeof(line), "PERFECT x%d", (int)combo);
      else           snprintf(line, sizeof(line), "PERFECT!");
      centered(line, 62, 2, rgb(255, 215, 70));
    }
  } else {
    centered("GAME OVER", 8, 3, rgb(255, 90, 80));
    if (newBest) snprintf(line, sizeof(line), "%d blocks  NEW BEST!", (int)score);
    else         snprintf(line, sizeof(line), "%d blocks   Best %d", (int)score, (int)best);
    centered(line, 38, 2, 0xFFFF);
    if (t - stateAt > 900 && (t / 450) % 2) centered("Touch to continue", 228, 1, 0xFFFF);
  }
}

// ---------- OLED: score, best and face (runs on the other processor core) ----------
void drawOled() {
  uint32_t t = millis();
  State s = state;
  int points = score;
  bool happy = s == PLAY && t - perfectAt < 700 && combo > 0;
  char buf[16];
  oled.clearBuffer();
  oled.setDrawColor(1);

  // score on the left
  oled.setFont(u8g2_font_6x10_tr);
  oled.drawStr(2, 9, "BLOCKS");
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
  } else if (happy) {                                // perfect drop
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y + 5, 8);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 42, 9);
    oled.setDrawColor(0);  oled.drawBox(89, 32, 21, 10);  oled.setDrawColor(1);
  } else {
    bool blink = t % 2600 < 130;
    int look = moverSide * 4;                        // eyes follow the sliding block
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
  prefs.begin("stack", false);
  best = prefs.getInt("best", 0);
  resetTower();
}

void enter() {                                       // each time the game is picked
  score = 0;  newBest = false;
  resetTower();
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace stack
