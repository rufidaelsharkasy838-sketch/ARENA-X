#include "arena_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct ax_alloc_plan {
    size_t user_offset;
    size_t next_offset;
    size_t align_waste;
    size_t canary_overhead;
} ax_alloc_plan_t;

ax_config_t ax_config_default(void) {
    ax_config_t cfg;
    cfg.initial_capacity = AX_DEFAULT_CHUNK_SIZE;
    cfg.max_chunk_size = 0u;
    cfg.max_total_bytes = 0u;
    cfg.growth_policy = AX_GROWTH_GEOMETRIC;
    cfg.growth_factor_num = 2u;
    cfg.growth_factor_den = 1u;
    cfg.flags = AX_FLAG_NONE;
    return cfg;
}

static bool ax_normalize_config(const ax_config_t *in_cfg, ax_config_t *out_cfg) {
    ax_config_t cfg = (in_cfg != NULL) ? *in_cfg : ax_config_default();

    if (cfg.initial_capacity == 0u) {
        cfg.initial_capacity = AX_DEFAULT_CHUNK_SIZE;
    }

    if (cfg.growth_policy != AX_GROWTH_NONE &&
        cfg.growth_policy != AX_GROWTH_FIXED &&
        cfg.growth_policy != AX_GROWTH_GEOMETRIC) {
        return false;
    }

    if (cfg.growth_policy == AX_GROWTH_GEOMETRIC) {
        if (cfg.growth_factor_num == 0u && cfg.growth_factor_den == 0u) {
            cfg.growth_factor_num = 2u;
            cfg.growth_factor_den = 1u;
        } else if (cfg.growth_factor_den == 0u || cfg.growth_factor_num <= cfg.growth_factor_den) {
            return false;
        }
    }

    if (cfg.max_total_bytes != 0u && cfg.initial_capacity > cfg.max_total_bytes) {
        return false;
    }

    *out_cfg = cfg;
    return true;
}

static ax_chunk_t *ax_chunk_create_owned(size_t capacity, uint32_t flags) {
    ax_chunk_t *chunk = (ax_chunk_t *)calloc(1u, sizeof(ax_chunk_t));
    if (chunk == NULL) {
        return NULL;
    }

    uint8_t *mem = (uint8_t *)malloc(capacity);
    if (mem == NULL) {
        free(chunk);
        return NULL;
    }

    ax_internal_poison_uninit(mem, capacity, flags);

    chunk->base = mem;
    chunk->capacity = capacity;
    chunk->used = 0u;
    chunk->owns_memory = true;
    chunk->next = NULL;
    return chunk;
}

static void ax_chunk_destroy(ax_chunk_t *chunk, uint32_t flags) {
    if (chunk == NULL) {
        return;
    }
    if (chunk->owns_memory && chunk->base != NULL) {
        ax_internal_poison_dead(chunk->base, chunk->capacity, flags);
        free(chunk->base);
    }
    free(chunk);
}

static bool ax_plan_alloc_in_chunk(
    const ax_chunk_t *chunk,
    size_t size,
    size_t align,
    uint32_t flags,
    ax_alloc_plan_t *out_plan,
    ax_error_t *out_err
) {
    const bool use_canaries = (flags & AX_FLAG_CANARIES) != 0u;
    const size_t record_offset = chunk->used;
    const uintptr_t mask = (uintptr_t)align - 1u;

    size_t min_user_offset = record_offset;
    size_t canary_overhead = 0u;
    if (use_canaries) {
        size_t prefix = sizeof(ax_canary_record_t) + sizeof(uint64_t);
        if (!ax_add_size_safe(record_offset, prefix, &min_user_offset)) {
            *out_err = AX_ERR_OVERFLOW;
            return false;
        }
        canary_overhead = AX_CANARY_FIXED_OVERHEAD;
    }

    uintptr_t base_addr = (uintptr_t)chunk->base;
    if (base_addr > UINTPTR_MAX - (uintptr_t)min_user_offset) {
        *out_err = AX_ERR_OVERFLOW;
        return false;
    }

    uintptr_t min_user_addr = base_addr + (uintptr_t)min_user_offset;
    if (min_user_addr > UINTPTR_MAX - mask) {
        *out_err = AX_ERR_OVERFLOW;
        return false;
    }

    uintptr_t aligned_addr = (min_user_addr + mask) & ~mask;
    size_t align_waste = (size_t)(aligned_addr - min_user_addr);

    size_t user_offset = 0u;
    if (!ax_add_size_safe(min_user_offset, align_waste, &user_offset)) {
        *out_err = AX_ERR_OVERFLOW;
        return false;
    }

    size_t tail_end = 0u;
    if (!ax_add_size_safe(user_offset, size, &tail_end)) {
        *out_err = AX_ERR_OVERFLOW;
        return false;
    }

    size_t next_offset = tail_end;
    if (use_canaries) {
        if (!ax_add_size_safe(tail_end, sizeof(uint64_t), &next_offset)) {
            *out_err = AX_ERR_OVERFLOW;
            return false;
        }
    }

    if (next_offset > chunk->capacity) {
        *out_err = AX_ERR_OUT_OF_MEMORY;
        return false;
    }

    out_plan->user_offset = user_offset;
    out_plan->next_offset = next_offset;
    out_plan->align_waste = align_waste;
    out_plan->canary_overhead = canary_overhead;
    *out_err = AX_OK;
    return true;
}

