/*
  Animations for the word clock.
  Holidays (that whole day, every time an animation is due):
    Feb 14 heart beat - Jan 1 fireworks (a long show at midnight) - Jul 1 Canada flag
    Oct 31 jack-o'-lantern - Dec 1..25 Christmas tree with snow (every other one, mixed with the random ones)
    Birthdays (set on the web page): cake with candles and confetti
  Any other day, one of these at random:
    bouncing balls, plasma, matrix rain, twinkling stars, fire, game of life, ripples,
    aquarium, lava lamp, warp stars

  Test from the Arduino Serial Monitor (115200 baud): type a number and press Enter
  to play that animation, or "d" to play them all. Type "?" for the list.
*/

// ---------- frame buffer (lets animations leave fading trails) ----------
uint8_t fbR[16][16], fbG[16][16], fbB[16][16];
uint32_t animStart, animDur;

uint32_t rgb(int r, int g, int b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b; }
uint32_t hueV(uint16_t h, uint8_t v) { return strip.gamma32(strip.ColorHSV(h, 255, v)); }
uint32_t hue(uint16_t h) { return hueV(h, 255); }
uint32_t dim(uint32_t c, int k) {   // k: 0..255
  return rgb(((c >> 16) & 255) * k >> 8, ((c >> 8) & 255) * k >> 8, (c & 255) * k >> 8);
}
void fbClear() { memset(fbR, 0, sizeof fbR); memset(fbG, 0, sizeof fbG); memset(fbB, 0, sizeof fbB); }
void fbSet(int r, int c, uint32_t col) {
  if (r < 0 || r >= N || c < 0 || c >= N) return;
  fbR[r][c] = col >> 16; fbG[r][c] = col >> 8; fbB[r][c] = col;
}
void fbAdd(int r, int c, uint32_t col) {
  if (r < 0 || r >= N || c < 0 || c >= N) return;
  fbR[r][c] = min(255, fbR[r][c] + (int)((col >> 16) & 255));
  fbG[r][c] = min(255, fbG[r][c] + (int)((col >> 8) & 255));
  fbB[r][c] = min(255, fbB[r][c] + (int)(col & 255));
}
void fbFade(int keep) {   // keep: 0..255, how much of each pixel survives a frame
  for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
    fbR[r][c] = fbR[r][c] * keep >> 8; fbG[r][c] = fbG[r][c] * keep >> 8; fbB[r][c] = fbB[r][c] * keep >> 8;
  }
}
void fbShow(int frameMs) {
  for (int r = 0; r < N; r++) for (int c = 0; c < N; c++)
    strip.setPixelColor(XY(r, c), fbR[r][c], fbG[r][c], fbB[r][c]);
  strip.show();
  uint32_t until = millis() + frameMs;      // keep the web page responsive mid-animation
  do { webPoll(); delay(1); } while ((int32_t)(until - millis()) > 0);
}
void animBegin(uint32_t ms) { animStart = millis(); animDur = ms; fbClear(); }
bool animRunning() { return !animAbort && millis() - animStart < animDur; }
float animT() { return (millis() - animStart) / 1000.0f; }   // seconds since start
float frand(float a, float b) { return a + (b - a) * (random(10000) / 10000.0f); }

// =========================== holiday animations ===========================

const char* const HEART_BIG[16] = {
  "................", "................", "..XXXX....XXXX..", ".XXXXXX..XXXXXX.",
  "XXXXXXXXXXXXXXXX", "XXXXXXXXXXXXXXXX", "XXXXXXXXXXXXXXXX", ".XXXXXXXXXXXXXX.",
  "..XXXXXXXXXXXX..", "...XXXXXXXXXX...", "....XXXXXXXX....", ".....XXXXXX.....",
  "......XXXX......", ".......XX.......", "................", "................" };
const char* const HEART_SMALL[16] = {
  "................", "................", "................", "................",
  "....XXX..XXX....", "...XXXXXXXXXX...", "...XXXXXXXXXX...", "...XXXXXXXXXX...",
  "....XXXXXXXX....", ".....XXXXXX.....", "......XXXX......", ".......XX.......",
  "................", "................", "................", "................" };

