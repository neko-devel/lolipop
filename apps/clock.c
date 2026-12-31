#include "crt.h"
#include <stdint.h>

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}
static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static uint8_t cmos_read(uint8_t reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static int bcd2bin(uint8_t v) {
    return (v & 0x0F) + ((v >> 4) * 10);
}

static int str_eq(const char *a, const char *b) {
    while (*a && *b && *a == *b) { a++; b++; }
    return *a == '\0' && *b == '\0';
}

static void print_2d(const exo_abi_t *abi, int v) {
    char buf[3];
    buf[0] = (char)('0' + (v / 10));
    buf[1] = (char)('0' + (v % 10));
    buf[2] = '\0';
    abi->puts(buf);
}

typedef struct {
    const char *name;
    int offset; /* смещение от UTC в часах */
} TZ;

static const TZ g_tz[] = {
    { "UTC",            0 },
    { "Europe/London",  0 },
    { "Europe/Berlin",  1 },
    { "Europe/Moscow",  3 },
    { "Asia/Almaty",    5 },
    { "Asia/Astana",    5 },
    { "Asia/Tashkent",  5 },
    { "Asia/Tokyo",     9 },
    { "America/New_York", -5 },
};

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    int offset = 0;
    const char *tz_name = "UTC";

    if (argc >= 2) {
        int found = 0;
        for (int i = 0; i < (int)(sizeof(g_tz) / sizeof(g_tz[0])); i++) {
            if (str_eq(argv[1], g_tz[i].name)) {
                offset = g_tz[i].offset;
                tz_name = g_tz[i].name;
                found = 1;
                break;
            }
        }
        if (!found) {
            abi->set_color(C_RED, C_BG);
            abi->puts("unknown tz: ");
            abi->puts(argv[1]);
            abi->puts("\n");
            abi->set_color(C_FG, C_BG);
            return 1;
        }
    }

    /* Ждем, пока RTC не обновляется */
    while (cmos_read(0x0A) & 0x80) {}

    uint8_t sec  = cmos_read(0x00);
    uint8_t min  = cmos_read(0x02);
    uint8_t hour = cmos_read(0x04);
    uint8_t regb = cmos_read(0x0B);

    if (!(regb & 0x04)) {
        sec  = (uint8_t)bcd2bin(sec);
        min  = (uint8_t)bcd2bin(min);
        hour = (uint8_t)bcd2bin(hour);
    }

    int h = (int)hour + offset;
    if (h >= 24) h -= 24;
    if (h < 0)   h += 24;

    abi->set_color(C_CYAN, C_BG);
    abi->puts(tz_name);
    abi->set_color(C_FG, C_BG);
    abi->puts(": ");
    print_2d(abi, h);
    abi->puts(":");
    print_2d(abi, (int)min);
    abi->puts(":");
    print_2d(abi, (int)sec);
    abi->puts("\n");

    return 0;
}
