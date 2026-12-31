#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : abi->get_cwd();
    if (!abi->fat_is_mounted()) {
        abi->set_color(C_RED, C_BG);
        abi->puts("fat32 not mounted\n");
        abi->set_color(C_FG, C_BG);
        return 1;
    }
    exo_dirent_t ents[64];
    int n = abi->fat_list(path, ents, 64);
    if (n < 0) {
        abi->set_color(C_RED, C_BG);
        abi->puts("cannot peek: ");
        abi->puts(path);
        abi->putc('\n');
        abi->set_color(C_FG, C_BG);
        return 2;
    }
    for (int i = 0; i < n; i++) {
        if (ents[i].attr & 0x10U) {
            abi->set_color(C_CYAN, C_BG);
            abi->puts("[DIR]  ");
        } else {
            abi->set_color(C_GREEN, C_BG);
            abi->puts("[FILE] ");
        }
        abi->set_color(C_FG, C_BG);
        abi->puts(ents[i].name);
        if (!(ents[i].attr & 0x10U)) {
            abi->set_color(C_MUTED, C_BG);
            abi->puts("  (");
            app_put_dec(abi, ents[i].size);
            abi->puts(" B)");
        }
        abi->putc('\n');
    }
    abi->set_color(C_FG, C_BG);
    return 0;
}