void animHeart(uint32_t ms) {               // Valentine's: "lub-dub" heartbeat
  animBegin(ms);
  while (animRunning()) {
    uint32_t ph = (millis() - animStart) % 1000;
    bool big; int k;
    if (ph < 120)      { big = true;  k = 255; }
    else if (ph < 250) { big = false; k = 170; }
    else if (ph < 400) { big = true;  k = 230; }
    else               { big = false; k = 170 - (ph - 400) / 10; }
    fbFade(215);                             // shrinking heart leaves a soft glow
    if (random(4) == 0) fbSet(random(N), random(N), rgb(255, 60, 140));   // pink sparkles
    const char* const* m = big ? HEART_BIG : HEART_SMALL;
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++)
      if (m[r][c] == 'X') fbSet(r, c, dim(rgb(255, 0, 25), k));
    fbShow(20);
  }
}

struct Spark { float x, y, vx, vy; uint16_t h; int life; bool rocket; };
Spark sparks[96];

void animFireworks(uint32_t ms) {           // New Year's
  animBegin(ms);
  for (auto& s : sparks) s.life = 0;
  uint32_t nextLaunch = 0;
  while (animRunning()) {
    uint32_t now = millis() - animStart;
    if (now >= nextLaunch && now + 1500 < animDur) {     // launch a rocket
      for (auto& s : sparks) if (s.life <= 0) {
        s = { frand(3, 12), 15, frand(-0.05, 0.05), frand(-0.62, -0.48), 0, 200, true };
        break;
      }
      nextLaunch = now + random(400, 1100);
    }
    fbFade(185);
    for (auto& s : sparks) {
      if (s.life <= 0) continue;
      s.x += s.vx; s.y += s.vy;
      if (s.rocket) {
        s.vy += 0.02;
        fbAdd((int)(s.y + 0.5), (int)(s.x + 0.5), rgb(255, 200, 120));
        if (s.vy > -0.05) {                              // top of the arc: burst
          s.life = 0;
          uint16_t base = random(65536);
          int made = 0;
          for (auto& p : sparks) if (p.life <= 0 && made < 26) {
            float a = frand(0, 6.283), v = frand(0.12, 0.45);
            p = { s.x, s.y, cosf(a) * v, sinf(a) * v, (uint16_t)(base + random(-3000, 3000)), (int)random(35, 60), false };
            made++;
          }
        }
      } else {
        s.vy += 0.008; s.vx *= 0.96; s.vy *= 0.96; s.life--;
        int k = min(255, s.life * 6);
        fbAdd((int)(s.y + 0.5), (int)(s.x + 0.5), s.life > 50 ? dim(rgb(255, 255, 255), k) : hueV(s.h, k));
      }
    }
    fbShow(25);
  }
}

const char* const TREE[16] = {
  "................", ".......YY.......", ".......GG.......", "......GGGG......",
  ".....GGGGGG.....", "......GGGG......", ".....GGGGGG.....", "....GGGGGGGG....",
  ".....GGGGGG.....", "....GGGGGGGG....", "...GGGGGGGGGG...", "..GGGGGGGGGGGG..",
  ".......TT.......", ".......TT.......", "WWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWW" };

void animChristmas(uint32_t ms) {           // December: tree, twinkling lights, snow
  animBegin(ms);
  uint8_t ornament[16][16] = {0};            // 0 = plain needles, else colour index
  for (int r = 0; r < N; r++) for (int c = 0; c < N; c++)
    if (TREE[r][c] == 'G' && random(4) == 0) ornament[r][c] = random(1, 5);
  const uint32_t ORN[5] = { 0, rgb(255, 0, 0), rgb(0, 80, 255), rgb(255, 170, 0), rgb(255, 0, 200) };
  float fx[18], fy[18], fv[18];
  for (int i = 0; i < 18; i++) { fx[i] = random(N); fy[i] = frand(-16, 14); fv[i] = frand(0.04, 0.12); }
  while (animRunning()) {
    float t = animT();
    fbClear();
    for (int i = 0; i < 18; i++) {           // snow falls behind the tree
      fy[i] += fv[i];
      if (fy[i] > 14) { fy[i] = -1; fx[i] = random(N); }
      fbSet((int)fy[i], (int)fx[i], rgb(110, 110, 130));
    }
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      switch (TREE[r][c]) {
        case 'G': {
          if (!ornament[r][c]) { fbSet(r, c, rgb(0, 90, 10)); break; }
          float s = sinf(t * 3 + r * 1.7 + c * 2.3);
          fbSet(r, c, dim(ORN[ornament[r][c]], s > 0 ? 80 + (int)(175 * s) : 40));
          break;
        }
        case 'Y': fbSet(r, c, dim(rgb(255, 200, 40), 170 + (int)(85 * sinf(t * 5)))); break;
        case 'T': fbSet(r, c, rgb(90, 40, 0)); break;
        case 'W': fbSet(r, c, rgb(140, 140, 160)); break;
      }
    }
    fbShow(40);
  }
}

