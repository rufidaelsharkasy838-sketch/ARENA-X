# ARENA-X API Reference

Header: `#include "arena_x.h"`

All public symbols use the `ax_` / `AX_` prefix and require ISO C17 or newer.

---

## 1. Constants & Macros
- `AX_VERSION_MAJOR`, `AX_VERSION_MINOR`, `AX_VERSION_PATCH` — Library semantic version (`1.0.0`).
- `AX_DEFAULT_CHUNK_SIZE` — Default initial chunk capacity (`65536` bytes / 64 KiB).
- `AX_DEFAULT_ALIGN` — Portable fundamental alignment (`_Alignof(ax_max_align_t)`, 16 bytes on 64-bit Windows).

---

## 2. Enumerations

### `ax_error_t`
Error codes retrieved via `ax_arena_last_error()` and formatted with `ax_error_string()`:
- `AX_OK`: Last operation succeeded.
- `AX_ERR_INVALID_ARG`: `NULL` pointer or invalid enum/parameter.
- `AX_ERR_INVALID_SIZE`: Requested allocation size was `0`.
- `AX_ERR_INVALID_ALIGN`: Alignment was `0` or not a power of two.
- `AX_ERR_OUT_OF_MEMORY`: Fixed arena ran out of space, or system `malloc()` failed.
- `AX_ERR_CAPACITY_LIMIT`: Allocation would exceed `config.max_total_bytes`.
- `AX_ERR_OVERFLOW`: Integer arithmetic overflow prevented safe address/size calculation.
- `AX_ERR_INVALID_CHECKPOINT`: Checkpoint is invalid, belongs to another arena, or was invalidated by `ax_arena_reset()`.
- `AX_ERR_CANARY_CORRUPTED`: `ax_arena_verify_canaries()` detected overwritten guard bytes or malformed canary record.

### `ax_growth_policy_t`
- `AX_GROWTH_NONE`: Single fixed buffer; never allocates extra chunks.
- `AX_GROWTH_FIXED`: Allocates new chunks of `initial_capacity` (or larger if a single request requires it).
- `AX_GROWTH_GEOMETRIC`: Scales each new chunk by `growth_factor_num / growth_factor_den` (clamped by `max_chunk_size` if non-zero).

### `ax_reset_mode_t`
- `AX_RESET_KEEP_CHUNKS`: Resets all chunks to `used = 0` and retains them for zero-malloc reuse.
- `AX_RESET_RELEASE_CHUNKS`: Retains only Chunk 0 and frees all additional chunks.

### `ax_flags_t`
Bitmask flags combined with bitwise OR (`|`):
- `AX_FLAG_NONE` (`0`): Fastest bump allocation, no scrubbing or canaries.
- `AX_FLAG_POISON`: Writes `0xCD` on chunk allocation, `0xDD` on rewind/reset, and `0xFE` right before freeing chunks.
- `AX_FLAG_CANARIES`: Adds metadata records plus 8-byte head/tail canary guards around each allocation.
- `AX_FLAG_ZERO_ON_RESET`: Zero-fills rewound/reset byte ranges (overridden by `AX_FLAG_POISON` if both are set).

---

## 3. Lifecycle Functions

### `ax_config_t ax_config_default(void)`
Returns default configuration: 64 KiB initial capacity, `AX_GROWTH_GEOMETRIC` (`2/1`), unlimited chunk/total caps, `AX_FLAG_NONE`.

### `ax_arena_t *ax_arena_create(const ax_config_t *config)`
Creates a heap-backed arena. Passing `NULL` uses `ax_config_default()`.
- Returns `NULL` if configuration is invalid (e.g., geometric factor `<= 1`, `growth_factor_den == 0`, or `initial_capacity > max_total_bytes`) or if allocation fails.

### `ax_arena_t *ax_arena_create_with_buffer(void *buffer, size_t buffer_size, uint32_t flags)`
Creates a fixed-capacity (`AX_GROWTH_NONE`) arena backed by caller-owned `buffer`.
- `buffer` is never passed to `free()` by `ax_arena_destroy()`; only the small `ax_arena_t` / `ax_chunk_t` descriptors are heap-allocated.
- Returns `NULL` if `buffer == NULL` or `buffer_size == 0`.

