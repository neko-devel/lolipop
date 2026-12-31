#include "crt.h"

static int str_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (*a != *b) return 0;
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    int redir_idx = -1;
    int append = 0;
    for (int i = 1; i < argc; i++) {
        if (str_eq(argv[i], ">>")) {
            redir_idx = i;
            append = 1;
            break;
        }
        if (str_eq(argv[i], ">")) {
            redir_idx = i;
            append = 0;
            break;
        }
    }

    char buf[1024];
    uint32_t p = 0;
    int end = (redir_idx >= 0) ? redir_idx : argc;
    for (int i = 1; i < end; i++) {
        if (i > 1 && p < sizeof(buf) - 2U) buf[p++] = ' ';
        const char *s = argv[i];
        while (*s && p < sizeof(buf) - 2U) buf[p++] = *s++;
    }
    buf[p++] = '\n';
    buf[p] = '\0';

    if (redir_idx >= 0) {
        if (redir_idx + 1 >= argc) {
            abi->set_color(C_RED, C_BG);
            abi->puts("echo: missing file\n");
            abi->set_color(C_FG, C_BG);
            return 1;
        }
        if (abi->fat_write(argv[redir_idx + 1], (const uint8_t *)buf, p, append) != 0) {
            abi->set_color(C_RED, C_BG);
            abi->puts("echo: write failed\n");
            abi->set_color(C_FG, C_BG);
            return 2;
        }
        return 0;
    }

    abi->puts(buf);
    return 0;
}