static bool ax_compute_min_chunk_capacity(
    size_t size,
    size_t align,
    uint32_t flags,
    size_t *out_min_cap
) {
    size_t cap = size;
    if (!ax_add_size_safe(cap, align - 1u, &cap)) {
        return false;
    }
    if ((flags & AX_FLAG_CANARIES) != 0u) {
        if (!ax_add_size_safe(cap, AX_CANARY_FIXED_OVERHEAD, &cap)) {
            return false;
        }
    }
    *out_min_cap = cap;
    return true;
}

static bool ax_compute_next_chunk_capacity(
    const ax_arena_t *arena,
    const ax_chunk_t *tail_chunk,
    size_t min_needed,
    size_t *out_capacity,
    ax_error_t *out_err
) {
    const ax_config_t *cfg = &arena->config;
    size_t candidate = cfg->initial_capacity;

    if (cfg->growth_policy == AX_GROWTH_GEOMETRIC) {
        size_t base_cap = tail_chunk != NULL ? tail_chunk->capacity : cfg->initial_capacity;
        size_t scaled = 0u;
        if (ax_mul_size_safe(base_cap, cfg->growth_factor_num, &scaled)) {
            candidate = scaled / cfg->growth_factor_den;
        } else {
            candidate = SIZE_MAX;
        }
        if (cfg->max_chunk_size != 0u && candidate > cfg->max_chunk_size) {
            candidate = cfg->max_chunk_size;
        }
    }

    if (candidate < min_needed) {
        candidate = min_needed;
    }

    if (cfg->max_total_bytes != 0u) {
        if (arena->total_reserved_bytes >= cfg->max_total_bytes) {
            *out_err = AX_ERR_CAPACITY_LIMIT;
            return false;
        }
        size_t remaining = cfg->max_total_bytes - arena->total_reserved_bytes;
        if (min_needed > remaining) {
            *out_err = AX_ERR_CAPACITY_LIMIT;
            return false;
        }
        if (candidate > remaining) {
            candidate = remaining;
        }
    }

    *out_capacity = candidate;
    *out_err = AX_OK;
    return true;
}

static void ax_write_canaries(
    ax_chunk_t *chunk,
    size_t record_offset,
    const ax_alloc_plan_t *plan,
    size_t user_size
) {
    ax_canary_record_t rec;
    rec.magic = AX_CANARY_HEADER_MAGIC;
    rec.user_offset = plan->user_offset;
    rec.user_size = user_size;
    rec.next_offset = plan->next_offset;

    uint64_t head_canary = AX_CANARY_HEAD_MAGIC ^ (uint64_t)plan->user_offset;
    uint64_t tail_canary = AX_CANARY_TAIL_MAGIC ^ (uint64_t)(plan->user_offset + user_size);

    memcpy(chunk->base + record_offset, &rec, sizeof(rec));
    memcpy(chunk->base + plan->user_offset - sizeof(uint64_t), &head_canary, sizeof(head_canary));
    memcpy(chunk->base + plan->user_offset + user_size, &tail_canary, sizeof(tail_canary));
}

ax_arena_t *ax_arena_create(const ax_config_t *config) {
    ax_config_t normalized;
    if (!ax_normalize_config(config, &normalized)) {
        return NULL;
    }

    ax_arena_t *arena = (ax_arena_t *)calloc(1u, sizeof(ax_arena_t));
    if (arena == NULL) {
        return NULL;
    }

    ax_chunk_t *head = ax_chunk_create_owned(normalized.initial_capacity, normalized.flags);
    if (head == NULL) {
        free(arena);
        return NULL;
    }

    arena->config = normalized;
    arena->head = head;
    arena->current = head;
    arena->chunk_count = 1u;
    arena->total_reserved_bytes = head->capacity;
    arena->peak_reserved_bytes = head->capacity;
    arena->generation = 1u;
    arena->last_error = AX_OK;
    return arena;
}

