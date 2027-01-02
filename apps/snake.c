#include "crt.h"

#define BOARD_W 32
#define BOARD_H 16
#define MAX_LEN 256
#define CELL_PX 16

static uint32_t g_rng = 0x12345678U;

static uint32_t rng_next(void) {
    g_rng = g_rng * 1664525U + 1013904223U;
    return g_rng;
}

static void delay_loop(volatile uint64_t ticks) {
    while (ticks--) {
        __asm__ volatile ("nop");
    }
}

static void fill_cell(uint32_t *fb, uint32_t ppsl, int ox, int oy, int cx, int cy, uint32_t color) {
    int px = ox + cx * CELL_PX;
    int py = oy + cy * CELL_PX;
    for (int y = 1; y < CELL_PX - 1; y++) {
        uint32_t *row = fb + (uint64_t)(py + y) * ppsl + (uint64_t)px;
        for (int x = 1; x < CELL_PX - 1; x++) {
            row[x] = color;
        }
    }
}

static void spawn_food(int *fx, int *fy, const int *sx, const int *sy, int len) {
    for (int tries = 0; tries < 500; tries++) {
        int x = 1 + (int)(rng_next() % (BOARD_W - 2));
        int y = 1 + (int)(rng_next() % (BOARD_H - 2));
        int hit = 0;
        for (int i = 0; i < len; i++) {
            if (sx[i] == x && sy[i] == y) {
                hit = 1;
                break;
            }
        }
        if (!hit) {
            *fx = x;
            *fy = y;
            return;
        }
    }
    *fx = 2;
    *fy = 2;
}

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;

    uint32_t *fb = abi->get_fb();
    if (!fb) return 1;

    uint32_t ppsl = abi->get_ppsl();
    if (ppsl == 0) ppsl = abi->get_width();

    int ox = ((int)abi->get_width() - BOARD_W * CELL_PX) / 2;
    int oy = ((int)abi->get_height() - BOARD_H * CELL_PX) / 2;
    if (ox < 0) ox = 0;
    if (oy < 0) oy = 0;

    uint16_t y;
    uint8_t mo, d, h, mi, s;
    abi->get_rtc(&y, &mo, &d, &h, &mi, &s);
    g_rng ^= ((uint32_t)s << 16) ^ ((uint32_t)mi << 8) ^ (uint32_t)h;

    abi->clear();
    abi->set_color(C_PINK, C_BG);
    abi->puts("LOLIPOP SNAKE  |  WASD move, Q quit\n");

    for (int gy = 0; gy < BOARD_H; gy++) {
        for (int gx = 0; gx < BOARD_W; gx++) {
            if (gy == 0 || gy == BOARD_H - 1 || gx == 0 || gx == BOARD_W - 1) {
                fill_cell(fb, ppsl, ox, oy, gx, gy, C_MUTED);
            } else {
                fill_cell(fb, ppsl, ox, oy, gx, gy, C_BG);
            }
        }
    }

    int sx[MAX_LEN];
    int sy[MAX_LEN];
    int len = 3;
    sx[0] = BOARD_W / 2;     sy[0] = BOARD_H / 2;
    sx[1] = BOARD_W / 2 - 1; sy[1] = BOARD_H / 2;
    sx[2] = BOARD_W / 2 - 2; sy[2] = BOARD_H / 2;

    for (int i = 0; i < len; i++) {
        fill_cell(fb, ppsl, ox, oy, sx[i], sy[i], i == 0 ? C_YELLOW : C_PINK);
    }

    int dx = 1;
    int dy = 0;
    int fx = 5;
    int fy = 5;
    int score = 0;
    int game_over = 0;

    spawn_food(&fx, &fy, sx, sy, len);
    fill_cell(fb, ppsl, ox, oy, fx, fy, C_RED);

    while (!game_over) {
        for (int step = 0; step < 25; step++) {
            uint16_t scan = 0;
            char c = 0;
            if (abi->poll_key && abi->poll_key(&scan, &c)) {
                if (c == 'q' || c == 'Q') {
                    abi->clear();
                    abi->set_color(C_FG, C_BG);
                    return 0;
                } else if (((c == 'w' || c == 'W') || scan == 0x01) && dy != 1) {
                    dx = 0; dy = -1;
                } else if (((c == 's' || c == 'S') || scan == 0x02) && dy != -1) {
                    dx = 0; dy = 1;
                } else if (((c == 'a' || c == 'A') || scan == 0x04) && dx != 1) {
                    dx = -1; dy = 0;
                } else if (((c == 'd' || c == 'D') || scan == 0x03) && dx != -1) {
                    dx = 1; dy = 0;
                }
            }
            delay_loop(14000000ULL);
        }

        int nx = sx[0] + dx;
        int ny = sy[0] + dy;

        if (nx <= 0 || nx >= BOARD_W - 1 || ny <= 0 || ny >= BOARD_H - 1) {
            game_over = 1;
            break;
        }

        for (int i = 0; i < len; i++) {
            if (sx[i] == nx && sy[i] == ny) {
                game_over = 1;
                break;
            }
        }
        if (game_over) break;

        int ate = (nx == fx && ny == fy);
        int old_tx = sx[len - 1];
        int old_ty = sy[len - 1];

        if (ate && len < MAX_LEN) {
            len++;
            score++;
        } else {
            fill_cell(fb, ppsl, ox, oy, old_tx, old_ty, C_BG);
        }

        fill_cell(fb, ppsl, ox, oy, sx[0], sy[0], C_PINK);

        for (int i = len - 1; i > 0; i--) {
            sx[i] = sx[i - 1];
            sy[i] = sy[i - 1];
        }
        sx[0] = nx;
        sy[0] = ny;

        fill_cell(fb, ppsl, ox, oy, sx[0], sy[0], C_YELLOW);

        if (ate) {
            spawn_food(&fx, &fy, sx, sy, len);
            fill_cell(fb, ppsl, ox, oy, fx, fy, C_RED);
        }
    }

    abi->set_color(C_RED, C_BG);
    abi->puts("GAME OVER! score: ");
    app_put_dec(abi, (uint64_t)score);
    abi->puts("  (press any key)\n");
    abi->set_color(C_FG, C_BG);
    if (abi->getchar) abi->getchar();
    abi->clear();
    return 0;
}