const char* const PUMPKIN[16] = {
  "................", ".......gg.......", ".......gg.......", "....OOOOOOOO....",
  "..OOOOOOOOOOOO..", ".OOOOOOOOOOOOOO.", ".OOYYOOOOOOYYOO.", "OOYYYOOOOOOYYYOO",
  "OOOOOOOYYOOOOOOO", "OOOOOOOOOOOOOOOO", "OOYOOYYYYYYOOYOO", ".OOYYYYYYYYYYOO.",
  ".OOOOYYOOYYOOOO.", "..OOOOOOOOOOOO..", "....OOOOOOOO....", "................" };

void animHalloween(uint32_t ms) {           // Oct 31: flickering jack-o'-lantern
  animBegin(ms);
  float flame = 1;
  while (animRunning()) {
    flame = constrain(flame + frand(-0.25, 0.25), 0.35, 1.0);
    bool blink = (millis() - animStart) % 3000 < 150;     // the face blinks every 3 s
    bool flash = random(120) == 0;                         // the odd lightning flash
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      uint32_t col;
      switch (PUMPKIN[r][c]) {
        case 'O': col = rgb(255, 60, 0); break;
        case 'g': col = rgb(20, 120, 0); break;
        case 'Y': col = blink ? rgb(0, 0, 0) : dim(rgb(255, 190, 30), (int)(255 * flame)); break;
        default:  col = flash ? rgb(160, 120, 255) : rgb(18, 0, 30);
      }
      fbSet(r, c, col);
    }
    fbShow(60);
  }
}

const char* const LEAF[16] = {
  "................", "................", "................", ".......RR.......",
  "....R..RR..R....", "....RRRRRRRR....", ".....RRRRRR.....", "...RRRRRRRRRR...",
  "....RRRRRRRR....", ".....RRRRRR.....", "......RRRR......", ".......RR.......",
  ".......RR.......", "................", "................", "................" };

void animCanada(uint32_t ms) {              // Jul 1: waving flag
  animBegin(ms);
  while (animRunning()) {
    float t = animT();
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      bool red = c < 3 || c > 12 || LEAF[r][c] == 'R';
      int k = 150 + (int)(105 * sinf(c * 0.55 + r * 0.15 - t * 4));
      fbSet(r, c, dim(red ? rgb(255, 0, 0) : rgb(255, 255, 255), k));
    }
    fbShow(30);
  }
}

// =========================== everyday animations ===========================

void animBalls(uint32_t ms) {
  animBegin(ms);
  float x[3], y[3], vx[3], vy[3]; uint16_t h[3];
  for (int i = 0; i < 3; i++) {
    x[i] = frand(0, 14); y[i] = frand(0, 6); vx[i] = frand(0.2, 0.4) * (random(2) ? 1 : -1);
    vy[i] = 0; h[i] = random(65536);
  }
  while (animRunning()) {
    fbFade(150);
    for (int i = 0; i < 3; i++) {
      vy[i] += 0.035; x[i] += vx[i]; y[i] += vy[i];
      if (x[i] < 0)  { x[i] = 0;  vx[i] = -vx[i]; h[i] += 9000; }
      if (x[i] > 14) { x[i] = 14; vx[i] = -vx[i]; h[i] += 9000; }
      if (y[i] > 14) { y[i] = 14; vy[i] = -frand(0.75, 0.95); h[i] += 9000; }
      int bx = (int)(x[i] + 0.5), by = (int)(y[i] + 0.5);   // 2x2 ball
      for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) fbSet(by + dy, bx + dx, hue(h[i]));
    }
    fbShow(25);
  }
}