ax_arena_t *ax_arena_create_with_buffer(void *buffer, size_t buffer_size, uint32_t flags) {
    if (buffer == NULL || buffer_size == 0u) {
        return NULL;
    }

    ax_arena_t *arena = (ax_arena_t *)calloc(1u, sizeof(ax_arena_t));
    if (arena == NULL) {
        return NULL;
    }

    ax_chunk_t *head = (ax_chunk_t *)calloc(1u, sizeof(ax_chunk_t));
    if (head == NULL) {
        free(arena);
        return NULL;
    }

    ax_internal_poison_uninit((uint8_t *)buffer, buffer_size, flags);

    head->base = (uint8_t *)buffer;
    head->capacity = buffer_size;
    head->used = 0u;
    head->owns_memory = false;
    head->next = NULL;

    arena->config.initial_capacity = buffer_size;
    arena->config.max_chunk_size = buffer_size;
    arena->config.max_total_bytes = buffer_size;
    arena->config.growth_policy = AX_GROWTH_NONE;
    arena->config.growth_factor_num = 1u;
    arena->config.growth_factor_den = 1u;
    arena->config.flags = flags;

    arena->head = head;
    arena->current = head;
    arena->chunk_count = 1u;
    arena->total_reserved_bytes = buffer_size;
    arena->peak_reserved_bytes = buffer_size;
    arena->generation = 1u;
    arena->last_error = AX_OK;
    return arena;
}

void ax_arena_destroy(ax_arena_t *arena) {
    if (arena == NULL) {
        return;
    }

    ax_chunk_t *chunk = arena->head;
    while (chunk != NULL) {
        ax_chunk_t *next = chunk->next;
        ax_chunk_destroy(chunk, arena->config.flags);
        chunk = next;
    }

    free(arena);
}

void *ax_alloc_aligned(ax_arena_t *arena, size_t size, size_t align) {
    if (arena == NULL) {
        return NULL;
    }

    if (size == 0u) {
        arena->last_error = AX_ERR_INVALID_SIZE;
        arena->failed_alloc_count += 1u;
        return NULL;
    }

    if (!ax_is_power_of_two(align)) {
        arena->last_error = AX_ERR_INVALID_ALIGN;
        arena->failed_alloc_count += 1u;
        return NULL;
    }

    ax_alloc_plan_t plan;
    ax_error_t err = AX_OK;
    ax_chunk_t *target = arena->current;

    if (!ax_plan_alloc_in_chunk(target, size, align, arena->config.flags, &plan, &err)) {
        if (err == AX_ERR_OVERFLOW) {
            arena->last_error = AX_ERR_OVERFLOW;
            arena->failed_alloc_count += 1u;
            return NULL;
        }

        if (arena->config.growth_policy == AX_GROWTH_NONE) {
            arena->last_error = AX_ERR_OUT_OF_MEMORY;
            arena->failed_alloc_count += 1u;
            return NULL;
        }

        /* Try existing pre-allocated chunks after current (e.g., after reset/rewind). */
        ax_chunk_t *probe = target->next;
        ax_chunk_t *found = NULL;
        while (probe != NULL) {
            ax_error_t probe_err = AX_OK;
            if (ax_plan_alloc_in_chunk(probe, size, align, arena->config.flags, &plan, &probe_err)) {
                found = probe;
                break;
            }
            if (probe_err == AX_ERR_OVERFLOW) {
                arena->last_error = AX_ERR_OVERFLOW;
                arena->failed_alloc_count += 1u;
                return NULL;
            }
            target = probe;
            probe = probe->next;
        }

        if (found != NULL) {
            arena->current = found;
            target = found;
        } else {
            size_t min_needed = 0u;
            if (!ax_compute_min_chunk_capacity(size, align, arena->config.flags, &min_needed)) {
                arena->last_error = AX_ERR_OVERFLOW;
                arena->failed_alloc_count += 1u;
                return NULL;
            }

            size_t next_cap = 0u;
            if (!ax_compute_next_chunk_capacity(arena, target, min_needed, &next_cap, &err)) {
                arena->last_error = err;
                arena->failed_alloc_count += 1u;
                return NULL;
            }

            ax_chunk_t *new_chunk = ax_chunk_create_owned(next_cap, arena->config.flags);
            if (new_chunk == NULL) {
                arena->last_error = AX_ERR_OUT_OF_MEMORY;
                arena->failed_alloc_count += 1u;
                return NULL;
            }

            /* Append at tail of chunk list. */
            target->next = new_chunk;
            arena->current = new_chunk;
            arena->chunk_count += 1u;
            arena->total_reserved_bytes += new_chunk->capacity;
            if (arena->total_reserved_bytes > arena->peak_reserved_bytes) {
                arena->peak_reserved_bytes = arena->total_reserved_bytes;
            }

            target = new_chunk;
            if (!ax_plan_alloc_in_chunk(target, size, align, arena->config.flags, &plan, &err)) {
                arena->last_error = err;
                arena->failed_alloc_count += 1u;
                return NULL;
            }
        }
    }

    const size_t record_offset = target->used;
    const size_t delta_used = plan.next_offset - record_offset;

    if ((arena->config.flags & AX_FLAG_CANARIES) != 0u) {
        ax_write_canaries(target, record_offset, &plan, size);
    }

    target->used = plan.next_offset;
    target->live_requested_bytes += size;
    target->alignment_waste_bytes += plan.align_waste;
    target->canary_overhead_bytes += plan.canary_overhead;
    target->alloc_count += 1u;

    arena->total_used_bytes += delta_used;
    arena->live_requested_bytes += size;
    arena->alignment_waste_bytes += plan.align_waste;
    arena->canary_overhead_bytes += plan.canary_overhead;
    arena->alloc_count += 1u;
    arena->live_alloc_count += 1u;

    if (arena->total_used_bytes > arena->peak_used_bytes) {
        arena->peak_used_bytes = arena->total_used_bytes;
    }

    arena->last_error = AX_OK;
    return (void *)(target->base + plan.user_offset);
}

