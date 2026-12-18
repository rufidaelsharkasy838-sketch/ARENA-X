#ifndef ARENA_X_H
#define ARENA_X_H

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AX_VERSION_MAJOR 1
#define AX_VERSION_MINOR 0
#define AX_VERSION_PATCH 0

/** Default initial chunk size (64 KiB) when config.initial_capacity == 0. */
#define AX_DEFAULT_CHUNK_SIZE ((size_t)(64u * 1024u))

/** Portable maximum fundamental alignment type across C17 compilers/CRTs. */
typedef union ax_max_align {
    long long ll;
    long double ld;
    void *ptr;
} ax_max_align_t;

/** Default alignment matching standard fundamental alignment (typically 16 bytes on x64). */
#define AX_DEFAULT_ALIGN (_Alignof(ax_max_align_t))

/** Opaque arena allocator handle. */
typedef struct ax_arena ax_arena_t;

/** Error codes reported by ARENA-X operations. */
typedef enum ax_error {
    AX_OK = 0,
    AX_ERR_INVALID_ARG,
    AX_ERR_INVALID_SIZE,
    AX_ERR_INVALID_ALIGN,
    AX_ERR_OUT_OF_MEMORY,
    AX_ERR_CAPACITY_LIMIT,
    AX_ERR_OVERFLOW,
    AX_ERR_INVALID_CHECKPOINT,
    AX_ERR_CANARY_CORRUPTED
} ax_error_t;

/** Chunk growth policy when the current chunk lacks space for an allocation. */
typedef enum ax_growth_policy {
    /** Fixed single-buffer arena: never allocates additional chunks. */
    AX_GROWTH_NONE = 0,
    /** Fixed-size growth: each new chunk uses initial_capacity (or needed size if larger). */
    AX_GROWTH_FIXED,
    /** Geometric growth: each new chunk scales by growth_factor_num / growth_factor_den. */
    AX_GROWTH_GEOMETRIC
} ax_growth_policy_t;

/** Reset behavior for multi-chunk arenas. */
typedef enum ax_reset_mode {
    /** Keep all allocated chunks and reset their offsets to 0 for zero-malloc reuse. */
    AX_RESET_KEEP_CHUNKS = 0,
    /** Keep only the first chunk and free any additional chunks back to the system. */
    AX_RESET_RELEASE_CHUNKS
} ax_reset_mode_t;

/** Optional diagnostic and safety behavior flags. */
typedef enum ax_flags {
    AX_FLAG_NONE = 0u,
    /**
     * Poison chunk memory with deterministic byte patterns:
     * - 0xCD on chunk allocation (uninitialized)
     * - 0xDD on rewind/reset (freed within arena)
     * - 0xFE immediately before freeing a chunk on release/destroy
     * Takes precedence over AX_FLAG_ZERO_ON_RESET if both are set.
     */
    AX_FLAG_POISON = 1u << 0,
    /**
     * Surround each allocation with 8-byte head and tail canary guards and
     * an internal record so ax_arena_verify_canaries() can detect adjacent
     * buffer underflows and overflows.
     */
    AX_FLAG_CANARIES = 1u << 1,
    /** Zero-fill previously used bytes on rewind/reset (unless AX_FLAG_POISON is set). */
    AX_FLAG_ZERO_ON_RESET = 1u << 2
} ax_flags_t;

/** Configuration used to create an arena via ax_arena_create(). */
typedef struct ax_config {
    size_t initial_capacity;
    size_t max_chunk_size;
    size_t max_total_bytes;
    ax_growth_policy_t growth_policy;
    size_t growth_factor_num;
    size_t growth_factor_den;
    uint32_t flags;
} ax_config_t;

/** Snapshot handle for temporary allocation scopes (mark / rewind). */
typedef struct ax_checkpoint {
    const ax_arena_t *arena;
    uint64_t generation;
    size_t chunk_index;
    size_t chunk_used;
    size_t chunk_live_requested;
    size_t chunk_alignment_waste;
    size_t chunk_canary_overhead;
    size_t chunk_alloc_count;
    size_t live_requested_bytes;
    size_t live_alloc_count;
    size_t alignment_waste_bytes;
    size_t canary_overhead_bytes;
    size_t skipped_tail_bytes;
    bool valid;
} ax_checkpoint_t;

/** Aggregate memory usage, fragmentation, and allocation statistics. */
typedef struct ax_stats {
    size_t chunk_count;
    size_t total_reserved_bytes;
    size_t total_used_bytes;
    size_t unused_tail_bytes;
    size_t live_requested_bytes;
    size_t alignment_waste_bytes;
    size_t canary_overhead_bytes;
    size_t skipped_tail_bytes;
    size_t peak_used_bytes;
    size_t peak_reserved_bytes;
    size_t alloc_count;
    size_t live_alloc_count;
    size_t failed_alloc_count;
    size_t reset_count;
    size_t rewind_count;
    size_t canary_failure_count;
    double utilization_ratio;
    double internal_fragmentation_ratio;
} ax_stats_t;