void animPlasma(uint32_t ms) {
  animBegin(ms);
  while (animRunning()) {
    float t = animT();
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      float dx = c - 7.5, dy = r - 7.5;
      float v = sinf(c * 0.4 + t) + sinf(r * 0.35 - t * 1.3) + sinf((c + r) * 0.25 + t * 0.7)
              + sinf(sqrtf(dx * dx + dy * dy) * 0.6 - t * 2);
      fbSet(r, c, hue((uint16_t)((v + 4) * 8192 + t * 3000)));
    }
    fbShow(30);
  }
}

void animMatrix(uint32_t ms) {
  animBegin(ms);
  float y[16], v[16];
  for (int c = 0; c < N; c++) { y[c] = frand(-20, 0); v[c] = frand(0.15, 0.5); }
  while (animRunning()) {
    fbFade(205);
    for (int c = 0; c < N; c++) {
      y[c] += v[c];
      int hy = (int)y[c];
      fbSet(hy - 1, c, rgb(0, 255, 0));
      fbSet(hy, c, rgb(170, 255, 170));       // bright head
      if (hy > N + 6) { y[c] = frand(-12, 0); v[c] = frand(0.15, 0.5); }
    }
    fbShow(30);
  }
}

void animTwinkle(uint32_t ms) {
  animBegin(ms);
  const int S = 40;
  uint8_t sr[S], sc[S]; uint16_t sh[S]; float ph[S], sp[S];
  for (int i = 0; i < S; i++) { sr[i] = random(N); sc[i] = random(N); sh[i] = random(65536); ph[i] = frand(0, 6.28); sp[i] = frand(0.05, 0.15); }
  while (animRunning()) {
    fbClear();
    for (int i = 0; i < S; i++) {
      ph[i] += sp[i];
      if (ph[i] > 6.283) { ph[i] -= 6.283; sr[i] = random(N); sc[i] = random(N); sh[i] = random(65536); }
      float b = sinf(ph[i]);
      if (b > 0) fbAdd(sr[i], sc[i], hueV(sh[i], (uint8_t)(255 * b * b)));
    }
    fbShow(30);
  }
}

void animFire(uint32_t ms) {
  animBegin(ms);
  uint8_t heat[18][16] = {0};                // two hidden rows below the panel feed the flames
  while (animRunning()) {
    for (int c = 0; c < N; c++) { heat[17][c] = random(150, 256); heat[16][c] = random(100, 256); }
    for (int r = 0; r < 16; r++) for (int c = 0; c < N; c++) {
      int s = heat[r + 1][(c + N - 1) % N] + heat[r + 1][c] + heat[r + 1][(c + 1) % N] + heat[r + 2][c];
      heat[r][c] = max(0, s / 4 - (int)random(0, 20));
    }
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      int h = heat[r][c];
      uint32_t col = h < 85 ? rgb(h * 3, 0, 0) : h < 170 ? rgb(255, (h - 85) * 3, 0) : rgb(255, 255, (h - 170) * 3);
      fbSet(r, c, col);
    }
    fbShow(45);
  }
}

void animLife(uint32_t ms) {                // Conway's Game of Life on a wrap-around board
  animBegin(ms);
  uint8_t age[16][16], nxt[16][16];
  auto seed = [&]() { for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) age[r][c] = random(100) < 35 ? 1 : 0; };
  seed();
  uint16_t baseHue = random(65536);
  int stale = 0;
  while (animRunning()) {
    int alive = 0, changed = 0;
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      int n = 0;
      for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++)
        if ((dr || dc) && age[(r + dr + N) % N][(c + dc + N) % N]) n++;
      bool live = age[r][c] ? (n == 2 || n == 3) : (n == 3);
      nxt[r][c] = live ? min(250, age[r][c] + 1) : 0;
      if ((nxt[r][c] > 0) != (age[r][c] > 0)) changed++;
      if (live) alive++;
    }
    memcpy(age, nxt, sizeof age);
    stale = changed < 3 ? stale + 1 : 0;
    if (alive < 5 || stale > 6) { seed(); baseHue += 12000; stale = 0; }
    for (int i = 0; i < 6; i++) {            // fade dead cells smoothly between steps
      fbFade(200);
      for (int r = 0; r < N; r++) for (int c = 0; c < N; c++)
        if (age[r][c]) fbSet(r, c, hue(baseHue + age[r][c] * 2500));
      fbShow(30);
    }
  }
}

