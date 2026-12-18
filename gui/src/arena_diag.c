#include "arena_internal.h"

#include <string.h>

void ax_internal_scrub_range(uint8_t *ptr, size_t len, uint32_t flags, bool is_release) {
    if (ptr == NULL || len == 0u) {
        return;
    }
    if ((flags & AX_FLAG_POISON) != 0u) {
        memset(ptr, is_release ? AX_POISON_FREED : AX_POISON_UNINIT, len);
    } else if (is_release && (flags & AX_FLAG_ZERO_ON_RESET) != 0u) {
        memset(ptr, 0, len);
    }
}

void ax_internal_poison_uninit(uint8_t *ptr, size_t len, uint32_t flags) {
    if (ptr == NULL || len == 0u) {
        return;
    }
    if ((flags & AX_FLAG_POISON) != 0u) {
        memset(ptr, AX_POISON_UNINIT, len);
    }
}

void ax_internal_poison_dead(uint8_t *ptr, size_t len, uint32_t flags) {
    if (ptr == NULL || len == 0u) {
        return;
    }
    if ((flags & AX_FLAG_POISON) != 0u) {
        memset(ptr, AX_POISON_DEAD, len);
    }
}

size_t ax_internal_chunk_index(const ax_arena_t *arena, const ax_chunk_t *target) {
    size_t idx = 0u;
    const ax_chunk_t *iter = arena->head;
    while (iter != NULL) {
        if (iter == target) {
            return idx;
        }
        idx += 1u;
        iter = iter->next;
    }
    return SIZE_MAX;
}

size_t ax_internal_skipped_tail_bytes(const ax_arena_t *arena) {
    size_t skipped = 0u;
    const ax_chunk_t *iter = arena->head;
    while (iter != NULL && iter != arena->current) {
        if (iter->capacity >= iter->used) {
            skipped += (iter->capacity - iter->used);
        }
        iter = iter->next;
    }
    return skipped;
}

bool ax_arena_get_stats(const ax_arena_t *arena, ax_stats_t *out_stats) {
    if (arena == NULL || out_stats == NULL) {
        return false;
    }

    size_t skipped = ax_internal_skipped_tail_bytes(arena);
    size_t unused_tail = (arena->total_reserved_bytes >= arena->total_used_bytes)
                             ? (arena->total_reserved_bytes - arena->total_used_bytes)
                             : 0u;

    out_stats->chunk_count = arena->chunk_count;
    out_stats->total_reserved_bytes = arena->total_reserved_bytes;
    out_stats->total_used_bytes = arena->total_used_bytes;
    out_stats->unused_tail_bytes = unused_tail;
    out_stats->live_requested_bytes = arena->live_requested_bytes;
    out_stats->alignment_waste_bytes = arena->alignment_waste_bytes;
    out_stats->canary_overhead_bytes = arena->canary_overhead_bytes;
    out_stats->skipped_tail_bytes = skipped;
    out_stats->peak_used_bytes = arena->peak_used_bytes;
    out_stats->peak_reserved_bytes = arena->peak_reserved_bytes;
    out_stats->alloc_count = arena->alloc_count;
    out_stats->live_alloc_count = arena->live_alloc_count;
    out_stats->failed_alloc_count = arena->failed_alloc_count;
    out_stats->reset_count = arena->reset_count;
    out_stats->rewind_count = arena->rewind_count;
    out_stats->canary_failure_count = arena->canary_failure_count;

    out_stats->utilization_ratio =
        arena->total_reserved_bytes > 0u
            ? (double)arena->live_requested_bytes / (double)arena->total_reserved_bytes
            : 0.0;

    size_t denom = arena->total_used_bytes + skipped;
    size_t overhead = arena->alignment_waste_bytes + arena->canary_overhead_bytes + skipped;
    out_stats->internal_fragmentation_ratio =
        denom > 0u ? (double)overhead / (double)denom : 0.0;

    return true;
}

bool ax_arena_get_config(const ax_arena_t *arena, ax_config_t *out_config) {
    if (arena == NULL || out_config == NULL) {
        return false;
    }
    *out_config = arena->config;
    return true;
}

uint64_t ax_arena_generation(const ax_arena_t *arena) {
    if (arena == NULL) {
        return 0u;
    }
    return arena->generation;
}

size_t ax_arena_chunk_count(const ax_arena_t *arena) {
    if (arena == NULL) {
        return 0u;
    }
    return arena->chunk_count;
}

