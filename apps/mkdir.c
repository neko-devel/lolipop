#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    if (argc < 2) {
        abi->set_color(C_RED, C_BG);
        abi->puts("usage: mkdir <dir>\n");
        abi->set_color(C_FG, C_BG);
        return 1;
    }
    if (abi->fat_mkdir(argv[1]) != 0) {
        abi->set_color(C_RED, C_BG);
        abi->puts("mkdir: failed ");
        abi->puts(argv[1]);
        abi->putc('\n');
        abi->set_color(C_FG, C_BG);
        return 2;
    }
    return 0;
}