void animRipple(uint32_t ms) {              // raindrops on a pond: several bright rings spreading at once
  animBegin(ms);
  const int R = 7;                           // up to 7 ripples on screen together
  const float LIFE = 2.6, SPEED = 6.0;       // seconds a ripple lasts, pixels per second it spreads
  float cx[R], cy[R], born[R]; uint16_t h[R]; bool on[R];
  for (int i = 0; i < R; i++) on[i] = false;
  float nextDrop = 0;
  while (animRunning()) {
    float now = animT();
    if (now >= nextDrop) {                   // a new drop lands somewhere
      for (int i = 0; i < R; i++) if (!on[i]) {
        cx[i] = frand(1, 14); cy[i] = frand(1, 14); born[i] = now; h[i] = random(65536); on[i] = true;
        break;
      }
      nextDrop = now + frand(0.25, 0.7);
    }
    fbClear();
    for (int i = 0; i < R; i++) {
      if (!on[i]) continue;
      float age = now - born[i];
      if (age > LIFE) { on[i] = false; continue; }
      float radius = age * SPEED, fade = 1 - age / LIFE;
      for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
        float x = sqrtf((c - cx[i]) * (c - cx[i]) + (r - cy[i]) * (r - cy[i])) - radius;
        if (x > 2 || x < -5) continue;       // only the band around the rings
        float y = x + 2.4f;                   // a fainter second ring follows behind
        float v = (expf(-x * x * 1.6f) + 0.45f * expf(-y * y * 1.6f)) * fade;
        if (v > 0.03f) fbAdd(r, c, hueV(h[i], (uint8_t)min(255, (int)(255 * v))));   // overlapping ripples blend
      }
    }
    fbShow(25);
  }
}

const char* const FISH[3] = { "t.BBB.", "ttBBeB", "t.BBB." };   // faces right; mirrored to swim left

void animAquarium(uint32_t ms) {            // fish, swaying seaweed and bubbles
  animBegin(ms);
  const int F = 3, B = 6;
  const int WEED_COL[4] = { 1, 5, 10, 14 }, WEED_H[4] = { 6, 4, 5, 7 };
  float x[F], v[F], ph[F]; uint16_t h[F];
  for (int i = 0; i < F; i++) {
    v[i] = frand(0.09, 0.2) * (random(2) ? 1 : -1);
    x[i] = frand(0, 10); ph[i] = frand(0, 6.28); h[i] = random(65536);
  }
  float bx[B], by[B], bv[B];
  for (int i = 0; i < B; i++) { bx[i] = random(N); by[i] = frand(0, 30); bv[i] = frand(0.08, 0.18); }
  while (animRunning()) {
    float t = animT();
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {   // water: lighter at the top, with drifting light
      int k = 75 - r * 3 + (int)(18 * sinf(c * 0.6f + r * 0.4f - t * 0.9f));
      fbSet(r, c, r == 15 ? rgb(150, 100, 35) : rgb(0, k / 3, k));
    }
    for (int w = 0; w < 4; w++) for (int i = 0; i < WEED_H[w]; i++) {   // the tips sway more than the roots
      int sway = (int)roundf(sinf(t * 1.6f + w * 2 - i * 0.5f) * i * 0.25f);
      fbSet(14 - i, WEED_COL[w] + sway, rgb(0, 100 + i * 18, 20));
    }
    for (int i = 0; i < B; i++) {
      by[i] -= bv[i];
      if (by[i] < 0) { by[i] = frand(14, 24); bx[i] = random(N); }
      if (by[i] < 14.5f) fbSet((int)by[i], (int)roundf(bx[i] + 0.7f * sinf(t * 3 + i)), rgb(130, 190, 220));
    }
    for (int i = 0; i < F; i++) {
      x[i] += v[i];
      if (x[i] < -7 || x[i] > 17) {          // off the edge: a new fish swims in from a random side
        bool right = random(2);
        x[i] = right ? -6 : 16; v[i] = frand(0.09, 0.2) * (right ? 1 : -1); h[i] = random(65536);
      }
      int top = 1 + i * 4 + (int)roundf(0.9f * sinf(t * 1.3f + ph[i])), left = (int)roundf(x[i]);
      bool flap = sinf(t * 9 + ph[i]) > 0;   // tail opens and closes
      for (int r = 0; r < 3; r++) for (int c = 0; c < 6; c++) {
        char p = FISH[r][v[i] > 0 ? c : 5 - c];
        if (p == '.' || (p == 't' && r != 1 && !flap)) continue;
        fbSet(top + r, left + c, p == 'e' ? rgb(255, 255, 255) : hue(p == 't' ? h[i] + 6000 : h[i]));
      }
    }
    fbShow(35);
  }
}

