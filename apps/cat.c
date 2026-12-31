#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    if (argc < 2) {
        abi->set_color(C_RED, C_BG);
        abi->puts("usage: cat <path>\n");
        abi->set_color(C_FG, C_BG);
        return 1;
    }
    uint8_t buf[4096];
    uint32_t n = 0;
    if (abi->fat_read(argv[1], buf, sizeof(buf) - 1U, &n) != 0) {
        abi->set_color(C_RED, C_BG);
        abi->puts("cat: cannot read ");
        abi->puts(argv[1]);
        abi->putc('\n');
        abi->set_color(C_FG, C_BG);
        return 2;
    }
    for (uint32_t i = 0; i < n; i++) {
        abi->putc((char)buf[i]);
    }
    abi->putc('\n');
    return 0;
}
