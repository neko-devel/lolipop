#include "exo.h"

static void exo_zero_cte(exo_cte_t *cte) {
    cte->cap.type = CAP_NULL;
    cte->cap.rights = 0;
    cte->cap.badge = 0;
    cte->cap.size_bits = 0;
    cte->cap.is_device = 0;
    cte->cap.reserved = 0;
    cte->cap.base_ptr = 0;
    cte->mdb.mdb_prev = EXO_CNODE_SLOTS;
    cte->mdb.mdb_next = EXO_CNODE_SLOTS;
    cte->mdb.mdb_parent = EXO_CNODE_SLOTS;
    cte->mdb.mdb_depth = 0;
}

void exo_cnode_init(exo_cnode_t *cn) {
    if (!cn) return;
    for (uint32_t i = 0; i < EXO_CNODE_SLOTS; i++) {
        exo_zero_cte(&cn->slots[i]);
    }
    cn->active_count = 0;
    cn->untyped_total_bytes = 0;
    cn->untyped_used_bytes = 0;
}

exo_err_t exo_cap_insert(exo_cnode_t *cn, uint32_t slot, exo_cap_t cap) {
    if (!cn || slot >= EXO_CNODE_SLOTS) return EXO_ERR_RANGE;
    if (cn->slots[slot].cap.type != CAP_NULL) return EXO_ERR_OCCUPIED;
    if (cap.type == CAP_NULL) return EXO_ERR_TYPE;
    cn->slots[slot].cap = cap;
    cn->slots[slot].mdb.mdb_prev = EXO_CNODE_SLOTS;
    cn->slots[slot].mdb.mdb_next = EXO_CNODE_SLOTS;
    cn->slots[slot].mdb.mdb_parent = EXO_CNODE_SLOTS;
    cn->slots[slot].mdb.mdb_depth = 0;
    cn->active_count++;
    if (cap.type == CAP_UNTYPED && cap.size_bits < 63) {
        cn->untyped_total_bytes += (1ULL << cap.size_bits);
    }
    return EXO_OK;
}

exo_err_t exo_cap_derive(exo_cnode_t *cn, uint32_t src, uint32_t dst, uint8_t new_rights, uint16_t badge) {
    if (!cn || src >= EXO_CNODE_SLOTS || dst >= EXO_CNODE_SLOTS) return EXO_ERR_RANGE;
    if (src == dst) return EXO_ERR_OCCUPIED;
    exo_cte_t *s = &cn->slots[src];
    exo_cte_t *d = &cn->slots[dst];
    if (s->cap.type == CAP_NULL) return EXO_ERR_EMPTY;
    if (d->cap.type != CAP_NULL) return EXO_ERR_OCCUPIED;
    if ((s->cap.rights & EXO_RIGHT_GRANT) == 0) return EXO_ERR_RIGHTS;
    if ((new_rights & ~(uint8_t)s->cap.rights) != 0) return EXO_ERR_RIGHTS;

    exo_cap_t derived = s->cap;
    derived.rights = new_rights;
    if (s->cap.badge == 0 && badge != 0) {
        derived.badge = badge;
    }

    d->cap = derived;
    d->mdb.mdb_parent = src;
    d->mdb.mdb_depth = s->mdb.mdb_depth + 1U;
    d->mdb.mdb_prev = src;
    d->mdb.mdb_next = s->mdb.mdb_next;
    if (s->mdb.mdb_next < EXO_CNODE_SLOTS) {
        cn->slots[s->mdb.mdb_next].mdb.mdb_prev = dst;
    }
    s->mdb.mdb_next = dst;
    cn->active_count++;
    return EXO_OK;
}

exo_err_t exo_cap_delete(exo_cnode_t *cn, uint32_t slot) {
    if (!cn || slot >= EXO_CNODE_SLOTS) return EXO_ERR_RANGE;
    exo_cte_t *c = &cn->slots[slot];
    if (c->cap.type == CAP_NULL) return EXO_ERR_EMPTY;
    uint32_t p = c->mdb.mdb_prev;
    uint32_t n = c->mdb.mdb_next;
    if (p < EXO_CNODE_SLOTS) cn->slots[p].mdb.mdb_next = n;
    if (n < EXO_CNODE_SLOTS) cn->slots[n].mdb.mdb_prev = p;
    exo_zero_cte(c);
    if (cn->active_count > 0) cn->active_count--;
    return EXO_OK;
}