void animLava(uint32_t ms) {                // lava lamp: soft blobs rise, sink, join and split
  animBegin(ms);
  const int B = 5;
  float ax[B], ay[B], sx[B], sy[B], rad[B];
  for (int i = 0; i < B; i++) {
    ax[i] = frand(0, 6.28); ay[i] = i * 1.257f + frand(-0.3, 0.3);
    sx[i] = frand(0.25, 0.5); sy[i] = frand(0.35, 0.7); rad[i] = frand(1.4, 2.1);
  }
  while (animRunning()) {
    float t = animT();
    uint16_t base = (uint16_t)(t * 700);     // starts red, slowly drifts through the colours
    uint32_t bg = dim(hue(base + 48000), 45);
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      float f = 0;
      for (int i = 0; i < B; i++) {
        float dx = c - (7.5f + 4.5f * sinf(ax[i] + t * sx[i])), dy = r - (7.5f + 7.5f * sinf(ay[i] + t * sy[i]));
        f += rad[i] * rad[i] / (dx * dx + dy * dy + 0.5f);
      }
      if (f < 0.75f) { fbSet(r, c, bg); continue; }
      int edge = min(255, (int)((f - 0.75f) * 700));                    // soft outline
      fbSet(r, c, dim(hue(base + (uint16_t)(min(f - 0.75f, 2.5f) * 3400)), max(45, edge)));   // hotter in the middle
    }
    fbShow(30);
  }
}

void animWarp(uint32_t ms) {                // flying through space: stars streak out from the centre
  animBegin(ms);
  const int S = 34;
  float x[S], y[S], z[S]; uint32_t col[S];
  auto spawn = [&](int i, float depth) {
    float a = frand(0, 6.283), d = frand(2.5, 9.0);
    x[i] = cosf(a) * d; y[i] = sinf(a) * d; z[i] = depth;
    int k = random(4);
    col[i] = k == 0 ? rgb(90, 150, 255) : k == 1 ? rgb(255, 170, 80) : k == 2 ? rgb(200, 110, 255) : rgb(255, 255, 255);
  };
  for (int i = 0; i < S; i++) spawn(i, frand(0.5, 4));
  while (animRunning()) {
    float speed = 0.045f + 0.03f * sinf(animT() * 0.8f);   // surges and eases off
    fbFade(170);
    for (int i = 0; i < S; i++) {
      float r0 = 7.5f + y[i] / z[i], c0 = 7.5f + x[i] / z[i];
      z[i] -= speed;
      if (z[i] < 0.12f) { spawn(i, 4); continue; }
      float r1 = 7.5f + y[i] / z[i], c1 = 7.5f + x[i] / z[i];
      if (r1 < -1 || r1 > 16 || c1 < -1 || c1 > 16) { spawn(i, frand(3, 4)); continue; }
      int k = constrain((int)(290 - z[i] * 75), 15, 255);  // brighter as it gets closer
      int steps = 1 + (int)max(fabsf(r1 - r0), fabsf(c1 - c0));
      for (int s = 1; s <= steps; s++)                     // fill the gap so fast stars leave a line
        fbSet((int)roundf(r0 + (r1 - r0) * s / steps), (int)roundf(c0 + (c1 - c0) * s / steps), dim(col[i], k));
    }
    fbShow(25);
  }
}

// =========================== birthday ===========================

