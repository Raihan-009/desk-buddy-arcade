// Reaction Duel: one of the games in the arcade. Included by main.cpp, which provides
// the displays (tft, oled, cv), the rgb() helper and the touch pad.
// Wait for "DRAW!", then tap before your rival does. Tap too soon and you lose. The rival gets faster every round.
#pragma once

namespace duel {

// ---------- difficulty: change these to taste ----------
const int LIMIT_START = 650, LIMIT_MIN = 270, LIMIT_STEP = 20;   // milliseconds the rival takes to draw: first round, fastest, and how much quicker after each win
const int WAIT_MIN = 1200, WAIT_MAX = 3800;          // milliseconds of "STEADY..." before "DRAW!", picked at random

// ---------- layout ----------
const int W = 320, H = 240, GROUND = 192;
const int YOU_X = 78, RIVAL_X = 242;

Preferences prefs;

// ---------- game state ----------
enum State { READY, PLAY, DEAD };
enum Phase { INTRO, WAIT, GO, WON };
volatile State state = READY;
volatile Phase phase = INTRO;
volatile int   score = 0, best = 0;                  // score = duels won in a row
volatile bool  newBest = false;
volatile int   lastMs = 0;                           // your time in the duel just won
int  fastest = 0;                                    // your quickest draw ever, 0 = none yet
int  limit = LIMIT_START;                            // the rival's time this round
bool tooSoon = false, record = false;
uint32_t stateAt = 0, phaseAt = 0, waitMs = 0, goAt = 0;

// ---------- game rules ----------
void setState(State s) { state = s; stateAt = millis(); }
void setPhase(Phase p) { phase = p; phaseAt = millis(); }

void startRound() {
  limit = max(LIMIT_MIN, LIMIT_START - score * LIMIT_STEP);
  record = false;
  setPhase(INTRO);
}

void newGame() {
  score = 0;  newBest = false;  tooSoon = false;
  startRound();
  setState(PLAY);
}

void lose(bool early) {
  tooSoon = early;
  if (score > best) {
    best = score;  newBest = true;
    prefs.putInt("best", best);                      // kept after power off
  }
  Serial.printf("Duel lost (%s). Won %d, best %d\n", early ? "too soon" : "too slow", (int)score, (int)best);
  setState(DEAD);
}

void win(int ms) {
  lastMs = ms;
  score = score + 1;
  if (!fastest || ms < fastest) { fastest = ms; record = true; prefs.putInt("fast", fastest); }
  Serial.printf("Duel won in %d ms (rival %d ms)\n", ms, limit);
  setPhase(WON);
}

void update(float dt, bool tap) {
  uint32_t now = millis();
  if (state == DEAD)  { if (tap && now - stateAt > 900) setState(READY); return; }
  if (state == READY) { if (tap) newGame(); return; }

  switch (phase) {
    case INTRO:                                      // "READY...": taps do nothing yet
      if (now - phaseAt > 1000) { waitMs = random(WAIT_MIN, WAIT_MAX + 1); setPhase(WAIT); }
      break;
    case WAIT:                                       // "STEADY...": any tap now is a false start
      if (tap) lose(true);
      else if (now - phaseAt >= waitMs) { goAt = 0; setPhase(GO); }
      break;
    case GO:
      if (goAt == 0) {                               // the clock starts once "DRAW!" is really on the screen
        if (tap) lose(true); else goAt = now ? now : 1;
        break;
      }
      if (tap) {                                     // timed from the instant the pad felt the touch, not from this frame
        int ms = max(1, (int)(lastTap - goAt));
        if (ms <= limit) win(ms); else lose(false);
      } else if ((int)(now - goAt) > limit) lose(false);   // the rival fired first
      break;
    case WON:
      if (now - phaseAt > 1900) startRound();
      break;
  }
}

// ---------- TFT drawing ----------
// A gunman standing on groundY. facing: 1 = looks right, -1 = looks left.
// pose: 0 = hand by the holster, 1 = firing, 2 = flat on the ground
void drawGunman(int x, int groundY, int facing, uint16_t shirt, int pose, bool flash = false) {
  const uint16_t skin = rgb(255, 205, 150), dark = rgb(50, 35, 40), hat = rgb(95, 60, 35);
  int g = groundY, f = facing;
  if (pose == 2) {                                   // knocked over, hat rolled away
    cv.fillRect(x + (f > 0 ? 12 : -26), g - 8, 14, 5, dark);
    cv.fillRoundRect(x - 14, g - 13, 28, 12, 4, shirt);
    cv.fillCircle(x - f * 21, g - 8, 8, skin);
    cv.drawLine(x - f * 24, g - 11, x - f * 20, g - 7, 0);  cv.drawLine(x - f * 20, g - 11, x - f * 24, g - 7, 0);
    cv.fillRect(x - f * 40 - 12, g - 3, 24, 3, hat);  cv.fillRect(x - f * 40 - 6, g - 10, 12, 7, hat);
    return;
  }
  cv.fillRect(x - 7, g - 16, 5, 16, dark);  cv.fillRect(x + 2, g - 16, 5, 16, dark);     // legs
  cv.fillRoundRect(x - 9, g - 42, 18, 28, 4, shirt);                                     // body
  cv.fillRect(x - 9, g - 22, 18, 3, dark);                                               // belt
  cv.fillCircle(x, g - 51, 9, skin);                                                     // head
  cv.fillCircle(x + f * 4, g - 52, 2, 0);
  cv.fillRect(x - 13, g - 60, 26, 3, hat);  cv.fillRect(x - 7, g - 68, 14, 8, hat);      // hat
  if (pose == 1) {                                   // arm out, gun fired
    cv.fillRect(f > 0 ? x + 6 : x - 22, g - 37, 16, 4, skin);
    cv.fillRect(f > 0 ? x + 20 : x - 28, g - 39, 8, 4, dark);
    if (flash) {
      int fx = x + f * 34, fy = g - 37;
      cv.fillTriangle(fx - f * 5, fy - 5, fx - f * 5, fy + 5, fx + f * 9, fy, rgb(255, 235, 110));
      cv.fillTriangle(fx - 4, fy - 9, fx + 4, fy, fx - 4, fy + 9, rgb(255, 160, 40));
    }
  } else {
    for (int k = 0; k < 3; k++) cv.drawLine(x + f * 6 + k, g - 36, x + f * 11 + k, g - 22, skin);
    cv.fillRect(x + f * 11 - 2, g - 22, 5, 7, dark);                                     // holster
  }
}

void centered(const char* s, int y, int size, uint16_t color, uint16_t shade = 0x2004) {
  int x = (W - (int)strlen(s) * 6 * size + size) / 2;
  cv.setTextSize(size);
  cv.setTextColor(shade);  cv.setCursor(x + size / 2 + 1, y + size / 2 + 1);  cv.print(s);
  cv.setTextColor(color);  cv.setCursor(x, y);  cv.print(s);
}

void drawScene() {
  uint32_t t = millis();
  State s = state;  Phase p = phase;
  uint16_t* fb = cv.getBuffer();
  for (int band = 0; band < H / 8; band++) {         // sunset sky over a desert floor
    uint16_t c = band * 8 >= GROUND ? rgb(150, 86, 46) : rgb(66 + band * 8, 30 + band * 5, 92 - band * 3);
    for (int i = band * 8 * W; i < (band + 1) * 8 * W; i++) fb[i] = c;
  }
  cv.fillCircle(160, GROUND, 36, rgb(255, 225, 130));                                    // setting sun
  cv.fillRect(124, GROUND, 73, 37, rgb(150, 86, 46));
  cv.fillRect(0, 168, 46, 24, rgb(120, 50, 60));  cv.fillRect(10, 156, 24, 12, rgb(120, 50, 60));        // far rocks
  cv.fillRect(272, 162, 48, 30, rgb(120, 50, 60));  cv.fillRect(284, 150, 22, 12, rgb(120, 50, 60));
  cv.drawFastHLine(0, GROUND, W, rgb(190, 120, 70));
  for (int k = 0; k < 7; k++) cv.drawFastHLine(14 + k * 47, GROUND + 10 + (k * 13) % 30, 9, rgb(120, 66, 36));
  cv.fillRoundRect(22, GROUND - 30, 7, 30, 3, rgb(50, 110, 60));                         // cactus
  cv.fillRoundRect(13, GROUND - 22, 5, 11, 2, rgb(50, 110, 60));  cv.fillRect(13, GROUND - 14, 11, 4, rgb(50, 110, 60));

  // who is standing, who fired
  bool youFired = s == PLAY && p == WON, rivalFired = s == DEAD;
  drawGunman(YOU_X, GROUND, 1, rgb(40, 170, 160), rivalFired ? 2 : youFired ? 1 : 0, youFired && t - phaseAt < 160);
  drawGunman(RIVAL_X, GROUND, -1, rgb(200, 55, 60), youFired ? 2 : rivalFired ? 1 : 0, rivalFired && t - stateAt < 160);

  char line[40];
  if (s == READY) {
    centered("REACTION DUEL", 16, 3, rgb(255, 215, 70));
    if ((t / 450) % 2) centered("Touch to start", 50, 2, 0xFFFF);
    centered("Wait for DRAW! then tap before your rival", 76, 1, 0xFFFF);
    if (fastest) { snprintf(line, sizeof(line), "Your quickest draw: %d ms", fastest); centered(line, 90, 1, rgb(255, 215, 70)); }
    centered("Hold for menu", 104, 1, 0xFFFF);
  } else if (s == PLAY) {
    snprintf(line, sizeof(line), "WINS %d", (int)score);
    cv.setTextSize(1);  cv.setTextColor(0xFFFF);  cv.setCursor(6, 6);  cv.print(line);
    if (p == INTRO) {
      centered("READY...", 30, 3, 0xFFFF);
      snprintf(line, sizeof(line), "Your rival draws in %d ms", limit);
      centered(line, 66, 1, 0xFFFF);
    } else if (p == WAIT) {
      centered("STEADY...", 30, 3, rgb(255, 215, 70));
    } else if (p == GO) {
      centered("DRAW!", 22, 6, 0xFFFF, rgb(220, 30, 30));
    } else {
      centered("YOU WIN!", 16, 3, rgb(255, 215, 70));
      snprintf(line, sizeof(line), "You %d ms", (int)lastMs);
      centered(line, 48, 2, 0xFFFF);
      snprintf(line, sizeof(line), "Rival %d ms", limit);
      centered(line, 70, 2, rgb(255, 170, 160));
      if (record) centered("Your quickest draw yet!", 94, 1, rgb(255, 215, 70));
    }
  } else {
    centered(tooSoon ? "TOO SOON!" : "TOO SLOW!", 14, 4, rgb(255, 90, 80));
    if (newBest) snprintf(line, sizeof(line), "Won %d  NEW BEST!", (int)score);
    else         snprintf(line, sizeof(line), "Won %d   Best %d", (int)score, (int)best);
    centered(line, 54, 2, 0xFFFF);
    if (tooSoon) centered("You moved before DRAW!", 78, 1, 0xFFFF);
    else { snprintf(line, sizeof(line), "Your rival drew in %d ms", limit); centered(line, 78, 1, 0xFFFF); }
    if (t - stateAt > 900 && (t / 450) % 2) centered("Touch to continue", 94, 1, 0xFFFF);
  }
}

// ---------- OLED: wins, best and face (runs on the other processor core) ----------
void drawOled() {
  uint32_t t = millis();
  State s = state;  Phase p = phase;
  int points = score;
  bool happy = s == PLAY && p == WON;
  char buf[16];
  oled.clearBuffer();
  oled.setDrawColor(1);

  // wins on the left
  oled.setFont(u8g2_font_6x10_tr);
  oled.drawStr(2, 9, "WINS");
  snprintf(buf, sizeof(buf), "%d", points);
  oled.setFont(points > 99 ? u8g2_font_logisoso26_tn : u8g2_font_logisoso32_tn);
  oled.drawStr(1, happy ? 45 : 48, buf);
  oled.setFont(u8g2_font_6x10_tr);
  if (s == DEAD && newBest) {
    if ((t / 250) % 2) { oled.drawBox(0, 53, 62, 11); oled.setDrawColor(0); }
    oled.drawStr(4, 62, "NEW BEST!");
    oled.setDrawColor(1);
  } else {
    if (happy) snprintf(buf, sizeof(buf), "%d ms", (int)lastMs);    // your time, while it is fresh
    else       snprintf(buf, sizeof(buf), "BEST %d", (int)best);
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
  } else if (happy) {                                // won the duel
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y + 5, 8);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 42, 9);
    oled.setDrawColor(0);  oled.drawBox(89, 32, 21, 10);  oled.setDrawColor(1);
  } else if (s == PLAY && p == GO) {                 // DRAW!: eyes wide, mouth open
    for (int cx : {L, R}) {
      oled.drawDisc(cx, Y, 10);
      oled.setDrawColor(0);  oled.drawDisc(cx, Y, 3);  oled.setDrawColor(1);
    }
    oled.drawDisc(99, 47, 5);
  } else if (s == PLAY && p == WAIT) {               // narrowed eyes, glancing from side to side
    int look = (t / 420) % 2 ? 4 : -4;
    for (int cx : {L, R}) {
      oled.drawBox(cx - 8, Y - 3, 17, 7);
      oled.setDrawColor(0);  oled.drawBox(cx + look - 2, Y - 2, 4, 5);  oled.setDrawColor(1);
    }
    oled.drawBox(93, 45, 13, 2);
  } else {
    bool blink = t % 2600 < 130;
    for (int cx : {L, R}) {
      if (blink) { oled.drawBox(cx - 7, Y, 15, 2); continue; }
      oled.drawDisc(cx, Y, 8);
      oled.setDrawColor(0);  oled.drawDisc(cx + 3, Y, 3);  oled.setDrawColor(1);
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
  prefs.begin("duel", false);
  best = prefs.getInt("best", 0);
  fastest = prefs.getInt("fast", 0);
}

void enter() {                                       // each time the game is picked
  score = 0;  newBest = false;  tooSoon = false;
  setPhase(INTRO);
  setState(READY);
}

void frame(float dt, bool tap) {
  update(dt, tap);
  drawScene();
}

}  // namespace duel
