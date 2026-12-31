#include "fat32.h"

#define MAX_DISKS 16

static EFI_BLOCK_IO_PROTOCOL *g_disks[MAX_DISKS];
static int g_disk_count = 0;

static struct {
    int mounted;
    uint32_t disk_idx;
    uint32_t part_lba;
    uint32_t bytes_per_sector;
    uint32_t sectors_per_cluster;
    uint32_t fat_lba;
    uint32_t data_lba;
    uint32_t root_cluster;
} g_fs;

static void mem_copy(void *dst, const void *src, uint32_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0; i < n; i++) d[i] = s[i];
}

static char to_upper(char c) {
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    return c;
}

static void format_83(const uint8_t raw[11], char out[12]) {
    int p = 0;
    for (int i = 0; i < 8; i++) {
        if (raw[i] == ' ') break;
        out[p++] = (char)raw[i];
    }
    int has_ext = 0;
    for (int i = 8; i < 11; i++) {
        if (raw[i] != ' ') has_ext = 1;
    }
    if (has_ext) {
        out[p++] = '.';
        for (int i = 8; i < 11; i++) {
            if (raw[i] == ' ') break;
            out[p++] = (char)raw[i];
        }
    }
    out[p] = '\0';
}

static int str_eq_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (to_upper(*a) != to_upper(*b)) return 0;
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

void fat32_init(EFI_BOOT_SERVICES *bs) {
    g_disk_count = 0;
    g_fs.mounted = 0;
    if (!bs || !bs->LocateHandleBuffer || !bs->HandleProtocol) return;
    EFI_HANDLE *handles = NULL;
    uint64_t count = 0;
    EFI_STATUS st = bs->LocateHandleBuffer(ByProtocol, (EFI_GUID *)&EFI_BLOCK_IO_PROTOCOL_GUID, NULL, &count, &handles);
    if (EFI_ERROR(st) || !handles) return;
    for (uint64_t i = 0; i < count && g_disk_count < MAX_DISKS; i++) {
        EFI_BLOCK_IO_PROTOCOL *bio = NULL;
        if (!EFI_ERROR(bs->HandleProtocol(handles[i], (EFI_GUID *)&EFI_BLOCK_IO_PROTOCOL_GUID, (void **)&bio)) && bio && bio->Media && bio->Media->MediaPresent) {
            if (bio->Media->BlockSize == 512) {
                g_disks[g_disk_count++] = bio;
            }
        }
    }
}

int fat32_disk_count(void) {
    return g_disk_count;
}

int fat32_read_sector(uint32_t disk_idx, uint64_t lba, uint8_t *out512) {
    if (disk_idx >= (uint32_t)g_disk_count || !out512) return -1;
    EFI_BLOCK_IO_PROTOCOL *bio = g_disks[disk_idx];
    if (!bio || !bio->ReadBlocks) return -1;
    EFI_STATUS st = bio->ReadBlocks(bio, bio->Media->MediaId, lba, 512, out512);
    return EFI_ERROR(st) ? -1 : 0;
}

static uint32_t cluster_to_lba(uint32_t cluster) {
    return g_fs.data_lba + (cluster - 2U) * g_fs.sectors_per_cluster;
}

static uint32_t fat_next_cluster(uint32_t cluster) {
    uint8_t sec[512];
    uint32_t off = cluster * 4U;
    uint32_t fat_sec = g_fs.fat_lba + (off / 512U);
    uint32_t ent_off = off % 512U;
    if (fat32_read_sector(g_fs.disk_idx, fat_sec, sec) != 0) return 0x0FFFFFFFU;
    uint32_t val = *(uint32_t *)(sec + ent_off);
    return val & 0x0FFFFFFFU;
}

int fat32_mount(uint32_t disk_idx, uint32_t part_idx) {
    uint8_t sec[512];
    if (fat32_read_sector(disk_idx, 0, sec) != 0) return -1;
    uint32_t lba_start = 0;
    mbr_t *mbr = (mbr_t *)sec;
    if (part_idx < 4 && mbr->sig == 0xAA55) {
        uint8_t t = mbr->part[part_idx].type;
        if (t == 0x0B || t == 0x0C || t == 0xEF || mbr->part[part_idx].lba_start != 0) {
            lba_start = mbr->part[part_idx].lba_start;
        }
    }
    if (fat32_read_sector(disk_idx, lba_start, sec) != 0) return -1;
    fat32_bpb_t *bpb = (fat32_bpb_t *)sec;
    if (bpb->bytes_per_sector != 512 || bpb->sectors_per_cluster == 0 || bpb->fat_size_32 == 0) {
        return -2;
    }
    g_fs.mounted = 1;
    g_fs.disk_idx = disk_idx;
    g_fs.part_lba = lba_start;
    g_fs.bytes_per_sector = bpb->bytes_per_sector;
    g_fs.sectors_per_cluster = bpb->sectors_per_cluster;
    g_fs.fat_lba = lba_start + bpb->reserved_sectors;
    g_fs.data_lba = g_fs.fat_lba + (uint32_t)bpb->num_fats * bpb->fat_size_32;
    g_fs.root_cluster = bpb->root_cluster;
    return 0;
}

int fat32_is_mounted(void) {
    return g_fs.mounted;
}

