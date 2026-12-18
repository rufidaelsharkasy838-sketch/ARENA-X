#ifndef ARENA_INTERNAL_H
#define ARENA_INTERNAL_H

#include "arena_x.h"

#define AX_POISON_UNINIT ((uint8_t)0xCDu)
#define AX_POISON_FREED  ((uint8_t)0xDDu)
#define AX_POISON_DEAD   ((uint8_t)0xFEu)

#define AX_CANARY_HEADER_MAGIC UINT64_C(0xA2E4A001CA4A2101)
#define AX_CANARY_HEAD_MAGIC   UINT64_C(0xCAFEBABE1337BEEF)
#define AX_CANARY_TAIL_MAGIC   UINT64_C(0xDEADC0DEFEEDFACE)

typedef struct ax_canary_record {
    uint64_t magic;
    size_t user_offset;
    size_t user_size;
    size_t next_offset;
} ax_canary_record_t;

#define AX_CANARY_FIXED_OVERHEAD (sizeof(ax_canary_record_t) + (2u * sizeof(uint64_t)))

typedef struct ax_chunk {
    uint8_t *base;
    size_t capacity;
    size_t used;
    size_t live_requested_bytes;
    size_t alignment_waste_bytes;
    size_t canary_overhead_bytes;
    size_t alloc_count;
    bool owns_memory;
    struct ax_chunk *next;
} ax_chunk_t;

struct ax_arena {
    ax_config_t config;
    ax_chunk_t *head;
    ax_chunk_t *current;
    size_t chunk_count;
    size_t total_reserved_bytes;
    size_t total_used_bytes;
    size_t live_requested_bytes;
    size_t alignment_waste_bytes;
    size_t canary_overhead_bytes;
    size_t peak_used_bytes;
    size_t peak_reserved_bytes;
    size_t alloc_count;
    size_t live_alloc_count;
    size_t failed_alloc_count;
    size_t reset_count;
    size_t rewind_count;
    size_t canary_failure_count;
    uint64_t generation;
    ax_error_t last_error;
};

static inline bool ax_is_power_of_two(size_t value) {
    return value != 0u && (value & (value - 1u)) == 0u;
}

static inline bool ax_add_size_safe(size_t a, size_t b, size_t *out) {
    if (a > SIZE_MAX - b) {
        return false;
    }
    *out = a + b;
    return true;
}

static inline bool ax_mul_size_safe(size_t a, size_t b, size_t *out) {
    if (a != 0u && b > SIZE_MAX / a) {
        return false;
    }
    *out = a * b;
    return true;
}

void ax_internal_scrub_range(uint8_t *ptr, size_t len, uint32_t flags, bool is_release);
void ax_internal_poison_uninit(uint8_t *ptr, size_t len, uint32_t flags);
void ax_internal_poison_dead(uint8_t *ptr, size_t len, uint32_t flags);
size_t ax_internal_chunk_index(const ax_arena_t *arena, const ax_chunk_t *target);
size_t ax_internal_skipped_tail_bytes(const ax_arena_t *arena);

#endif /* ARENA_INTERNAL_H */
