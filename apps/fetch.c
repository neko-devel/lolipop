#include "crt.h"

static const char *ASCII_ART =
    "   .-------------.   \n"
    "  /               \\  \n"
    "  |     wine      |  \n"
    "  |               |  \n"
    "  |  ___________  |  \n"
    "  | |           | |  \n"
    "  | |           | |  \n"
    "   \\ \\_________/ /   \n"
    "    \\           /    \n"
    "     '-.     .-'     \n"
    "        |   |        \n"
    "        |   |        \n"
    "        |   |        \n"
    "        |   |        \n"
    "       _|   |_       \n"
    "    .-'       '-.    \n"
    "   (=============)   \n"
    "    '-----------'    \n";
static int str_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

static int get_art_line(const char *art, int target, char *out, int max_len) {
    int line = 0;
    int i = 0;
    while (art[i] && line < target) {
        if (art[i] == '\n') line++;
        i++;
    }
    if (line != target || !art[i]) {
        out[0] = '\0';
        return 0;
    }
    int p = 0;
    while (art[i] && art[i] != '\n' && p < max_len - 1) {
        out[p++] = art[i++];
    }
    out[p] = '\0';
    return 1;
}

static int count_art_lines(const char *art) {
    int lines = 0;
    int has_char = 0;
    for (int i = 0; art[i]; i++) {
        if (art[i] == '\n') {
            lines++;
            has_char = 0;
        } else {
            has_char = 1;
        }
    }
    if (has_char) lines++;
    return lines;
}

static int get_art_width(const char *art) {
    int max_w = 0;
    int cur = 0;
    for (int i = 0; art[i]; i++) {
        if (art[i] == '\n') {
            if (cur > max_w) max_w = cur;
            cur = 0;
        } else {
            cur++;
        }
    }
    if (cur > max_w) max_w = cur;
    return max_w;
}

static void print_spaces(const exo_abi_t *abi, int n) {
    for (int i = 0; i < n; i++) abi->putc(' ');
}

static void put_dec2(const exo_abi_t *abi, uint64_t v) {
    if (v < 10ULL) abi->putc('0');
    app_put_dec(abi, v);
}

static void print_info_line(const exo_abi_t *abi, int idx, const char *cpu,
                            uint64_t real_used_mb, uint64_t real_used_kb,
                            uint64_t total_mb, uint64_t fb_bytes,
                            uint64_t ut_used, uint64_t ut_total,
                            uint16_t y, uint8_t mo, uint8_t d,
                            uint8_t h, uint8_t mi, uint8_t s) {
    switch (idx) {
        case 0:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("OS: ");
            abi->set_color(C_FG, C_BG);
            abi->puts("Lolipop Exokernel x86_64 (UEFI)");
            break;
        case 1:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("Kernel: ");
            abi->set_color(C_FG, C_BG);
            abi->puts("Lolipop Kernel 1.0");
            break;
        case 2:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("CPU: ");
            abi->set_color(C_FG, C_BG);
            abi->puts(cpu);
            break;
        case 3:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("RAM: ");
            abi->set_color(C_FG, C_BG);
            if (real_used_mb > 0) {
                app_put_dec(abi, real_used_mb);
                abi->puts(" MiB / ");
            } else {
                app_put_dec(abi, real_used_kb);
                abi->puts(" KiB / ");
            }
            app_put_dec(abi, total_mb);
            abi->puts(" MiB (FB: ");
            app_put_dec(abi, fb_bytes / 1024ULL);
            abi->puts(" KiB)");
            break;
        case 4:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("Untyped: ");
            abi->set_color(C_FG, C_BG);
            app_put_dec(abi, ut_used / 1024ULL);
            abi->putc('/');
            app_put_dec(abi, ut_total / 1024ULL);
            abi->puts(" KiB | GOP: ");
            app_put_dec(abi, abi->get_width());
            abi->putc('x');
            app_put_dec(abi, abi->get_height());
            break;
        case 5:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("Caps: ");
            abi->set_color(C_FG, C_BG);
            app_put_dec(abi, (uint64_t)abi->cap_count());
            abi->puts(" / 256 | Inv: ");
            if (abi->exo_verify()) {
                abi->set_color(C_GREEN, C_BG);
                abi->puts("OK");
            } else {
                abi->set_color(C_RED, C_BG);
                abi->puts("FAIL");
            }
            break;
        case 6:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("FAT32: ");
            abi->set_color(C_FG, C_BG);
            abi->puts(abi->fat_is_mounted() ? "mounted" : "boot-sfs");
            abi->puts(" | Disks: ");
            app_put_dec(abi, (uint64_t)abi->disk_count());
            break;
        case 7:
            abi->set_color(C_CYAN, C_BG);
            abi->puts("RTC: ");
            abi->set_color(C_FG, C_BG);
            app_put_dec(abi, y);
            abi->putc('-');
            put_dec2(abi, mo);
            abi->putc('-');
            put_dec2(abi, d);
            abi->putc(' ');
            put_dec2(abi, h);
            abi->putc(':');
            put_dec2(abi, mi);
            abi->putc(':');
            put_dec2(abi, s);
            break;
        default:
            break;
    }
}

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;

    char cpu[49];
    abi->get_cpuid_brand(cpu);
    uint16_t y;
    uint8_t mo, d, h, mi, s;
    abi->get_rtc(&y, &mo, &d, &h, &mi, &s);

    uint64_t total_mb = abi->get_mem_kb() / 1024ULL;
    uint64_t ut_used = abi->untyped_used();
    uint64_t ut_total = abi->untyped_total();

    uint64_t fb_bytes = 0;
    if (abi->get_fb && abi->get_fb() != NULL) {
        uint64_t ppsl = (uint64_t)abi->get_ppsl();
        if (ppsl == 0) ppsl = (uint64_t)abi->get_width();
        fb_bytes = ppsl * (uint64_t)abi->get_height() * 4ULL;
    }

    uint64_t kernel_static_bytes = (512ULL + 128ULL + 256ULL + 16ULL) * 1024ULL;
    uint64_t real_used_bytes = ut_used + fb_bytes + kernel_static_bytes;
    uint64_t real_used_kb = real_used_bytes / 1024ULL;
    uint64_t real_used_mb = real_used_kb / 1024ULL;

    int info_count = 8;
    int art_lines = count_art_lines(ASCII_ART);
    int art_width = get_art_width(ASCII_ART);
    int total = (art_lines > info_count) ? art_lines : info_count;
    int gap = 3;

    char buf[128];

    for (int i = 0; i < total; i++) {
        int has_art = get_art_line(ASCII_ART, i, buf, sizeof(buf));
        int len = has_art ? str_len(buf) : 0;

        abi->set_color(C_PINK, C_BG);
        if (has_art) abi->puts(buf);
        print_spaces(abi, (art_width - len) + gap);

        if (i < info_count) {
            print_info_line(abi, i, cpu, real_used_mb, real_used_kb,
                            total_mb, fb_bytes, ut_used, ut_total,
                            y, mo, d, h, mi, s);
        }
        abi->putc('\n');
    }

    abi->set_color(C_FG, C_BG);
    return 0;
}
