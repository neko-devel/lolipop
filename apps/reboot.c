#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;
    abi->puts("Rebooting...\n");
    if (abi->reboot) abi->reboot();
    return 0;
}
