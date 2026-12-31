#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;
    abi->set_color(C_CYAN, C_BG);
    abi->puts("Active caps: ");
    abi->set_color(C_FG, C_BG);
    app_put_dec(abi, (uint64_t)abi->cap_count());
    abi->puts(" / 256\n");

    abi->set_color(C_CYAN, C_BG);
    abi->puts("Untyped used: ");
    abi->set_color(C_FG, C_BG);
    app_put_dec(abi, abi->untyped_used());
    abi->puts(" / ");
    app_put_dec(abi, abi->untyped_total());
    abi->puts(" B\n");

    abi->set_color(C_CYAN, C_BG);
    abi->puts("Invariant check: ");
    if (abi->exo_verify()) {
        abi->set_color(C_GREEN, C_BG);
        abi->puts("OK (mathematically valid)\n");
    } else {
        abi->set_color(C_RED, C_BG);
        abi->puts("VIOLATION\n");
    }
    abi->set_color(C_FG, C_BG);
    return 0;
}
