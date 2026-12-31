#include "crt.h"

static int is_cmd(const char *line, const char *cmd) {
    while (*line && *cmd) {
        if (*line != *cmd) return 0;
        line++;
        cmd++;
    }
    return (*line == '\0' && *cmd == '\0');
}

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    if (argc < 2) {
        abi->set_color(C_RED, C_BG);
        abi->puts("usage: edit <file>\n");
        abi->set_color(C_FG, C_BG);
        return 1;
    }
    abi->set_color(C_PINK, C_BG);
    abi->puts("edit: ");
    abi->set_color(C_FG, C_BG);
    abi->puts(argv[1]);
    abi->set_color(C_MUTED, C_BG);
    abi->puts("  (:wq save, :q quit)\n");
    abi->set_color(C_FG, C_BG);

    uint8_t data[4096];
    uint32_t pos = 0;
    char line[256];
    for (;;) {
        abi->set_color(C_CYAN, C_BG);
        abi->puts("| ");
        abi->set_color(C_FG, C_BG);
        int n = abi->readline(line, sizeof(line));
        if (is_cmd(line, ":q")) {
            return 0;
        }
        if (is_cmd(line, ":wq")) {
            if (abi->fat_write(argv[1], data, pos, 0) != 0) {
                abi->set_color(C_RED, C_BG);
                abi->puts("edit: save failed\n");
                abi->set_color(C_FG, C_BG);
                return 2;
            }
            abi->set_color(C_GREEN, C_BG);
            abi->puts("saved\n");
            abi->set_color(C_FG, C_BG);
            return 0;
        }
        for (int i = 0; i < n && pos < sizeof(data) - 2U; i++) {
            data[pos++] = (uint8_t)line[i];
        }
        if (pos < sizeof(data) - 1U) data[pos++] = '\n';
    }
}