### `void ax_arena_destroy(ax_arena_t *arena)`
Destroys the arena, scrubs/frees owned chunks, and releases the arena descriptor. Safe with `NULL`.

---

## 4. Allocation Functions

### `void *ax_alloc(ax_arena_t *arena, size_t size)`
Allocates `size` uninitialized bytes aligned to `AX_DEFAULT_ALIGN`.

### `void *ax_alloc_aligned(ax_arena_t *arena, size_t size, size_t align)`
Allocates `size` uninitialized bytes aligned to `align` (must be a non-zero power of two).

### `void *ax_alloc_zero(ax_arena_t *arena, size_t size)`
Allocates `size` zero-initialized bytes aligned to `AX_DEFAULT_ALIGN`.

### `void *ax_alloc_zero_aligned(ax_arena_t *arena, size_t size, size_t align)`
Allocates `size` zero-initialized bytes aligned to `align`.

### `char *ax_strdup(ax_arena_t *arena, const char *str)`
Allocates `strlen(str) + 1` bytes and copies `str`. Returns `NULL` on `NULL` input (`AX_ERR_INVALID_ARG`) or allocation failure.

### `void *ax_memdup(ax_arena_t *arena, const void *src, size_t size)`
Allocates `size` bytes with default alignment and copies `src`. Returns `NULL` if `src == NULL` (`AX_ERR_INVALID_ARG`) or allocation fails.

---

## 5. Reset & Checkpoint Functions

### `bool ax_arena_reset(ax_arena_t *arena, ax_reset_mode_t mode)`
Resets allocation state to the beginning of Chunk 0, increments `generation` (invalidating older checkpoints), and applies `mode`.

### `ax_checkpoint_t ax_arena_mark(const ax_arena_t *arena)`
Captures a snapshot of the current chunk and offset. Check `cp.valid` before relying on it if `arena` could be `NULL`.

### `bool ax_arena_rewind(ax_arena_t *arena, ax_checkpoint_t checkpoint)`
Restores the arena to `checkpoint`, scrubbing rewound ranges if configured and keeping subsequent chunks warm for reuse.

---

## 6. Diagnostics, Statistics & Chunk Inspection

### `bool ax_arena_get_stats(const ax_arena_t *arena, ax_stats_t *out_stats)`
Populates `out_stats` with reserved/used/requested bytes, alignment waste, canary overhead, skipped tail bytes, peak values, counts, and ratios.

### `bool ax_arena_get_config(const ax_arena_t *arena, ax_config_t *out_config)`
Populates `out_config` with the arena's normalized configuration (`initial_capacity`, `growth_policy`, growth factor, caps, and `flags`).

### `uint64_t ax_arena_generation(const ax_arena_t *arena)`
Returns the current reset generation counter for `arena` (`0` if `NULL`). Increments on every `ax_arena_reset()`.

### `size_t ax_arena_chunk_count(const ax_arena_t *arena)`
Returns the number of chunks attached to `arena` (`0` if `NULL`).

### `bool ax_arena_get_chunk_info(const ax_arena_t *arena, size_t chunk_index, ax_chunk_info_t *out_info)`
Populates `out_info` for `chunk_index` (`0 .. count - 1`). Useful for diagnostics and Task 2 GUI rendering.

### `bool ax_arena_verify_canaries(ax_arena_t *arena, ax_canary_report_t *out_report)`
Walks all canary-guarded allocations across all chunks. Returns `true` if intact (or if `AX_FLAG_CANARIES` is disabled); returns `false` and populates `out_report` on corruption.

### `ax_error_t ax_arena_last_error(const ax_arena_t *arena)`
Returns the most recent `ax_error_t` on `arena` (`AX_ERR_INVALID_ARG` if `NULL`).

### `const char *ax_error_string(ax_error_t err)` / `const char *ax_growth_policy_string(ax_growth_policy_t policy)`
Returns static human-readable strings for error codes and growth policies.

### `void ax_arena_print_report(const ax_arena_t *arena, FILE *stream)`
Prints a formatted multi-line diagnostic report to `stream` (`stdout` if `NULL`).
