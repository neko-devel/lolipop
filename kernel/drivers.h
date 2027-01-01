#ifndef LOLIPOP_DRIVERS_H
#define LOLIPOP_DRIVERS_H

#include "uefi.h"

#define COLOR_BG       0x001E1114
#define COLOR_FG       0x00E8C4CC
#define COLOR_PINK     0x00F29BB2
#define COLOR_CYAN     0x00D8A6B4
#define COLOR_GREEN    0x00C9A090
#define COLOR_YELLOW   0x00EBD0B0
#define COLOR_RED      0x00D95B66
#define COLOR_MUTED    0x008A646D
typedef struct {
    uint32_t *fb;
    uint32_t width;
    uint32_t height;
    uint32_t ppsl;
    uint32_t cols;
    uint32_t rows;
    uint32_t cx;
    uint32_t cy;
    uint32_t fg;
    uint32_t bg;
    int active;
} gop_console_t;

typedef struct {
    uint8_t usage_id;
    char ascii;
    uint8_t pressed;
} hid_key_event_t;

void drv_init(EFI_SYSTEM_TABLE *st, EFI_GRAPHICS_OUTPUT_PROTOCOL *gop);
void drv_clear(void);
void drv_set_color(uint32_t fg, uint32_t bg);
void drv_putc(char c);
void drv_puts(const char *s);
void drv_put_dec(uint64_t v);
void drv_put_hex(uint64_t v, int digits);
uint32_t drv_get_width(void);
uint32_t drv_get_height(void);
uint32_t drv_get_ppsl(void);
uint32_t *drv_get_fb(void);
uint32_t drv_get_cols(void);
uint32_t drv_get_rows(void);
void drv_set_cursor(uint32_t col, uint32_t row);
void drv_stall_ms(uint32_t ms);
int drv_hid_poll(hid_key_event_t *ev);
int drv_poll_key(uint16_t *scan, char *ascii);
char drv_getchar(void);
int drv_readline(char *buf, int max_len);

#endif