void *ax_alloc(ax_arena_t *arena, size_t size) {
    return ax_alloc_aligned(arena, size, AX_DEFAULT_ALIGN);
}

void *ax_alloc_zero_aligned(ax_arena_t *arena, size_t size, size_t align) {
    void *ptr = ax_alloc_aligned(arena, size, align);
    if (ptr != NULL) {
        memset(ptr, 0, size);
    }
    return ptr;
}

void *ax_alloc_zero(ax_arena_t *arena, size_t size) {
    return ax_alloc_zero_aligned(arena, size, AX_DEFAULT_ALIGN);
}

char *ax_strdup(ax_arena_t *arena, const char *str) {
    if (arena == NULL) {
        return NULL;
    }
    if (str == NULL) {
        arena->last_error = AX_ERR_INVALID_ARG;
        arena->failed_alloc_count += 1u;
        return NULL;
    }
    size_t len = strlen(str);
    char *copy = (char *)ax_alloc_aligned(arena, len + 1u, _Alignof(char));
    if (copy != NULL) {
        memcpy(copy, str, len + 1u);
    }
    return copy;
}

void *ax_memdup(ax_arena_t *arena, const void *src, size_t size) {
    if (arena == NULL) {
        return NULL;
    }
    if (src == NULL) {
        arena->last_error = AX_ERR_INVALID_ARG;
        arena->failed_alloc_count += 1u;
        return NULL;
    }
    void *copy = ax_alloc(arena, size);
    if (copy != NULL) {
        memcpy(copy, src, size);
    }
    return copy;
}

bool ax_arena_reset(ax_arena_t *arena, ax_reset_mode_t mode) {
    if (arena == NULL) {
        return false;
    }
    if (mode != AX_RESET_KEEP_CHUNKS && mode != AX_RESET_RELEASE_CHUNKS) {
        arena->last_error = AX_ERR_INVALID_ARG;
        return false;
    }

    ax_chunk_t *head = arena->head;
    if (mode == AX_RESET_RELEASE_CHUNKS && head != NULL) {
        ax_chunk_t *extra = head->next;
        head->next = NULL;
        while (extra != NULL) {
            ax_chunk_t *next = extra->next;
            arena->total_reserved_bytes -= extra->capacity;
            arena->chunk_count -= 1u;
            ax_chunk_destroy(extra, arena->config.flags);
            extra = next;
        }
    }

    ax_chunk_t *chunk = arena->head;
    while (chunk != NULL) {
        if (chunk->used > 0u) {
            ax_internal_scrub_range(chunk->base, chunk->used, arena->config.flags, true);
        }
        chunk->used = 0u;
        chunk->live_requested_bytes = 0u;
        chunk->alignment_waste_bytes = 0u;
        chunk->canary_overhead_bytes = 0u;
        chunk->alloc_count = 0u;
        chunk = chunk->next;
    }

    arena->current = arena->head;
    arena->total_used_bytes = 0u;
    arena->live_requested_bytes = 0u;
    arena->alignment_waste_bytes = 0u;
    arena->canary_overhead_bytes = 0u;
    arena->live_alloc_count = 0u;
    arena->reset_count += 1u;
    arena->generation += 1u;
    arena->last_error = AX_OK;
    return true;
}

