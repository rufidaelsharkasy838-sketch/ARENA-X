# ARENA-X — Project Engineering & Governance Rules

## 1. Project Identity
- **Project Name:** ARENA-X
- **Language:** ISO C17 (`-std=c17` / `/std:c17`) exclusively. No C++, Python, JavaScript, or other implementation languages.
- **Target OS:** Windows (primary), portable across POSIX where standard C17 suffices.
- **Build System:** CMake (>= 3.20 recommended).
- **Primary Compiler Target:** GCC (MSYS2 UCRT64), with clean compatibility for MSVC C17 and Clang C17.
- **Project Phases:**
  - **Task 1 (Current):** Core arena allocator engine, advanced features, unit tests, `malloc`/`free` benchmarks, and full documentation.
  - **Task 2 (Future):** Graphical visualization and interactive memory inspector using **Raylib**. Do not build GUI code in Task 1, but keep public telemetry/chunk-inspection APIs clean and UI-ready.

---

## 2. Permanent Technical Requirements
1. **Strict C17 Compliance:**
   - All source and header files must compile cleanly under ISO C17 (`-std=c17`).
   - Do not use GNU-only extensions (`typeof`, statement expressions, zero-length arrays `T x[0]`, void pointer arithmetic) in public headers or core source files.
   - Use standard C17 headers: `<stddef.h>`, `<stdint.h>`, `<stdbool.h>`, `<stdalign.h>`, `<string.h>`, `<stdlib.h>`, `<stdio.h>`, `<time.h>`.
   - Where Windows-specific high-resolution timing is used in benchmarks (`QueryPerformanceCounter`), isolate it behind `#ifdef _WIN32` with a standard C17 `timespec_get(..., TIME_UTC)` fallback.
2. **Compiler Warnings as Quality Gate:**
   - GCC / Clang: `-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion` (or documented clean warning profile).
   - MSVC: `/W4 /std:c17`.
3. **Public API Naming Convention:**
   - All public types, enums, macros, and functions use the `ax_` or `AX_` prefix (`ax_arena_t`, `ax_arena_create`, `ax_alloc`, etc.).
   - Public headers live in `include/`. Internal headers and implementations live in `src/`.
4. **Memory & Safety Rules:**
   - Every allocation path must check for `NULL` arena pointers, zero sizes, non-power-of-two alignments, and `size_t` / `uintptr_t` integer overflow before pointer arithmetic.
   - Never invoke Undefined Behavior (no unaligned pointer dereferences—use `memcpy` for canary headers/footers; no out-of-bounds pointer formation; no reading freed memory).
   - No memory leaks in the library, examples, tests, or benchmarks.
5. **Honest Engineering Rule:**
   - Never implement fake features or claim security/diagnostic guarantees that the code does not enforce.
   - Document exact capabilities and limitations of canary guards, memory poisoning, and fragmentation metrics.

---

## 3. Architecture Rules
- **`include/arena_x.h`:** Single primary public header exposing configuration, error codes, core allocation API, checkpoint/rewind API, diagnostics/canaries, statistics, and chunk inspection API.
- **`src/arena_internal.h`:** Private chunk structures, overflow-safe alignment helpers, poison byte constants, and canary layout definitions.
- **`src/arena_core.c`:** Arena creation/destruction, buffer-backed initialization, bump allocation, aligned/zeroed allocation, fixed and geometric chunk growth, reset policies, and checkpoint/rewind.
- **`src/arena_diag.c`:** Canary verification, memory poisoning helpers, fragmentation & usage statistics, and chunk snapshot inspection (used by tests, benchmarks, and future Task 2 GUI).
- **Zero Global Mutable State:** All arena state resides inside `ax_arena_t` instances so multiple independent arenas can coexist safely (including inside a future Raylib render loop).

---

## 4. Testing Rules
1. Every public function and error path must have automated test coverage.
2. Tests live in `tests/` and are registered with CTest via `CMakeLists.txt`.
3. Required test categories:
   - Initialization, external buffer initialization, destruction, and `NULL`/invalid argument handling.
   - Alignment invariants (1, 2, 4, 8, 16, 32, 64, 128, 256 bytes) and overflow protection.
   - Zero-initialized allocations (`ax_alloc_zero`) and bounds enforcement (`AX_GROWTH_NONE`).
   - Chunked growth (`AX_GROWTH_FIXED` and `AX_GROWTH_GEOMETRIC`), oversized allocations, and chunk reuse across resets.
   - Checkpoints (`ax_arena_mark` / `ax_arena_rewind`), nested checkpoints, and stale checkpoint rejection across resets.
   - Canary guard integrity under normal usage and corruption detection on deliberate 1-byte underflow/overflow tests.
   - Memory poisoning verification on chunk allocation, rewind, and reset.
   - Statistics accuracy (`used`, `reserved`, `requested`, `alignment_waste`, `canary_overhead`, `peak`, `chunk_count`).
4. All tests must pass with zero warnings and exit code `0`.

---

## 5. Bonus & Advanced Requirements
- Chunked/growing arena with `AX_GROWTH_NONE`, `AX_GROWTH_FIXED`, and `AX_GROWTH_GEOMETRIC` policies.
- Optional max-chunk-size cap and total-capacity cap (`max_total_bytes`).
- Checkpoint / mark / rewind across single and multiple chunks with generation validation.
- Real-time memory usage and fragmentation analysis (`ax_stats_t` and `ax_arena_get_chunk_info`).
- Optional head & tail canary guards (`AX_FLAG_CANARIES`) verified on demand or on reset/destroy.
- Optional memory poisoning (`AX_FLAG_POISON`) on allocation, rewind, reset, and destruction.
- Reproducible C17 benchmarks comparing ARENA-X strategies against standard `malloc`/`free` with CSV export.

---

## 6. Final Acceptance Criteria
- **Task 1 Complete When:**
  1. Complete directory tree (`include/`, `src/`, `tests/`, `benchmarks/`, `examples/`, `scripts/`, `docs/`) exists and is cleanly organized.
  2. Library compiles cleanly as C17 with zero errors.
  3. All unit tests pass via CTest.
  4. Benchmarks compile, execute, and write real measured CSV results into `benchmarks/results/`.
  5. Documentation (`README.md`, `ARCHITECTURE.md`, `API_REFERENCE.md`, `TESTING.md`, `BENCHMARKS.md`, `DEFENSE_GUIDE.md`, `PROJECT_STATUS.md`) accurately reflects the actual code and actual measured outputs.
- **Task 2 Complete When (Future):**
  1. Raylib is integrated via CMake.
  2. Interactive GUI visualizes live chunks, bump pointers, fragmentation, canary health, and allocation workloads using `arena_x`'s inspection APIs.
