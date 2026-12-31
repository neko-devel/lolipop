#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;
    abi->puts(abi->get_cwd());
    abi->putc('\n');
    return 0;
}