ax_checkpoint_t ax_arena_mark(const ax_arena_t *arena) {
    ax_checkpoint_t cp;
    memset(&cp, 0, sizeof(cp));
    if (arena == NULL || arena->current == NULL) {
        cp.valid = false;
        return cp;
    }

    cp.arena = arena;
    cp.generation = arena->generation;
    cp.chunk_index = ax_internal_chunk_index(arena, arena->current);
    cp.chunk_used = arena->current->used;
    cp.chunk_live_requested = arena->current->live_requested_bytes;
    cp.chunk_alignment_waste = arena->current->alignment_waste_bytes;
    cp.chunk_canary_overhead = arena->current->canary_overhead_bytes;
    cp.chunk_alloc_count = arena->current->alloc_count;
    cp.live_requested_bytes = arena->live_requested_bytes;
    cp.live_alloc_count = arena->live_alloc_count;
    cp.alignment_waste_bytes = arena->alignment_waste_bytes;
    cp.canary_overhead_bytes = arena->canary_overhead_bytes;
    cp.skipped_tail_bytes = ax_internal_skipped_tail_bytes(arena);
    cp.valid = true;
    return cp;
}

bool ax_arena_rewind(ax_arena_t *arena, ax_checkpoint_t checkpoint) {
    if (arena == NULL) {
        return false;
    }

    if (!checkpoint.valid ||
        checkpoint.arena != arena ||
        checkpoint.generation != arena->generation ||
        checkpoint.chunk_index >= arena->chunk_count) {
        arena->last_error = AX_ERR_INVALID_CHECKPOINT;
        return false;
    }

    size_t current_index = ax_internal_chunk_index(arena, arena->current);
    if (checkpoint.chunk_index > current_index) {
        arena->last_error = AX_ERR_INVALID_CHECKPOINT;
        return false;
    }

    ax_chunk_t *target = arena->head;
    for (size_t i = 0u; i < checkpoint.chunk_index && target != NULL; ++i) {
        target = target->next;
    }

    if (target == NULL || checkpoint.chunk_used > target->used) {
        arena->last_error = AX_ERR_INVALID_CHECKPOINT;
        return false;
    }

    /* Scrub and reset all chunks strictly after target chunk. */
    ax_chunk_t *after = target->next;
    while (after != NULL) {
        if (after->used > 0u) {
            ax_internal_scrub_range(after->base, after->used, arena->config.flags, true);
        }
        after->used = 0u;
        after->live_requested_bytes = 0u;
        after->alignment_waste_bytes = 0u;
        after->canary_overhead_bytes = 0u;
        after->alloc_count = 0u;
        after = after->next;
    }

    /* Scrub rewound tail of target chunk. */
    if (target->used > checkpoint.chunk_used) {
        size_t rewound_len = target->used - checkpoint.chunk_used;
        ax_internal_scrub_range(
            target->base + checkpoint.chunk_used,
            rewound_len,
            arena->config.flags,
            true
        );
    }

    target->used = checkpoint.chunk_used;
    target->live_requested_bytes = checkpoint.chunk_live_requested;
    target->alignment_waste_bytes = checkpoint.chunk_alignment_waste;
    target->canary_overhead_bytes = checkpoint.chunk_canary_overhead;
    target->alloc_count = checkpoint.chunk_alloc_count;

    arena->current = target;
    arena->live_requested_bytes = checkpoint.live_requested_bytes;
    arena->live_alloc_count = checkpoint.live_alloc_count;
    arena->alignment_waste_bytes = checkpoint.alignment_waste_bytes;
    arena->canary_overhead_bytes = checkpoint.canary_overhead_bytes;

    /* Recompute exact total_used_bytes across chunks up to target. */
    size_t recomputed_used = 0u;
    ax_chunk_t *iter = arena->head;
    while (iter != NULL) {
        recomputed_used += iter->used;
        if (iter == target) {
            break;
        }
        iter = iter->next;
    }
    arena->total_used_bytes = recomputed_used;
    arena->rewind_count += 1u;
    arena->last_error = AX_OK;
    return true;
}
