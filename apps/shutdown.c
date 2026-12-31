#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;
    abi->puts("Shutting down...\n");
    if (abi->shutdown) abi->shutdown();
    return 0;
}