bool ax_arena_get_chunk_info(const ax_arena_t *arena, size_t chunk_index, ax_chunk_info_t *out_info) {
    if (arena == NULL || out_info == NULL || chunk_index >= arena->chunk_count) {
        return false;
    }

    const ax_chunk_t *iter = arena->head;
    bool before_current = true;
    for (size_t i = 0u; i < chunk_index && iter != NULL; ++i) {
        if (iter == arena->current) {
            before_current = false;
        }
        iter = iter->next;
    }

    if (iter == NULL) {
        return false;
    }

    bool is_curr = (iter == arena->current);
    size_t skipped = (before_current && !is_curr && iter->capacity >= iter->used)
                         ? (iter->capacity - iter->used)
                         : 0u;

    out_info->index = chunk_index;
    out_info->base_address = (uintptr_t)iter->base;
    out_info->capacity = iter->capacity;
    out_info->used = iter->used;
    out_info->live_requested_bytes = iter->live_requested_bytes;
    out_info->alignment_waste_bytes = iter->alignment_waste_bytes;
    out_info->canary_overhead_bytes = iter->canary_overhead_bytes;
    out_info->skipped_tail_bytes = skipped;
    out_info->alloc_count = iter->alloc_count;
    out_info->owns_memory = iter->owns_memory;
    out_info->is_current = is_curr;
    return true;
}

bool ax_arena_verify_canaries(ax_arena_t *arena, ax_canary_report_t *out_report) {
    ax_canary_report_t local_report;
    memset(&local_report, 0, sizeof(local_report));
    local_report.ok = true;

    if (arena == NULL) {
        local_report.ok = false;
        if (out_report != NULL) {
            *out_report = local_report;
        }
        return false;
    }

    if ((arena->config.flags & AX_FLAG_CANARIES) == 0u) {
        arena->last_error = AX_OK;
        if (out_report != NULL) {
            *out_report = local_report;
        }
        return true;
    }

    const ax_chunk_t *chunk = arena->head;
    size_t chunk_idx = 0u;

    while (chunk != NULL) {
        size_t offset = 0u;
        while (offset < chunk->used) {
            if (chunk->used - offset < sizeof(ax_canary_record_t)) {
                if (local_report.ok) {
                    local_report.ok = false;
                    local_report.first_bad_chunk = chunk_idx;
                    local_report.first_bad_offset = offset;
                }
                local_report.corrupted_allocs += 1u;
                break;
            }

            ax_canary_record_t rec;
            memcpy(&rec, chunk->base + offset, sizeof(rec));

            bool rec_valid =
                (rec.magic == AX_CANARY_HEADER_MAGIC) &&
                (rec.next_offset > offset) &&
                (rec.next_offset <= chunk->used) &&
                (rec.user_offset >= offset + sizeof(ax_canary_record_t) + sizeof(uint64_t)) &&
                (rec.user_offset < rec.next_offset) &&
                (rec.next_offset - rec.user_offset > sizeof(uint64_t)) &&
                (rec.user_size == rec.next_offset - rec.user_offset - sizeof(uint64_t));

            if (!rec_valid) {
                if (local_report.ok) {
                    local_report.ok = false;
                    local_report.first_bad_chunk = chunk_idx;
                    local_report.first_bad_offset = offset;
                }
                local_report.corrupted_allocs += 1u;
                break;
            }

            uint64_t head_canary = 0u;
            uint64_t tail_canary = 0u;
            memcpy(&head_canary, chunk->base + rec.user_offset - sizeof(uint64_t), sizeof(head_canary));
            memcpy(&tail_canary, chunk->base + rec.user_offset + rec.user_size, sizeof(tail_canary));

            uint64_t expected_head = AX_CANARY_HEAD_MAGIC ^ (uint64_t)rec.user_offset;
            uint64_t expected_tail = AX_CANARY_TAIL_MAGIC ^ (uint64_t)(rec.user_offset + rec.user_size);

            local_report.checked_allocs += 1u;
            if (head_canary != expected_head || tail_canary != expected_tail) {
                if (local_report.ok) {
                    local_report.ok = false;
                    local_report.first_bad_chunk = chunk_idx;
                    local_report.first_bad_offset = rec.user_offset;
                }
                local_report.corrupted_allocs += 1u;
            }

            offset = rec.next_offset;
        }

        chunk = chunk->next;
        chunk_idx += 1u;
    }

    if (!local_report.ok) {
        arena->last_error = AX_ERR_CANARY_CORRUPTED;
        arena->canary_failure_count += 1u;
    } else {
        arena->last_error = AX_OK;
    }

    if (out_report != NULL) {
        *out_report = local_report;
    }
    return local_report.ok;
}

