#include "uefi.h"
#include "exo.h"
#include "drivers.h"
#include "fat32.h"
#include "exo_abi.h"
#include "elf64.h"
#include "shell.h"

static EFI_SYSTEM_TABLE *g_st = NULL;
static EFI_FILE_PROTOCOL *g_boot_root = NULL;
static exo_cnode_t g_cnode;
static char g_cwd[128] = "/";
static uint64_t g_mem_kb = 0;
static uint8_t g_untyped_pool[512 * 1024] __attribute__((aligned(4096)));

static int boot_fs_read(const char *path, uint8_t *buf, uint32_t max_bytes, uint32_t *out_read) {
    if (!g_boot_root || !path || !buf) return -1;
    CHAR16 wpath[128];
    int i = 0;
    while (path[i] && i < 126) {
        wpath[i] = (path[i] == '/') ? (CHAR16)'\\' : (CHAR16)(uint8_t)path[i];
        i++;
    }
    wpath[i] = 0;
    EFI_FILE_PROTOCOL *f = NULL;
    if (EFI_ERROR(g_boot_root->Open(g_boot_root, &f, wpath, EFI_FILE_MODE_READ, 0)) || !f) {
        return -1;
    }
    uint64_t sz = (uint64_t)max_bytes;
    EFI_STATUS st = f->Read(f, &sz, buf);
    f->Close(f);
    if (EFI_ERROR(st)) return -1;
    if (out_read) *out_read = (uint32_t)sz;
    return 0;
}

static int boot_fs_list(const char *path, exo_dirent_t *out, int max_entries) {
    if (!g_boot_root || !out || max_entries <= 0) return -1;
    CHAR16 wpath[128];
    const char *src = (path && path[0]) ? path : "/";
    int i = 0;
    while (src[i] && i < 126) {
        wpath[i] = (src[i] == '/') ? (CHAR16)'\\' : (CHAR16)(uint8_t)src[i];
        i++;
    }
    wpath[i] = 0;
    EFI_FILE_PROTOCOL *dir = NULL;
    if (EFI_ERROR(g_boot_root->Open(g_boot_root, &dir, wpath, EFI_FILE_MODE_READ, 0)) || !dir) {
        return -1;
    }
    int count = 0;
    uint8_t info_buf[512];
    while (count < max_entries) {
        uint64_t sz = sizeof(info_buf);
        EFI_STATUS st = dir->Read(dir, &sz, info_buf);
        if (EFI_ERROR(st) || sz == 0) break;
        EFI_FILE_INFO *fi = (EFI_FILE_INFO *)info_buf;
        int p = 0;
        while (fi->FileName[p] && p < 11) {
            out[count].name[p] = (char)(fi->FileName[p] & 0x7F);
            p++;
        }
        out[count].name[p] = '\0';
        out[count].size = (uint32_t)fi->FileSize;
        out[count].cluster = 0;
        out[count].attr = (fi->Attribute & EFI_FILE_DIRECTORY) ? 0x10U : 0x00U;
        count++;
    }
    dir->Close(dir);
    return count;
}

static int abi_list_dir(const char *path, exo_dirent_t *out, int max_entries) {
    if (fat32_is_mounted()) {
        int n = fat32_list(path, out, max_entries);
        if (n >= 0) return n;
    }
    return boot_fs_list(path, out, max_entries);
}

static int abi_read_file(const char *path, uint8_t *buf, uint32_t max_bytes, uint32_t *out_read) {
    if (fat32_is_mounted() && fat32_read_file(path, buf, max_bytes, out_read) == 0) {
        return 0;
    }
    return boot_fs_read(path, buf, max_bytes, out_read);
}

static int abi_write_file(const char *path, const uint8_t *buf, uint32_t bytes, int append) {
    if (!g_boot_root || !path || !buf) return -1;
    CHAR16 wpath[128];
    int i = 0;
    while (path[i] && i < 126) {
        wpath[i] = (path[i] == '/') ? (CHAR16)'\\' : (CHAR16)(uint8_t)path[i];
        i++;
    }
    wpath[i] = 0;
    EFI_FILE_PROTOCOL *f = NULL;
    if (EFI_ERROR(g_boot_root->Open(g_boot_root, &f, wpath, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0)) || !f) {
        return -1;
    }
    if (append && f->SetPosition) {
        f->SetPosition(f, 0xFFFFFFFFFFFFFFFFULL);
    }
    uint64_t sz = (uint64_t)bytes;
    EFI_STATUS st = f->Write(f, &sz, (void *)buf);
    if (f->Flush) f->Flush(f);
    f->Close(f);
    return EFI_ERROR(st) ? -1 : 0;
}

