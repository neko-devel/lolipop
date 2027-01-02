#include "drivers.h"
#include "font8x16.h"
#define MAX_CON_COLS 256U
#define MAX_CON_ROWS 128U

static char g_shadow_ch[MAX_CON_ROWS][MAX_CON_COLS];
static uint32_t g_shadow_fg[MAX_CON_ROWS][MAX_CON_COLS];
static uint32_t g_shadow_bg[MAX_CON_ROWS][MAX_CON_COLS];
static EFI_SYSTEM_TABLE *g_st = NULL;
static gop_console_t g_con;

#define CELL_W 18U
#define CELL_H 32U

static void con_draw_cell(uint32_t col, uint32_t row, char ch, uint32_t fg, uint32_t bg) {
    if (!g_con.active || col >= g_con.cols || row >= g_con.rows) return;
    uint8_t c = (uint8_t)ch;
    if (c < 32 || c > 126) c = ' ';
    const uint8_t *glyph = font8x16_basic[c - 32];
    uint32_t px = col * CELL_W;
    uint32_t py = row * CELL_H;
    for (uint32_t y = 0; y < 16U; y++) {
        uint8_t bits = glyph[y];
        uint32_t *line0 = g_con.fb + (py + y * 2) * g_con.ppsl + px;
        uint32_t *line1 = line0 + g_con.ppsl;
        for (uint32_t x = 0; x < 8U; x++) {
            uint32_t col_px = (bits & (1U << x)) ? fg : bg;
            line0[x * 2] = col_px;
            line0[x * 2 + 1] = col_px;
            line1[x * 2] = col_px;
            line1[x * 2 + 1] = col_px;
        }
        line0[16] = bg; line0[17] = bg;
        line1[16] = bg; line1[17] = bg;
    }
}
// void drv_set_tty_redirect(int en) { g_tty_redirect = en; }
static void con_scroll(void) {
    if (!g_con.active) return;

    uint32_t rows = g_con.rows;
    uint32_t cols = g_con.cols;
    if (rows > MAX_CON_ROWS) rows = MAX_CON_ROWS;
    if (cols > MAX_CON_COLS) cols = MAX_CON_COLS;

    for (uint32_t y = 0; y < rows - 1U; y++) {
        for (uint32_t x = 0; x < cols; x++) {
            char next_ch = g_shadow_ch[y + 1U][x];
            uint32_t next_fg = g_shadow_fg[y + 1U][x];
            uint32_t next_bg = g_shadow_bg[y + 1U][x];

            if (g_shadow_ch[y][x] != next_ch ||
                g_shadow_fg[y][x] != next_fg ||
                g_shadow_bg[y][x] != next_bg) {
                g_shadow_ch[y][x] = next_ch;
                g_shadow_fg[y][x] = next_fg;
                g_shadow_bg[y][x] = next_bg;
                con_draw_cell(x, y, next_ch, next_fg, next_bg);
            }
        }
    }

    uint32_t last = rows - 1U;
    for (uint32_t x = 0; x < cols; x++) {
        if (g_shadow_ch[last][x] != ' ' ||
            g_shadow_fg[last][x] != g_con.fg ||
            g_shadow_bg[last][x] != g_con.bg) {
            g_shadow_ch[last][x] = ' ';
            g_shadow_fg[last][x] = g_con.fg;
            g_shadow_bg[last][x] = g_con.bg;
            con_draw_cell(x, last, ' ', g_con.fg, g_con.bg);
        }
    }
}
void drv_init(EFI_SYSTEM_TABLE *st, EFI_GRAPHICS_OUTPUT_PROTOCOL *gop) {
    g_st = st;
    g_con.active = 0;
    g_con.fg = COLOR_FG;
    g_con.bg = COLOR_BG;
    g_con.cx = 0;
    g_con.cy = 0;
    if (gop && gop->Mode && gop->Mode->Info && gop->Mode->FrameBufferBase &&
        gop->Mode->Info->PixelFormat != PixelBltOnly) {
        g_con.fb = (uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase;
        g_con.width = gop->Mode->Info->HorizontalResolution;
        g_con.height = gop->Mode->Info->VerticalResolution;
        g_con.ppsl = gop->Mode->Info->PixelsPerScanLine;
        g_con.cols = g_con.width / CELL_W;
        g_con.rows = g_con.height / CELL_H;
        g_con.active = (g_con.cols > 0 && g_con.rows > 0 && g_con.ppsl >= g_con.width);
    }
    drv_clear();
}

void drv_clear(void) {
    if (g_con.active) {
        for (uint32_t y = 0; y < g_con.height; y++) {
            uint32_t *dst = g_con.fb + y * g_con.ppsl;
            for (uint32_t x = 0; x < g_con.width; x++) {
                dst[x] = g_con.bg;
            }
        }
        for (uint32_t y = 0; y < MAX_CON_ROWS; y++) {
            for (uint32_t x = 0; x < MAX_CON_COLS; x++) {
                g_shadow_ch[y][x] = ' ';
                g_shadow_fg[y][x] = g_con.fg;
                g_shadow_bg[y][x] = g_con.bg;
            }
        }
        g_con.cx = 0;
        g_con.cy = 0;
    } else if (g_st && g_st->ConOut) {
        g_st->ConOut->ClearScreen(g_st->ConOut);
    }
}

void drv_set_color(uint32_t fg, uint32_t bg) {
    g_con.fg = fg;
    g_con.bg = bg;
}

void drv_putc(char c) {
    if (g_con.active) {
        if (c == '\r') {
            g_con.cx = 0;
            return;
        }
        if (c == '\n') {
            g_con.cx = 0;
            g_con.cy++;
            if (g_con.cy >= g_con.rows) {
                con_scroll();
                g_con.cy = g_con.rows - 1U;
            }
            return;
        }
        if (c == '\b') {
            if (g_con.cx > 0) {
                g_con.cx--;
                con_draw_cell(g_con.cx, g_con.cy, ' ', g_con.fg, g_con.bg);
            }
            return;
        }
        con_draw_cell(g_con.cx, g_con.cy, c, g_con.fg, g_con.bg);
        g_con.cx++;
if (g_con.cy < MAX_CON_ROWS && g_con.cx < MAX_CON_COLS) {
    g_shadow_ch[g_con.cy][g_con.cx] = c;
    g_shadow_fg[g_con.cy][g_con.cx] = g_con.fg;
    g_shadow_bg[g_con.cy][g_con.cx] = g_con.bg;
}
        if (g_con.cx >= g_con.cols) {
            g_con.cx = 0;
            g_con.cy++;
            if (g_con.cy >= g_con.rows) {
                con_scroll();
                g_con.cy = g_con.rows - 1U;
            }
        }
    } else if (g_st && g_st->ConOut) {
        CHAR16 u[3];
        if (c == '\n') {
            u[0] = '\r';
            u[1] = '\n';
            u[2] = 0;
        } else {
            u[0] = (CHAR16)(uint8_t)c;
            u[1] = 0;
        }
        g_st->ConOut->OutputString(g_st->ConOut, u);
    }
}

void drv_puts(const char *s) {
    if (!s) return;
    while (*s) {
        drv_putc(*s++);
    }
}

void drv_put_dec(uint64_t v) {
    char buf[24];
    int i = 0;
    if (v == 0) {
        drv_putc('0');
        return;
    }
    while (v > 0 && i < 23) {
        buf[i++] = (char)('0' + (v % 10ULL));
        v /= 10ULL;
    }
    while (i > 0) drv_putc(buf[--i]);
}

void drv_put_hex(uint64_t v, int digits) {
    static const char hex[] = "0123456789ABCDEF";
    for (int i = (digits - 1) * 4; i >= 0; i -= 4) {
        drv_putc(hex[(v >> i) & 0xFULL]);
    }
}

uint32_t drv_get_width(void) {
    return g_con.active ? g_con.width : 0U;
}

uint32_t drv_get_height(void) {
    return g_con.active ? g_con.height : 0U;
}

uint32_t drv_get_ppsl(void) {
    return g_con.active ? g_con.ppsl : 0U;
}

uint32_t *drv_get_fb(void) {
    return g_con.active ? g_con.fb : NULL;
}

uint32_t drv_get_cols(void) {
    return g_con.active ? g_con.cols : 80U;
}

uint32_t drv_get_rows(void) {
    return g_con.active ? g_con.rows : 25U;
}

void drv_set_cursor(uint32_t col, uint32_t row) {
    if (col < g_con.cols) g_con.cx = col;
    if (row < g_con.rows) g_con.cy = row;
    if (!g_con.active && g_st && g_st->ConOut && g_st->ConOut->SetCursorPosition) {
        g_st->ConOut->SetCursorPosition(g_st->ConOut, col, row);
    }
}

void drv_stall_ms(uint32_t ms) {
    if (g_st && g_st->BootServices && g_st->BootServices->Stall) {
        g_st->BootServices->Stall((uint64_t)ms * 1000ULL);
    }
}

static uint8_t ascii_to_hid_usage(char c) {
    if (c >= 'a' && c <= 'z') return (uint8_t)(0x04 + (c - 'a'));
    if (c >= 'A' && c <= 'Z') return (uint8_t)(0x04 + (c - 'A'));
    if (c >= '1' && c <= '9') return (uint8_t)(0x1E + (c - '1'));
    if (c == '0') return 0x27;
    if (c == '\r' || c == '\n') return 0x28;
    if (c == '\b') return 0x2A;
    if (c == ' ') return 0x2C;
    return 0x00;
}

int drv_hid_poll(hid_key_event_t *ev) {
    if (!g_st || !g_st->ConIn || !ev) return 0;
    EFI_INPUT_KEY k;
    EFI_STATUS s = g_st->ConIn->ReadKeyStroke(g_st->ConIn, &k);
    if (EFI_ERROR(s)) return 0;
    char ch = (k.UnicodeChar < 128) ? (char)k.UnicodeChar : 0;
    ev->ascii = ch;
    ev->usage_id = ascii_to_hid_usage(ch);
    ev->pressed = 1;
    return 1;
}

int drv_poll_key(uint16_t *scan, char *ascii) {
    if (!g_st || !g_st->ConIn) return 0;
    EFI_INPUT_KEY k;
    EFI_STATUS s = g_st->ConIn->ReadKeyStroke(g_st->ConIn, &k);
    if (EFI_ERROR(s)) return 0;
    if (scan) *scan = k.ScanCode;
    if (ascii) *ascii = (k.UnicodeChar < 128) ? (char)k.UnicodeChar : 0;
    return 1;
}

char drv_getchar(void) {
    hid_key_event_t ev;
    for (;;) {
        if (drv_hid_poll(&ev) && ev.ascii != 0) {
            return ev.ascii;
        }
        if (g_st && g_st->BootServices && g_st->BootServices->WaitForEvent && g_st->ConIn) {
            uint64_t idx = 0;
            g_st->BootServices->WaitForEvent(1, &g_st->ConIn->WaitForKey, &idx);
        }
    }
}

int drv_readline(char *buf, int max_len) {
    int pos = 0;
    for (;;) {
        char c = drv_getchar();
        if (c == '\r' || c == '\n') {
            drv_putc('\n');
            buf[pos] = '\0';
            return pos;
        }
        if (c == '\b' || c == 0x7F) {
            if (pos > 0) {
                pos--;
                drv_putc('\b');
            }
            continue;
        }
        if (c >= 32 && c <= 126 && pos < max_len - 1) {
            buf[pos++] = c;
            drv_putc(c);
        }
    }
}
uint32_t *fb_ptr(void)    { return g_con.fb; }
uint32_t  fb_width(void)  { return g_con.width; }
uint32_t  fb_height(void) { return g_con.height; }
uint32_t  fb_ppsl(void)   { return g_con.ppsl; }