static uint32_t resolve_dir_cluster(const char *path) {
    if (!g_fs.mounted) return 0;
    if (!path || path[0] == '\0' || (path[0] == '/' && path[1] == '\0')) {
        return g_fs.root_cluster;
    }
    const char *p = path;
    while (*p == '/') p++;
    uint32_t cur = g_fs.root_cluster;
    char comp[16];
    while (*p) {
        int i = 0;
        while (*p && *p != '/' && i < 15) comp[i++] = *p++;
        comp[i] = '\0';
        while (*p == '/') p++;
        if (i == 0) break;
        exo_dirent_t ents[32];
        int found = 0;
        uint32_t cl = cur;
        uint8_t sec[512];
        while (cl >= 2U && cl < 0x0FFFFFF8U && !found) {
            uint32_t lba = cluster_to_lba(cl);
            for (uint32_t s = 0; s < g_fs.sectors_per_cluster && !found; s++) {
                if (fat32_read_sector(g_fs.disk_idx, lba + s, sec) != 0) return 0;
                fat_dir_entry_t *de = (fat_dir_entry_t *)sec;
                for (int e = 0; e < 16; e++) {
                    if (de[e].name[0] == 0x00) return 0;
                    if (de[e].name[0] == 0xE5 || (de[e].attr & FAT_ATTR_LFN) == FAT_ATTR_LFN) continue;
                    char nm[12];
                    format_83(de[e].name, nm);
                    if ((de[e].attr & FAT_ATTR_DIR) && str_eq_ci(nm, comp)) {
                        cur = ((uint32_t)de[e].fst_clus_hi << 16) | de[e].fst_clus_lo;
                        if (cur == 0) cur = g_fs.root_cluster;
                        found = 1;
                        break;
                    }
                }
            }
            cl = fat_next_cluster(cl);
        }
        (void)ents;
        if (!found) return 0;
    }
    return cur;
}

int fat32_list(const char *path, exo_dirent_t *out, int max_entries) {
    if (!g_fs.mounted || !out || max_entries <= 0) return -1;
    uint32_t cl = resolve_dir_cluster(path);
    if (cl < 2U) return -1;
    int count = 0;
    uint8_t sec[512];
    while (cl >= 2U && cl < 0x0FFFFFF8U && count < max_entries) {
        uint32_t lba = cluster_to_lba(cl);
        for (uint32_t s = 0; s < g_fs.sectors_per_cluster && count < max_entries; s++) {
            if (fat32_read_sector(g_fs.disk_idx, lba + s, sec) != 0) return count;
            fat_dir_entry_t *de = (fat_dir_entry_t *)sec;
            for (int e = 0; e < 16 && count < max_entries; e++) {
                if (de[e].name[0] == 0x00) return count;
                if (de[e].name[0] == 0xE5) continue;
                if ((de[e].attr & FAT_ATTR_LFN) == FAT_ATTR_LFN) continue;
                if (de[e].attr & 0x08U) continue;
                format_83(de[e].name, out[count].name);
                out[count].size = de[e].file_size;
                out[count].cluster = ((uint32_t)de[e].fst_clus_hi << 16) | de[e].fst_clus_lo;
                out[count].attr = de[e].attr;
                count++;
            }
        }
        cl = fat_next_cluster(cl);
    }
    return count;
}

int fat32_read_file(const char *path, uint8_t *buf, uint32_t max_bytes, uint32_t *out_read) {
    if (!g_fs.mounted || !path || !buf) return -1;
    char dir[128];
    const char *base = path;
    int last_slash = -1;
    for (int i = 0; path[i]; i++) {
        if (path[i] == '/') last_slash = i;
    }
    if (last_slash >= 0) {
        int len = last_slash == 0 ? 1 : last_slash;
        if (len >= 127) len = 127;
        for (int i = 0; i < len; i++) dir[i] = path[i];
        dir[len] = '\0';
        base = path + last_slash + 1;
    } else {
        dir[0] = '/';
        dir[1] = '\0';
    }
    uint32_t dir_cl = resolve_dir_cluster(dir);
    if (dir_cl < 2U) return -1;
    uint32_t fcl = 0;
    uint32_t fsize = 0;
    int found = 0;
    uint8_t sec[512];
    while (dir_cl >= 2U && dir_cl < 0x0FFFFFF8U && !found) {
        uint32_t lba = cluster_to_lba(dir_cl);
        for (uint32_t s = 0; s < g_fs.sectors_per_cluster && !found; s++) {
            if (fat32_read_sector(g_fs.disk_idx, lba + s, sec) != 0) return -1;
            fat_dir_entry_t *de = (fat_dir_entry_t *)sec;
            for (int e = 0; e < 16; e++) {
                if (de[e].name[0] == 0x00) return -1;
                if (de[e].name[0] == 0xE5 || (de[e].attr & FAT_ATTR_LFN) == FAT_ATTR_LFN) continue;
                if (de[e].attr & FAT_ATTR_DIR) continue;
                char nm[12];
                format_83(de[e].name, nm);
                if (str_eq_ci(nm, base)) {
                    fcl = ((uint32_t)de[e].fst_clus_hi << 16) | de[e].fst_clus_lo;
                    fsize = de[e].file_size;
                    found = 1;
                    break;
                }
            }
        }
        dir_cl = fat_next_cluster(dir_cl);
    }
    if (!found) return -1;
    uint32_t to_read = fsize < max_bytes ? fsize : max_bytes;
    uint32_t done = 0;
    while (fcl >= 2U && fcl < 0x0FFFFFF8U && done < to_read) {
        uint32_t lba = cluster_to_lba(fcl);
        for (uint32_t s = 0; s < g_fs.sectors_per_cluster && done < to_read; s++) {
            if (fat32_read_sector(g_fs.disk_idx, lba + s, sec) != 0) return -1;
            uint32_t chunk = to_read - done;
            if (chunk > 512U) chunk = 512U;
            mem_copy(buf + done, sec, chunk);
            done += chunk;
        }
        fcl = fat_next_cluster(fcl);
    }
    if (out_read) *out_read = done;
    return 0;
}