static char *g_pty_buf = NULL;
static int g_pty_len = 0;
static int g_pty_max = 0;
static exo_abi_t g_kernel_abi;
static uint8_t g_pty_img[128 * 1024];
static uint8_t g_pty_arena[256 * 1024] __attribute__((aligned(4096)));

static void pty_putc(char c) {
    if (!g_pty_buf || g_pty_len >= g_pty_max - 1) return;
    g_pty_buf[g_pty_len++] = c;
    g_pty_buf[g_pty_len] = '\0';
}

static void pty_puts(const char *s) {
    if (!s) return;
    while (*s) pty_putc(*s++);
}

static void pty_clear(void) {
    g_pty_len = 0;
    if (g_pty_buf) g_pty_buf[0] = '\0';
}

static void pty_set_color(uint32_t fg, uint32_t bg) {
    (void)fg;
    (void)bg;
}

static void abi_reboot(void) {
    if (g_st && g_st->RuntimeServices && g_st->RuntimeServices->ResetSystem) {
        g_st->RuntimeServices->ResetSystem(0, 0, 0, NULL);
    }
}

static void abi_shutdown(void) {
    if (g_st && g_st->RuntimeServices && g_st->RuntimeServices->ResetSystem) {
        g_st->RuntimeServices->ResetSystem(2, 0, 0, NULL);
    }
}

static int abi_exec_pty(const char *path, int argc, char **argv, char *out_buf, int max_out) {
    if (!path || !out_buf || max_out <= 1) return -1;
    uint32_t sz = 0;
    if (abi_read_file(path, g_pty_img, sizeof(g_pty_img), &sz) != 0) {
        return -100;
    }
    g_pty_buf = out_buf;
    g_pty_len = 0;
    g_pty_max = max_out;
    out_buf[0] = '\0';

    exo_abi_t child = g_kernel_abi;
    child.puts = pty_puts;
    child.putc = pty_putc;
    child.clear = pty_clear;
    child.set_color = pty_set_color;

    int rc = elf64_exec(g_pty_img, sz, g_pty_arena, sizeof(g_pty_arena), &child, argc, argv);
    g_pty_buf = NULL;
    return rc;
}

static int abi_mkdir(const char *path) {
    if (!g_boot_root || !path || !path[0]) return -1;
    CHAR16 wpath[128];
    int i = 0;
    while (path[i] && i < 126) {
        wpath[i] = (path[i] == '/') ? (CHAR16)'\\' : (CHAR16)(uint8_t)path[i];
        i++;
    }
    wpath[i] = 0;
    EFI_FILE_PROTOCOL *dir = NULL;
    if (EFI_ERROR(g_boot_root->Open(g_boot_root, &dir, wpath, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, EFI_FILE_DIRECTORY)) || !dir) {
        return -1;
    }
    dir->Close(dir);
    return 0;
}

static int abi_delete(const char *path) {
    if (!g_boot_root || !path || !path[0]) return -1;
    CHAR16 wpath[128];
    int i = 0;
    while (path[i] && i < 126) {
        wpath[i] = (path[i] == '/') ? (CHAR16)'\\' : (CHAR16)(uint8_t)path[i];
        i++;
    }
    wpath[i] = 0;
    EFI_FILE_PROTOCOL *f = NULL;
    if (EFI_ERROR(g_boot_root->Open(g_boot_root, &f, wpath, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, 0)) || !f) {
        return -1;
    }
    EFI_STATUS st = f->Delete(f);
    return EFI_ERROR(st) ? -1 : 0;
}

typedef struct {
    int32_t RelativeMovementX;
    int32_t RelativeMovementY;
    int32_t RelativeMovementZ;
    BOOLEAN LeftButton;
    BOOLEAN RightButton;
} efi_pointer_state_t;

typedef struct efi_simple_pointer_t efi_simple_pointer_t;

struct efi_simple_pointer_t {
    EFI_STATUS (EFIAPI *Reset)(efi_simple_pointer_t *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *GetState)(efi_simple_pointer_t *This, efi_pointer_state_t *State);
    EFI_EVENT WaitForInput;
    void *Mode;
};

