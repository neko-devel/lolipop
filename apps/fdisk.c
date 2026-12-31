#include "crt.h"

typedef struct __attribute__((packed)) {
    uint8_t status;
    uint8_t chs_first[3];
    uint8_t type;
    uint8_t chs_last[3];
    uint32_t lba_start;
    uint32_t sector_count;
} part_entry_t;

typedef struct __attribute__((packed)) {
    uint8_t boot[446];
    part_entry_t part[4];
    uint16_t sig;
} mbr_sector_t;

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;
    int ndisks = abi->disk_count();
    abi->set_color(C_CYAN, C_BG);
    abi->puts("Disks detected: ");
    abi->set_color(C_FG, C_BG);
    app_put_dec(abi, (uint64_t)ndisks);
    abi->putc('\n');

    uint8_t sec[512];
    for (int d = 0; d < ndisks; d++) {
        abi->set_color(C_PINK, C_BG);
        abi->puts("disk");
        app_put_dec(abi, (uint64_t)d);
        abi->set_color(C_FG, C_BG);
        abi->puts(":\n");
        if (abi->disk_read_sector((uint32_t)d, 0, sec) != 0) {
            abi->puts("  read error\n");
            continue;
        }
        mbr_sector_t *mbr = (mbr_sector_t *)sec;
        if (mbr->sig != 0xAA55) {
            abi->puts("  no MBR signature (0xAA55)\n");
            continue;
        }
        for (int p = 0; p < 4; p++) {
            if (mbr->part[p].type == 0) continue;
            abi->puts("  p");
            app_put_dec(abi, (uint64_t)p);
            abi->puts(" type=0x");
            app_put_hex(abi, mbr->part[p].type, 2);
            abi->puts(" lba=");
            app_put_dec(abi, mbr->part[p].lba_start);
            abi->puts(" sectors=");
            app_put_dec(abi, mbr->part[p].sector_count);
            abi->putc('\n');
        }
    }
    abi->set_color(C_FG, C_BG);
    return 0;
}
