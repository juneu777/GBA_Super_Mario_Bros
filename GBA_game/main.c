// main.c
#include <stdio.h>
#include <stdlib.h>
#include "gba.h"

// ---- image assets (nin10kit) ----
#include "images/mario.h"
#include "images/flag.h"
#include "images/mariostart.h"
#include "images/courseclear.h"
#include "images/bowser.h"

// ---------------------------------
#define USE_BOWSER 1
#define SKY COLOR(8, 25, 31)

// ---------------------------------
enum gba_state { START, PLAY, OVER, CLEAR };

typedef struct Sprite {
  int row, col;      // top-left
  int w, h;
  const u16 *img;    // Mode 3 (RGB5) pixels, row-major
} Sprite;

static inline int intersects(const Sprite *a, const Sprite *b) {
  return !(a->col + a->w <= b->col ||
           b->col + b->w <= a->col ||
           a->row + a->h <= b->row ||
           b->row + b->h <= a->row);
}

// Extract 5-bit channels from RGB5
static inline int px_r(u16 px) { return  px        & 31; }
static inline int px_g(u16 px) { return (px >> 5)  & 31; }
static inline int px_b(u16 px) { return (px >> 10) & 31; }

// Small fuzzy match so we swallow tiny export jitters (no big halos)
static inline int approx_eq_rgb5(u16 a, u16 b) {
  int dr = px_r(a) - px_r(b); if (dr < 0) dr = -dr;
  int dg = px_g(a) - px_g(b); if (dg < 0) dg = -dg;
  int db = px_b(a) - px_b(b); if (db < 0) db = -db;
  // Allow +-1 step per channel in 5-bit space
  return (dr <= 1 && dg <= 1 && db <= 1);
}

// DMA run copy helper (channel 3), 16-bit pixels, increment src/dst
static inline void dmaCopyRun(const volatile u16 *src, volatile u16 *dst, int count) {
  // count is in u16 units
  DMA[3].cnt = 0;
  DMA[3].src = src;
  DMA[3].dst = dst;
  DMA[3].cnt = count | DMA_ON | DMA_SOURCE_INCREMENT | DMA_DESTINATION_INCREMENT;
}

// Fast chroma-key blit using DMA runs along each scanline.
// Key color = img[0] (top-left of sprite).
static inline void drawImageChromaDMA(int row, int col, int w, int h, const u16 *img) {
  if (!img) return;
  u16 key = img[0];

  for (int r = 0; r < h; r++) {
    int dr = row + r;
    if ((unsigned)dr >= HEIGHT) continue;

    const u16 *src = img + r * w;
    volatile u16 *dst = videoBuffer + dr * WIDTH + col;

    int c = 0;
    while (c < w) {
      // Skip key-colored pixels
      while (c < w) {
        int dc = col + c;
        if ((unsigned)dc >= WIDTH) { c++; continue; }
        if (!approx_eq_rgb5(src[c], key)) break; // start of solid run
        c++;
      }
      if (c >= w) break;

      int runStart = c;
      // Find end of solid run (non-key)
      while (c < w) {
        int dc = col + c;
        if ((unsigned)dc >= WIDTH) break;
        if (approx_eq_rgb5(src[c], key)) break;
        c++;
      }
      int runLen = c - runStart;
      if (runLen > 0) {
        dmaCopyRun(src + runStart, dst + runStart, runLen);
      }
    }
  }
}

static inline void drawSprite(const Sprite *s) {
  drawImageChromaDMA(s->row, s->col, s->w, s->h, s->img);
}

