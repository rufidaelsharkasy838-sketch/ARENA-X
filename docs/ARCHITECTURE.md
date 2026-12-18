# ARENA-X Architecture

## 1. Design Philosophy
**ARENA-X** is a deterministic, zero-global-state ISO C17 arena (region-based) memory allocator designed for:
- High-throughput bulk and frame-scoped allocations (`O(1)` bump pointer fast path).
- Explicit lifetime management via `ax_arena_reset()` and `ax_arena_rewind()`.
- Clean instrumentation and per-chunk introspection so a graphical inspector (Task 2 Raylib GUI) can render live memory layouts without touching private library internals.

---

## 2. Module Layout
| File | Responsibility |
| :--- | :--- |
| `include/arena_x.h` | Public C17 API, configuration structs, error codes, checkpoint types, statistics, and chunk snapshot structs. |
| `src/arena_internal.h` | Private `ax_arena` and `ax_chunk` definitions, overflow-safe arithmetic helpers, poison constants, and canary record layout. |
| `src/arena_core.c` | Arena lifecycle, external buffer attachment, aligned bump allocation, chunk growth policies (`NONE`, `FIXED`, `GEOMETRIC`), reset modes, and checkpoint/rewind. |
| `src/arena_diag.c` | Memory scrubbing/poisoning, canary verification walker, fragmentation and utilization metrics, chunk info snapshots, and formatted diagnostic reporting. |

---

## 3. Memory Model

### 3.1 Arena and Chunk Chain
An `ax_arena_t` manages a singly-linked list of `ax_chunk_t` blocks:

```text
ax_arena_t
  ├── config (policy, growth ratio, caps, flags)
  ├── head ──▶ [ Chunk 0 ] ──▶ [ Chunk 1 ] ──▶ [ Chunk 2 ] ──▶ NULL
  ├── current ──────────────────────▲
  └── aggregate counters (reserved, used, requested, alignment waste, canary overhead, peak, generation)
```

- **Fixed single-buffer mode (`AX_GROWTH_NONE`):** Only `Chunk 0` exists. When full, allocations return `NULL` and record `AX_ERR_OUT_OF_MEMORY`.
- **External buffer mode (`ax_arena_create_with_buffer`):** `Chunk 0` wraps the caller's stack/static/heap buffer with `owns_memory = false` so `ax_arena_destroy()` never calls `free()` on it.
- **Fixed chunk growth (`AX_GROWTH_FIXED`):** New chunks have size `max(initial_capacity, min_needed_for_request)`.
- **Geometric chunk growth (`AX_GROWTH_GEOMETRIC`):** New chunks scale from the tail chunk's capacity by `growth_factor_num / growth_factor_den` (default `2/1`), clamped to `max_chunk_size` (if non-zero) and floored at `min_needed_for_request`.
- **Global total limit (`max_total_bytes`):** If non-zero, total reserved bytes across all chunks never exceed `max_total_bytes`, returning `AX_ERR_CAPACITY_LIMIT` when exhausted.

### 3.2 Bump Pointer Fast Path (`AX_FLAG_CANARIES` disabled)
Each chunk maintains `base` (`uint8_t *`), `capacity`, and `used`.
For a request `(size, align)`:
1. Compute `curr_addr = (uintptr_t)chunk->base + chunk->used`.
2. Align up: `aligned_addr = (curr_addr + align - 1) & ~(align - 1)` (with pre-addition overflow checks).
3. `align_waste = aligned_addr - curr_addr`.
4. `next_offset = chunk->used + align_waste + size`.
5. If `next_offset <= chunk->capacity`, commit `chunk->used = next_offset` and return `chunk->base + chunk->used - size`.

No per-allocation headers or free lists exist on the fast path.

### 3.3 Canary-Guarded Layout (`AX_FLAG_CANARIES` enabled)
When `AX_FLAG_CANARIES` is active, each allocation inside a chunk is stored as:

```text
+--------------------+------------------+-------------+----------------+------------------+
| ax_canary_record_t | Alignment Pad    | Head Canary | User Payload   | Tail Canary      |
| (32 bytes on x64)  | (0..align-1 B)   | (8 bytes)   | (size bytes)   | (8 bytes)        |
+--------------------+------------------+-------------+----------------+------------------+
^                                       ^             ^                ^
record_offset                           user_off - 8  user_off         user_off + size
```

- All header and canary reads/writes use `memcpy` to remain strict-aliasing and alignment-safe in ISO C17.
- Head and tail canary 64-bit values are XORed with their chunk-relative offsets (`user_offset` and `user_offset + user_size`), preventing relocated byte patterns from matching.
- `ax_arena_verify_canaries()` walks every chunk from offset `0` to `chunk->used` validating record invariants and both guards.

### 3.4 Checkpoints, Rewind, and Reset
- **Generation counter:** `arena->generation` increments on every `ax_arena_reset()`. Checkpoints store `generation` and `arena` pointer so stale or cross-arena checkpoints are safely rejected (`AX_ERR_INVALID_CHECKPOINT`).
- **Multi-chunk rewind:** Rewinding to a checkpoint in `Chunk k` restores `Chunk k` offsets/counters, resets all chunks `> k` to `used = 0` (keeping them linked for zero-malloc reuse), and scrubs freed ranges if `AX_FLAG_POISON` or `AX_FLAG_ZERO_ON_RESET` is enabled.
- **Reset modes:**
  - `AX_RESET_KEEP_CHUNKS`: resets `used = 0` across all chunks and sets `current = head`. Subsequent allocations reuse existing chunks without calling `malloc()`.
  - `AX_RESET_RELEASE_CHUNKS`: frees chunks `1..N-1`, keeping only `Chunk 0`.

---

## 4. Fragmentation & Telemetry Metrics
ARENA-X separates overhead into exact, non-overlapping components:
- **`live_requested_bytes`**: sum of `size` passed by the caller for active allocations.
- **`alignment_waste_bytes`**: bytes inserted solely to satisfy alignment constraints.
- **`canary_overhead_bytes`**: fixed record + head/tail guard bytes when `AX_FLAG_CANARIES` is enabled.
- **`skipped_tail_bytes`**: bytes left unused at the end of chunks `0 .. current-1` when an allocation did not fit and spilled into a later chunk.
- **`unused_tail_bytes`**: `total_reserved_bytes - total_used_bytes`.
- **`utilization_ratio`**: `live_requested_bytes / total_reserved_bytes`.
- **`internal_fragmentation_ratio`**: `(alignment_waste_bytes + canary_overhead_bytes + skipped_tail_bytes) / (total_used_bytes + skipped_tail_bytes)`.

---

## 5. Readiness for Task 2 (Raylib GUI)
Task 2 can read `ax_stats_t` via `ax_arena_get_stats()` and iterate `0 .. ax_arena_chunk_count() - 1` via `ax_arena_get_chunk_info()` every frame to visualize:
- Per-chunk capacity bars divided into requested payload, alignment waste, canary overhead, skipped tail, and free tail.
- Live watermark / peak usage, growth policy behavior, and canary corruption alerts.