const char* const CAKE[16] = {
  "................", "................", "...F..F..F..F...", "...F..F..F..F...",
  "...1..2..3..4...", "...1..2..3..4...", ".PPPPPPPPPPPPPP.", ".PKPPKPPKPPKPPK.",
  ".KKKKKKKKKKKKKK.", ".KKKKKKKKKKKKKK.", ".PPPPPPPPPPPPPP.", ".KKKKKKKKKKKKKK.",
  ".KKKKKKKKKKKKKK.", "SSSSSSSSSSSSSSSS", "................", "................" };

void animBirthday(uint32_t ms) {            // cake, flickering candles, confetti; candles blown out at the end
  animBegin(ms);
  const uint32_t CANDLE[5] = { 0, rgb(0, 120, 255), rgb(255, 0, 160), rgb(0, 200, 60), rgb(255, 200, 0) };
  uint16_t sprinkle[16][16] = {0};            // random coloured sprinkles in the sponge
  for (int r = 0; r < N; r++) for (int c = 0; c < N; c++)
    if (CAKE[r][c] == 'K' && random(5) == 0) sprinkle[r][c] = random(1, 65535);
  const int C = 24;
  float cx[C], cy[C], cv[C]; uint16_t ch[C];
  for (int i = 0; i < C; i++) { cx[i] = random(N); cy[i] = frand(-16, 15); cv[i] = frand(0.08, 0.2); ch[i] = random(65536); }
  float flick[4] = { 1, 1, 1, 1 };
  while (animRunning()) {
    uint32_t left = animDur - (millis() - animStart);
    bool blownOut = left < 2000;              // last 2 s: candles out, smoke rises
    fbClear();
    for (int i = 0; i < C; i++) {             // confetti behind the cake
      cy[i] += cv[i]; cx[i] += frand(-0.15, 0.15);
      if (cy[i] > 15) { cy[i] = -1; cx[i] = random(N); ch[i] = random(65536); }
      fbSet((int)cy[i], (int)(cx[i] + 0.5), hueV(ch[i], 140));
    }
    for (int i = 0; i < 4; i++) flick[i] = constrain(flick[i] + frand(-0.3, 0.3), 0.4, 1.0);
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) {
      char ch2 = CAKE[r][c];
      switch (ch2) {
        case 'F': {
          int k = (c - 3) / 3;
          if (blownOut) {                      // a wisp of smoke drifting up from each wick
            int sy = 3 - (int)((2000 - left) / 250);
            if (r == 3 && sy >= 0) fbSet(sy, c, rgb(60, 60, 60));
          } else {
            fbSet(r, c, r == 2 ? dim(rgb(255, 120, 0), (int)(255 * flick[k])) : dim(rgb(255, 230, 120), (int)(255 * flick[k])));
          }
          break;
        }
        case '1': case '2': case '3': case '4': fbSet(r, c, CANDLE[ch2 - '0']); break;
        case 'P': fbSet(r, c, rgb(255, 90, 170)); break;                  // pink icing
        case 'K': fbSet(r, c, sprinkle[r][c] ? hue(sprinkle[r][c]) : rgb(200, 120, 40)); break;
        case 'S': fbSet(r, c, rgb(90, 90, 110)); break;                   // plate
      }
    }
    fbShow(50);
  }
}

// =========================== scheduling ===========================

typedef void (*AnimFn)(uint32_t);
const AnimFn ALL_ANIMS[] = { animHeart, animFireworks, animChristmas, animHalloween, animCanada,
                             animBalls, animPlasma, animMatrix, animTwinkle, animFire, animLife, animRipple, animBirthday,
                             animAquarium, animLava, animWarp };
const char* const ALL_NAMES[] = { "heart (Feb 14)", "fireworks (Jan 1)", "christmas (Dec 1-25)", "halloween (Oct 31)",
                                  "canada (Jul 1)", "bouncing balls", "plasma", "matrix rain", "twinkle",
                                  "fire", "game of life", "ripples", "birthday cake",
                                  "aquarium", "lava lamp", "warp stars" };
const uint8_t EVERYDAY[] = { 5, 6, 7, 8, 9, 10, 11, 13, 14, 15 };   // the random ones, as positions in ALL_ANIMS
const int NUM_EVERYDAY = sizeof(EVERYDAY) / sizeof(EVERYDAY[0]);
const int NUM_ANIMS = sizeof(ALL_ANIMS) / sizeof(ALL_ANIMS[0]);