ax_error_t ax_arena_last_error(const ax_arena_t *arena) {
    if (arena == NULL) {
        return AX_ERR_INVALID_ARG;
    }
    return arena->last_error;
}

const char *ax_error_string(ax_error_t err) {
    switch (err) {
    case AX_OK:
        return "AX_OK";
    case AX_ERR_INVALID_ARG:
        return "AX_ERR_INVALID_ARG";
    case AX_ERR_INVALID_SIZE:
        return "AX_ERR_INVALID_SIZE";
    case AX_ERR_INVALID_ALIGN:
        return "AX_ERR_INVALID_ALIGN";
    case AX_ERR_OUT_OF_MEMORY:
        return "AX_ERR_OUT_OF_MEMORY";
    case AX_ERR_CAPACITY_LIMIT:
        return "AX_ERR_CAPACITY_LIMIT";
    case AX_ERR_OVERFLOW:
        return "AX_ERR_OVERFLOW";
    case AX_ERR_INVALID_CHECKPOINT:
        return "AX_ERR_INVALID_CHECKPOINT";
    case AX_ERR_CANARY_CORRUPTED:
        return "AX_ERR_CANARY_CORRUPTED";
    default:
        return "AX_ERR_UNKNOWN";
    }
}

const char *ax_growth_policy_string(ax_growth_policy_t policy) {
    switch (policy) {
    case AX_GROWTH_NONE:
        return "NONE";
    case AX_GROWTH_FIXED:
        return "FIXED";
    case AX_GROWTH_GEOMETRIC:
        return "GEOMETRIC";
    default:
        return "UNKNOWN";
    }
}

void ax_arena_print_report(const ax_arena_t *arena, FILE *stream) {
    if (stream == NULL) {
        stream = stdout;
    }
    if (arena == NULL) {
        fprintf(stream, "ARENA-X Report: <NULL arena>\n");
        return;
    }

    ax_stats_t stats;
    if (!ax_arena_get_stats(arena, &stats)) {
        return;
    }

    fprintf(stream, "=== ARENA-X Diagnostic Report ===\n");
    fprintf(stream, "Policy          : %s\n", ax_growth_policy_string(arena->config.growth_policy));
    fprintf(stream, "Flags           : poison=%s, canaries=%s, zero_on_reset=%s\n",
            (arena->config.flags & AX_FLAG_POISON) ? "ON" : "OFF",
            (arena->config.flags & AX_FLAG_CANARIES) ? "ON" : "OFF",
            (arena->config.flags & AX_FLAG_ZERO_ON_RESET) ? "ON" : "OFF");
    fprintf(stream, "Chunks          : %zu\n", stats.chunk_count);
    fprintf(stream, "Reserved / Used : %zu / %zu bytes (unused tail: %zu)\n",
            stats.total_reserved_bytes, stats.total_used_bytes, stats.unused_tail_bytes);
    fprintf(stream, "Live Requested  : %zu bytes (%zu live allocs, %zu total allocs)\n",
            stats.live_requested_bytes, stats.live_alloc_count, stats.alloc_count);
    fprintf(stream, "Alignment Waste : %zu bytes\n", stats.alignment_waste_bytes);
    fprintf(stream, "Canary Overhead : %zu bytes\n", stats.canary_overhead_bytes);
    fprintf(stream, "Skipped Tail    : %zu bytes\n", stats.skipped_tail_bytes);
    fprintf(stream, "Peak Used/Resv  : %zu / %zu bytes\n",
            stats.peak_used_bytes, stats.peak_reserved_bytes);
    fprintf(stream, "Utilization     : %.2f%%\n", stats.utilization_ratio * 100.0);
    fprintf(stream, "Internal Frag   : %.2f%%\n", stats.internal_fragmentation_ratio * 100.0);
    fprintf(stream, "Resets/Rewinds  : %zu / %zu (failed allocs: %zu)\n",
            stats.reset_count, stats.rewind_count, stats.failed_alloc_count);
}
