#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    const char *target = (argc > 1) ? argv[1] : "/";
    if (abi->set_cwd(target) != 0) {
        abi->set_color(C_RED, C_BG);
        abi->puts("cd: invalid path\n");
        abi->set_color(C_FG, C_BG);
        return 1;
    }
    return 0;
}
