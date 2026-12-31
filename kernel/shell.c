#include "shell.h"
#include "drivers.h"
#include "elf64.h"

#define MAX_APP_IMAGE (128U * 1024U)
#define MAX_APP_ARENA (256U * 1024U)
#define MAX_ARGS 16

static uint8_t g_app_image[MAX_APP_IMAGE];
static uint8_t g_app_arena[MAX_APP_ARENA] __attribute__((aligned(4096)));

static int str_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}
static int str_eq(const char *a, const char *b) {
    while (*a && *b && *a == *b) { a++; b++; }
    return *a == '\0' && *b == '\0';
}

static char to_up(char c) {
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    return c;
}

static void build_bin_path(const char *cwd, const char *cmd, char out[128], int mode) {
    int p = 0;
    if (cmd[0] == '/') {
        int has_dot = 0;
        for (int i = 0; cmd[i] && p < 120; i++) {
            if (cmd[i] == '.') has_dot = 1;
            out[p++] = to_up(cmd[i]);
        }
        if (!has_dot && p < 122) {
            out[p++] = '.';
            out[p++] = 'E';
            out[p++] = 'L';
            out[p++] = 'F';
        }
        out[p] = '\0';
        return;
    }
    if (mode == 0) {
        const char *pfx = "/PROGRAMS/";
        while (*pfx && p < 120) out[p++] = *pfx++;
    } else if (mode == 1) {
        out[p++] = '/';
    } else {
        int i = 0;
        while (cwd[i] && p < 110) out[p++] = cwd[i++];
        if (p > 0 && out[p - 1] != '/') out[p++] = '/';
    }
    int has_dot = 0;
    for (int i = 0; cmd[i] && p < 120; i++) {
        if (cmd[i] == '.') has_dot = 1;
        out[p++] = to_up(cmd[i]);
    }
    if (!has_dot && p < 122) {
        out[p++] = '.';
        out[p++] = 'E';
        out[p++] = 'L';
        out[p++] = 'F';
    }
    out[p] = '\0';
}

static int parse_args(char *line, char *argv[MAX_ARGS]) {
    int argc = 0;
    char *p = line;
    while (*p && argc < MAX_ARGS) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        if (*p) *p++ = '\0';
    }
    return argc;
}

static int try_exec(const exo_abi_t *abi, const char *path, int argc, char **argv) {
    uint32_t read_bytes = 0;
    if (abi->fat_read(path, g_app_image, MAX_APP_IMAGE, &read_bytes) != 0) {
        return -100;
    }
    return elf64_exec(g_app_image, read_bytes, g_app_arena, MAX_APP_ARENA, abi, argc, argv);
}

void shell_run(const exo_abi_t *abi) {
    char line[256];
    char *argv[MAX_ARGS];
    char path[128];

    drv_set_color(COLOR_PINK, COLOR_BG);
    drv_puts("Lolipop Exokernel OS x86_64\n");
    drv_set_color(COLOR_MUTED, COLOR_BG);
    drv_puts("capability core | ELF64 exec shell | FAT32\n\n");

    for (;;) {
        drv_set_color(COLOR_CYAN, COLOR_BG);
        drv_puts("lolipop");
        drv_set_color(COLOR_MUTED, COLOR_BG);
        drv_puts("=");
        drv_set_color(COLOR_GREEN, COLOR_BG);
        drv_puts(abi->get_cwd());
        drv_set_color(COLOR_PINK, COLOR_BG);
        drv_puts(" % ");
        drv_set_color(COLOR_FG, COLOR_BG);

        int n = drv_readline(line, sizeof(line));
        if (n <= 0) continue;

        int argc = parse_args(line, argv);
        if (argc == 0) continue;

        int rc = -100;
        for (int mode = 0; mode < 3; mode++) {
            build_bin_path(abi->get_cwd(), argv[0], path, mode);
            rc = try_exec(abi, path, argc, argv);
            if (rc != -100) break;
        }

        if (rc == -100) {
            drv_set_color(COLOR_RED, COLOR_BG);
            drv_puts("exec fail: binary not found: ");
            drv_puts(argv[0]);
            drv_putc('\n');
            drv_set_color(COLOR_FG, COLOR_BG);
        } else if (rc < 0) {
            drv_set_color(COLOR_RED, COLOR_BG);
            drv_puts("elf64 error: ");
            drv_put_dec((uint64_t)(-rc));
            drv_putc('\n');
            drv_set_color(COLOR_FG, COLOR_BG);
        }
        (void)str_len;
    }
}