int main(void) {
  REG_DISPCNT = MODE3 | BG2_ENABLE;

  u32 previousButtons = BUTTONS;
  u32 currentButtons  = BUTTONS;
  enum gba_state state = START;

  Sprite marioS = { .row = HEIGHT - MARIO_HEIGHT, .col = 0,
                    .w = MARIO_WIDTH, .h = MARIO_HEIGHT, .img = mario };
  Sprite flagS  = { .row = (HEIGHT - FLAG_HEIGHT) / 2, .col = WIDTH - FLAG_WIDTH,
                    .w = FLAG_WIDTH, .h = FLAG_HEIGHT, .img = flag };
#if USE_BOWSER
  Sprite bowserS = { .row = (HEIGHT - BOWSER_HEIGHT) / 2, .col = (WIDTH - BOWSER_WIDTH) / 2,
                     .w = BOWSER_WIDTH, .h = BOWSER_HEIGHT, .img = bowser };
#endif

  int time = 0;
  char hud[64];

  while (1) {
    currentButtons = BUTTONS;

    // Wait for VBlank before drawing the whole frame.
    waitForVBlank();

    switch (state) {
      case START:
        drawFullScreenImageDMA(mariostart);
        drawCenteredString(110, 80, 80, 80, "Press START", WHITE);
        if (KEY_JUST_PRESSED(BUTTON_START, currentButtons, previousButtons)) {
          vBlankCounter = 0;
          marioS.row = HEIGHT - MARIO_HEIGHT;
          marioS.col = 0;
          state = PLAY;
        }
        break;

      case PLAY: {
        // 0) Background
        fillScreenDMA(SKY);

        // 1) HUD
        time = vBlankCounter / 30;
        drawRectDMA(0, 0, WIDTH, 10, SKY);
        snprintf(hud, sizeof(hud), "Time: %d", time);
        drawString(0, 0, hud, WHITE);

        // 2) Movement
        int speed = 1;
        if (KEY_DOWN(BUTTON_RIGHT, currentButtons)) marioS.col += speed;
        if (KEY_DOWN(BUTTON_LEFT,  currentButtons)) marioS.col -= speed;
        if (KEY_DOWN(BUTTON_DOWN,  currentButtons)) marioS.row += speed;
        if (KEY_DOWN(BUTTON_UP,    currentButtons)) marioS.row -= speed;

        // Clamp
        if (marioS.col < 0) marioS.col = 0;
        if (marioS.row < 0) marioS.row = 0;
        if (marioS.col > WIDTH  - marioS.w) marioS.col = WIDTH  - marioS.w;
        if (marioS.row > HEIGHT - marioS.h) marioS.row = HEIGHT - marioS.h;

        // 3) Draw world (DMA chroma, fast)
        drawSprite(&flagS);
#if USE_BOWSER
        drawSprite(&bowserS);
#endif
        drawSprite(&marioS); // draw hero last

        // Collisions
#if USE_BOWSER
        if (intersects(&marioS, &bowserS)) { state = OVER; break; }
#endif
        if (intersects(&marioS, &flagS)) { state = CLEAR; break; }

        // Reset
        if (KEY_JUST_PRESSED(BUTTON_SELECT, currentButtons, previousButtons)) {
          state = START;
          vBlankCounter = 0;
        }
        break;
      }

      case OVER:
        fillScreenDMA(WHITE);
        drawCenteredString(60, 0, WIDTH, 16, "GAME OVER", RED);
        drawCenteredString(90, 0, WIDTH, 16, "Press START to retry", BLACK);
        if (KEY_JUST_PRESSED(BUTTON_START, currentButtons, previousButtons)) {
          vBlankCounter = 0; state = START;
        }
        if (KEY_JUST_PRESSED(BUTTON_SELECT, currentButtons, previousButtons)) {
          vBlankCounter = 0; state = START;
        }
        break;

      case CLEAR:
        drawFullScreenImageDMA(courseclear);
        drawCenteredString(110, 80, 80, 80, "Press START", BLACK);
        if (KEY_JUST_PRESSED(BUTTON_START, currentButtons, previousButtons)) {
          vBlankCounter = 0; state = START;
        }
        if (KEY_JUST_PRESSED(BUTTON_SELECT, currentButtons, previousButtons)) {
          vBlankCounter = 0; state = START;
        }
        break;
    }

    previousButtons = currentButtons;
  }
  return 0;
}