/** Per-chunk snapshot for diagnostics, telemetry, and GUI visualization. */
typedef struct ax_chunk_info {
    size_t index;
    uintptr_t base_address;
    size_t capacity;
    size_t used;
    size_t live_requested_bytes;
    size_t alignment_waste_bytes;
    size_t canary_overhead_bytes;
    size_t skipped_tail_bytes;
    size_t alloc_count;
    bool owns_memory;
    bool is_current;
} ax_chunk_info_t;

/** Result of walking all canary-guarded allocations in an arena. */
typedef struct ax_canary_report {
    bool ok;
    size_t checked_allocs;
    size_t corrupted_allocs;
    size_t first_bad_chunk;
    size_t first_bad_offset;
} ax_canary_report_t;

/** Return a default configuration (64 KiB initial, geometric 2x growth, no flags). */
ax_config_t ax_config_default(void);

/**
 * Create a new heap-backed arena with the given configuration.
 * Passing NULL uses ax_config_default().
 * Returns NULL on invalid configuration or allocation failure.
 */
ax_arena_t *ax_arena_create(const ax_config_t *config);

/**
 * Create a fixed-capacity arena backed by a caller-supplied buffer.
 * The caller remains responsible for the lifetime of `buffer`, which is never
 * freed by ax_arena_destroy(). The small arena descriptor is heap-allocated.
 * Returns NULL if buffer is NULL or buffer_size == 0.
 */
ax_arena_t *ax_arena_create_with_buffer(void *buffer, size_t buffer_size, uint32_t flags);

/** Destroy an arena and release all owned chunk memory. Safe to call with NULL. */
void ax_arena_destroy(ax_arena_t *arena);

/** Allocate `size` bytes with default alignment (AX_DEFAULT_ALIGN). */
void *ax_alloc(ax_arena_t *arena, size_t size);

/**
 * Allocate `size` bytes aligned to `align` (must be a non-zero power of two).
 * Returns NULL on invalid arguments, overflow, or capacity exhaustion.
 */
void *ax_alloc_aligned(ax_arena_t *arena, size_t size, size_t align);

/** Allocate `size` zero-initialized bytes with default alignment. */
void *ax_alloc_zero(ax_arena_t *arena, size_t size);

/** Allocate `size` zero-initialized bytes aligned to `align`. */
void *ax_alloc_zero_aligned(ax_arena_t *arena, size_t size, size_t align);

/** Duplicate a NUL-terminated C string into the arena. */
char *ax_strdup(ax_arena_t *arena, const char *str);

/** Duplicate `size` bytes from `src` into the arena with default alignment. */
void *ax_memdup(ax_arena_t *arena, const void *src, size_t size);

/**
 * Reset the arena so all memory can be reused from the beginning.
 * Invalidates all previously captured checkpoints.
 * Returns false if arena is NULL or mode is invalid.
 */
bool ax_arena_reset(ax_arena_t *arena, ax_reset_mode_t mode);

/**
 * Capture a checkpoint representing the arena's current allocation position.
 * Returns a checkpoint with `valid == false` if arena is NULL.
 */
ax_checkpoint_t ax_arena_mark(const ax_arena_t *arena);

/**
 * Rewind the arena back to a previously captured checkpoint.
 * Fails if the checkpoint belongs to another arena, was invalidated by a reset,
 * or points past the current position.
 */
bool ax_arena_rewind(ax_arena_t *arena, ax_checkpoint_t checkpoint);

/** Populate `out_stats` with current usage, fragmentation, and lifetime stats. */
bool ax_arena_get_stats(const ax_arena_t *arena, ax_stats_t *out_stats);

/** Populate `out_config` with the normalized configuration of `arena`. */
bool ax_arena_get_config(const ax_arena_t *arena, ax_config_t *out_config);

/** Return the current reset generation counter for `arena` (0 if NULL). */
uint64_t ax_arena_generation(const ax_arena_t *arena);

/** Return the number of chunks currently owned/attached to the arena (0 if NULL). */
size_t ax_arena_chunk_count(const ax_arena_t *arena);

/** Populate `out_info` for the chunk at `chunk_index` (0-based). */
bool ax_arena_get_chunk_info(const ax_arena_t *arena, size_t chunk_index, ax_chunk_info_t *out_info);

/**
 * Verify all canary guards across all chunks in the arena.
 * If AX_FLAG_CANARIES is not enabled, returns true with checked_allocs == 0.
 * If corruption is detected, returns false, updates arena->last_error to
 * AX_ERR_CANARY_CORRUPTED, increments canary_failure_count, and fills out_report.
 */
bool ax_arena_verify_canaries(ax_arena_t *arena, ax_canary_report_t *out_report);

/** Return the last error recorded on `arena` (AX_ERR_INVALID_ARG if NULL). */
ax_error_t ax_arena_last_error(const ax_arena_t *arena);

/** Return a static human-readable string describing `err`. */
const char *ax_error_string(ax_error_t err);

/** Return a static human-readable string describing `policy`. */
const char *ax_growth_policy_string(ax_growth_policy_t policy);

/** Print a formatted diagnostic summary of the arena to `stream`. */
void ax_arena_print_report(const ax_arena_t *arena, FILE *stream);

#ifdef __cplusplus
}
#endif

#endif /* ARENA_X_H */