exo_err_t exo_cap_revoke(exo_cnode_t *cn, uint32_t slot) {
    if (!cn || slot >= EXO_CNODE_SLOTS) return EXO_ERR_RANGE;
    exo_cte_t *root = &cn->slots[slot];
    if (root->cap.type == CAP_NULL) return EXO_ERR_EMPTY;
    uint32_t depth = root->mdb.mdb_depth;
    uint32_t cur = root->mdb.mdb_next;
    while (cur < EXO_CNODE_SLOTS) {
        if (cn->slots[cur].mdb.mdb_depth <= depth) break;
        uint32_t nxt = cn->slots[cur].mdb.mdb_next;
        exo_cap_delete(cn, cur);
        cur = nxt;
    }
    return EXO_OK;
}

exo_err_t exo_untyped_retype(exo_cnode_t *cn, uint32_t ut_slot, uint32_t dst_slot, exo_cap_type_t new_type, uint8_t size_bits, uint64_t *out_addr) {
    if (!cn || ut_slot >= EXO_CNODE_SLOTS || dst_slot >= EXO_CNODE_SLOTS) return EXO_ERR_RANGE;
    if (ut_slot == dst_slot) return EXO_ERR_OCCUPIED;
    exo_cte_t *ut = &cn->slots[ut_slot];
    if (ut->cap.type != CAP_UNTYPED) return EXO_ERR_TYPE;
    if ((ut->cap.rights & EXO_RIGHT_WRITE) == 0) return EXO_ERR_RIGHTS;
    if (cn->slots[dst_slot].cap.type != CAP_NULL) return EXO_ERR_OCCUPIED;
    if (new_type == CAP_NULL || size_bits >= 63 || size_bits > ut->cap.size_bits) return EXO_ERR_ALIGN;

    uint64_t req_bytes = 1ULL << size_bits;
    uint64_t total_bytes = 1ULL << ut->cap.size_bits;
    uint64_t align_mask = req_bytes - 1ULL;
    uint64_t aligned_used = (cn->untyped_used_bytes + align_mask) & ~align_mask;

    if (aligned_used > total_bytes || req_bytes > (total_bytes - aligned_used)) {
        return EXO_ERR_OOM;
    }

    uint64_t obj_addr = ut->cap.base_ptr + aligned_used;
    cn->untyped_used_bytes = aligned_used + req_bytes;

    exo_cap_t nc;
    nc.type = (uint64_t)new_type;
    nc.rights = ut->cap.rights;
    nc.badge = 0;
    nc.size_bits = size_bits;
    nc.is_device = ut->cap.is_device;
    nc.reserved = 0;
    nc.base_ptr = obj_addr;

    exo_err_t err = exo_cap_insert(cn, dst_slot, nc);
    if (err == EXO_OK && out_addr) *out_addr = obj_addr;
    return err;
}

int exo_cnode_verify_invariants(const exo_cnode_t *cn) {
    if (!cn) return 0;
    uint32_t counted = 0;
    for (uint32_t i = 0; i < EXO_CNODE_SLOTS; i++) {
        const exo_cte_t *c = &cn->slots[i];
        if (c->cap.type != CAP_NULL) {
            counted++;
            if (c->mdb.mdb_parent < EXO_CNODE_SLOTS) {
                const exo_cte_t *p = &cn->slots[c->mdb.mdb_parent];
                if (p->cap.type == CAP_NULL) return 0;
                if ((c->cap.rights & ~(uint8_t)p->cap.rights) != 0) return 0;
                if (c->mdb.mdb_depth != p->mdb.mdb_depth + 1U) return 0;
            }
            if (c->mdb.mdb_next < EXO_CNODE_SLOTS) {
                if (cn->slots[c->mdb.mdb_next].mdb.mdb_prev != i) return 0;
            }
        }
    }
    if (counted != cn->active_count) return 0;
    if (cn->untyped_used_bytes > cn->untyped_total_bytes) return 0;
    return 1;
}