typedef struct {
    uint64_t CurrentX;
    uint64_t CurrentY;
    uint64_t CurrentZ;
    uint32_t ActiveButtons;
} efi_abs_pointer_state_t;

typedef struct {
    uint64_t AbsoluteMinX;
    uint64_t AbsoluteMinY;
    uint64_t AbsoluteMinZ;
    uint64_t AbsoluteMaxX;
    uint64_t AbsoluteMaxY;
    uint64_t AbsoluteMaxZ;
    uint32_t Attributes;
} efi_abs_pointer_mode_t;

typedef struct efi_abs_pointer_t efi_abs_pointer_t;

struct efi_abs_pointer_t {
    EFI_STATUS (EFIAPI *Reset)(efi_abs_pointer_t *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *GetState)(efi_abs_pointer_t *This, efi_abs_pointer_state_t *State);
    EFI_EVENT WaitForInput;
    efi_abs_pointer_mode_t *Mode;
};

static const EFI_GUID EFI_SIMPLE_POINTER_GUID = {
    0x31878c87, 0x0b75, 0x11d5, {0x9a, 0x4f, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d}
};

static const EFI_GUID EFI_ABS_POINTER_GUID = {
    0x8d59d32b, 0xc655, 0x4ae9, {0x9b, 0x15, 0xf2, 0x59, 0x04, 0x99, 0x2a, 0x43}
};

static efi_simple_pointer_t *g_pointer = NULL;
static efi_abs_pointer_t *g_abs_pointer = NULL;
static uint64_t g_last_ax = 0, g_last_ay = 0;
static int g_abs_init = 0;

static int abi_pointer_poll(int *dx, int *dy, int *btn) {
    if (g_pointer && g_pointer->GetState) {
        efi_pointer_state_t st;
        if (!EFI_ERROR(g_pointer->GetState(g_pointer, &st))) {
            int rx = (int)st.RelativeMovementX;
            int ry = (int)st.RelativeMovementY;
            if (rx != 0 && rx > -16 && rx < 16) rx = (rx > 0) ? 4 : -4;
            else rx /= 8;
            if (ry != 0 && ry > -16 && ry < 16) ry = (ry > 0) ? 4 : -4;
            else ry /= 8;
            if (dx) *dx = rx;
            if (dy) *dy = ry;
            if (btn) *btn = (st.LeftButton ? 1 : 0) | (st.RightButton ? 2 : 0);
            return 1;
        }
    }
    if (g_abs_pointer && g_abs_pointer->GetState) {
        efi_abs_pointer_state_t ast;
        if (!EFI_ERROR(g_abs_pointer->GetState(g_abs_pointer, &ast))) {
            if (!g_abs_init) {
                g_last_ax = ast.CurrentX;
                g_last_ay = ast.CurrentY;
                g_abs_init = 1;
                return 0;
            }
            if (dx) *dx = (int)((int64_t)ast.CurrentX - (int64_t)g_last_ax) / 8;
            if (dy) *dy = (int)((int64_t)ast.CurrentY - (int64_t)g_last_ay) / 8;
            if (btn) *btn = (int)ast.ActiveButtons;
            g_last_ax = ast.CurrentX;
            g_last_ay = ast.CurrentY;
            return 1;
        }
    }
    return 0;
}

static const uint32_t loader_logo_x = 46U;
static const uint32_t loader_logo_y = 4U;

