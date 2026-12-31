#ifndef LOLIPOP_EXO_H
#define LOLIPOP_EXO_H

#include <stdint.h>
#include <stddef.h>

#define EXO_CNODE_SLOTS 256U
#define EXO_MAX_UNTYPED 32U
#define EXO_WORDS_INVALID 0xFFFFFFFFFFFFFFFFULL

#define EXO_RIGHT_READ   (1U << 0)
#define EXO_RIGHT_WRITE  (1U << 1)
#define EXO_RIGHT_GRANT  (1U << 2)
#define EXO_RIGHT_EXEC   (1U << 3)
#define EXO_RIGHT_ALL    (EXO_RIGHT_READ | EXO_RIGHT_WRITE | EXO_RIGHT_GRANT | EXO_RIGHT_EXEC)

typedef enum {
    CAP_NULL = 0,
    CAP_UNTYPED = 1,
    CAP_FRAME = 2,
    CAP_ENDPOINT = 3,
    CAP_CNODE = 4,
    CAP_IO_PORT = 5,
    CAP_IRQ = 6,
    CAP_DISK = 7
} exo_cap_type_t;

typedef struct {
    uint64_t type : 8;
    uint64_t rights : 8;
    uint64_t badge : 16;
    uint64_t size_bits : 8;
    uint64_t is_device : 1;
    uint64_t reserved : 23;
    uint64_t base_ptr;
} exo_cap_t;

typedef struct {
    uint32_t mdb_prev;
    uint32_t mdb_next;
    uint32_t mdb_parent;
    uint32_t mdb_depth;
} exo_mdb_node_t;

typedef struct {
    exo_cap_t cap;
    exo_mdb_node_t mdb;
} exo_cte_t;

typedef struct {
    exo_cte_t slots[EXO_CNODE_SLOTS];
    uint32_t active_count;
    uint64_t untyped_total_bytes;
    uint64_t untyped_used_bytes;
} exo_cnode_t;

typedef enum {
    EXO_OK = 0,
    EXO_ERR_RANGE = -1,
    EXO_ERR_OCCUPIED = -2,
    EXO_ERR_EMPTY = -3,
    EXO_ERR_RIGHTS = -4,
    EXO_ERR_TYPE = -5,
    EXO_ERR_OOM = -6,
    EXO_ERR_ALIGN = -7
} exo_err_t;

_Static_assert(sizeof(exo_cap_t) == 16, "cap_size_invariant");
_Static_assert(EXO_CNODE_SLOTS == 256U, "cnode_radix_invariant");

void exo_cnode_init(exo_cnode_t *cn);
exo_err_t exo_cap_insert(exo_cnode_t *cn, uint32_t slot, exo_cap_t cap);
exo_err_t exo_cap_derive(exo_cnode_t *cn, uint32_t src, uint32_t dst, uint8_t new_rights, uint16_t badge);
exo_err_t exo_cap_revoke(exo_cnode_t *cn, uint32_t slot);
exo_err_t exo_cap_delete(exo_cnode_t *cn, uint32_t slot);
exo_err_t exo_untyped_retype(exo_cnode_t *cn, uint32_t ut_slot, uint32_t dst_slot, exo_cap_type_t new_type, uint8_t size_bits, uint64_t *out_addr);
int exo_cnode_verify_invariants(const exo_cnode_t *cn);

#endif
