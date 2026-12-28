#ifndef JRQ_MOTOR_TBL_H
#define JRQ_MOTOR_TBL_H

#include <stdint.h>
#include <stddef.h>

#define JQ_TBL_MAGIC      0x004C42544D51524AULL
#define JQ_TBL_VERSION    1u
#define JQ_SIZE_48_MASK   ((1ULL << 48) - 1ULL)
#define JQ_TBL_MAX_BYTES  (64ULL * 1024ULL * 1024ULL)

enum {
    JQ_TIER_RAM = 0,
    JQ_TIER_L3  = 1,
    JQ_TIER_L2  = 2,
    JQ_TIER_L1  = 3
};

enum {
    JQ_FLAG_RESIDENT   = 1u << 2,
    JQ_FLAG_SHARED_LIB = 1u << 3,
    JQ_FLAG_USER_CTX   = 1u << 4,
    JQ_FLAG_PIN_REF    = 1u << 5
};

enum {
    JQ_HDR_USER_DOMAIN = 1u << 0
};

typedef struct {
    uint64_t magic;
    uint16_t version;
    uint16_t hdr_flags;
    uint32_t entry_cnt;
    uint64_t table_len;
    uint64_t checksum64;
} jq_tbl_hdr_t;

typedef struct {
    uint64_t packed;
    uint32_t opcode;
    uint32_t policy_id;
    uint64_t code_off;
    uint32_t refcount;
    uint32_t reserved;
} jq_tbl_entry_t;

_Static_assert(sizeof(jq_tbl_hdr_t) == 32, "jq_tbl_hdr_t must be 32 bytes");
_Static_assert(sizeof(jq_tbl_entry_t) == 32, "jq_tbl_entry_t must be 32 bytes");

static inline uint64_t jq_pack_desc(uint16_t ctrl, uint64_t size_bytes) {
    return ((uint64_t)ctrl) | ((size_bytes & JQ_SIZE_48_MASK) << 16);
}

static inline uint16_t jq_get_ctrl(uint64_t packed) {
    return (uint16_t)(packed & 0xFFFFu);
}

static inline uint64_t jq_get_size(uint64_t packed) {
    return (packed >> 16) & JQ_SIZE_48_MASK;
}

uint64_t jq_fnv1a64(const void *data, size_t len);
int jq_validate_tbl_buffer(const void *buf, size_t len, int is_root_domain);
int jq_load_motor_tbl(const char *path, int require_root_owner,
                      void **out_buf, size_t *out_len);

#endif