static void boot_menu_draw(int countdown, int paused) {
    drv_set_color(COLOR_FG, COLOR_BG);
    drv_clear();

    drv_set_cursor(2, 2);
    drv_set_color(COLOR_CYAN, COLOR_BG);
    drv_puts("Lolipop Exokernel Boot Loader 1.0");

    drv_set_cursor(2, 4);
    drv_set_color(COLOR_FG, COLOR_BG);
    drv_puts("+------------------------------------------+");
    for (uint32_t r = 5; r <= 13; r++) {
        drv_set_cursor(2, r);
        drv_puts("|                                          |");
    }
    drv_set_cursor(2, 14);
    drv_puts("+------------------------------------------+");

    drv_set_cursor(4, 5);
    drv_set_color(COLOR_PINK, COLOR_BG);
    drv_puts("1. Boot Multi-User (CLI)");
    drv_set_cursor(4, 7);
    drv_set_color(COLOR_FG, COLOR_BG);
    drv_puts("3. Verify CNode Invariants");
    drv_set_cursor(4, 11);
    drv_puts("4. Escape to loader prompt");
    drv_set_cursor(4, 13);
    drv_puts("5. Reboot");

    static const char *logo[] = {
        "      .-------.      ",
        "    .'  (@)    '.    ",
        "   /  /\\   /\\    \\   ",
        "   |  \\_/ \\_/    |   ",
        "   \\   lolipop   /   ",
        "    '.         .'    ",
        "      '-------'      ",
        "         | |         ",
        "         | |         ",
        "         | |         "
    };
    for (uint32_t i = 0; i < 10U; i++) {
        drv_set_cursor(loader_logo_x, loader_logo_y + i);
        drv_set_color((i < 7U) ? COLOR_PINK : COLOR_YELLOW, COLOR_BG);
        drv_puts(logo[i]);
    }

    drv_set_cursor(2, 17);
    drv_set_color(COLOR_MUTED, COLOR_BG);
    if (paused) {
        drv_puts("Autoboot paused. Press 1-5 to choose.");
    } else {
        drv_puts("Autoboot in ");
        drv_put_dec((uint64_t)countdown);
        drv_puts(" seconds. [Space] to pause.   ");
    }
    drv_set_color(COLOR_FG, COLOR_BG);
}

static int run_boot_menu(void) {
    int countdown = 5;
    int paused = 0;
    uint32_t elapsed_ms = 0;
    boot_menu_draw(countdown, paused);

    for (;;) {
        hid_key_event_t ev;
        if (drv_hid_poll(&ev) && ev.ascii != 0) {
            if (ev.ascii == '1' || ev.ascii == '\r' || ev.ascii == '\n') return 1;
            if (ev.ascii == '2') return 2;
            if (ev.ascii == '3') {
                drv_set_cursor(2, 19);
                drv_set_color(exo_cnode_verify_invariants(&g_cnode) ? COLOR_GREEN : COLOR_RED, COLOR_BG);
                drv_puts(exo_cnode_verify_invariants(&g_cnode) ? "CNode invariants: OK       " : "CNode invariants: FAIL     ");
                drv_set_color(COLOR_FG, COLOR_BG);
                paused = 1;
                continue;
            }
            if (ev.ascii == '4') {
                drv_clear();
                drv_puts("OK ");
                char lbuf[128];
                for (;;) {
                    drv_readline(lbuf, sizeof(lbuf));
                    if (lbuf[0] == 'b' && lbuf[1] == 'o' && lbuf[2] == 'o' && lbuf[3] == 't') return 1;
                    drv_puts("OK ");
                }
            }
            if (ev.ascii == '5') {
                if (g_st && g_st->RuntimeServices && g_st->RuntimeServices->ResetSystem) {
                    g_st->RuntimeServices->ResetSystem(0, 0, 0, NULL);
                }
                return 1;
            }
            if (ev.ascii == ' ') {
                paused = 1;
                boot_menu_draw(countdown, paused);
            }
        }
        drv_stall_ms(50);
        if (!paused) {
            elapsed_ms += 50U;
            if (elapsed_ms >= 1000U) {
                elapsed_ms = 0;
                countdown--;
                if (countdown <= 0) return 1;
                boot_menu_draw(countdown, paused);
            }
        }
    }
}

void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

void *memset(void *dst, int v, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    for (size_t i = 0; i < n; i++) d[i] = (uint8_t)v;
    return dst;
}

static uint64_t rdtsc_now(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static void get_cpuid_brand(char out49[49]) {
    uint32_t eax, ebx, ecx, edx;
    uint32_t *p = (uint32_t *)out49;
    __asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0x80000000U));
    if (eax >= 0x80000004U) {
        for (uint32_t i = 0; i < 3U; i++) {
            __asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0x80000002U + i));
            p[i * 4U + 0U] = eax;
            p[i * 4U + 1U] = ebx;
            p[i * 4U + 2U] = ecx;
            p[i * 4U + 3U] = edx;
        }
        out49[48] = '\0';
    } else {
        const char *fb = "x86_64 CPU";
        int i = 0;
        while (fb[i]) {
            out49[i] = fb[i];
            i++;
        }
        out49[i] = '\0';
    }
}

