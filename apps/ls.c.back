#include "crt.h"

static void put_pad_left(const exo_abi_t *abi, uint32_t val, int width) {
    char buf[16];
    int len = 0;
    if (val == 0) {
        buf[len++] = '0';
    } else {
        uint32_t tmp = val;
        while (tmp > 0 && len < 15) {
            buf[len++] = (char)('0' + (tmp % 10));
            tmp /= 10;
        }
    }
    for (int i = len; i < width; i++) abi->putc(' ');
    for (int i = len - 1; i >= 0; i--) abi->putc(buf[i]);
}

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : abi->get_cwd();
    exo_dirent_t ents[64];
    int n = abi->fat_list(path, ents, 64);

    if (n < 0) {
        abi->set_color(C_RED, C_BG);
        abi->puts("File Not Found: ");
        abi->puts(path);
        abi->putc('\n');
        abi->set_color(C_FG, C_BG);
        return 1;
    }

    abi->set_color(C_FG, C_BG);
    abi->puts(" Volume in drive C is LOLIPOP\n");
    abi->puts(" Directory of ");
    abi->puts(path);
    abi->puts("\n\n");

    uint32_t file_count = 0;
    uint32_t dir_count = 0;
    uint32_t total_bytes = 0;

    for (int i = 0; i < n; i++) {
        if (ents[i].attr & 0x10U) {
            abi->set_color(C_CYAN, C_BG);
            abi->puts("    <DIR>          ");
            abi->puts(ents[i].name);
            abi->putc('\n');
            dir_count++;
        } else {
            abi->set_color(C_MUTED, C_BG);
            put_pad_left(abi, ents[i].size, 14);
            abi->puts("     ");
            abi->set_color(C_GREEN, C_BG);
            abi->puts(ents[i].name);
            abi->putc('\n');
            file_count++;
            total_bytes += ents[i].size;
        }
    }

    abi->set_color(C_FG, C_BG);
    abi->putc('\n');
    put_pad_left(abi, file_count, 10);
    abi->puts(" File(s) ");
    put_pad_left(abi, total_bytes, 14);
    abi->puts(" bytes\n");

    put_pad_left(abi, dir_count, 10);
    abi->puts(" Dir(s)\n");

    return 0;
}
