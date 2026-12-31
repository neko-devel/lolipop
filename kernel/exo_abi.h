#ifndef LOLIPOP_EXO_ABI_H
#define LOLIPOP_EXO_ABI_H

#include <stdint.h>
#include <stddef.h>
#include "exo.h"

#define EXO_ABI_MAGIC 0x4C4F4C49504F5031ULL
#define EXO_CALL __attribute__((ms_abi))

typedef struct {
    char name[12];
    uint32_t size;
    uint32_t cluster;
    uint8_t attr;
} exo_dirent_t;

typedef struct {
    uint64_t magic;
    void (EXO_CALL *puts)(const char *s);
    void (EXO_CALL *putc)(char c);
    void (EXO_CALL *clear)(void);
    void (EXO_CALL *set_color)(uint32_t fg, uint32_t bg);
    uint32_t (EXO_CALL *get_width)(void);
    uint32_t (EXO_CALL *get_height)(void);
    uint64_t (EXO_CALL *get_mem_kb)(void);
    uint64_t (EXO_CALL *get_ticks)(void);
    const char *(EXO_CALL *get_cwd)(void);
    int (EXO_CALL *set_cwd)(const char *path);
    int (EXO_CALL *fat_mount)(uint32_t disk_idx, uint32_t part_idx);
    int (EXO_CALL *fat_is_mounted)(void);
    int (EXO_CALL *fat_list)(const char *path, exo_dirent_t *out, int max_entries);
    int (EXO_CALL *fat_read)(const char *path, uint8_t *buf, uint32_t max_bytes, uint32_t *out_read);
    int (EXO_CALL *fat_write)(const char *path, const uint8_t *buf, uint32_t bytes, int append);
    int (EXO_CALL *fat_mkdir)(const char *path);
    int (EXO_CALL *fat_delete)(const char *path);
    int (EXO_CALL *readline)(char *buf, int max_len);
    char (EXO_CALL *getchar)(void);
    int (EXO_CALL *poll_key)(uint16_t *scan, char *ascii);
    int (EXO_CALL *pointer_poll)(int *dx, int *dy, int *btn);
    uint32_t *(EXO_CALL *get_fb)(void);
    uint32_t (EXO_CALL *get_ppsl)(void);
    void (EXO_CALL *set_cursor)(uint32_t col, uint32_t row);
    uint32_t (EXO_CALL *get_rows)(void);
    int (EXO_CALL *exec_pty)(const char *path, int argc, char **argv, char *out_buf, int max_out);
    void (EXO_CALL *reboot)(void);
    void (EXO_CALL *shutdown)(void);
    int (EXO_CALL *disk_count)(void);
    int (EXO_CALL *disk_read_sector)(uint32_t disk_idx, uint64_t lba, uint8_t *out512);
    const exo_cnode_t *(EXO_CALL *get_cnode)(void);
    void (EXO_CALL *get_cpuid_brand)(char out49[49]);
    void (EXO_CALL *get_rtc)(uint16_t *y, uint8_t *mo, uint8_t *d, uint8_t *h, uint8_t *mi, uint8_t *s);
    int (EXO_CALL *exo_verify)(void);
    int (EXO_CALL *cap_count)(void);
    uint64_t (EXO_CALL *untyped_used)(void);
    uint64_t (EXO_CALL *untyped_total)(void);
} exo_abi_t;

typedef int (EXO_CALL *exo_app_entry_t)(const exo_abi_t *abi, int argc, char **argv);

#endif