static void get_rtc(uint16_t *y, uint8_t *mo, uint8_t *d, uint8_t *h, uint8_t *mi, uint8_t *s) {
    EFI_TIME t;
    if (g_st && g_st->RuntimeServices && g_st->RuntimeServices->GetTime) {
        if (!EFI_ERROR(g_st->RuntimeServices->GetTime(&t, NULL))) {
            if (y) *y = t.Year;
            if (mo) *mo = t.Month;
            if (d) *d = t.Day;
            if (h) *h = t.Hour;
            if (mi) *mi = t.Minute;
            if (s) *s = t.Second;
            return;
        }
    }
    if (y) *y = 0;
    if (mo) *mo = 0;
    if (d) *d = 0;
    if (h) *h = 0;
    if (mi) *mi = 0;
    if (s) *s = 0;
}

static uint64_t abi_get_mem_kb(void) { return g_mem_kb; }
static uint64_t abi_get_ticks(void) { return rdtsc_now(); }
static const char *abi_get_cwd(void) { return g_cwd; }

static int abi_set_cwd(const char *path) {
    if (!path || path[0] == '\0') return -1;
    int p = 0;
    if (path[0] == '/') {
        while (path[p] && p < 126) {
            g_cwd[p] = path[p];
            p++;
        }
        g_cwd[p] = '\0';
    } else if (path[0] == '.' && path[1] == '.' && path[2] == '\0') {
        int len = 0;
        while (g_cwd[len]) len++;
        while (len > 1 && g_cwd[len - 1] != '/') len--;
        if (len > 1) len--;
        g_cwd[len] = '\0';
    } else {
        while (g_cwd[p]) p++;
        if (p > 0 && g_cwd[p - 1] != '/' && p < 126) g_cwd[p++] = '/';
        int i = 0;
        while (path[i] && p < 126) g_cwd[p++] = path[i++];
        g_cwd[p] = '\0';
    }
    return 0;
}

static const exo_cnode_t *abi_get_cnode(void) { return &g_cnode; }
static int abi_exo_verify(void) { return exo_cnode_verify_invariants(&g_cnode); }
static int abi_cap_count(void) { return (int)g_cnode.active_count; }
static uint64_t abi_untyped_used(void) { return g_cnode.untyped_used_bytes; }
static uint64_t abi_untyped_total(void) { return g_cnode.untyped_total_bytes; }

static uint64_t detect_mem_kb(EFI_BOOT_SERVICES *bs) {
    static uint8_t mmap_buf[16384];
    uint64_t msize = sizeof(mmap_buf);
    uint64_t mkey = 0, dsize = 0;
    uint32_t dver = 0;
    if (!bs || !bs->GetMemoryMap) return 0;
    if (EFI_ERROR(bs->GetMemoryMap(&msize, (EFI_MEMORY_DESCRIPTOR *)mmap_buf, &mkey, &dsize, &dver))) {
        return 0;
    }
    uint64_t pages = 0;
    for (uint64_t off = 0; off + dsize <= msize; off += dsize) {
        EFI_MEMORY_DESCRIPTOR *d = (EFI_MEMORY_DESCRIPTOR *)(mmap_buf + off);
        if (d->Type == EfiConventionalMemory || d->Type == EfiBootServicesData || d->Type == EfiLoaderData) {
            pages += d->NumberOfPages;
        }
    }
    return pages * 4ULL;
}
static uint8_t g_mmap_buf[16384] __attribute__((aligned(16)));

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    g_st = SystemTable;

    g_boot_root = NULL;
    if (SystemTable->BootServices && SystemTable->BootServices->SetWatchdogTimer) {
        SystemTable->BootServices->SetWatchdogTimer(0, 0, 0, NULL);
    }

    if (SystemTable->BootServices && SystemTable->BootServices->HandleProtocol) {
        EFI_LOADED_IMAGE_PROTOCOL *li = NULL;
        if (!EFI_ERROR(SystemTable->BootServices->HandleProtocol(ImageHandle, (EFI_GUID *)&EFI_LOADED_IMAGE_PROTOCOL_GUID, (void **)&li)) && li && li->DeviceHandle) {
            EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *sfs = NULL;
            if (!EFI_ERROR(SystemTable->BootServices->HandleProtocol(li->DeviceHandle, (EFI_GUID *)&EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID, (void **)&sfs)) && sfs && sfs->OpenVolume) {
                sfs->OpenVolume(sfs, &g_boot_root);
            }
        }
    }

    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    if (SystemTable->BootServices && SystemTable->BootServices->LocateProtocol) {
        SystemTable->BootServices->LocateProtocol((EFI_GUID *)&EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID, NULL, (void **)&gop);
        SystemTable->BootServices->LocateProtocol((EFI_GUID *)&EFI_SIMPLE_POINTER_GUID, NULL, (void **)&g_pointer);
        SystemTable->BootServices->LocateProtocol((EFI_GUID *)&EFI_ABS_POINTER_GUID, NULL, (void **)&g_abs_pointer);
    }

    drv_init(SystemTable, gop);
    static uint8_t g_kernel_stack[16 * 1024] __attribute__((aligned(16)));
    g_mem_kb = detect_mem_kb(SystemTable->BootServices);
