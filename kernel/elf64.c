#include "elf64.h"

static void elf_memcpy(uint8_t *dst, const uint8_t *src, uint64_t n) {
    for (uint64_t i = 0; i < n; i++) dst[i] = src[i];
}

static void elf_memset(uint8_t *dst, uint8_t val, uint64_t n) {
    for (uint64_t i = 0; i < n; i++) dst[i] = val;
}

int elf64_exec(const uint8_t *image, uint32_t image_size, uint8_t *arena, uint32_t arena_size, const exo_abi_t *abi, int argc, char **argv) {
    if (!image || !arena || image_size < sizeof(elf64_ehdr_t)) return -1;
    const elf64_ehdr_t *eh = (const elf64_ehdr_t *)image;
    if (eh->e_magic != ELF_MAGIC) return -2;
    if (eh->e_machine != 62U) return -3;
    if (eh->e_phoff + (uint64_t)eh->e_phnum * eh->e_phentsize > image_size) return -4;

    elf_memset(arena, 0, arena_size);

    for (uint16_t i = 0; i < eh->e_phnum; i++) {
        const elf64_phdr_t *ph = (const elf64_phdr_t *)(image + eh->e_phoff + (uint64_t)i * eh->e_phentsize);
        if (ph->p_type != PT_LOAD) continue;
        if (ph->p_offset + ph->p_filesz > image_size) return -5;
        if (ph->p_vaddr + ph->p_memsz > arena_size) return -6;
        elf_memcpy(arena + ph->p_vaddr, image + ph->p_offset, ph->p_filesz);
        if (ph->p_memsz > ph->p_filesz) {
            elf_memset(arena + ph->p_vaddr + ph->p_filesz, 0, ph->p_memsz - ph->p_filesz);
        }
    }

    if (eh->e_entry >= arena_size) return -7;
    exo_app_entry_t entry = (exo_app_entry_t)(uintptr_t)(arena + eh->e_entry);
    return entry(abi, argc, argv);
}