bool isQuietHour(int h) {
  int f = cfg.quietFrom, t = cfg.quietTo;
  if (f == t) return false;
  return f < t ? (h >= f && h < t) : (h >= f || h < t);
}

bool animationDue(const struct tm& t) {
  if (t.tm_mon == 0 && t.tm_mday == 1 && t.tm_hour == 0 && t.tm_min == 0) return true;   // never miss New Year's midnight
  if (cfg.everyMin == 0) return false;
  if (cfg.everyMin == EVERY_RANDOM) {        // random: 5 to 15 minutes apart
    time_t now = time(nullptr);
    if (nextAnimAt == 0 || nextAnimAt - now > 20 * 60) nextAnimAt = now + random(5, 16) * 60;   // first time, or the clock was set
    if (now < nextAnimAt) return false;
    nextAnimAt = now + random(5, 16) * 60;
    return true;
  }
  nextAnimAt = 0;
  return (t.tm_hour * 60 + t.tm_min) % cfg.everyMin == 0;
}

bool isBirthday(int mon, int day) {
  for (int i = 0; i < cfg.nBdays; i++) if (cfg.bdays[i][0] == mon && cfg.bdays[i][1] == day) return true;
  return false;
}

bool christmasTurn = false;               // December 1-25 alternates: Christmas, a random one, Christmas...

void runScheduled(int i, uint32_t ms) {    // i = index into ALL_ANIMS
  lastAnimName = ALL_NAMES[i]; lastAnimAt = time(nullptr);
  Serial.printf("Automatic animation: %s\n", ALL_NAMES[i]);
  ALL_ANIMS[i](ms);
}

// Plays the right animation for this moment. Returns false if it's quiet hours.
bool playScheduledAnimation(const struct tm& t) {
  int mon = t.tm_mon + 1, day = t.tm_mday;
  uint32_t ms = cfg.animSecs * 1000UL;
  if (mon == 1 && day == 1 && t.tm_hour == 0 && t.tm_min == 0) { runScheduled(1, 60000); return true; }  // Happy New Year!
  if (isQuietHour(t.tm_hour)) return false;
  if      (isBirthday(mon, day))      runScheduled(12, ms);
  else if (mon == 2  && day == 14) runScheduled(0, ms);
  else if (mon == 1  && day == 1)  runScheduled(1, ms);
  else if (mon == 7  && day == 1)  runScheduled(4, ms);
  else if (mon == 10 && day == 31) runScheduled(3, ms);
  else if (mon == 12 && day <= 25 && (christmasTurn = !christmasTurn)) runScheduled(2, ms);   // every other one in December
  else {
    static int last = -1;
    int i;
    do { i = random(NUM_EVERYDAY); } while (i == last && NUM_EVERYDAY > 1);
    last = i;
    runScheduled(EVERYDAY[i], ms);
  }
  return true;
}

void playAnimation(int i, uint32_t ms) {
  if (i < 0 || i >= NUM_ANIMS) return;
  Serial.printf("Playing %d: %s\n", i, ALL_NAMES[i]);
  ALL_ANIMS[i](ms);
}

void playAllAnimations(uint32_t msEach) {
  for (int i = 0; i < NUM_ANIMS && !animAbort; i++) playAnimation(i, msEach);
}

// Serial Monitor: a number plays that animation, "d" plays all, "?" lists them.
// Returns true if something was played (so the clock face gets redrawn).
bool handleSerialCommands() {
  if (!Serial.available()) return false;
  String s = Serial.readStringUntil('\n'); s.trim();
  if (s.length() == 0) return false;
  if (s == "d") { playAllAnimations(cfg.animSecs * 1000UL); return true; }
  if (isDigit(s[0])) {
    int i = s.toInt();
    if (i >= 0 && i < NUM_ANIMS) { Serial.printf("Playing %d: %s\n", i, ALL_NAMES[i]); ALL_ANIMS[i](cfg.animSecs * 1000UL); return true; }
  }
  Serial.println("Animations (type the number, or d for all):");
  for (int i = 0; i < NUM_ANIMS; i++) Serial.printf("  %d  %s\n", i, ALL_NAMES[i]);
  return false;
}
