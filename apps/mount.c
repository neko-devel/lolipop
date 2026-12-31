#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    uint32_t disk = (argc > 1) ? app_parse_u32(argv[1]) : 0U;
    uint32_t part = (argc > 2) ? app_parse_u32(argv[2]) : 0U;
    int rc = abi->fat_mount(disk, part);
    if (rc == 0) {
        abi->set_color(C_GREEN, C_BG);
        abi->puts("mounted FAT32 disk");
        app_put_dec(abi, disk);
        abi->putc('p');
        app_put_dec(abi, part);
        abi->putc('\n');
    } else {
        abi->set_color(C_RED, C_BG);
        abi->puts("mount failed (rc=");
        app_put_dec(abi, (uint64_t)(-rc));
        abi->puts(")\n");
    }
    abi->set_color(C_FG, C_BG);
    return rc;
}
