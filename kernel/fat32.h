#ifndef LOLIPOP_FAT32_H
#define LOLIPOP_FAT32_H

#include "uefi.h"
#include "exo_abi.h"

#define FAT_ATTR_DIR 0x10U
#define FAT_ATTR_LFN 0x0FU

typedef struct __attribute__((packed)) {
    uint8_t status;
    uint8_t chs_first[3];
    uint8_t type;
    uint8_t chs_last[3];
    uint32_t lba_start;
    uint32_t sector_count;
} mbr_part_t;

typedef struct __attribute__((packed)) {
    uint8_t boot[446];
    mbr_part_t part[4];
    uint16_t sig;
} mbr_t;

typedef struct __attribute__((packed)) {
    uint8_t jmp[3];
    uint8_t oem[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t num_fats;
    uint16_t root_entries;
    uint16_t total_sectors_16;
    uint8_t media;
    uint16_t fat_size_16;
    uint16_t sectors_per_track;
    uint16_t num_heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;
    uint32_t fat_size_32;
    uint16_t ext_flags;
    uint16_t fs_version;
    uint32_t root_cluster;
} fat32_bpb_t;

typedef struct __attribute__((packed)) {
    uint8_t name[11];
    uint8_t attr;
    uint8_t nt_res;
    uint8_t crt_time_tenth;
    uint16_t crt_time;
    uint16_t crt_date;
    uint16_t lst_acc_date;
    uint16_t fst_clus_hi;
    uint16_t wrt_time;
    uint16_t wrt_date;
    uint16_t fst_clus_lo;
    uint32_t file_size;
} fat_dir_entry_t;

void fat32_init(EFI_BOOT_SERVICES *bs);
int fat32_disk_count(void);
int fat32_read_sector(uint32_t disk_idx, uint64_t lba, uint8_t *out512);
int fat32_mount(uint32_t disk_idx, uint32_t part_idx);
int fat32_is_mounted(void);
int fat32_list(const char *path, exo_dirent_t *out, int max_entries);
int fat32_read_file(const char *path, uint8_t *buf, uint32_t max_bytes, uint32_t *out_read);

#endif
