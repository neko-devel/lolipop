#include "crt.h"

__attribute__((section(".text.entry"))) EXO_CALL
int _start(const exo_abi_t *abi, int argc, char **argv) {
    (void)argc;
    (void)argv;

    abi->puts("dir      = list of current items in the directory\n");
    abi->puts("cd       = change directory\n");
    abi->puts("rm       = remove object\n");
    abi->puts("cat      = show file contents\n");
    abi->puts("clear    = clear display\n");
    abi->puts("mkdir    = create dir\n");
    abi->puts("pwd      = show current dir\n");
    abi->puts("whoami   = show current user\n");
    abi->puts("echo     = print text\n");
    abi->puts("edit     = edit file\n");
    abi->puts("fetch    = show systeminfo like fastfetch\n");
    abi->puts("fdisk    = fat32 disk manage utility\n");
    abi->puts("mount    = mount disk partition\n");
    abi->puts("stat     = stat\n");
    abi->puts("reboot   = restart system\n");
    abi->puts("shutdown = poweroff\n");

    return 0;
}