//    gdt_init((uint64_t)(uintptr_t)&g_kernel_stack[sizeof(g_kernel_stack)]);
    exo_cnode_init(&g_cnode);
    exo_cap_t ut_cap = {
        .type = CAP_UNTYPED,
        .rights = EXO_RIGHT_ALL,
        .badge = 0,
        .size_bits = 19,
        .is_device = 0,
        .reserved = 0,
        .base_ptr = (uint64_t)(uintptr_t)g_untyped_pool
    };
    exo_cap_insert(&g_cnode, 0, ut_cap);

    uint64_t fb_addr = (gop && gop->Mode) ? (uint64_t)gop->Mode->FrameBufferBase : 0;
    exo_cap_t fb_cap = {
        .type = CAP_FRAME,
        .rights = EXO_RIGHT_READ | EXO_RIGHT_WRITE,
        .badge = 1,
        .size_bits = 22,
        .is_device = 1,
        .reserved = 0,
        .base_ptr = fb_addr
    };
    exo_cap_insert(&g_cnode, 1, fb_cap);

    uint64_t retyped = 0;
    exo_untyped_retype(&g_cnode, 0, 2, CAP_ENDPOINT, 12, &retyped);
    exo_cap_derive(&g_cnode, 0, 3, EXO_RIGHT_READ, 42);

    fat32_init(SystemTable->BootServices);
    int mounted = 0;
    for (int d = 0; d < fat32_disk_count() && !mounted; d++) {
        for (uint32_t p = 0; p < 4U; p++) {
            if (fat32_mount((uint32_t)d, p) == 0) {
                mounted = 1;
                break;
            }
        }
    }

    exo_abi_t abi = {
        .magic = EXO_ABI_MAGIC,
        .puts = drv_puts,
        .putc = drv_putc,
        .clear = drv_clear,
        .set_color = drv_set_color,
        .get_width = drv_get_width,
        .get_height = drv_get_height,
        .get_mem_kb = abi_get_mem_kb,
        .get_ticks = abi_get_ticks,
        .get_cwd = abi_get_cwd,
        .set_cwd = abi_set_cwd,
        .fat_mount = fat32_mount,
        .fat_is_mounted = fat32_is_mounted,
        .fat_list = abi_list_dir,
        .fat_read = abi_read_file,
        .fat_write = abi_write_file,
        .fat_mkdir = abi_mkdir,
        .fat_delete = abi_delete,
        .readline = drv_readline,
        .getchar = drv_getchar,
        .poll_key = drv_poll_key,
        .pointer_poll = abi_pointer_poll,
        .get_fb = drv_get_fb,
        .get_ppsl = drv_get_ppsl,
        .set_cursor = drv_set_cursor,
        .get_rows = drv_get_rows,
        .exec_pty = abi_exec_pty,
        .reboot = abi_reboot,
        .shutdown = abi_shutdown,
        .disk_count = fat32_disk_count,
        .disk_read_sector = fat32_read_sector,
        .get_cnode = abi_get_cnode,
        .get_cpuid_brand = get_cpuid_brand,
        .get_rtc = get_rtc,
        .exo_verify = abi_exo_verify,
        .cap_count = abi_cap_count,
        .untyped_used = abi_untyped_used,
        .untyped_total = abi_untyped_total
    };

    g_kernel_abi = abi;
    int boot_choice = run_boot_menu();
    drv_clear();
    shell_run(&abi);
    return EFI_SUCCESS;
}
