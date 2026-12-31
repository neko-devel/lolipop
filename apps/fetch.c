#include "crt.h"

static void put_dec2(const exo_abi_t *abi, uint64_t v) {
    if (v < 10ULL) abi->putc('0');
    app_put_dec(abi, v);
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

    /* Фреймбуфер GOP (если инициализирован) */
    uint64_t fb_bytes = 0;
    if (abi->get_fb && abi->get_fb() != NULL) {
        uint64_t ppsl = (uint64_t)abi->get_ppsl();
        if (ppsl == 0) ppsl = (uint64_t)abi->get_width();
        fb_bytes = ppsl * (uint64_t)abi->get_height() * 4ULL;
    }

    /* Статические пулы/арены ядра: untyped_pool (512K) + pty_img (128K) + pty_arena (256K) + stack (16K) */
    uint64_t kernel_static_bytes = (512ULL + 128ULL + 256ULL + 16ULL) * 1024ULL;
    uint64_t real_used_bytes = ut_used + fb_bytes + kernel_static_bytes;
    uint64_t real_used_kb = real_used_bytes / 1024ULL;
    uint64_t real_used_mb = real_used_kb / 1024ULL;

    abi->set_color(C_PINK, C_BG);
    abi->puts("     .-------.      ");
    abi->set_color(C_CYAN, C_BG);
    abi->puts("OS: ");
    abi->set_color(C_FG, C_BG);
    abi->puts("Lolipop Exokernel x86_64 (UEFI)\n");

    abi->set_color(C_PINK, C_BG);
    abi->puts("   .'  (@)    '.    ");
    abi->set_color(C_CYAN, C_BG);
    abi->puts("Kernel: ");
    abi->set_color(C_FG, C_BG);
    abi->puts("Lolipop Kernel 1.0\n");

    abi->set_color(C_PINK, C_BG);
    abi->puts("  /  /\\   /\\    \\   ");
    abi->set_color(C_CYAN, C_BG);
    abi->puts("CPU: ");
    abi->set_color(C_FG, C_BG);
    abi->puts(cpu);
    abi->putc('\n');

    abi->set_color(C_PINK, C_BG);
    abi->puts("  |  \\_/ \\_/    |   ");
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
    abi->puts(" KiB)\n");

    abi->set_color(C_PINK, C_BG);
    abi->puts("  \\   lolipop   /   ");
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
    abi->putc('\n');

    abi->set_color(C_PINK, C_BG);
    abi->puts("   '.         .'    ");
    abi->set_color(C_CYAN, C_BG);
    abi->puts("Caps: ");
    abi->set_color(C_FG, C_BG);
    app_put_dec(abi, (uint64_t)abi->cap_count());
    abi->puts(" / 256 | Inv: ");
    if (abi->exo_verify()) {
        abi->set_color(C_GREEN, C_BG);
        abi->puts("OK\n");
    } else {
        abi->set_color(C_RED, C_BG);
        abi->puts("FAIL\n");
    }

    abi->set_color(C_PINK, C_BG);
    abi->puts("     '-------'      ");
    abi->set_color(C_CYAN, C_BG);
    abi->puts("FAT32: ");
    abi->set_color(C_FG, C_BG);
    abi->puts(abi->fat_is_mounted() ? "mounted" : "boot-sfs");
    abi->puts(" | Disks: ");
    app_put_dec(abi, (uint64_t)abi->disk_count());
    abi->putc('\n');

    abi->set_color(C_YELLOW, C_BG);
    abi->puts("        | |         ");
    abi->set_color(C_CYAN, C_BG);

    abi->set_color(C_YELLOW, C_BG);
    abi->puts("        | |         ");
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
    abi->putc('\n');

    abi->set_color(C_FG, C_BG);
    return 0;
}
