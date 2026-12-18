# ARENA-X Testing Guide

## 1. Overview
ARENA-X uses a lightweight, dependency-free C17 unit testing harness (`tests/test_framework.h`) integrated with **CTest**.

Three test suites cover core, advanced, and GUI integration behavior:
1. `test_arena_basic` (`tests/test_arena_basic.c`)
2. `test_arena_advanced` (`tests/test_arena_advanced.c`)
3. `test_gui_integration` (`tests/test_gui_integration.c`)

---

## 2. Test Coverage Matrix

### `test_arena_basic` (5 tests)
| Test | Verifies |
| :--- | :--- |
| `test_create_destroy_default` | Default config (`AX_DEFAULT_CHUNK_SIZE`), initial chunk count, initial zeroed statistics, safe `ax_arena_destroy(NULL)`. |
| `test_invalid_inputs` | `NULL` arena pointers, zero-size allocations (`AX_ERR_INVALID_SIZE`), non-power-of-two alignments (`0, 3, 12`), `SIZE_MAX` overflow handling, `NULL` external buffer, invalid geometric factor (`< 1x`), `initial_capacity > max_total_bytes`, invalid reset modes. |
| `test_alignment_invariants` | Unaligned 1-byte offsets followed by alignments `1, 2, 4, 8, 16, 32, 64, 128, 256` bytes, checking `((uintptr_t)ptr % align) == 0`. |
| `test_zero_initialized_and_helpers` | `ax_alloc_zero()` and `ax_alloc_zero_aligned()` override `AX_FLAG_POISON` (`0xCD`) with `0x00`; verifies `ax_strdup()` and `ax_memdup()`. |
| `test_fixed_capacity_bounds_and_reset` | `ax_arena_create_with_buffer()` with `AX_FLAG_ZERO_ON_RESET`, OOM enforcement at fixed capacity (`AX_ERR_OUT_OF_MEMORY`), zeroing on reset, and full capacity recovery. |

### `test_arena_advanced` (5 tests)
| Test | Verifies |
| :--- | :--- |
| `test_fixed_chunk_growth_and_oversized` | `AX_GROWTH_FIXED` spawning new chunks, oversized single allocations (`1024` bytes aligned to `64` inside a `256`-byte chunk arena), `AX_RESET_KEEP_CHUNKS` zero-malloc chunk reuse, and `AX_RESET_RELEASE_CHUNKS` shrinking back to 1 chunk. |
| `test_geometric_growth_and_caps` | `AX_GROWTH_GEOMETRIC` (2x scaling: `128 -> 256 -> 512`), `max_chunk_size` clamping, `max_total_bytes` (`1024`) clamping on last chunk, and `AX_ERR_CAPACITY_LIMIT` enforcement. |
| `test_checkpoints_and_multichunk_rewind` | Nested `ax_arena_mark()` / `ax_arena_rewind()` across 3 chunks, `0xDD` poisoning of rewound memory, idempotent rewind, data preservation before checkpoint, exact stats restoration, and stale checkpoint rejection after `ax_arena_reset()` (`AX_ERR_INVALID_CHECKPOINT`). |
| `test_canary_guards_detect_underflow_and_overflow` | `AX_FLAG_CANARIES` integrity verification under aligned allocations, detection of a deliberate 1-byte tail overflow (`b[48]`) and 1-byte head underflow (`p[-1]`), and `AX_ERR_CANARY_CORRUPTED`. |
| `test_statistics_and_fragmentation_metrics` | Exact accounting invariant `total_used_bytes == live_requested_bytes + alignment_waste_bytes + canary_overhead_bytes` plus `utilization_ratio` and `internal_fragmentation_ratio`. |

---

## 3. Running Tests

### Using PowerShell helper script
```powershell
.\scripts\build_and_test.ps1 -BuildType Release
```

### Using CMake + CTest directly
With MSYS2 UCRT64 GCC:
```bash
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure -V
```

With Visual Studio 2022 Developer Command Prompt (x64):
```cmd
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure -V
```

---

## 4. Latest Verified Test Run
- **Compiler used:** MSVC 19.42.34435.0 (`-std:c17 /W4 /WX`, Release) on Windows x64 (MSYS2 UCRT64 GCC was not installed on this host).
- **Result:** `3/3` CTest suites passed (`arena_x_basic`: 5/5 passed, `arena_x_advanced`: 5/5 passed, `arena_x_gui_integration`: ALL CHECKS PASSED; 0 failures).
