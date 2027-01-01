#ifndef LOLIPOP_APP_CRT_H
#define LOLIPOP_APP_CRT_H

#include "../kernel/exo_abi.h"

#define C_BG     0x001E1114
#define C_FG     0x00E8C4CC
#define C_PINK   0x00F29BB2
#define C_CYAN   0x00D8A6B4
#define C_GREEN  0x00C9A090
#define C_YELLOW 0x00EBD0B0
#define C_RED    0x00D95B66
#define C_MUTED  0x008A646D

static inline void app_put_dec(const exo_abi_t *abi, uint64_t v) {
    char buf[24];
    int i = 0;
    if (v == 0) {
        abi->putc('0');
        return;
    }
    while (v > 0 && i < 23) {
        buf[i++] = (char)('0' + (v % 10ULL));
        v /= 10ULL;
    }
    while (i > 0) abi->putc(buf[--i]);
}

static inline void app_put_hex(const exo_abi_t *abi, uint64_t v, int digits) {
    static const char hex[] = "0123456789ABCDEF";
    for (int i = (digits - 1) * 4; i >= 0; i -= 4) {
        abi->putc(hex[(v >> i) & 0xFULL]);
    }
}

static inline uint32_t app_parse_u32(const char *s) {
    uint32_t v = 0;
    if (!s) return 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10U + (uint32_t)(*s - '0');
        s++;
    }
    return v;
}

#endif
